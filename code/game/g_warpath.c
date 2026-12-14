/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

/*
Quake AfterLive: Warpath (factory qcwarpath, g_warpath 1 on Domination).

Doom (2016)'s moving King of the Hill: one capture point travels around the
map along a fixed loop, and the Demon Rune travels in lockstep on the
opposite side of the loop (half a lap away).

  Capture point  an ordinary Domination point (g_domination.c), moved every
                 frame, so capture, contest, ownership, the score per
                 g_domScoreRate, announcer, awards and HUD are retail
                 Domination.  The factory sets 8 s to capture (Doom),
                 teammates speed it up (g_domTeammateCapScale) and 1 point
                 per second for the owner.
  Kills          every enemy kill gives the killer's team g_warpathKillScore
                 points (1); suicides and team kills give nothing.
  Path           warpath/<map>.path if present, else built from the bot
                 navigation (AAS) through spawns and items, else from the
                 same anchors joined by walkable straight lines.  One lap
                 takes g_warpathLapTime seconds.  warpath_record and
                 warpath_save (sv_cheats) write a path file.
  Demon Rune     picked up by touch: g_warpathDemonTime seconds as a demon
                 with at least g_warpathDemonHealth health, damage times
                 g_warpathDemonDamage and a third of the damage taken in the
                 first 3 s.  A slain demon drops the rune where it died (its
                 own team cannot take it for 5 s, it returns to the path
                 after 20 s); an expired demon sends it back to the path
                 after g_warpathRuneRespawn seconds.

Doom's values used: 8 s capture, faster with teammates, the rune opposite
the point, 60 s as a demon, a third of the damage in its first seconds and
the 5 s lock for the demon's own team.  Point radius, lap time, kill points,
demon health and damage are our choices.
*/

#include "g_local.h"
#include "bg_fnql_ext.h"
#include "botlib.h"
#include "be_aas.h"

#define WP_MAX_POINTS		512		// what the clients get
#define WP_BUILD_POINTS		2048	// while building, before WP_Simplify
#define WP_MAX_ANCHORS		64
#define WP_LOOP_ANCHORS		7
#define WP_CHUNK			36		// path points per client command
#define WP_PICKUP_RADIUS	44.0f
#define WP_LOCK_TIME		5000	// the demon's own team waits for a dropped rune
#define WP_DROP_TIME		20000	// a dropped rune goes back to the path
#define WP_SHIELD_TIME		3000	// a new demon takes a third of the damage
#define WP_FLAG_DROP		9.0f	// the flag stands 15 u above the floor, the path is at 24
#define WP_TFL ( TFL_WALK | TFL_CROUCH | TFL_BARRIERJUMP | TFL_JUMP | TFL_LADDER \
	| TFL_WALKOFFLEDGE | TFL_AIR )	// no teleports, jump pads, lifts or water

typedef enum { RUNE_PATH, RUNE_CARRIED, RUNE_DROPPED, RUNE_COOLDOWN } runeState_t;

static const vec3_t wpMins = { -15, -15, -24 }, wpMaxs = { 15, 15, 32 };

static struct {
	vec3_t		point[WP_BUILD_POINTS];
	qboolean	portalAfter[WP_BUILD_POINTS];
	int			portalNode[WP_MAX_POINTS];
	int			escortNode, escortUntil;
	int			portalCount;
	float		along[WP_BUILD_POINTS + 1];	// distance at each point; [count] is the lap
	int			count;
	float		length;
	char		source[16];
	qboolean	active, ready, failed;
	int			giveUpAt;					// stop waiting for the AAS
	float		distance;					// the capture point's place on the loop
	gentity_t	*flag, *rune;
	runeState_t	runeState;
	int			runeUntil, lockTeam, lockUntil, carrier;
	int			recorder;					// client recording a path, or -1
	vec3_t		recorded[WP_MAX_POINTS];
	int			recordedCount;
} wp;

qboolean G_WarpathActive( void ) {
	return wp.active;
}

// ----------------------------------------------------------------------------
// path geometry
// ----------------------------------------------------------------------------

// Consecutive waypoints at a real trigger and its destination form an instant transition.
static void WP_FindPortals( void ) {
	int i, j, k;
	memset( wp.portalAfter, 0, sizeof(wp.portalAfter) );
	for ( i = MAX_CLIENTS; i < level.num_entities; ++i ) {
		const gentity_t *trigger = &g_entities[i];
		if ( !trigger->inuse || trigger->s.eType != ET_TELEPORT_TRIGGER ||
			 !trigger->target || (trigger->spawnflags & 1) ) continue;
		for ( j = 0; j < wp.count; ++j ) {
			vec3_t mins, maxs;
			VectorAdd(wp.point[j], wpMins, mins);
			VectorAdd(wp.point[j], wpMaxs, maxs);
			if ( !trap_EntityContact(mins, maxs, trigger) ) continue;
			for ( k = MAX_CLIENTS; k < level.num_entities; ++k ) {
				const gentity_t *dest = &g_entities[k];
				if ( dest->inuse && dest->targetname && !Q_stricmp(trigger->target, dest->targetname) &&
					 DistanceSquared(dest->s.origin, wp.point[(j+1) % wp.count]) < 16*16 ) {
					wp.portalAfter[j] = qtrue;
					break;
				}
			}
		}
	}
}

