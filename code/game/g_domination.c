/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/
#include "g_local.h"
#include <limits.h>

// Retail 0x1004ace0: signed progress, red negative and blue positive.
// Each map point owns its progress and capturer; level only owns the bounded
// point registry and the score batch so simultaneous ticks rank together.
static int DomDeadline( void ) {
	long long deadline = (long long)level.time + (long long)g_domScoreRate.integer * 1000;
	return deadline > INT_MAX ? INT_MAX : deadline < 1 ? 1 : (int)deadline;
}

static int DomStep( double value ) {
	// Server cvars can contain non-finite or out-of-range values. Limit
	// the conversion, not ordinary capture progress or its rounding order.
	if ( value != value ) return 0;
	if ( value > INT_MAX / 2 ) return INT_MAX / 2;
	if ( value < -INT_MAX / 2 ) return -INT_MAX / 2;
	return (int)value;
}

static void DomEvent( gentity_t *point, qboolean neutral ) {
	gentity_t *event = G_TempEntity(neutral ? point->s.pos.trBase : vec3_origin, EV_GLOBAL_TEAM_SOUND);
	event->r.svFlags |= SVF_BROADCAST;
	event->s.eventParm = 23;
	event->s.modelindex2 = point->s.modelindex2;
	if ( !neutral ) {
		event->s.powerups = level.warmupTime ? 0 : point->s.powerups;
		if ( level.warmupTime && point->activator && point->activator->client ) {
			// Retail 0x1004b4ad excludes the warmup capturer from this sound.
			event->r.svFlags |= SVF_NOTSINGLECLIENT;
			event->r.singleClient = point->activator->client->ps.clientNum;
		}
	}
}

static void DomAwards( gentity_t *point, gentity_t **players, int count ) {
	int i;
	for ( i = 0; i < count; ++i ) {
		gentity_t *player = players[i];
		gclient_t *cl = player->client;
		qboolean capture = player == point->activator;
		if ( capture ) {
			cl->pers.teamState.captures++;
			cl->stats.captures++;
			G_StatsReportMedal( player, "CAPTURE", cl->stats.captures );	// retail 0x1004abcc
			cl->ps.persistant[PERS_CAPTURES]++;
		} else {
			cl->pers.teamState.assists++;
			cl->stats.assists++;
			G_StatsReportMedal( player, "ASSIST", cl->stats.assists );
			cl->ps.persistant[PERS_ASSIST_COUNT]++;
		}
		cl->ps.eFlags = (cl->ps.eFlags & ~EF_AWARDS) | (capture ? EF_AWARD_CAP : EF_AWARD_ASSIST);
		cl->rewardTime = level.time + REWARD_SPRITE_TIME;
		AddScore(player, point->r.currentOrigin, capture ? 25 : 15);
	}
}

