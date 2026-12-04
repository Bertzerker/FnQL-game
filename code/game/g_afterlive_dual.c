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

void G_ResetAfterliveDual( gentity_t *ent ) {
	if ( ent->client && ent->client->afterliveDualUntil ) {
		ent->client->afterliveDualUntil = 0;
		G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va("afterlive_dual %i 0", ent->s.number) );
	}
}

void G_AfterliveDualCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	int cooldown = client->afterliveAbilityReadyTime - level.time;
	if ( ent->health <= 0 || client->ps.pm_type != PM_NORMAL || client->noclip ||
		client->sess.sessionTeam == TEAM_SPECTATOR || client->deferredSpawnTime ||
		client->ps.powerups[PW_FROZEN] || level.intermissionQueued || level.intermissiontime ||
		level.restarted || level.timeoutStartTime ) return;
	if ( statusOnly || cooldown > 0 ) {
		trap_SendServerCommand( ent->s.number, va("print \"Dual Wield: %s (%i ms).\n\"",
			client->afterliveDualUntil > level.time ? "active" : cooldown > 0 ? "cooldown" : "ready",
			client->afterliveDualUntil > level.time ? client->afterliveDualUntil - level.time : cooldown > 0 ? cooldown : 0) );
		return;
	}
	client->afterliveDualUntil = level.time + 5000;
	G_QCAbilitySound(ent, "bj/cast");
	client->afterliveAbilityReadyTime = level.time + 45000;
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va("afterlive_dual %i %i", ent->s.number, client->afterliveDualUntil) );
	G_LogPrintf( "AfterliveDual: %i start\n", ent->s.number );
}

void G_AfterliveBlockRegen( gentity_t *ent ) {
	gclient_t *client = ent->client;
	int ceiling;
	if ( ent->health <= 0 || ent->health >= client->ps.stats[STAT_MAX_HEALTH] ||
		client->ps.pm_type != PM_NORMAL || level.intermissiontime ||
		level.time - client->regenDamageTime < 3000 ) return;
	ceiling = ((ent->health + 24) / 25) * 25;
	if ( ceiling > client->ps.stats[STAT_MAX_HEALTH] ) ceiling = client->ps.stats[STAT_MAX_HEALTH];
	if ( ent->health < ceiling ) {
		ent->health += ceiling - ent->health < 5 ? ceiling - ent->health : 5;
		client->ps.stats[STAT_HEALTH] = ent->s.health = ent->health;
		G_LogPrintf( "AfterliveDual: %i regen %i\n", ent->s.number, ent->health );
	}
}
