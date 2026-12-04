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

#define ACID_COOLDOWN 30000
#define ACID_FLIGHT_TIME 3000
#define ACID_POOL_TIME 5000
#define ACID_PULSE_INTERVAL 500
#define ACID_DIRECT_DAMAGE 4
#define ACID_PULSE_DAMAGE 6
#define ACID_SPEED 800.0f
#define ACID_SPRAY_INTERVAL 65
#define ACID_SPRAY_COUNT 5

static qboolean AcidAvailable( const gentity_t *ent ) {
	const gclient_t *client = ent->client;
	return ent->health > 0 && client->sess.sessionTeam != TEAM_SPECTATOR
		&& client->ps.pm_type == PM_NORMAL && !client->noclip && !client->deferredSpawnTime
		&& !client->ps.powerups[PW_FROZEN] && !level.intermissionQueued && !level.intermissiontime
		&& !level.restarted && !level.timeoutStartTime;
}

static gentity_t *AcidOwner( const gentity_t *acid ) {
	gentity_t *owner = acid->parent;

	// A disconnected owner's slot can be reused before the pool expires.
	if ( !owner->inuse || !owner->client || owner->client->pers.connected != CON_CONNECTED
		|| owner->client->pers.enterTime != acid->count ) {
		return NULL;
	}
	return owner;
}

static void AcidDamage( gentity_t *acid, gentity_t *owner, gentity_t *target, int damage ) {
	const afterliveClass_t *cls = G_AfterliveClass( target );
	int oldHealth;
	int oldArmor;

	if ( !target->inuse || !target->client || !target->takedamage || target->health <= 0
		|| target->client->sess.sessionTeam == TEAM_SPECTATOR || ( cls && cls->passive == AL_PASSIVE_ACID_IMMUNE ) ) {
		return;
	}
	oldHealth = target->health;
	oldArmor = target->client->ps.stats[STAT_ARMOR];
	G_Damage( target, acid, owner, NULL, acid->r.currentOrigin, damage, DAMAGE_NO_KNOCKBACK, MOD_UNKNOWN );
	if ( target->health < oldHealth || target->client->ps.stats[STAT_ARMOR] < oldArmor ) {
		G_LogPrintf( "AfterliveAcid: %i damage %i\n", owner->s.number, target->s.number );
	}
}

void G_ExpireAfterliveAcid( gentity_t *acid ) {
	gentity_t *owner = AcidOwner( acid );
	if ( owner ) {
		G_LogPrintf( "AfterliveAcid: %i %s\n", owner->s.number,
			acid->think == G_RunAfterliveAcidPool ? "pool_end" : "miss" );
	}
	G_FreeEntity( acid );
}

void G_RunAfterliveAcidPool( gentity_t *acid ) {
	gentity_t *owner = AcidOwner( acid );
	int i;

	if ( !owner || level.time >= acid->timestamp || level.intermissionQueued || level.intermissiontime ) {
		G_ExpireAfterliveAcid( acid );
		return;
	}
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *other = &g_entities[i];
		vec3_t delta;
		trace_t line;

		if ( other == owner || !other->inuse || !other->client || other->health <= 0
			|| owner->client->afterliveAcidPulseUntil[i] > level.time
			|| other->client->sess.sessionTeam == TEAM_SPECTATOR ) {
			continue;
		}
		VectorSubtract( other->client->ps.origin, acid->r.currentOrigin, delta );
		if ( DotProduct( delta, delta ) > AFTERLIVE_ACID_POOL_RADIUS * AFTERLIVE_ACID_POOL_RADIUS ) {
			continue;
		}
		trap_Trace( &line, acid->r.currentOrigin, NULL, NULL, other->client->ps.origin,
			acid->s.number, MASK_SOLID );
		if ( line.fraction == 1.0f && !line.startsolid ) {
			owner->client->afterliveAcidPulseUntil[i] = level.time + ACID_PULSE_INTERVAL;
			AcidDamage( acid, owner, other, ACID_PULSE_DAMAGE );
		}
	}
	acid->nextthink = level.time + ACID_PULSE_INTERVAL;
}