static void DomCapture( gentity_t *point ) {
	gentity_t *players[TEAM_NUM_TEAMS][MAX_CLIENTS];
	int counts[TEAM_NUM_TEAMS] = { 0 }, i, team, delta, old = point->health;
	double fbase, raw = 0.0;
	qboolean contestedNeutral = qfalse, crossedZero = qfalse;
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *player = &g_entities[i];
		vec3_t distance;
		float squared;
		if ( !player->inuse || !player->client || player->client->pers.connected != CON_CONNECTED || player->health <= 0 ) continue;
		team = player->client->sess.sessionTeam;
		if ( team != TEAM_RED && team != TEAM_BLUE ) continue;
		VectorSubtract(point->r.currentOrigin, player->r.currentOrigin, distance);
		squared = (float)((double)distance[0]*distance[0] + (double)distance[1]*distance[1] + (double)distance[2]*distance[2]);
		if ( squared <= (double)point->count * point->count ) players[team][counts[team]++] = player;
	}
	team = counts[TEAM_RED] ? (counts[TEAM_BLUE] ? TEAM_FREE : TEAM_RED) : counts[TEAM_BLUE] ? TEAM_BLUE : TEAM_FREE;
	if ( team ) {
		qboolean found = qfalse;
		for ( i = 0; i < counts[team]; ++i ) if ( players[team][i] == point->activator ) found = qtrue;
		if ( !found ) point->activator = players[team][0];
	} else if ( counts[TEAM_RED] && counts[TEAM_BLUE] ) point->activator = NULL;
	point->s.otherEntityNum2 = team ? counts[team] : 0;
	fbase = g_domCapTime.integer > 0 ? (double)level.msec / (double)g_domCapTime.integer : 0.0;
	if ( g_domNeutralFlag.integer && g_domEnableContention.integer && counts[TEAM_RED] && counts[TEAM_BLUE] ) {
		raw = old ? fbase * (1.0 + (double)g_domTeammateCapScale.value) * (old > 0 ? -1.0 : 1.0) : 0.0;
	} else {
		if ( counts[TEAM_RED] ) raw -= fbase * (1.0 + (double)g_domTeammateCapScale.value * (counts[TEAM_RED] - 1));
		if ( counts[TEAM_BLUE] ) raw += fbase * (1.0 + (double)g_domTeammateCapScale.value * (counts[TEAM_BLUE] - 1));
	}
	if ( raw == 0.0 ) {
		delta = 0;
		point->wait = 0.0f;
	} else if ( raw != raw || raw >= INT_MAX / 2 || raw <= -INT_MAX / 2 ) {
		delta = DomStep(raw);
		point->wait = 0.0f;
	} else {
		double total = raw + (double)point->wait;
		delta = DomStep(total);
		point->wait = (float)(total - (double)delta);
	}
	if ( g_domNeutralFlag.integer && g_domEnableContention.integer && counts[TEAM_RED] && counts[TEAM_BLUE] ) {
		contestedNeutral = delta && ((old < 0 && old + delta >= 0) || (old > 0 && old + delta <= 0));
	}
	point->health = (int)Com_Clamp(-1000, 1000, (float)((double)old + delta));
	point->s.generic1 = abs(point->health) / 10;
	point->s.eventParm = point->health > 0 ? TEAM_BLUE : TEAM_RED;
	if ( counts[TEAM_RED] && counts[TEAM_RED] == counts[TEAM_BLUE] ) point->s.weapon = 2;
	else if ( counts[TEAM_RED] && counts[TEAM_BLUE] ) point->s.weapon = 1;
	else point->s.weapon = ((!point->s.modelindex2 && point->s.generic1 > 0 && point->s.generic1 < 100)
		|| (point->s.generic1 && point->s.generic1 < g_domDistressThreshold.value)) ? 1 : 0;
	if ( !delta ) return;
	crossedZero = point->s.modelindex2 && ((old < 0 && delta > 0 && (double)old + delta >= 0.0)
		|| (old > 0 && delta < 0 && (double)old + delta <= 0.0) || old == 0);
	if ( contestedNeutral || crossedZero ) {
		if ( !g_domNeutralFlag.integer && !contestedNeutral ) point->health = point->s.modelindex2 == TEAM_RED ? 1000 : -1000;
		point->s.modelindex2 = TEAM_FREE;
		if ( g_domNeutralFlag.integer || contestedNeutral ) {
			point->health = 0;
			point->wait = 0.0f;
			DomEvent(point, qtrue);
		}
	}
	if ( abs(point->health) == 1000 && !point->s.modelindex2 ) {
		team = point->health < 0 ? TEAM_RED : TEAM_BLUE;
		point->s.modelindex2 = team;
		point->wait = 0.0f;
		point->s.generic1 = 100;
		point->s.eventParm = team;
		point->s.weapon = 0;
		DomEvent(point, qfalse);
		DomAwards(point, players[team], counts[team]);
	}
}

