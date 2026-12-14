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

#define DODGE_SPEED 500
#define DODGE_DURATION 230
#define DODGE_RECHARGE 4000

static qboolean ClutchAvailable( const gentity_t *ent ) {
	const gclient_t *cl = ent->client;
	return ent->health > 0 && cl->ps.pm_type == PM_NORMAL && !cl->noclip &&
		cl->sess.sessionTeam != TEAM_SPECTATOR && !cl->deferredSpawnTime &&
		!cl->ps.powerups[PW_FROZEN] && !level.timeoutStartTime && !level.restarted &&
		!level.intermissiontime && !level.intermissionQueued;
}

void G_ResetClutch( gentity_t *ent ) {
	if ( ent->client && (ent->client->barrierUntil || ent->client->drillUntil) ) {
		ent->client->barrierUntil = ent->client->drillUntil = 0;
		G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va("afterlive_barrier %i 0", ent->s.number) );
	}
}

void G_ClutchCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *cl = ent->client;
	int remaining = cl->afterliveAbilityReadyTime - level.time;
	if ( !ClutchAvailable( ent ) ) return;
	if ( statusOnly ) {
		trap_SendServerCommand( ent->s.number, va("print \"Barrier: %i ms cooldown.\n\"", remaining > 0 ? remaining : 0) );
		return;
	}
	if ( cl->barrierUntil > level.time ) {
		cl->barrierUntil = 0;
		cl->drillUntil = level.time + 3000;
		cl->drillNext = level.time + 250;
		G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va("afterlive_drill %i %i", ent->s.number, cl->drillUntil) );
		G_LogPrintf( "AfterliveClutch: %i drill\n", ent->s.number );
	} else if ( remaining <= 0 ) {
		cl->barrierUntil = level.time + 5000;
		cl->barrierOpenUntil = level.time + 250;
		cl->afterliveAbilityReadyTime = level.time + 45000;
		G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va("afterlive_barrier %i %i", ent->s.number, cl->barrierUntil) );
		G_LogPrintf( "AfterliveClutch: %i barrier\n", ent->s.number );
	}
}

qboolean G_ClutchBlocks( gentity_t *ent, const gentity_t *attacker, const vec3_t dir, int flags, int mod ) {
	vec3_t forward, incoming;
	if ( !ent->client || ent->client->barrierUntil <= level.time || ent->client->barrierOpenUntil > level.time ||
		!attacker || attacker == ent || !attacker->client || (flags & DAMAGE_NO_PROTECTION) ||
		mod == MOD_TELEFRAG ) return qfalse;
	PM_AngleVectors( ent->client->ps.viewangles, forward, NULL, NULL );
	if ( dir && VectorLengthSquared(dir) > 0 ) VectorScale( dir, -1, incoming );
	else VectorSubtract( attacker->client->ps.origin, ent->client->ps.origin, incoming );
	VectorNormalize( incoming );
	if ( DotProduct( forward, incoming ) < 0.5f ) return qfalse;
	G_LogPrintf( "AfterliveClutch: %i blocked %i\n", ent->s.number, attacker->s.number );
	return qtrue;
}

static void MiningDrill( gentity_t *ent ) {
	vec3_t start, end, forward, right;
	trace_t trace;
	gentity_t *beam;
	VectorCopy( ent->client->ps.origin, start );
	start[2] += ent->client->ps.viewheight;
	PM_AngleVectors( ent->client->ps.viewangles, forward, right, NULL );
	VectorMA( start, 768, forward, end );
	G_ShotTrace( &trace, start, NULL, NULL, end, ent->s.number, MASK_SHOT, ent, qfalse );
	beam = G_TempEntity( trace.endpos, EV_MISSILE_MISS );
	beam->s.generic1 = AFTERLIVE_DRILL_BEAM;
	beam->s.otherEntityNum = ent->s.number;
	VectorMA( start, 16, forward, beam->s.origin2 );
	VectorMA( beam->s.origin2, 9, right, beam->s.origin2 );
	beam->s.origin2[2] -= 8;
	if ( trace.entityNum < ENTITYNUM_WORLD && g_entities[trace.entityNum].takedamage ) {
		G_Damage( &g_entities[trace.entityNum], ent, ent, forward, trace.endpos, 8, DAMAGE_NO_KNOCKBACK, MOD_LIGHTNING );
		G_LogPrintf( "AfterliveClutch: %i hit %i\n", ent->s.number, trace.entityNum );
	}
}

void G_ClutchMove( gentity_t *ent, usercmd_t *cmd ) {
	gclient_t *cl = ent->client;
	int keys = (cmd->forwardmove > 64) | ((cmd->forwardmove < -64) << 1) |
		((cmd->rightmove > 64) << 2) | ((cmd->rightmove < -64) << 3);
	int pressed = keys & ~cl->dodgeButtons;
	int i;
	cl->dodgeButtons = keys;
	while ( cl->dodgeSpent && level.time >= cl->dodgeNextCharge ) {
		--cl->dodgeSpent;
		cl->dodgeNextCharge += DODGE_RECHARGE;
	}
	if ( !ClutchAvailable(ent) || (cmd->buttons & BUTTON_TALK) ) return;
	if ( cl->barrierUntil > level.time ) {
		if ( cmd->buttons & BUTTON_ATTACK ) cl->barrierOpenUntil = level.time + 400;
		return;
	}
	if ( cl->drillUntil > level.time ) {
		if ( (cmd->buttons & BUTTON_ATTACK) && level.time >= cl->drillNext ) {
			cl->drillNext = level.time + AFTERLIVE_DRILL_TICK;
			MiningDrill( ent );
		}
		cmd->buttons &= ~BUTTON_ATTACK;
		return;
	}
	if ( cl->ps.pm_flags & PMF_TIME_WATERJUMP ) return;
	for ( i = 0; i < 4; ++i ) {
		vec3_t angles = {0, 0, 0}, direction;
		if ( !(pressed & (1 << i)) ) continue;
		if ( cl->dodgeTapped[i] && cmd->serverTime > cl->dodgeTapped[i] &&
			cmd->serverTime - cl->dodgeTapped[i] <= 220 ) {
			static const float yaw[4] = {0, 180, -90, 90};
			cl->dodgeTapped[i] = 0;
			if ( cl->dodgeSpent >= AFTERLIVE_DASH_CAPACITY || level.time < cl->dodgeReady ) continue;
			angles[YAW] = cl->ps.viewangles[YAW] + yaw[i];
			PM_AngleVectors( angles, direction, NULL, NULL );
			cl->ps.velocity[0] = DODGE_SPEED * direction[0];
			cl->ps.velocity[1] = DODGE_SPEED * direction[1];
			// Pmove honours this timer on both client and server: ground friction
			// resumes at the end of the burst. Leave vertical motion intact.
			cl->ps.pm_flags |= PMF_TIME_KNOCKBACK;
			if ( cl->ps.pm_time < DODGE_DURATION ) cl->ps.pm_time = DODGE_DURATION;
			cl->dodgeReady = level.time + DODGE_DURATION;
			if ( !cl->dodgeSpent ) cl->dodgeNextCharge = level.time + DODGE_RECHARGE;
			++cl->dodgeSpent;
			G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_dodge_pose %i %i %i",ent->s.number,level.time,i));
			G_QCAbilitySound(ent, "clutch/dodge");
			G_LogPrintf( "AfterliveClutch: %i dodge direction %i charges %i\n", ent->s.number,
				i, AFTERLIVE_DASH_CAPACITY - cl->dodgeSpent );
		} else cl->dodgeTapped[i] = cmd->serverTime;
	}
}
