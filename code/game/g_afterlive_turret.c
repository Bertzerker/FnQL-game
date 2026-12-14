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

#define TURRET_COOLDOWN 45000
#define TURRET_RANGE 800
#define TURRET_MODEL "models/powerups/qc/eisen_turret/eisen_turret.iqm"

static void RunTurret( gentity_t *turret );

qboolean G_AfterliveTurretProtected( const gentity_t *ent, const gentity_t *attacker ) {
	return ent->think == RunTurret && attacker && attacker->client &&
		(attacker == ent->parent || OnSameTeam( ent->parent, (gentity_t *)attacker ));
}

qboolean G_IsHostileSentry( gentity_t *sentry, gentity_t *viewer ) {
	return sentry->inuse && sentry->think == RunTurret && sentry->takedamage &&
		!G_AfterliveTurretProtected( sentry, viewer );
}

void G_ShotTrace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, int pass, int mask, const gentity_t *shooter, qboolean capsule ) {
	void (*traceFn)( trace_t *, const vec3_t, const vec3_t, const vec3_t, const vec3_t, int, int ) =
		capsule ? trap_TraceCapsule : trap_Trace;
	gentity_t *ignored[MAX_CLIENTS];
	int count = 0;

	for ( ;; ) {
		gentity_t *hit;
		traceFn( trace, start, mins, maxs, end, pass, mask );
		if ( trace->entityNum < MAX_CLIENTS || trace->entityNum >= ENTITYNUM_WORLD ) {
			break;
		}
		hit = &g_entities[trace->entityNum];
		if ( hit->think != RunTurret || hit->r.contents != CONTENTS_CORPSE ||
			( shooter && shooter->client && !G_AfterliveTurretProtected( hit, shooter ) ) ) {
			break;
		}
		// There is at most one turret per player. Retrace from the original start
		// so nearby geometry and overlapping enemies still register normally.
		ignored[count++] = hit;
		hit->r.contents = 0;
	}
	while ( count > 0 ) {
		ignored[--count]->r.contents = CONTENTS_CORPSE;
	}
}

static void DestroyTurret( gentity_t *turret, gentity_t *inflictor, gentity_t *attacker, int damage, int mod ) {
	vec3_t center;
	VectorCopy( turret->r.currentOrigin, center );
	center[2] += 17;
	gentity_t *burst = G_TempEntity( center, EV_MISSILE_MISS );
	burst->s.weapon = WP_GRENADE_LAUNCHER;
	burst->s.eventParm = DirToByte( (vec3_t){0,0,1} );
	G_LogPrintf( "AfterliveTurret: %i destroyed by %i mod %i\n",
		turret->s.otherEntityNum, attacker->s.number, mod );
	turret->takedamage = qfalse;
	G_QCAbilitySound(turret, "eisen/destroy");
	turret->r.contents = 0;
	turret->s.modelindex = 0;
	G_FreeEntity( turret );
}

static gentity_t *FindTarget( gentity_t *turret, const vec3_t muzzle ) {
	float nearest = TURRET_RANGE * TURRET_RANGE;
	gentity_t *best = NULL;
	int i;
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *enemy = &g_entities[i];
		vec3_t delta;
		float distance;
		trace_t trace;
		if ( !enemy->inuse || !enemy->client || enemy->health <= 0 || !enemy->takedamage ||
			enemy->client->sess.sessionTeam == TEAM_SPECTATOR || enemy == turret->parent ||
			G_AfterliveGhostActive( enemy ) || OnSameTeam( turret->parent, enemy ) ) continue;
		VectorSubtract( enemy->client->ps.origin, muzzle, delta );
		distance = VectorLengthSquared( delta );
		if ( distance >= nearest ) continue;
		G_ShotTrace( &trace, muzzle, NULL, NULL, enemy->client->ps.origin, turret->s.number, MASK_SHOT, turret->parent, qfalse );
		if ( trace.entityNum != i ) continue;
		nearest = distance;
		best = enemy;
	}
	return best;
}

static void RunTurret( gentity_t *turret ) {
	gentity_t *owner = turret->parent, *enemy;
	vec3_t muzzle, direction;
	if ( !owner->inuse || !owner->client || owner->client->pers.enterTime != turret->count ||
		owner->client->pers.afterliveClass != AL_CLASS_EISEN || owner->client->sess.sessionTeam == TEAM_SPECTATOR ||
		level.intermissiontime ) {
		G_FreeEntity( turret );
		return;
	}
	turret->nextthink = level.time + 100;
	turret->s.frame = ((level.time - turret->timestamp) / 50) % AFTERLIVE_TURRET_SCAN_FRAMES;
	if ( level.time - turret->timestamp < 1000 ) return;
	VectorCopy( turret->r.currentOrigin, muzzle );
	muzzle[2] += 25;
	enemy = FindTarget( turret, muzzle );
	if ( !enemy ) return;
	VectorSubtract( enemy->client->ps.origin, muzzle, direction );
	float yaw = AngleNormalize360( vectoyaw( direction ) - turret->s.apos.trBase[YAW] );
	int aimFrame = (int)(yaw * (AFTERLIVE_TURRET_AIM_FRAMES / 360.0f) + 0.5f);
	turret->s.frame = AFTERLIVE_TURRET_SCAN_FRAMES + aimFrame % AFTERLIVE_TURRET_AIM_FRAMES;
	if ( turret->s.time2 <= level.time ) {
		gentity_t *event = G_TempEntity( enemy->client->ps.origin, EV_MISSILE_MISS );
		event->s.generic1 = AFTERLIVE_TURRET_SHOT;
		G_QCAbilitySound(turret, "eisen/shot");
		VectorCopy( muzzle, event->s.origin2 );
		turret->s.time2 = level.time + 300;
		enemy->client->afterliveSentryThreat = turret->s.number;
		G_Damage( enemy, turret, owner, direction, enemy->client->ps.origin, 8, DAMAGE_NO_KNOCKBACK | DAMAGE_ABILITY_PLUM, MOD_MACHINEGUN );
		G_LogPrintf( "AfterliveTurret: %i shot %i\n", owner->s.number, enemy->s.number );
	}
}

