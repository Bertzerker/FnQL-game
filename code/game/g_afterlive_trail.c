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
#include "bg_fnql_ext.h"

#define TRAIL_DURATION 4000
#define TRAIL_COOLDOWN 30000
#define TRAIL_POINT_DURATION 2500
#define TRAIL_POINT_INTERVAL 200
#define TRAIL_POINT_SPACING 24.0f
#define TRAIL_TOUCH_RADIUS 42.0f
#define TRAIL_BLAST_RADIUS 96.0f
#define TRAIL_TOUCH_DAMAGE 8
#define TRAIL_BLAST_DAMAGE 35
#define TRAIL_HIT_DELAY 500

static qboolean TrailAvailable( const gentity_t *ent ) {
	const gclient_t *client = ent->client;
	return ent->health > 0 && client->sess.sessionTeam != TEAM_SPECTATOR
		&& client->ps.pm_type == PM_NORMAL && !client->noclip && !client->deferredSpawnTime
		&& client->pers.connected == CON_CONNECTED && !client->ps.powerups[PW_FROZEN]
		&& !level.intermissionQueued && !level.intermissiontime
		&& !level.restarted && !level.timeoutStartTime;
}

static qboolean TrailDamage( gentity_t *point, gentity_t *target, float radius, int damage ) {
	gentity_t *owner = point->parent;
	trace_t line;
	vec3_t delta;
	int health, armor;

	if ( target == owner || !target->inuse || !target->client || !target->takedamage || target->health <= 0
		|| target->client->sess.sessionTeam == TEAM_SPECTATOR || OnSameTeam( owner, target ) ) {
		return qfalse;
	}
	VectorSubtract( target->client->ps.origin, point->r.currentOrigin, delta );
	if ( DotProduct( delta, delta ) > radius * radius ) {
		return qfalse;
	}
	trap_Trace( &line, point->r.currentOrigin, NULL, NULL, target->client->ps.origin,
		point->s.number, MASK_SOLID );
	if ( line.fraction != 1.0f || line.startsolid ) {
		return qfalse;
	}

	health = target->health;
	armor = target->client->ps.stats[STAT_ARMOR];
	G_Damage( target, point, owner, NULL, point->r.currentOrigin, damage, DAMAGE_NO_KNOCKBACK, MOD_UNKNOWN );
	return target->health < health || target->client->ps.stats[STAT_ARMOR] < armor;
}

void G_RunAfterliveTrailPoint( gentity_t *point ) {
	gentity_t *owner = point->parent;
	int i;

	if ( level.time >= point->timestamp || !owner->inuse || !owner->client
		|| point->count != owner->client->pers.enterTime
		|| owner->client->afterliveTrailDetonateUntil <= level.time || !TrailAvailable( owner ) ) {
		G_FreeEntity( point );
		return;
	}
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *target = &g_entities[i];
		if ( target->client && target->client->afterliveTrailHitTime <= level.time
			&& TrailDamage( point, target, TRAIL_TOUCH_RADIUS, TRAIL_TOUCH_DAMAGE ) ) {
			target->client->afterliveTrailHitTime = level.time + TRAIL_HIT_DELAY;
			G_LogPrintf( "AfterliveTrail: %i contact %i\n", owner->s.number, i );
		}
	}
	point->nextthink = level.time + 100;
}

static void PlaceTrailPoint( gentity_t *owner ) {
	gclient_t *client = owner->client;
	gentity_t *point = G_Spawn();
	vec3_t origin, delta;

	VectorCopy( client->ps.origin, origin );
	origin[2] += owner->r.mins[2] + 10.0f;
	G_SetOrigin( point, origin );
	point->classname = "afterlive_plasma_trail";
	point->s.eType = ET_MISSILE;
	point->s.weapon = WP_PLASMAGUN;
	point->s.generic1 = AFTERLIVE_TRAIL_MARKER;
	point->s.otherEntityNum = owner->s.number;
	point->s.constantLight = 96 | (64 << 8) | (240 << 16) | (16 << 24);
	point->r.ownerNum = owner->s.number;
	point->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	point->parent = owner;
	point->count = client->pers.enterTime;
	point->think = G_RunAfterliveTrailPoint;
	point->nextthink = level.time + 100;
	point->timestamp = level.time + TRAIL_POINT_DURATION;
	point->s.time = point->timestamp;
	VectorSubtract( client->ps.origin, client->afterliveTrailLastPoint, delta );
	if ( client->afterliveTrailDetonateUntil > level.time && VectorLengthSquared( delta ) < 160.0f * 160.0f ) {
		VectorSubtract( origin, delta, point->s.origin2 );
		point->s.time2 = 1;
	}
	trap_LinkEntity( point );
	VectorCopy( client->ps.origin, client->afterliveTrailLastPoint );
	client->afterliveTrailDetonateUntil = point->timestamp;
	G_LogPrintf( "AfterliveTrail: %i point\n", owner->s.number );
}

