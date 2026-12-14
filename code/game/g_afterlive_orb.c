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

#define ORB_SPEED        900.0f
#define ORB_LIFETIME     4000
#define ORB_COOLDOWN     30000
#define ORB_RELEASE_LIFT 12.0f

static void OrbTrace( trace_t *hit, const gentity_t *orb, const vec3_t start,
		const vec3_t mins, const vec3_t maxs, const vec3_t end ) {
	trap_Trace( hit, start, mins, maxs, end, orb->r.ownerNum, MASK_PLAYERSOLID );
}

static void OrbBurst( gentity_t *orb ) {
	gentity_t *event = G_TempEntity( orb->r.currentOrigin, EV_MISSILE_MISS );
	event->s.weapon = WP_PLASMAGUN;
	event->s.generic1 = AFTERLIVE_ORB_MARKER;
	G_QCAbilitySound(orb, "ranger/impact");
	event->s.eventParm = 5; // up (the burst is centred on the orb)
	G_LogPrintf( "AfterliveAbility: %i burst %.1f %.1f %.1f\n", orb->r.ownerNum,
		orb->r.currentOrigin[0], orb->r.currentOrigin[1], orb->r.currentOrigin[2] );
}

static qboolean OrbAvailableTo( gentity_t *owner ) {
	const afterliveClass_t *playerClass;

	if ( !owner || !owner->inuse || !owner->client || owner->health <= 0
		|| owner->client->pers.connected != CON_CONNECTED
		|| owner->client->sess.sessionTeam == TEAM_SPECTATOR
		|| owner->client->ps.pm_type != PM_NORMAL || owner->client->noclip
		|| owner->client->ps.powerups[PW_FROZEN]
		|| level.intermissionQueued || level.intermissiontime || level.restarted ) return qfalse;
	playerClass = G_AfterliveClass( owner );
	return playerClass && playerClass->active == AL_ACTIVE_ORB;
}

void G_FreeAfterliveOrb( gentity_t *orb ) {
	gentity_t *owner = orb->parent;

	if ( owner && owner->client && owner->client->afterliveOrb == orb ) {
		owner->client->afterliveOrb = NULL;
	}
	G_FreeEntity( orb );
}

void G_RunAfterliveOrb( gentity_t *orb ) {
	gentity_t *owner = orb->parent;
	vec3_t desired;
	trace_t hit;

	if ( !OrbAvailableTo( owner ) || owner->client->afterliveOrb != orb ) {
		G_FreeAfterliveOrb( orb );
		return;
	}
	if ( level.time >= orb->nextthink ) {
		OrbBurst( orb );
		G_FreeAfterliveOrb( orb );
		return;
	}
	if ( orb->s.pos.trType == TR_STATIONARY ) return;

	BG_EvaluateTrajectory( &orb->s.pos, level.time, desired );
	OrbTrace( &hit, orb, orb->r.currentOrigin, orb->r.mins, orb->r.maxs, desired );
	if ( hit.allsolid || hit.startsolid || ( hit.fraction < 1 && ( hit.surfaceFlags & SURF_NOIMPACT ) ) ) {
		G_FreeAfterliveOrb( orb );
		return;
	}
	if ( hit.fraction < 1 ) {
		VectorCopy( hit.plane.normal, orb->movedir );
		VectorMA( hit.endpos, 0.25f, hit.plane.normal, desired );
		G_SetOrigin( orb, desired );
		orb->s.loopSound = 0;
		G_QCAbilitySound(orb, "ranger/hit");
	} else {
		VectorCopy( hit.endpos, orb->r.currentOrigin );
	}
	trap_LinkEntity( orb );
}