void G_AfterliveAcidImpact( gentity_t *acid, const trace_t *hit ) {
	gentity_t *owner = AcidOwner( acid );
	vec3_t start, down;
	trace_t floor;

	if ( !owner || hit->allsolid || hit->startsolid ) {
		G_ExpireAfterliveAcid( acid );
		return;
	}
	AcidDamage( acid, owner, &g_entities[hit->entityNum], ACID_DIRECT_DAMAGE );

	// Turn the glob into a stationary floor hazard near the impact.
	VectorMA( hit->endpos, 2.0f, hit->plane.normal, start );
	VectorCopy( start, down );
	down[2] -= 96.0f;
	trap_Trace( &floor, start, NULL, NULL, down, acid->s.number, MASK_SOLID );
	if ( floor.fraction == 1.0f || floor.startsolid || floor.plane.normal[2] < 0.65f
		|| ( floor.surfaceFlags & SURF_NOIMPACT ) ) {
		G_ExpireAfterliveAcid( acid );
		return;
	}
	floor.endpos[2] += AFTERLIVE_ACID_POOL_LIFT;
	G_SetOrigin( acid, floor.endpos );
	VectorCopy( floor.plane.normal, acid->s.origin2 );
	acid->classname = "afterlive_acid_pool";
	G_QCAbilitySound(acid, "sorlag/hit");
	acid->s.loopSound = G_QCLoopIndex("sorlag/loop");
	acid->think = G_RunAfterliveAcidPool;
	acid->timestamp = level.time + ACID_POOL_TIME;
	acid->s.time = acid->timestamp;
	acid->s.time2 = level.time;
	acid->nextthink = level.time + ACID_PULSE_INTERVAL;
	trap_LinkEntity( acid );
	G_LogPrintf( "AfterliveAcid: %i pool\n", owner->s.number );
}

static void LaunchAcidGlob( gentity_t *ent, int index ) {
	static const float spread[ACID_SPRAY_COUNT][3] = {
		{ 0.0f, 0.0f, 1.00f }, { 0.5f, -1.5f, 0.96f }, { -0.5f, 1.5f, 1.03f },
		{ 0.7f, 0.7f, 0.94f }, { -0.5f, -0.7f, 1.05f }
	};
	gclient_t *client = ent->client;
	gentity_t *acid;
	vec3_t angles, forward, muzzle;

	VectorCopy( client->ps.viewangles, angles );
	angles[PITCH] += spread[index][0];
	angles[YAW] += spread[index][1];
	PM_AngleVectors( angles, forward, NULL, NULL );
	VectorCopy( client->ps.origin, muzzle );
	muzzle[2] += client->ps.viewheight;
	acid = G_Spawn();
	acid->classname = "afterlive_acid";
	acid->s.eType = ET_MISSILE;
	acid->s.weapon = WP_PLASMAGUN;
	acid->s.generic1 = AFTERLIVE_ACID_MISSILE_MARKER;
	acid->s.otherEntityNum = ent->s.number;
	acid->s.constantLight = 48 | (212 << 8) | (32 << 16) | (9 << 24);
	acid->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	acid->r.ownerNum = ent->s.number;
	acid->parent = ent;
	acid->count = client->pers.enterTime;
	acid->clipmask = pmove_noPlayerClip.integer ? MASK_SOLID : MASK_SHOT;
	G_SetOrigin( acid, muzzle );
	acid->s.pos.trType = TR_GRAVITY;
	acid->s.pos.trTime = level.time;
	VectorScale( forward, ACID_SPEED * spread[index][2], acid->s.pos.trDelta );
	acid->think = G_ExpireAfterliveAcid;
	acid->nextthink = level.time + ACID_FLIGHT_TIME;
	trap_LinkEntity( acid );
	G_LogPrintf( "AfterliveAcid: %i launch\n", ent->s.number );
}

void G_UpdateAfterliveAcid( gentity_t *ent ) {
	gclient_t *client = ent->client;
	const afterliveClass_t *cls = G_AfterliveClass( ent );

	if ( !cls || cls->active != AL_ACTIVE_ACID || !AcidAvailable( ent ) ) {
		client->afterliveAcidRemaining = 0;
		return;
	}
	if ( client->afterliveAcidRemaining > 0 && level.time >= client->afterliveAcidNext ) {
		LaunchAcidGlob( ent, ACID_SPRAY_COUNT - client->afterliveAcidRemaining );
		--client->afterliveAcidRemaining;
		client->afterliveAcidNext = level.time + ACID_SPRAY_INTERVAL;
	}
}

void G_AfterliveAcidCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const int cooldown = client->afterliveAbilityReadyTime - level.time;

	if ( !AcidAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Acid unavailable.\n\"" );
		return;
	}
	if ( statusOnly || cooldown > 0 ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Acid: %s (%i ms).\n\"",
			cooldown > 0 ? "cooldown" : "ready", cooldown > 0 ? cooldown : 0 ) );
		return;
	}
	client->afterliveAbilityReadyTime = level.time + ACID_COOLDOWN;
	G_QCAbilitySound(ent, "sorlag/cast");
	client->afterliveAcidRemaining = ACID_SPRAY_COUNT - 1;
	client->afterliveAcidNext = level.time + ACID_SPRAY_INTERVAL;
	G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_acid_pose %i %i", ent->s.number, level.time));
	LaunchAcidGlob( ent, 0 );
}