static void WP_Measure( void ) {
	int i;
	wp.portalCount = 0;
	wp.along[0] = 0;
	for ( i = 0; i < wp.count; ++i ) {
		wp.along[i + 1] = wp.along[i];
		if ( wp.portalAfter[i] ) wp.portalNode[wp.portalCount++] = i;
		else wp.along[i+1] += Distance(wp.point[i], wp.point[(i+1) % wp.count]);
	}
	wp.length = wp.along[wp.count];
}

static int WP_CrossedPortal( float from, float to ) {
	int i;
	for ( i = 0; i < wp.portalCount; ++i ) {
		const float distance = wp.along[wp.portalNode[i]];
		const float at = distance == wp.length ? 0 : distance;
		if ( from <= to ? from < at && at <= to : at > from || at <= to ) return wp.portalNode[i] + 1;
	}
	return 0;
}

qboolean G_WarpathEscortEntry( const gentity_t *point, const vec3_t previousGoal, const vec3_t origin, vec3_t entry ) {
	const float *entrance, *exit;
	float distance2;
	if ( !wp.ready || !point || point != wp.flag || level.time >= wp.escortUntil ) return qfalse;
	entrance = wp.point[wp.escortNode];
	exit = wp.point[(wp.escortNode + 1) % wp.count];
	distance2 = DistanceSquared(origin, entrance);
	if ( distance2 > Square(point->count) || distance2 >= DistanceSquared(origin, exit) ||
		 DistanceSquared(previousGoal, entrance) > Square(point->count) ) return qfalse;
	if ( entry ) VectorCopy(entrance, entry);
	return qtrue;
}

// position and direction at a distance along the loop
static void WP_At( float d, vec3_t pos, vec3_t dir ) {
	int lo = 0, hi = wp.count - 1;
	float f, seg;
	d = fmodf( d, wp.length );
	if ( d < 0 ) d += wp.length;
	while ( lo < hi ) {			// last point with along <= d
		const int mid = ( lo + hi + 1 ) / 2;
		if ( wp.along[mid] <= d ) lo = mid; else hi = mid - 1;
	}
	seg = wp.along[lo + 1] - wp.along[lo];
	f = seg > 0.001f ? ( d - wp.along[lo] ) / seg : 0;
	VectorSubtract( wp.point[( lo + 1 ) % wp.count], wp.point[lo], dir );
	VectorMA( wp.point[lo], f, dir, pos );
	if ( VectorNormalize( dir ) < 0.001f ) VectorSet( dir, 1, 0, 0 );
}

static void WP_Add( const vec3_t p ) {
	if ( wp.count && DistanceSquared( p, wp.point[wp.count - 1] ) < 16.0f * 16.0f ) return;
	if ( wp.count >= WP_BUILD_POINTS ) return;
	VectorCopy( p, wp.point[wp.count] );	// VectorCopy is a macro: no ++ inside
	++wp.count;
}

// distance of p from the segment a-b
static float WP_Off( const vec3_t p, const vec3_t a, const vec3_t b ) {
	vec3_t ab, ap, closest;
	float len2, f;
	VectorSubtract( b, a, ab );
	VectorSubtract( p, a, ap );
	len2 = DotProduct( ab, ab );
	f = len2 > 0.001f ? DotProduct( ap, ab ) / len2 : 0;
	f = f < 0 ? 0 : f > 1 ? 1 : f;
	VectorMA( a, f, ab, closest );
	return Distance( p, closest );
}

// drops points that lie (almost) on the line between their neighbours, with
// a growing tolerance until the loop fits the limit; the loop never leaves
// the original route by more than that tolerance
static void WP_Simplify( int limit ) {
	float tolerance;
	for ( tolerance = 2.0f; wp.count > 4; tolerance *= 1.5f ) {
		int i, n = 0;
		for ( i = 0; i < wp.count; ++i ) {
			const float *prev = n ? wp.point[n - 1] : wp.point[wp.count - 1];
			const float *next = wp.point[( i + 1 ) % wp.count];
			if ( i && !wp.portalAfter[i] && !wp.portalAfter[i-1] && WP_Off( wp.point[i], prev, next ) < tolerance && Distance( prev, next ) < 512 ) continue;
			wp.portalAfter[n] = wp.portalAfter[i];
			VectorCopy( wp.point[i], wp.point[n] );
			++n;
		}
		wp.count = n;
		if ( wp.count <= limit && tolerance >= 4.0f ) break;
		if ( tolerance > 64.0f ) break;
	}
	if ( wp.count > limit ) wp.count = limit;	// only a very long, very winding loop gets here
}