static void DomScore( gentity_t *point ) {
	int red, blue, oldRed, oldBlue;
	point->nextthink = DomDeadline();
	if ( level.warmupTime || level.intermissiontime || level.intermissionQueued ) return;
	if ( point->s.modelindex2 ) level.domPending[point->s.modelindex2]++;
	if ( ++level.domTickCount < level.domPointCount ) return;
	// Retail 0x1004b649, once every point has ticked and before the scores
	// move: when the first point's owner also holds two more (points no
	// longer in use count), each of that team's players is asked for
	// achievement 0x29, earned as the hold time (gclient +0x88c) passes
	// thirty, and the hold time grows by g_domScoreRate.
	{
		const int	owner = level.domPoints[0]->s.modelindex2;
		int			held = 0, i;

		for ( i = 0; i < level.domPointCount; ++i ) {
			const gentity_t *other = level.domPoints[i];
			if ( !other->inuse || ( other->s.modelindex2 && other->s.modelindex2 == owner ) ) held++;
		}
		if ( held >= 3 ) {
			for ( i = 0; i < level.maxclients; ++i ) {
				gclient_t *cl = g_entities[i].client;
				long long next;
				if ( !cl || (int)cl->sess.sessionTeam != owner ) continue;
				// a server's score rate can be anything: add without overflowing
				next = (long long)cl->stats.domHoldTime + g_domScoreRate.integer;
				if ( G_SteamAchievementLacks( &g_entities[i], 0x29 ) && cl->stats.domHoldTime < 30
					&& next >= 30 ) G_SteamAchievementUnlock( &g_entities[i], 0x29 );
				cl->stats.domHoldTime = next > INT_MAX ? INT_MAX : next < INT_MIN ? INT_MIN : (int)next;
			}
		}
	}
	oldRed = level.teamScores[TEAM_RED]; oldBlue = level.teamScores[TEAM_BLUE];
	red = oldRed + level.domPending[TEAM_RED]; blue = oldBlue + level.domPending[TEAM_BLUE];
	if ( (oldRed <= oldBlue && red > blue) || (oldBlue <= oldRed && blue > red) ) {
		gentity_t *event = G_TempEntity(vec3_origin, EV_GLOBAL_TEAM_SOUND);
		event->r.svFlags |= SVF_BROADCAST;
		event->s.eventParm = red > blue ? GTS_REDTEAM_TOOK_LEAD : GTS_BLUETEAM_TOOK_LEAD;
	}
	level.teamScores[TEAM_RED] = red; level.teamScores[TEAM_BLUE] = blue;
	level.domTickCount = 0;
	memset(level.domPending, 0, sizeof(level.domPending));
	CalculateRanks();
}

static void DomPlace( gentity_t *point ) {
	vec3_t end, start, mins = { -15, -15, -15 }, maxs = { 15, 15, 35 };
	trace_t trace;
	VectorCopy(point->r.currentOrigin, start);
	VectorCopy(start, end); end[2] -= 256;
	trap_Trace(&trace, start, mins, maxs, end, ENTITYNUM_NONE, CONTENTS_SOLID);
	if ( trace.startsolid ) {
		start[2] += 128;
		trap_Trace(&trace, start, mins, maxs, end, ENTITYNUM_NONE, CONTENTS_SOLID);
	}
	if ( !trace.startsolid && trace.fraction < 1 ) {
		G_SetOrigin(point, trace.endpos);
		trap_LinkEntity(point);
	}
	point->nextthink = DomDeadline();
	point->think = DomScore;
	point->frameThink = DomCapture;
}

/*
Warpath (g_warpath.c): one point without a map entity, moved every frame.
Same fields as a map point with identifier 0 (A); it scores and captures
from the start instead of dropping to the floor first.
*/
static void DomInitPoint( gentity_t *point, int radius, int identifier, void (*thinkFn)(gentity_t *), int nextThink ) {
	point->r.svFlags |= SVF_BROADCAST;
	point->health = 0;
	point->wait = 0.0f;
	point->count = radius;
	point->s.groundEntityNum = point->count;
	point->s.loopSound = G_SoundIndex("sound/ambient/loop_elec_hum_01_short.wav");
	point->s.modelindex = G_ModelIndex("models/flag3/d_flag3.md3");
	point->s.modelindex2 = TEAM_FREE;
	point->s.powerups = identifier;
	point->think = thinkFn;
	point->nextthink = nextThink;
	trap_LinkEntity(point);
}

static gentity_t *DomSpawnPointAt( const vec3_t origin, int radius, int identifier, void (*thinkFn)(gentity_t *), int nextThink ) {
	gentity_t *point;
	if ( level.domPointCount >= ARRAY_LEN(level.domPoints) ) return NULL;
	point = G_Spawn();
	point->classname = "team_dom_point";
	G_SetOrigin(point, (float *)origin);
	DomInitPoint(point, radius, identifier, thinkFn, nextThink);
	level.domPoints[level.domPointCount++] = point;
	return point;
}