void G_AfterliveTurretCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const vec3_t mins = { -AFTERLIVE_TURRET_HALF_WIDTH, -AFTERLIVE_TURRET_HALF_WIDTH, 0 };
	const vec3_t maxs = { AFTERLIVE_TURRET_HALF_WIDTH, AFTERLIVE_TURRET_HALF_WIDTH, AFTERLIVE_TURRET_HEIGHT };
	vec3_t start, end, forward;
	trace_t trace;
	gentity_t *turret;
	int i, cooldown = client->afterliveAbilityReadyTime - level.time;
	if ( ent->health <= 0 || client->ps.pm_type != PM_NORMAL || client->noclip || client->ps.powerups[PW_FROZEN] ||
		client->sess.sessionTeam == TEAM_SPECTATOR || client->deferredSpawnTime || level.timeoutStartTime ||
		level.intermissiontime || level.intermissionQueued || level.restarted ) return;
	if ( statusOnly || cooldown > 0 ) {
		trap_SendServerCommand( ent->s.number, va("print \"Sentry Turret: %i ms.\n\"", cooldown > 0 ? cooldown : 0) );
		return;
	}
	VectorCopy( client->ps.origin, start );
	start[2] += 8;
	PM_AngleVectors( client->ps.viewangles, forward, NULL, NULL );
	VectorMA( start, 90, forward, end );
	trap_Trace( &trace, start, mins, maxs, end, ent->s.number, MASK_PLAYERSOLID );
	if ( trace.startsolid || trace.fraction < 0.55f ) goto unavailable;
	VectorCopy( trace.endpos, start );
	VectorCopy( start, end );
	end[2] -= 160;
	trap_Trace( &trace, start, mins, maxs, end, ent->s.number, MASK_PLAYERSOLID );
	if ( trace.startsolid || trace.fraction == 1 || trace.entityNum != ENTITYNUM_WORLD || trace.plane.normal[2] < 0.7f ||
		(trap_PointContents( trace.endpos, ent->s.number ) & (CONTENTS_LAVA|CONTENTS_SLIME)) ) goto unavailable;
	for ( i = MAX_CLIENTS; i < level.num_entities; ++i ) {
		gentity_t *old = &g_entities[i];
		if ( old->inuse && old->think == RunTurret && old->parent == ent ) G_FreeEntity( old );
	}
	turret = G_Spawn();
	turret->classname = "afterlive_sentry";
	turret->parent = ent;
	turret->count = client->pers.enterTime;
	turret->s.otherEntityNum = ent->s.number;
	turret->s.modelindex = G_ModelIndex( TURRET_MODEL );
	turret->s.generic1 = AFTERLIVE_TURRET_MODEL;
	turret->s.apos.trBase[YAW] = client->ps.viewangles[YAW];
	turret->health = 125;
	turret->takedamage = qtrue;
	turret->die = DestroyTurret;
	// MASK_SHOT includes this contents bit, MASK_PLAYERSOLID does not.
	turret->r.contents = CONTENTS_CORPSE;
	VectorCopy( mins, turret->r.mins );
	VectorCopy( maxs, turret->r.maxs );
	G_SetOrigin( turret, trace.endpos );
	turret->think = RunTurret;
	G_QCAbilitySound(ent, "eisen/cast");
	turret->s.loopSound = G_QCLoopIndex("eisen/loop");
	turret->timestamp = level.time;
	turret->nextthink = level.time + 100;
	trap_LinkEntity( turret );
	client->afterliveAbilityReadyTime = level.time + TURRET_COOLDOWN;
	G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_sentry_pose %i %i", ent->s.number, level.time));
	G_LogPrintf( "AfterliveTurret: %i placed\n", ent->s.number );
	return;
unavailable:
	trap_SendServerCommand( ent->s.number, "print \"Sentry needs clear, level ground.\n\"" );
}

void G_AfterliveSalvage( gentity_t *ent, int armorTier ) {
	int cut = TURRET_COOLDOWN / 20;
	int *ready = &ent->client->afterliveAbilityReadyTime;
	if ( *ready <= level.time ) return;
	if ( armorTier == ARMOR_TIER_RED ) cut *= 3;
	else if ( armorTier == ARMOR_TIER_GREEN || armorTier == ARMOR_TIER_YELLOW ) cut *= 2;
	*ready = *ready - level.time <= cut ? level.time : *ready - cut;
}