// standing origin above the floor below p, or qfalse in the void
static qboolean WP_Stand( const vec3_t p, vec3_t out ) {
	trace_t tr;
	vec3_t start, end;
	VectorCopy( p, start ); start[2] += 24;
	VectorCopy( p, end ); end[2] -= 512;
	trap_Trace( &tr, start, wpMins, wpMaxs, end, ENTITYNUM_NONE, MASK_PLAYERSOLID );
	if ( tr.startsolid || tr.fraction >= 1.0f || tr.plane.normal[2] < 0.6f ) return qfalse;
	VectorCopy( tr.endpos, out );
	return qtrue;
}

// ----------------------------------------------------------------------------
// path sources
// ----------------------------------------------------------------------------

static const char *WP_FileName( void ) {
	return va( "warpath/%s.path", g_mapname.string );
}

static qboolean WP_Load( void ) {
	fileHandle_t f;
	char *text;
	const char *p, *token;
	vec3_t v;
	int len, axis = 0;

	len = trap_FS_FOpenFile( WP_FileName(), &f, FS_READ );
	if ( len <= 0 || !f ) {
		if ( f ) trap_FS_FCloseFile( f );
		return qfalse;
	}
	text = G_Alloc( len + 1 );
	trap_FS_Read( text, len, f );
	trap_FS_FCloseFile( f );
	text[len] = 0;
	wp.count = 0;
	p = text;
	while ( 1 ) {
		token = COM_Parse( (char **)&p );
		if ( !token[0] ) break;
		v[axis++] = atof( token );
		if ( axis == 3 ) { WP_Add( v ); axis = 0; }
	}
	if ( wp.count < 4 ) { wp.count = 0; return qfalse; }
	Q_strncpyz( wp.source, "file", sizeof( wp.source ) );
	return qtrue;
}

static void WP_Save( void ) {
	fileHandle_t f;
	int i;
	char line[64];
	trap_FS_FOpenFile( WP_FileName(), &f, FS_WRITE );
	if ( !f ) return;
	Com_sprintf( line, sizeof( line ), "// Warpath loop for %s, %i points (x y z, standing origins)\n",
		g_mapname.string, wp.count );
	trap_FS_Write( line, strlen( line ), f );
	for ( i = 0; i < wp.count; ++i ) {
		Com_sprintf( line, sizeof( line ), "%i %i %i\n", (int)wp.point[i][0], (int)wp.point[i][1], (int)wp.point[i][2] );
		trap_FS_Write( line, strlen( line ), f );
	}
	trap_FS_FCloseFile( f );
}

typedef struct { vec3_t pos; int area; } wpAnchor_t;

// spawn points and items, merged within 96 u, on the floor
static int WP_Anchors( wpAnchor_t *anchors, qboolean needArea ) {
	int i, j, n = 0;
	for ( i = MAX_CLIENTS; i < level.num_entities && n < WP_MAX_ANCHORS; ++i ) {
		const gentity_t *e = &g_entities[i];
		vec3_t stand;
		qboolean near = qfalse;
		if ( !e->inuse || !e->classname ) continue;
		if ( !e->item && Q_stricmp( e->classname, "info_player_deathmatch" ) && Q_stricmp( e->classname, "info_player_start" )
			&& Q_stricmpn( e->classname, "team_CTF_", 9 ) ) continue;
		if ( !WP_Stand( e->s.origin, stand ) ) continue;
		for ( j = 0; j < n; ++j ) if ( DistanceSquared( stand, anchors[j].pos ) < 96.0f * 96.0f ) near = qtrue;
		if ( near ) continue;
		anchors[n].area = trap_AAS_PointAreaNum( stand );
		if ( needArea && ( anchors[n].area <= 0 || !trap_AAS_AreaReachability( anchors[n].area ) ) ) continue;
		VectorCopy( stand, anchors[n].pos );
		++n;
	}
	return n;
}

// k anchors spread over the map: farthest point sampling
static int WP_Spread( const wpAnchor_t *anchors, int n, int k, int *pick ) {
	vec3_t centre = { 0, 0, 0 };
	float best = -1;
	int i, j, chosen;
	if ( k > n ) k = n;
	for ( i = 0; i < n; ++i ) VectorAdd( centre, anchors[i].pos, centre );
	if ( n ) VectorScale( centre, 1.0f / n, centre );
	pick[0] = 0;
	for ( i = 0; i < n; ++i ) {
		const float d = DistanceSquared( anchors[i].pos, centre );
		if ( d > best ) { best = d; pick[0] = i; }
	}
	for ( chosen = 1; chosen < k; ++chosen ) {
		int far = -1;
		float farthest = -1;
		for ( i = 0; i < n; ++i ) {
			float nearest = 1e30f;
			for ( j = 0; j < chosen; ++j ) {
				const float d = DistanceSquared( anchors[i].pos, anchors[pick[j]].pos );
				if ( d < nearest ) nearest = d;
			}
			if ( nearest > farthest ) { farthest = nearest; far = i; }
		}
		pick[chosen] = far;
	}
	return k;
}

// cheapest closed tour through k (<= 8) anchors, first anchor fixed
static float tourBest;
static int tourOrder[WP_LOOP_ANCHORS], tourTry[WP_LOOP_ANCHORS];