gentity_t *G_SpawnMovingDomPoint( const vec3_t origin, int radius ) {
	gentity_t *point;
	if ( g_gametype.integer != GT_DOMINATION ) return NULL;
	point = DomSpawnPointAt(origin, radius, 0, DomScore, DomDeadline());
	if ( point ) point->frameThink = DomCapture;
	return point;
}

void SP_team_dom_point( gentity_t *point ) {
	int identifier = 0;
	// Warpath brings its own moving point instead of the map's points
	if ( g_gametype.integer != GT_DOMINATION || g_warpath.integer ) { G_FreeEntity(point); return; }
	if ( level.domPointCount >= ARRAY_LEN(level.domPoints) ) {
		G_Printf("Ignoring Domination point beyond the five-point limit\n");
		G_FreeEntity(point); return;
	}
	G_SpawnInt("identifier", "0", &identifier);
	// Retail spawn 0x1004bb10: radius in groundEntityNum, identifier in
	// powerups, owner in modelindex2, and signed capture progress privately.
	DomInitPoint(point, point->count, identifier, DomPlace, level.time < INT_MAX ? level.time + 1 : INT_MAX);
	level.domPoints[level.domPointCount++] = point;
}

static qboolean DomTryFloor( const vec3_t seed, vec3_t out ) {
	static const vec3_t mins = { -15, -15, -15 }, maxs = { 15, 15, 35 };
	vec3_t start, end, floorPos, top;
	trace_t tr, headTr;
	int contents;

	VectorCopy(seed, start);
	start[2] += 16.0f;
	VectorCopy(seed, end);
	end[2] -= 128.0f;
	trap_Trace(&tr, start, mins, maxs, end, ENTITYNUM_NONE, CONTENTS_SOLID);
	if ( tr.startsolid || tr.allsolid || tr.fraction >= 1.0f || tr.plane.normal[2] < 0.7f ) {
		return qfalse;
	}
	VectorCopy(tr.endpos, floorPos);
	VectorCopy(floorPos, top);
	top[2] += 40.0f;
	trap_Trace(&headTr, floorPos, mins, maxs, top, ENTITYNUM_NONE, CONTENTS_SOLID);
	if ( headTr.startsolid || headTr.allsolid || headTr.fraction < 1.0f ) {
		return qfalse;
	}
	contents = trap_PointContents(floorPos, -1);
	if ( contents & (CONTENTS_LAVA | CONTENTS_SLIME | CONTENTS_NODROP) ) {
		return qfalse;
	}
	VectorCopy(floorPos, out);
	return qtrue;
}

static qboolean DomStartsWith( const char *text, const char *prefix ) {
	while ( *prefix ) {
		if ( *text++ != *prefix++ ) return qfalse;
	}
	return qtrue;
}

