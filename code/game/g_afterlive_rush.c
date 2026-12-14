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

void G_AfterliveRushCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	int remaining = client->afterliveAbilityReadyTime - level.time;
	if ( statusOnly || remaining > 0 ) {
		G_LogPrintf( "AfterliveRush: %i %s %i\n", ent->s.number, statusOnly ? "status" : "blocked", remaining > 0 ? remaining : 0 );
		trap_SendServerCommand( ent->s.number, va("print \"Bull Rush: %i ms.\n\"", remaining > 0 ? remaining : 0) );
		return;
	}
	if ( ent->health <= 0 || client->ps.pm_type != PM_NORMAL || client->noclip ||
		client->sess.sessionTeam == TEAM_SPECTATOR || client->deferredSpawnTime ||
		client->ps.powerups[PW_FROZEN] || level.intermissionQueued || level.intermissiontime ||
		level.restarted || level.timeoutStartTime ) return;
	client->afterliveAbilityReadyTime = level.time + AFTERLIVE_RUSH_COOLDOWN;
	G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_rush_pose %i %i",ent->s.number,level.time));
	trap_SendServerCommand( ent->s.number, "cp \"Bull Rush!\"" );
	G_LogPrintf( "AfterliveRush: %i start\n", ent->s.number );
}

void G_AfterliveHeavyImpact( gentity_t *ent, gentity_t *target, const vec3_t velocity, qboolean rushing ) {
	vec3_t direction, separation;
	float speed;
	int damage, slot = target->s.number;
	if ( ent->health <= 0 || ent->client->ps.pm_type != PM_NORMAL || ent->client->noclip ||
		target == ent || slot < 0 || slot >= level.maxclients || !target->takedamage ||
		target->health <= 0 || OnSameTeam( ent, target ) ||
		ent->client->afterliveImpactNext[slot] > level.time ) return;
	VectorCopy( velocity, direction );
	// A fast descent also counts as a stomp; rising into someone does not.
	if ( direction[2] > 0 ) direction[2] = 0;
	speed = VectorNormalize( direction );
	VectorSubtract( target->client->ps.origin, ent->client->ps.origin, separation );
	// A blocking contact can occur on the first charge step, before the
	// previous velocity reaches the passive Heavyweight threshold.
	if ( rushing ) {
		vec3_t angles = { 0, ent->client->ps.viewangles[YAW], 0 }, forward;
		AngleVectors( angles, forward, NULL, NULL );
		if ( DotProduct( forward, separation ) > 0 ) {
			VectorCopy( forward, direction );
			speed = ent->client->ps.speed;
		}
	}
	if ( speed < 400 || DotProduct( direction, separation ) <= 0 ) return;
	damage = (int)Com_Clamp( 25, 100, 25 + (speed - 400) * 0.25f );
	ent->client->afterliveImpactNext[slot] = level.time + 750;
	if ( rushing ) {
		G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_rush_strike %i %i",ent->s.number,level.time));
	}
	G_Damage( target, ent, ent, direction, target->r.currentOrigin, damage, 0, MOD_UNKNOWN );
	G_LogPrintf( "AfterliveRush: %i impact %i %i\n", ent->s.number, slot, damage );
}