static void WP_Tour( float cost[WP_LOOP_ANCHORS][WP_LOOP_ANCHORS], int k, int depth, int used, float sum ) {
	int i;
	if ( sum >= tourBest ) return;
	if ( depth == k ) {
		const float back = cost[tourTry[k - 1]][tourTry[0]];
		if ( back > 0 && sum + back < tourBest ) {
			tourBest = sum + back;
			memcpy( tourOrder, tourTry, sizeof( tourOrder ) );
		}
		return;
	}
	for ( i = 1; i < k; ++i ) {
		const float step = cost[tourTry[depth - 1]][i];
		if ( ( used & ( 1 << i ) ) || step <= 0 ) continue;
		tourTry[depth] = i;
		WP_Tour( cost, k, depth + 1, used | ( 1 << i ), sum + step );
	}
}

static qboolean WP_BestTour( float cost[WP_LOOP_ANCHORS][WP_LOOP_ANCHORS], int k ) {
	tourBest = 1e30f;
	tourTry[0] = 0;
	WP_Tour( cost, k, 1, 1, 0 );
	return tourBest < 1e29f;
}

// --- from the bot navigation ---------------------------------------------------

// one reachability at a time: the end point of each step is a walkable corner
static qboolean WP_Route( const wpAnchor_t *from, const wpAnchor_t *to ) {
	aas_predictroute_t route;
	vec3_t pos;
	int area = from->area, guard;
	VectorCopy( from->pos, pos );
	WP_Add( pos );
	for ( guard = 0; area != to->area; ++guard ) {
		if ( guard >= 512 ) return qfalse;
		memset( &route, 0, sizeof( route ) );
		trap_AAS_PredictRoute( &route, area, pos, to->area, WP_TFL, 1, 0, RSE_NONE, 0, 0, 0 );
		// no route leaves endarea at the goal and endpos where it started
		if ( route.stopevent == RSE_NOROUTE || route.endarea <= 0 || route.endarea == area ) return qfalse;
		WP_Add( route.endpos );
		area = route.endarea;
		VectorCopy( route.endpos, pos );
	}
	return qtrue;
}

static qboolean WP_BuildFromAAS( void ) {
	wpAnchor_t anchors[WP_MAX_ANCHORS], loop[WP_LOOP_ANCHORS];
	float cost[WP_LOOP_ANCHORS][WP_LOOP_ANCHORS];
	int pick[WP_LOOP_ANCHORS], n, k, i, j;

	if ( !trap_AAS_Initialized() ) return qfalse;
	n = WP_Anchors( anchors, qtrue );
	for ( k = n < WP_LOOP_ANCHORS ? n : WP_LOOP_ANCHORS; k >= 3; --k ) {
		WP_Spread( anchors, n, k, pick );
		for ( i = 0; i < k; ++i ) loop[i] = anchors[pick[i]];
		for ( i = 0; i < k; ++i ) for ( j = 0; j < k; ++j ) {
			cost[i][j] = i == j ? 0 : (float)trap_AAS_AreaTravelTimeToGoalArea( loop[i].area, loop[i].pos, loop[j].area, WP_TFL );
		}
		if ( !WP_BestTour( cost, k ) ) continue;
		wp.count = 0;
		for ( i = 0; i < k; ++i ) {
			if ( !WP_Route( &loop[tourOrder[i]], &loop[tourOrder[( i + 1 ) % k]] ) ) break;
		}
		if ( i < k ) continue;			// a leg without a walking route: fewer anchors
		if ( wp.count >= 8 ) {
			Q_strncpyz( wp.source, "aas", sizeof( wp.source ) );
			return qtrue;
		}
	}
	return qfalse;
}

// --- without navigation: anchors joined by walkable straight lines ------------

static qboolean WP_Walkable( const vec3_t a, const vec3_t b ) {
	static const vec3_t mins = { -15, -15, -6 }, maxs = { 15, 15, 30 };	// 18 u steps
	trace_t tr;
	vec3_t start, end, step, prev;
	float len;
	int i, n;
	VectorCopy( a, start ); start[2] += 18;
	VectorCopy( b, end ); end[2] += 18;
	trap_Trace( &tr, start, mins, maxs, end, ENTITYNUM_NONE, MASK_PLAYERSOLID );
	if ( tr.startsolid || tr.fraction < 1.0f ) return qfalse;
	len = Distance( a, b );
	n = (int)( len / 32.0f ) + 1;
	VectorCopy( a, prev );
	for ( i = 1; i <= n; ++i ) {		// floor all along, no gap deeper than a step down
		vec3_t ground;
		VectorSubtract( b, a, step );
		VectorMA( a, (float)i / n, step, step );
		if ( !WP_Stand( step, ground ) || ground[2] < prev[2] - 40 || ground[2] > prev[2] + 24 ) return qfalse;
		VectorCopy( ground, prev );
	}
	return qtrue;
}