static int DomLoadPointsFile( int maxPoints, int defaultRadius ) {
	char path[128], buf[2048], *p, *end;
	fileHandle_t f = 0;
	int len, added = 0;

	if ( !g_mapname.string[0] ) return 0;
	Com_sprintf(path, sizeof(path), "maps/%s.dompoints", g_mapname.string);
	len = trap_FS_FOpenFile(path, &f, FS_READ);
	if ( len <= 0 || !f ) {
		if ( f ) trap_FS_FCloseFile(f);
		return 0;
	}
	if ( len >= (int)sizeof(buf) ) len = sizeof(buf) - 1;
	trap_FS_Read(buf, len, f);
	buf[len] = '\0';
	trap_FS_FCloseFile(f);

	p = buf;
	while ( *p && level.domPointCount < maxPoints && level.domPointCount < ARRAY_LEN(level.domPoints) ) {
		vec3_t origin;
		int radius = defaultRadius;
		double x, y, z, r;
		while ( *p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' ) ++p;
		if ( !*p ) break;
		if ( *p == '#' || (p[0] == '/' && p[1] == '/') ) {
			while ( *p && *p != '\n' ) ++p;
			continue;
		}
		x = strtod(p, &end); if ( end == p ) { while ( *p && *p != '\n' ) ++p; continue; } p = end;
		y = strtod(p, &end); if ( end == p ) { while ( *p && *p != '\n' ) ++p; continue; } p = end;
		z = strtod(p, &end); if ( end == p ) { while ( *p && *p != '\n' ) ++p; continue; } p = end;
		while ( *p == ' ' || *p == '\t' ) ++p;
		if ( *p && *p != '\r' && *p != '\n' && *p != '#' && !(p[0] == '/' && p[1] == '/') ) {
			r = strtod(p, &end);
			if ( end != p && r > 16.0 ) {
				radius = (int)r;
				p = end;
			}
		}
		while ( *p && *p != '\n' ) ++p;
		VectorSet(origin, (float)x, (float)y, (float)z);
		if ( DomSpawnPointAt(origin, radius, level.domPointCount + 1, DomPlace,
				level.time < INT_MAX ? level.time + 1 : INT_MAX) ) {
			added++;
		}
	}
	return added;
}

static void DomTrimToCount( int target ) {
	qboolean keep[ARRAY_LEN(level.domPoints)] = { qfalse };
	gentity_t *kept[ARRAY_LEN(level.domPoints)];
	int i, j, bestA = 0, bestB = 0, keptCount = 0;
	float bestD2 = -1.0f;

	if ( level.domPointCount <= target || target <= 0 ) return;
	for ( i = 0; i < level.domPointCount; ++i ) {
		for ( j = i + 1; j < level.domPointCount; ++j ) {
			float d2 = DistanceSquared(level.domPoints[i]->r.currentOrigin, level.domPoints[j]->r.currentOrigin);
			if ( d2 > bestD2 ) {
				bestD2 = d2;
				bestA = i;
				bestB = j;
			}
		}
	}
	keep[bestA] = qtrue;
	keptCount = 1;
	if ( target >= 2 && bestB != bestA ) {
		keep[bestB] = qtrue;
		keptCount = 2;
	}
	while ( keptCount < target ) {
		int pick = -1;
		float maxMinD2 = -1.0f;
		for ( i = 0; i < level.domPointCount; ++i ) {
			float minD2 = 1e30f;
			if ( keep[i] ) continue;
			for ( j = 0; j < level.domPointCount; ++j ) {
				float d2;
				if ( !keep[j] ) continue;
				d2 = DistanceSquared(level.domPoints[i]->r.currentOrigin, level.domPoints[j]->r.currentOrigin);
				if ( d2 < minD2 ) minD2 = d2;
			}
			if ( minD2 > maxMinD2 ) {
				maxMinD2 = minD2;
				pick = i;
			}
		}
		if ( pick < 0 ) break;
		keep[pick] = qtrue;
		keptCount++;
	}
	keptCount = 0;
	for ( i = 0; i < level.domPointCount; ++i ) {
		if ( keep[i] ) kept[keptCount++] = level.domPoints[i];
		else G_FreeEntity(level.domPoints[i]);
	}
	for ( i = 0; i < keptCount; ++i ) {
		level.domPoints[i] = kept[i];
		level.domPoints[i]->s.powerups = i + 1;
	}
	level.domPointCount = keptCount;
}

typedef struct {
	vec3_t origin;
	qboolean isItem;
	qboolean awayFromSpawns;
} domAnchor_t;

static void DomAutoPlacePoints( int target, int radius ) {
	domAnchor_t anchors[128];
	vec3_t spawns[64], chosen[ARRAY_LEN(level.domPoints)];
	int anchorCount = 0, spawnCount = 0, chosenCount = 0;
	int i, j, k, nextTick = level.time < INT_MAX ? level.time + 1 : INT_MAX;

	for ( i = MAX_CLIENTS; i < level.num_entities && spawnCount < ARRAY_LEN(spawns); ++i ) {
		const gentity_t *e = &g_entities[i];
		if ( !e->inuse || !e->classname ) continue;
		if ( !Q_stricmp(e->classname, "info_player_deathmatch") || DomStartsWith(e->classname, "team_CTF_") ) {
			VectorCopy(e->s.origin, spawns[spawnCount]);
			spawnCount++;
		}
	}
	for ( i = MAX_CLIENTS; i < level.num_entities && anchorCount < ARRAY_LEN(anchors); ++i ) {
		const gentity_t *e = &g_entities[i];
		qboolean isItem, isSpawn;
		vec3_t pos;
		if ( !e->inuse || !e->classname || (e->flags & FL_DROPPED_ITEM) ) continue;
		isItem = e->item != NULL || DomStartsWith(e->classname, "item_") || DomStartsWith(e->classname, "weapon_")
			|| DomStartsWith(e->classname, "ammo_") || DomStartsWith(e->classname, "holdable_");
		isSpawn = !Q_stricmp(e->classname, "info_player_deathmatch") || DomStartsWith(e->classname, "team_CTF_");
		if ( !isItem && !isSpawn ) continue;
		if ( !DomTryFloor(e->s.origin, pos) ) continue;
		for ( j = 0; j < anchorCount; ++j ) {
			if ( DistanceSquared(anchors[j].origin, pos) < 96.0f * 96.0f ) {
				if ( isItem && !anchors[j].isItem ) {
					VectorCopy(pos, anchors[j].origin);
					anchors[j].isItem = qtrue;
				}
				break;
			}
		}
		if ( j < anchorCount ) continue;
		VectorCopy(pos, anchors[anchorCount].origin);
		anchors[anchorCount].isItem = isItem;
		anchors[anchorCount].awayFromSpawns = qtrue;
		for ( j = 0; j < spawnCount; ++j ) {
			if ( DistanceSquared(spawns[j], pos) < 96.0f * 96.0f ) {
				anchors[anchorCount].awayFromSpawns = qfalse;
				break;
			}
		}
		anchorCount++;
	}
	if ( !anchorCount ) return;

	if ( level.domPointCount == 0 && target == 3 && anchorCount >= 3 ) {
		int bestA = 0, bestB = 1, bestC = 2;
		float bestPair = -1.0f, bestMid = -1.0f;
		vec3_t span;
		for ( i = 0; i < anchorCount; ++i ) {
			for ( j = i + 1; j < anchorCount; ++j ) {
				float score = Distance(anchors[i].origin, anchors[j].origin);
				if ( anchors[i].isItem ) score += 64.0f;
				if ( anchors[j].isItem ) score += 64.0f;
				if ( anchors[i].awayFromSpawns ) score += 48.0f;
				if ( anchors[j].awayFromSpawns ) score += 48.0f;
				if ( score > bestPair ) {
					bestPair = score;
					bestA = i;
					bestC = j;
				}
			}
		}
		for ( i = 0; i < anchorCount; ++i ) {
			float dA, dC, minD, score;
			if ( i == bestA || i == bestC ) continue;
			dA = Distance(anchors[i].origin, anchors[bestA].origin);
			dC = Distance(anchors[i].origin, anchors[bestC].origin);
			minD = dA < dC ? dA : dC;
			score = minD + (anchors[i].isItem ? 64.0f : 0.0f) + (anchors[i].awayFromSpawns ? 48.0f : 0.0f);
			if ( score > bestMid ) {
				bestMid = score;
				bestB = i;
			}
		}
		// Order A -> B -> C consistently along the A->C axis
		VectorSubtract(anchors[bestC].origin, anchors[bestA].origin, span);
		if ( DotProduct(anchors[bestA].origin, span) > DotProduct(anchors[bestC].origin, span) ) {
			int tmp = bestA; bestA = bestC; bestC = tmp;
		}
		DomSpawnPointAt(anchors[bestA].origin, radius, 1, DomPlace, nextTick);
		DomSpawnPointAt(anchors[bestB].origin, radius, 2, DomPlace, nextTick);
		DomSpawnPointAt(anchors[bestC].origin, radius, 3, DomPlace, nextTick);
		return;
	}

	for ( i = 0; i < level.domPointCount; ++i ) {
		VectorCopy(level.domPoints[i]->r.currentOrigin, chosen[chosenCount]);
		chosenCount++;
	}
	while ( level.domPointCount < target && level.domPointCount < ARRAY_LEN(level.domPoints) ) {
		int best = -1;
		float bestScore = -1.0f;
		for ( i = 0; i < anchorCount; ++i ) {
			float minD = 1e30f, score;
			for ( j = 0; j < chosenCount; ++j ) {
				float d = Distance(anchors[i].origin, chosen[j]);
				if ( d < minD ) minD = d;
			}
			score = ( chosenCount ? minD : 0.0f ) + (anchors[i].isItem ? 48.0f : 0.0f)
				+ (anchors[i].awayFromSpawns ? 32.0f : 0.0f);
			for ( k = 0; k < chosenCount; ++k ) {
				if ( DistanceSquared(anchors[i].origin, chosen[k]) < 16.0f * 16.0f ) score = -1.0f;
			}
			if ( score > bestScore ) {
				bestScore = score;
				best = i;
			}
		}
		if ( best < 0 || bestScore < 0.0f ) break;
		VectorCopy(anchors[best].origin, chosen[chosenCount]);
		chosenCount++;
		DomSpawnPointAt(anchors[best].origin, radius, level.domPointCount + 1, DomPlace, nextTick);
	}
}

void G_DominationEnsurePoints( void ) {
	int target, radius, i;

	if ( g_gametype.integer != GT_DOMINATION || g_warpath.integer ) return;
	target = g_domMaxPoints.integer > 0 && g_domMaxPoints.integer <= ARRAY_LEN(level.domPoints)
		? g_domMaxPoints.integer : ( g_domAutoPoints.integer ? 3 : level.domPointCount );
	radius = g_domCaptureRadius.integer > 0 ? g_domCaptureRadius.integer : 144;

	if ( target > 0 && level.domPointCount > target ) {
		DomTrimToCount(target);
	}
	if ( g_domAutoPoints.integer && level.domPointCount < target ) {
		if ( !level.domPointCount ) {
			DomLoadPointsFile(target, radius);
		}
		if ( level.domPointCount < target ) {
			DomAutoPlacePoints(target, radius);
		}
	}
	for ( i = 0; i < level.domPointCount; ++i ) {
		gentity_t *point = level.domPoints[i];
		if ( !point->inuse ) continue;
		if ( g_domCaptureRadius.integer > 0 ) {
			point->count = g_domCaptureRadius.integer;
		} else if ( point->count <= 0 && g_domAutoPoints.integer ) {
			point->count = 144;
		}
		point->s.groundEntityNum = point->count;
		if ( point->s.powerups <= 0 || point->s.powerups > 5 ) {
			point->s.powerups = i + 1;
		}
		if ( g_domAutoPoints.integer || g_domMaxPoints.integer ) {
			G_Printf("Domination point %c (%d) at (%.0f %.0f %.0f) r=%d\n",
				'A' + ( point->s.powerups - 1 ), point->s.powerups,
				point->r.currentOrigin[0], point->r.currentOrigin[1], point->r.currentOrigin[2],
				point->count);
		}
	}
}

void G_DominationPlayerDied( gentity_t *self, gentity_t *attacker ) {
	int team, other, before;
	gentity_t *event;

	if ( g_gametype.integer != GT_DOMINATION || g_warpath.integer || g_domKillScore.integer <= 0 ) return;
	if ( !self || !self->client || !attacker || attacker == self || !attacker->client ) return;
	if ( level.warmupTime || level.intermissiontime || level.intermissionQueued ) return;
	team = attacker->client->sess.sessionTeam;
	if ( (team != TEAM_RED && team != TEAM_BLUE) || team == self->client->sess.sessionTeam ) return;
	other = team == TEAM_RED ? TEAM_BLUE : TEAM_RED;
	before = level.teamScores[team];
	level.teamScores[team] += g_domKillScore.integer;
	if ( level.teamScores[team] == level.teamScores[other] ) {
		event = G_TempEntity(vec3_origin, EV_GLOBAL_TEAM_SOUND);
		event->r.svFlags |= SVF_BROADCAST;
		event->s.eventParm = GTS_TEAMS_ARE_TIED;
	} else if ( before <= level.teamScores[other] && level.teamScores[team] > level.teamScores[other] ) {
		event = G_TempEntity(vec3_origin, EV_GLOBAL_TEAM_SOUND);
		event->r.svFlags |= SVF_BROADCAST;
		event->s.eventParm = team == TEAM_RED ? GTS_REDTEAM_TOOK_LEAD : GTS_BLUETEAM_TOOK_LEAD;
	}
	CalculateRanks();
}

void G_RunDomination( void ) {
	int counts[TEAM_NUM_TEAMS] = { 0 }, i;
	if ( g_gametype.integer != GT_DOMINATION ) return;
	for ( i = 0; i < level.domPointCount; ++i ) {
		gentity_t *point = level.domPoints[i];
		if ( point->inuse && point->s.modelindex2 >= TEAM_RED && point->s.modelindex2 <= TEAM_BLUE ) counts[point->s.modelindex2]++;
	}
	trap_SetConfigstring(0x2bc, va("%d", counts[TEAM_RED]));
	trap_SetConfigstring(0x2bd, va("%d", counts[TEAM_BLUE]));
}

void G_DominationDefense( gentity_t *attacker, gentity_t *victim ) {
	int i;
	for ( i = 0; i < level.domPointCount; ++i ) {
		gentity_t *point = level.domPoints[i];
		vec3_t distance;
		if ( !point->inuse || point->s.modelindex2 != attacker->client->sess.sessionTeam ) continue;
		VectorSubtract(victim->r.currentOrigin, point->r.currentOrigin, distance);
		if ( VectorLength(distance) >= 500 || !trap_InPVS(point->r.currentOrigin, victim->r.currentOrigin) ) continue;
		attacker->client->pers.teamState.basedefense++;
		attacker->client->stats.defends++;
		G_StatsReportMedal( attacker, "DEFENSE", attacker->client->stats.defends );	// retail 0x1004baf4
		AddScore(attacker, victim->r.currentOrigin, 10);
		attacker->client->ps.persistant[PERS_DEFEND_COUNT]++;
		attacker->client->ps.eFlags = (attacker->client->ps.eFlags & ~EF_AWARDS) | EF_AWARD_DEFEND;
		attacker->client->rewardTime = level.time + REWARD_SPRITE_TIME;
		return;
	}
}

// Retail 0x10038b60 associates point.target with deathmatch targetnames.
// The candidate pool is bounded to 25, including repeated map associations.
gentity_t *G_DominationSpawn( gentity_t *player, vec3_t origin, vec3_t angles ) {
	gentity_t *spots[25], *point = NULL, *spot;
	int count = 0, eligible = 0, i, j;
	double minimum = (double)g_spawnMinDistance.integer * g_spawnMinDistance.integer;
	while ( (point = G_Find(point, FOFS(classname), "team_dom_point")) != NULL ) {
		if ( point->s.modelindex2 != player->client->sess.sessionTeam || !point->target ) continue;
		spot = NULL;
		while ( (spot = G_Find(spot, FOFS(classname), "info_player_deathmatch")) != NULL ) {
			if ( spot->targetname && !Q_stricmp(point->target, spot->targetname) && count < ARRAY_LEN(spots) ) spots[count++] = spot;
		}
	}
	for ( i = 0; i < count; ++i ) {
		float nearest = 100000000.0f;
		for ( j = 0; j < level.maxclients; ++j ) {
			gentity_t *other = &g_entities[j];
			vec3_t d;
			float distance;
			if ( !other->client || other->client->pers.connected == CON_DISCONNECTED || other->client->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR || other->client->ps.stats[STAT_HEALTH] <= 0 ) continue;
			VectorSubtract(spots[i]->r.currentOrigin, other->r.currentOrigin, d);
			distance = (float)((double)d[1]*d[1] + (double)d[0]*d[0] + (double)d[2]*d[2]);
			if ( distance < nearest ) nearest = distance;
		}
		if ( nearest > minimum ) spots[eligible++] = spots[i];
	}
	if ( eligible <= 1 ) return NULL;
	i = (int)((double)(rand() & 0x7fff) / 32767.0 * eligible);
	if ( i >= eligible ) return NULL;
	spot = spots[i];
	VectorCopy(spot->s.origin, origin); origin[2] += 9;
	VectorCopy(spot->s.angles, angles);
	return spot;
}