void G_UpdateAfterliveTrail( gentity_t *ent ) {
	gclient_t *client = ent->client;
	vec3_t delta;

	if ( client->afterliveTrailUntil <= level.time || !TrailAvailable( ent ) ) {
		client->afterliveTrailUntil = 0;
		return;
	}
	if ( client->afterliveTrailNextPoint > level.time ) {
		return;
	}
	client->afterliveTrailNextPoint = level.time + TRAIL_POINT_INTERVAL;
	VectorSubtract( client->ps.origin, client->afterliveTrailLastPoint, delta );
	if ( DotProduct( delta, delta ) >= TRAIL_POINT_SPACING * TRAIL_POINT_SPACING ) {
		PlaceTrailPoint( ent );
	}
}

static void DetonateTrail( gentity_t *owner ) {
	qboolean hit[MAX_CLIENTS] = { qfalse };
	vec3_t up = { 0.0f, 0.0f, 1.0f };
	int i, j, exploded = 0;

	for ( i = MAX_CLIENTS; i < level.num_entities; ++i ) {
		gentity_t *point = &g_entities[i];
		if ( !point->inuse || point->think != G_RunAfterliveTrailPoint
			|| point->parent != owner || point->count != owner->client->pers.enterTime
			|| point->timestamp <= level.time ) {
			continue;
		}
		for ( j = 0; j < level.maxclients; ++j ) {
			if ( !hit[j] && TrailDamage( point, &g_entities[j], TRAIL_BLAST_RADIUS, TRAIL_BLAST_DAMAGE ) ) {
				hit[j] = qtrue;
				G_LogPrintf( "AfterliveTrail: %i blast_hit %i\n", owner->s.number, j );
			}
		}
		point->s.eType = ET_GENERAL;
		point->s.constantLight = 0;
		point->think = NULL;
		point->nextthink = 0;
		G_AddEvent( point, EV_MISSILE_MISS, DirToByte( up ) );
		point->freeAfterEvent = qtrue;
		trap_LinkEntity( point );
		++exploded;
	}
	owner->client->afterliveTrailUntil = 0;
	owner->client->afterliveTrailDetonateUntil = 0;
	if (exploded) G_QCAbilitySound(owner, "slash/impact");
	G_LogPrintf( "AfterliveTrail: %i detonate %i\n", owner->s.number, exploded );
}

void G_AfterliveTrailCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const int cooldown = client->afterliveAbilityReadyTime - level.time;
	const qboolean canDetonate = client->afterliveTrailDetonateUntil > level.time;

	if ( !TrailAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Plasma Trail unavailable.\n\"" );
		return;
	}
	if ( canDetonate && !statusOnly ) {
		DetonateTrail( ent );
		G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_trail_blast %i %i", ent->s.number, level.time));
		return;
	}
	if ( statusOnly || cooldown > 0 ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Plasma Trail: %s (%i ms).\n\"",
			canDetonate ? "detonation ready" : cooldown > 0 ? "cooldown" : "ready",
			canDetonate ? client->afterliveTrailDetonateUntil - level.time : cooldown > 0 ? cooldown : 0 ) );
		if ( !statusOnly && cooldown > 0 ) {
			G_LogPrintf( "AfterliveTrail: %i blocked\n", ent->s.number );
		}
		return;
	}

	client->afterliveAbilityReadyTime = level.time + TRAIL_COOLDOWN;
	client->afterliveTrailUntil = level.time + TRAIL_DURATION;
	G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_trail_pose %i %i", ent->s.number, level.time));
	client->afterliveTrailNextPoint = level.time + TRAIL_POINT_INTERVAL;
	G_LogPrintf( "AfterliveTrail: %i start\n", ent->s.number );
	PlaceTrailPoint( ent );
}