static qboolean WP_BuildFromAnchors( void ) {
	static float dist[WP_MAX_ANCHORS][WP_MAX_ANCHORS];
	static signed char next[WP_MAX_ANCHORS][WP_MAX_ANCHORS];
	wpAnchor_t anchors[WP_MAX_ANCHORS];
	float cost[WP_LOOP_ANCHORS][WP_LOOP_ANCHORS];
	int pick[WP_LOOP_ANCHORS], n, k, i, j, m;

	n = WP_Anchors( anchors, qfalse );
	for ( i = 0; i < n; ++i ) for ( j = 0; j < n; ++j ) {
		dist[i][j] = i == j ? 0 : -1;
		next[i][j] = (signed char)j;
	}
	for ( i = 0; i < n; ++i ) for ( j = i + 1; j < n; ++j ) {
		if ( Distance( anchors[i].pos, anchors[j].pos ) < 1200 && WP_Walkable( anchors[i].pos, anchors[j].pos )
			&& WP_Walkable( anchors[j].pos, anchors[i].pos ) ) {
			dist[i][j] = dist[j][i] = Distance( anchors[i].pos, anchors[j].pos );
		}
	}
	for ( m = 0; m < n; ++m ) for ( i = 0; i < n; ++i ) for ( j = 0; j < n; ++j ) {	// Floyd-Warshall
		if ( dist[i][m] < 0 || dist[m][j] < 0 ) continue;
		if ( dist[i][j] < 0 || dist[i][m] + dist[m][j] < dist[i][j] ) {
			dist[i][j] = dist[i][m] + dist[m][j];
			next[i][j] = next[i][m];
		}
	}
	for ( k = n < WP_LOOP_ANCHORS ? n : WP_LOOP_ANCHORS; k >= 3; --k ) {
		WP_Spread( anchors, n, k, pick );
		for ( i = 0; i < k; ++i ) for ( j = 0; j < k; ++j ) {
			cost[i][j] = i == j ? 0 : dist[pick[i]][pick[j]] > 0 ? dist[pick[i]][pick[j]] : 0;
		}
		if ( !WP_BestTour( cost, k ) ) continue;
		wp.count = 0;
		for ( i = 0; i < k; ++i ) {
			int at = pick[tourOrder[i]], goal = pick[tourOrder[( i + 1 ) % k]], guard = 0;
			while ( at != goal && guard++ < WP_MAX_ANCHORS ) {
				WP_Add( anchors[at].pos );
				at = next[at][goal];
			}
		}
		if ( wp.count >= 4 ) {
			Q_strncpyz( wp.source, "anchors", sizeof( wp.source ) );
			return qtrue;
		}
	}
	return qfalse;
}

// ----------------------------------------------------------------------------
// clients
// ----------------------------------------------------------------------------

static void WP_ResendAll( void ) {
	int i;
	for ( i = 0; i < level.maxclients; ++i ) level.clients[i].warpathPathSent = qfalse;
}

static void WP_SendState( int clientNum ) {
	char message[MAX_STRING_CHARS];
	int i, first;
	for ( first = 0; first < wp.count; first += WP_CHUNK ) {
		int used = Com_sprintf( message, sizeof( message ), "%s %i %i", wp.portalCount ? "warpath_portalpath" : "warpath_path", first, wp.count );
		for ( i = first; i < wp.count && i < first + WP_CHUNK; ++i ) {
			used += Com_sprintf( message + used, sizeof( message ) - used, " %i %i %i",
				(int)wp.point[i][0], (int)wp.point[i][1], (int)wp.point[i][2] );
			if ( wp.portalCount ) used += Com_sprintf(message+used, sizeof(message)-used, " %i", (int)wp.portalAfter[i]);
		}
		G_FnQLExtSend( clientNum, FNQL_EXT_AFTERLIVE, message );
	}
	G_FnQLExtSend( clientNum, FNQL_EXT_AFTERLIVE, va( "warpath_ents %i %i %i",
		wp.flag ? wp.flag->s.number : -1, wp.rune ? wp.rune->s.number : -1, g_warpathRadius.integer ) );
	for ( i = 0; i < level.maxclients; ++i ) {
		if ( level.clients[i].warpathDemonUntil > level.time ) {
			G_FnQLExtSend( clientNum, FNQL_EXT_AFTERLIVE, va( "afterlive_demon %i %i", i, level.clients[i].warpathDemonUntil ) );
		}
	}
}

static void WP_Announce( const char *text ) {
	trap_SendServerCommand( -1, va( "cp \"%s\n\"", text ) );
	trap_SendServerCommand( -1, va( "print \"%s\n\"", text ) );
}

// ----------------------------------------------------------------------------
// the Demon Rune
// ----------------------------------------------------------------------------

static void WP_RuneShow( qboolean show ) {
	if ( show ) wp.rune->r.svFlags &= ~SVF_NOCLIENT;
	else wp.rune->r.svFlags |= SVF_NOCLIENT;
}