static void LaunchOrb( gentity_t *owner ) {
	gentity_t *orb = G_Spawn();
	vec3_t forward, release;
	trace_t lift;

	orb->classname = "afterlive_orb";
	orb->parent = owner;
	orb->r.ownerNum = owner->s.number;
	orb->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	orb->s.eType = ET_MISSILE;
	orb->s.weapon = WP_PLASMAGUN;
	orb->s.generic1 = AFTERLIVE_ORB_MARKER;
	orb->s.otherEntityNum = owner->s.number;
	orb->think = G_FreeAfterliveOrb;
	orb->nextthink = level.time + ORB_LIFETIME;
	VectorSet( orb->r.mins, -AFTERLIVE_ORB_CORE_RADIUS, -AFTERLIVE_ORB_CORE_RADIUS, -AFTERLIVE_ORB_CORE_RADIUS );
	VectorSet( orb->r.maxs, AFTERLIVE_ORB_CORE_RADIUS, AFTERLIVE_ORB_CORE_RADIUS, AFTERLIVE_ORB_CORE_RADIUS );
	// Keep the initial teleport destination usable even under a low ceiling.
	VectorCopy( owner->client->ps.origin, release );
	release[2] += ORB_RELEASE_LIFT;
	OrbTrace( &lift, orb, owner->client->ps.origin, owner->r.mins, owner->r.maxs, release );
	G_SetOrigin( orb, lift.startsolid || lift.allsolid ? owner->client->ps.origin : lift.endpos );
	orb->s.pos.trType = TR_LINEAR;
	orb->s.pos.trTime = level.time;
	PM_AngleVectors( owner->client->ps.viewangles, forward, NULL, NULL );
	VectorScale( forward, ORB_SPEED, orb->s.pos.trDelta );
	SnapVector( orb->s.pos.trDelta );
	orb->s.loopSound = G_QCLoopIndex("ranger/loop");
	G_QCAbilitySound(owner, "ranger/cast");
	owner->client->afterliveOrb = orb;
	owner->client->afterliveAbilityReadyTime = level.time + ORB_COOLDOWN;
	trap_LinkEntity( orb );
	G_LogPrintf( "AfterliveAbility: %i launch %.1f %.1f %.1f\n", owner->s.number,
		orb->r.currentOrigin[0], orb->r.currentOrigin[1], orb->r.currentOrigin[2] );
}

static qboolean OrbTeleportDestination( const gentity_t *orb, const gentity_t *player, vec3_t destination ) {
	trace_t hit;
	float offset = 0;
	int i;

	VectorCopy( orb->r.currentOrigin, destination );
	OrbTrace( &hit, orb, destination, player->r.mins, player->r.maxs, destination );
	if ( !hit.startsolid && !hit.allsolid ) return qtrue;
	if ( orb->s.pos.trType != TR_STATIONARY ) return qfalse;

	// Move away from the contact plane by the difference in hull support distances.
	for ( i = 0; i < 3; ++i ) {
		const float n = orb->movedir[i];
		offset += n * ( n > 0 ? orb->r.mins[i] - player->r.mins[i] : orb->r.maxs[i] - player->r.maxs[i] );
	}
	if ( offset <= 0 ) return qfalse;
	VectorMA( orb->r.currentOrigin, offset, orb->movedir, destination );
	OrbTrace( &hit, orb, orb->r.currentOrigin, orb->r.mins, orb->r.maxs, destination );
	if ( hit.startsolid || hit.allsolid || hit.fraction < 1 ) return qfalse;
	OrbTrace( &hit, orb, destination, player->r.mins, player->r.maxs, destination );
	return !hit.startsolid && !hit.allsolid;
}

void G_AfterliveAbilityCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	gentity_t *orb = client->afterliveOrb;
	const int remaining = client->afterliveAbilityReadyTime - level.time;
	vec3_t destination;

	if ( !OrbAvailableTo( ent ) || level.timeoutStartTime ) {
		trap_SendServerCommand( ent->s.number, "print \"Ability unavailable.\\n\"" );
		return;
	}
	if ( orb && ( !orb->inuse || orb->parent != ent || orb->think != G_FreeAfterliveOrb ) ) {
		client->afterliveOrb = orb = NULL;
	}
	if ( orb && level.time >= orb->nextthink ) {
		OrbBurst( orb );
		G_FreeAfterliveOrb( orb );
		orb = NULL;
	}
	if ( statusOnly || ( !orb && remaining > 0 ) ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Afterlive ability: %s (%d ms).\\n\"",
			orb ? "orb in play" : ( remaining > 0 ? "cooldown" : "ready" ),
			orb ? orb->nextthink - level.time : ( remaining > 0 ? remaining : 0 ) ) );
		return;
	}
	if ( !orb ) {
		LaunchOrb( ent );
		G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_orb_throw %i %i", ent->s.number, level.time ) );
		return;
	}

	if ( !OrbTeleportDestination( orb, ent, destination ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Orb destination blocked.\\n\"" );
		return;
	}
	destination[2] -= 1.0f; // TeleportPlayer adds one unit to the supplied z.
	OrbBurst( orb );
	G_FreeAfterliveOrb( orb );
	G_QCAbilitySound(ent, "ranger/teleport");
	G_TeleportWithEffect( ent, destination, NULL, AFTERLIVE_ORB_MARKER );
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_orb_strike %i %i", ent->s.number, level.time ) );
	G_LogPrintf( "AfterliveAbility: %i teleport %.1f %.1f %.1f\n", ent->s.number,
		client->ps.origin[0], client->ps.origin[1], client->ps.origin[2] );
}
