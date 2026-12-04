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

#define GRENADE_RECHARGE_TIME 9000
#define GRENADE_FIRE_DELAY 400
#define GRENADE_AMMO_BONUS 1000
#define GRENADE_FUSE 1600

void G_RefreshAfterliveGrenades( gentity_t *ent ) {
	gclient_t *client = ent->client;
	int recovered;

	if ( !client->afterliveGrenadesSpent || level.time < client->afterliveAbilityReadyTime ) {
		return;
	}

	recovered = 1 + (level.time - client->afterliveAbilityReadyTime) / GRENADE_RECHARGE_TIME;
	if ( recovered >= client->afterliveGrenadesSpent ) {
		client->afterliveGrenadesSpent = 0;
		client->afterliveAbilityReadyTime = 0;
	} else {
		client->afterliveGrenadesSpent -= recovered;
		client->afterliveAbilityReadyTime += recovered * GRENADE_RECHARGE_TIME;
	}
	G_LogPrintf( "AfterliveGrenades: %i recharge %i\n", ent->s.number,
		AFTERLIVE_GRENADE_CAPACITY - client->afterliveGrenadesSpent );
}

void G_AfterliveStockpile( gentity_t *ent ) {
	const afterliveClass_t *cls = G_AfterliveClass( ent );
	gclient_t *client = ent->client;
	int reduction;

	if ( !cls || cls->passive != AL_PASSIVE_STOCKPILE ) {
		return;
	}
	G_RefreshAfterliveGrenades( ent );
	if ( !client->afterliveGrenadesSpent ) {
		return;
	}

	reduction = client->afterliveAbilityReadyTime - level.time;
	if ( reduction > GRENADE_AMMO_BONUS ) {
		reduction = GRENADE_AMMO_BONUS;
	}
	client->afterliveAbilityReadyTime -= reduction;
	G_LogPrintf( "AfterliveGrenades: %i stockpile %i\n", ent->s.number, reduction );
	G_RefreshAfterliveGrenades( ent );
}

void G_AfterliveGrenadeCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	vec3_t muzzle, forward, right, eye;
	trace_t clearance;
	gentity_t *grenade;
	int charges;

	if ( ent->health <= 0 || client->sess.sessionTeam == TEAM_SPECTATOR
		|| client->ps.pm_type != PM_NORMAL || client->noclip || client->deferredSpawnTime
		|| client->ps.powerups[PW_FROZEN] || level.intermissionQueued || level.intermissiontime
		|| level.restarted || level.timeoutStartTime ) {
		trap_SendServerCommand( ent->s.number, "print \"Grenade Swarm unavailable.\n\"" );
		return;
	}
	G_RefreshAfterliveGrenades( ent );
	charges = AFTERLIVE_GRENADE_CAPACITY - client->afterliveGrenadesSpent;
	if ( statusOnly || !charges || level.time < client->afterliveGrenadeFireTime ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Grenade Swarm: %i/%i | next charge %i ms\n\"",
			charges, AFTERLIVE_GRENADE_CAPACITY, client->afterliveGrenadesSpent
				? client->afterliveAbilityReadyTime - level.time : 0 ) );
		if ( !statusOnly ) {
			G_LogPrintf( "AfterliveGrenades: %i blocked %i\n", ent->s.number, charges );
		}
		return;
	}

	PM_AngleVectors( client->ps.viewangles, forward, right, NULL );
	VectorCopy( client->ps.origin, muzzle );
	muzzle[2] += client->ps.viewheight;
	VectorCopy(muzzle,eye);
    VectorMA(muzzle,(client->afterliveGrenadesSpent & 1) ? 6.8f : -6.8f,right,muzzle);
    muzzle[2]+=4;
    G_ShotTrace( &clearance, eye, NULL, NULL, muzzle, ent->s.number, MASK_SHOT, ent, qfalse );
    VectorCopy(clearance.endpos,muzzle);
    grenade = fire_grenade( ent, muzzle, forward );
	grenade->nextthink = level.time + GRENADE_FUSE;
	G_QCAbilitySound(ent, (client->afterliveGrenadesSpent & 1) ? "keel/castright" : "keel/castleft");
	grenade->damage = 60;
	grenade->splashDamage = 45;
	grenade->splashRadius = 110;
	trap_LinkEntity( grenade );

	if ( !client->afterliveGrenadesSpent ) {
		client->afterliveAbilityReadyTime = level.time + GRENADE_RECHARGE_TIME;
	}
	G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_grenade_%s %i %i",
        (client->afterliveGrenadesSpent & 1) ? "right" : "left", ent->s.number, level.time));
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_grenade_model %i %i %i",
		grenade->s.number, grenade->s.clientNum, grenade->nextthink ) );
    ++client->afterliveGrenadesSpent;
	client->afterliveGrenadeFireTime = level.time + GRENADE_FIRE_DELAY;
	G_LogPrintf( "AfterliveGrenades: %i launch %i\n", ent->s.number, charges - 1 );
}