static void WP_RunePlace( const vec3_t pos, const vec3_t velocity ) {
	VectorCopy( pos, wp.rune->s.pos.trBase );
	VectorCopy( velocity, wp.rune->s.pos.trDelta );
	wp.rune->s.pos.trType = VectorLengthSquared( velocity ) > 0 ? TR_LINEAR : TR_STATIONARY;
	wp.rune->s.pos.trTime = level.time;
	VectorCopy( pos, wp.rune->r.currentOrigin );
	trap_LinkEntity( wp.rune );
}

static void WP_EndDemon( gentity_t *ent, qboolean died ) {
	gclient_t *client = ent->client;
	vec3_t ground, still = { 0, 0, 0 };
	if ( !client || !client->warpathDemonUntil ) return;
	client->warpathDemonUntil = 0;
	client->warpathShieldUntil = 0;
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_demon %i 0", (int)( ent - g_entities ) ) );
	if ( wp.runeState != RUNE_CARRIED || wp.carrier != ent - g_entities ) return;
	if ( died ) {
		if ( !WP_Stand( client->ps.origin, ground ) ) VectorCopy( client->ps.origin, ground );
		wp.runeState = RUNE_DROPPED;
		wp.runeUntil = level.time + WP_DROP_TIME;
		wp.lockTeam = client->sess.sessionTeam;
		wp.lockUntil = level.time + WP_LOCK_TIME;
		wp.rune->s.time2 = 1;
		WP_RunePlace( ground, still );
		WP_RuneShow( qtrue );
		WP_Announce( va( "%s^7 has fallen. The Demon Rune is loose!", client->pers.netname ) );
	} else {
		wp.runeState = RUNE_COOLDOWN;
		wp.runeUntil = level.time + g_warpathRuneRespawn.integer * 1000;
		WP_RuneShow( qfalse );
		trap_SendServerCommand( -1, va( "print \"%s^7 is human again.\n\"", client->pers.netname ) );
	}
	wp.carrier = -1;
}

static void WP_BecomeDemon( gentity_t *ent ) {
	gclient_t *client = ent->client;
	client->warpathDemonUntil = level.time + g_warpathDemonTime.integer * 1000;
	client->warpathShieldUntil = level.time + WP_SHIELD_TIME;
	if ( ent->health < g_warpathDemonHealth.integer ) {
		ent->health = client->ps.stats[STAT_HEALTH] = g_warpathDemonHealth.integer;
	}
	wp.runeState = RUNE_CARRIED;
	wp.carrier = (int)( ent - g_entities );
	WP_RuneShow( qfalse );
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_demon %i %i", wp.carrier, client->warpathDemonUntil ) );
	WP_Announce( va( "%s^7 became the Demon!", client->pers.netname ) );
	G_LogPrintf( "Warpath: %i demon\n", wp.carrier );
}

static void WP_RunRune( const vec3_t pos, const vec3_t velocity ) {
	int i;
	if ( !wp.rune ) return;
	switch ( wp.runeState ) {
	case RUNE_COOLDOWN:
		if ( level.time < wp.runeUntil ) return;
		wp.runeState = RUNE_PATH;
		WP_Announce( "The Demon Rune is back on the Warpath." );
		// fall through
	case RUNE_PATH:
		wp.rune->s.time2 = 0;
		WP_RunePlace( pos, velocity );
		WP_RuneShow( qtrue );
		break;
	case RUNE_DROPPED:
		if ( level.time >= wp.runeUntil ) {
			wp.runeState = RUNE_PATH;
			WP_RunePlace( pos, velocity );
		}
		break;
	case RUNE_CARRIED:
		return;
	}
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *player = &g_entities[i];
		gclient_t *cl = player->client;
		if ( !player->inuse || !cl || cl->pers.connected != CON_CONNECTED || player->health <= 0
			|| cl->ps.pm_type != PM_NORMAL || cl->warpathDemonUntil
			|| ( cl->sess.sessionTeam != TEAM_RED && cl->sess.sessionTeam != TEAM_BLUE ) ) continue;
		if ( wp.runeState == RUNE_DROPPED && cl->sess.sessionTeam == wp.lockTeam && level.time < wp.lockUntil ) continue;
		if ( DistanceSquared( cl->ps.origin, wp.rune->r.currentOrigin ) > WP_PICKUP_RADIUS * WP_PICKUP_RADIUS ) continue;
		WP_BecomeDemon( player );
		return;
	}
}

// G_Damage, after the handicap: the demon hits harder and is shielded at first
int G_WarpathScaleDamage( gentity_t *targ, gentity_t *attacker, int damage ) {
	if ( !wp.active ) return damage;
	if ( attacker && attacker != targ && attacker->client && attacker->client->warpathDemonUntil > level.time ) {
		damage = (int)( damage * g_warpathDemonDamage.value );
	}
	if ( targ && targ->client && targ->client->warpathShieldUntil > level.time ) {
		damage = ( damage + 2 ) / 3;
	}
	return damage;
}

// player_die: kill points for the team, and a slain demon drops the rune
void G_WarpathPlayerDied( gentity_t *self, gentity_t *attacker ) {
	if ( !wp.active || !self->client ) return;
	WP_EndDemon( self, qtrue );
	if ( attacker && attacker != self && attacker->client && g_warpathKillScore.integer > 0
		&& !level.warmupTime && !level.intermissiontime && !level.intermissionQueued ) {
		const int team = attacker->client->sess.sessionTeam;
		if ( ( team == TEAM_RED || team == TEAM_BLUE ) && team != self->client->sess.sessionTeam ) {
			const int other = team == TEAM_RED ? TEAM_BLUE : TEAM_RED;
			const int before = level.teamScores[team];
			level.teamScores[team] += g_warpathKillScore.integer;
			if ( before <= level.teamScores[other] && level.teamScores[team] > level.teamScores[other] ) {
				gentity_t *event = G_TempEntity( vec3_origin, EV_GLOBAL_TEAM_SOUND );
				event->r.svFlags |= SVF_BROADCAST;
				event->s.eventParm = team == TEAM_RED ? GTS_REDTEAM_TOOK_LEAD : GTS_BLUETEAM_TOOK_LEAD;
			}
			CalculateRanks();
		}
	}
}

void G_WarpathPlayerSpawned( gentity_t *ent ) {
	if ( wp.active && ent->client && ent->client->warpathDemonUntil ) WP_EndDemon( ent, qfalse );
}

void G_WarpathClientLeft( gentity_t *ent ) {
	if ( !wp.active || !ent->client ) return;
	if ( ent->client->warpathDemonUntil ) WP_EndDemon( ent, qtrue );
	if ( wp.recorder == ent - g_entities ) wp.recorder = -1;
}

// ----------------------------------------------------------------------------
// setup and frame
// ----------------------------------------------------------------------------

static void WP_Ready( void ) {
	vec3_t pos, dir;
	WP_FindPortals();
	WP_Simplify( WP_MAX_POINTS );
	WP_Measure();
	wp.ready = wp.length > 256;
	if ( !wp.ready ) {
		G_Printf( S_COLOR_YELLOW "Warpath: the %s path of %s is too short (%.0f u)\n", wp.source, g_mapname.string, wp.length );
		return;
	}
	if ( wp.portalCount ) G_Printf("Warpath: %i directed portal transitions\n", wp.portalCount);
	wp.distance = 0;
	wp.escortUntil = 0;
	WP_At( 0, pos, dir );
	if ( !wp.flag ) {
		pos[2] -= WP_FLAG_DROP;
		wp.flag = G_SpawnMovingDomPoint( pos, g_warpathRadius.integer );
	}
	if ( !wp.rune ) {
		wp.rune = G_Spawn();
		wp.rune->classname = "warpath_rune";
		wp.rune->s.eType = ET_MISSILE;
		wp.rune->s.weapon = WP_PLASMAGUN;
		wp.rune->s.generic1 = AFTERLIVE_RUNE_MARKER;
		wp.rune->r.svFlags = SVF_BROADCAST;
		wp.rune->r.ownerNum = ENTITYNUM_NONE;
		wp.runeState = RUNE_PATH;
		wp.carrier = -1;
		G_SetOrigin( wp.rune, pos );
		trap_LinkEntity( wp.rune );
	}
	WP_ResendAll();
	G_Printf( "Warpath: %s path on %s, %i points, %.0f u, a lap in %i s\n", wp.source, g_mapname.string,
		wp.count, wp.length, g_warpathLapTime.integer );
	G_LogPrintf( "Warpath: path %s %i %.0f\n", wp.source, wp.count, wp.length );
}

void G_InitWarpath( void ) {
	memset( &wp, 0, sizeof( wp ) );
	wp.recorder = -1;
	wp.carrier = -1;
	if ( !g_warpath.integer || g_gametype.integer != GT_DOMINATION ) return;
	wp.active = qtrue;
	wp.giveUpAt = level.time + 3000;	// the bot navigation finishes loading in the first frames
	if ( WP_Load() ) WP_Ready();
}

void G_RunWarpath( void ) {
	vec3_t pos, dir, velocity;
	float speed, previous, oldRune, newRune;
	int i;

	if ( !wp.active ) return;
	if ( !wp.ready ) {
		if ( wp.failed ) return;
		if ( WP_BuildFromAAS() || ( level.time >= wp.giveUpAt && WP_BuildFromAnchors() ) ) {
			WP_Ready();
		} else if ( level.time >= wp.giveUpAt ) {
			wp.failed = qtrue;
			G_Printf( S_COLOR_YELLOW "Warpath: no path for %s. Walk one with warpath_record (sv_cheats 1).\n", g_mapname.string );
			trap_SendServerCommand( -1, "print \"Warpath: this map has no path yet.\n\"" );
		}
		if ( !wp.ready ) return;
	}

	// the capture point and the rune half a lap ahead of it
	previous = wp.distance;
	speed = wp.length / ( g_warpathLapTime.value > 10 ? g_warpathLapTime.value : 10 );
	if ( !level.intermissiontime && !level.intermissionQueued && !level.timeoutStartTime ) {
		wp.distance = fmodf( wp.distance + speed * level.msec * 0.001f, wp.length );
	} else {
		speed = 0;
	}
	if ( wp.flag && wp.flag->inuse ) {
		int crossed = WP_CrossedPortal(previous, wp.distance);
		if ( crossed ) {
			wp.flag->s.eFlags ^= EF_TELEPORT_BIT;
			wp.escortNode = crossed - 1;
			wp.escortUntil = level.time + 4000;
		}
		WP_At( wp.distance, pos, dir );
		pos[2] -= WP_FLAG_DROP;
		VectorScale( dir, speed, velocity );
		VectorCopy( pos, wp.flag->s.pos.trBase );
		VectorCopy( velocity, wp.flag->s.pos.trDelta );
		wp.flag->s.pos.trType = TR_LINEAR;
		wp.flag->s.pos.trTime = level.time;
		vectoangles( dir, wp.flag->s.apos.trBase );
		VectorCopy( pos, wp.flag->r.currentOrigin );
		trap_LinkEntity( wp.flag );
	}
	oldRune = fmodf(previous + wp.length*0.5f, wp.length);
	newRune = fmodf(wp.distance + wp.length*0.5f, wp.length);
	if ( wp.runeState == RUNE_PATH && WP_CrossedPortal(oldRune, newRune) ) wp.rune->s.eFlags ^= EF_TELEPORT_BIT;
	WP_At( newRune, pos, dir );
	VectorScale( dir, speed, velocity );
	WP_RunRune( pos, velocity );

	// demons whose time is up, path for new clients, path recording
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *ent = &g_entities[i];
		gclient_t *cl = &level.clients[i];
		if ( cl->pers.connected != CON_CONNECTED ) continue;
		if ( cl->warpathDemonUntil && level.time >= cl->warpathDemonUntil ) WP_EndDemon( ent, qfalse );
		if ( !cl->warpathPathSent && cl->pers.fnqlExtConfirmed && ( G_FnQLExtensions( i ) & FNQL_EXT_AFTERLIVE ) ) {
			cl->warpathPathSent = qtrue;
			WP_SendState( i );
		}
	}
	if ( wp.recorder >= 0 ) {
		gclient_t *cl = &level.clients[wp.recorder];
		if ( cl->ps.groundEntityNum != ENTITYNUM_NONE && wp.recordedCount < WP_MAX_POINTS
			&& ( !wp.recordedCount || DistanceSquared( cl->ps.origin, wp.recorded[wp.recordedCount - 1] ) > 64.0f * 64.0f ) ) {
			VectorCopy( cl->ps.origin, wp.recorded[wp.recordedCount] );
			++wp.recordedCount;
		}
	}
}

// ----------------------------------------------------------------------------
// commands
// ----------------------------------------------------------------------------

qboolean G_WarpathCommand( gentity_t *ent, const char *cmd ) {
	const int clientNum = (int)( ent - g_entities );
	const qboolean cheats = trap_Cvar_VariableIntegerValue( "sv_cheats" ) != 0;

	if ( !Q_stricmp( cmd, "warpath_info" ) ) {
		trap_SendServerCommand( clientNum, va( "print \"Warpath: %s, %s path, %i points, %.0f u, lap %i s, rune %i\n\"",
			wp.active ? "on" : "off", wp.source[0] ? wp.source : "no", wp.count, wp.length,
			g_warpathLapTime.integer, (int)wp.runeState ) );
		return qtrue;
	}
	if ( Q_stricmp( cmd, "warpath_record" ) && Q_stricmp( cmd, "warpath_save" ) ) return qfalse;
	if ( !wp.active || !cheats ) {
		trap_SendServerCommand( clientNum, "print \"Warpath path tools need Warpath and sv_cheats 1.\n\"" );
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "warpath_save" ) ) {
		if ( wp.count >= 4 ) WP_Save();
		trap_SendServerCommand( clientNum, va( "print \"Warpath: saved %i points to %s\n\"", wp.count, WP_FileName() ) );
		return qtrue;
	}
	if ( wp.recorder != clientNum ) {	// start: walk the loop once, then stop where you began
		wp.recorder = clientNum;
		wp.recordedCount = 0;
		trap_SendServerCommand( clientNum, "print \"Warpath: recording. Walk the loop, then warpath_record again.\n\"" );
		return qtrue;
	}
	wp.recorder = -1;
	if ( wp.recordedCount < 8 ) {
		trap_SendServerCommand( clientNum, "print \"Warpath: too few points, nothing changed.\n\"" );
		return qtrue;
	}
	memcpy( wp.point, wp.recorded, sizeof( wp.point[0] ) * wp.recordedCount );
	wp.count = wp.recordedCount;
	Q_strncpyz( wp.source, "recorded", sizeof( wp.source ) );
	WP_Ready();
	WP_Save();
	trap_SendServerCommand( clientNum, va( "print \"Warpath: %i points saved to %s\n\"", wp.count, WP_FileName() ) );
	return qtrue;
}
