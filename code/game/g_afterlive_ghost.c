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

#define GHOST_DURATION 2500
#define GHOST_COOLDOWN 35000

static qboolean GhostAvailable( const gentity_t *ent ) {
	const gclient_t *client = ent->client;

	return ent->health > 0 && client->sess.sessionTeam != TEAM_SPECTATOR
		&& client->ps.pm_type == PM_NORMAL && !client->noclip && !client->deferredSpawnTime
		&& client->pers.connected == CON_CONNECTED && !client->ps.powerups[PW_FROZEN]
		&& !level.intermissionQueued && !level.intermissiontime
		&& !level.restarted && !level.timeoutStartTime;
}

qboolean G_AfterliveGhostActive( const gentity_t *ent ) {
	return ent->client && ent->client->afterliveGhostUntil > level.time;
}

void G_EndAfterliveGhost( gentity_t *ent ) {
	if ( !ent->client || !ent->client->afterliveGhostUntil ) {
		return;
	}

	ent->client->afterliveGhostUntil = 0;
	ent->r.svFlags &= ~SVF_NOCLIENT;
	if ( ent->health > 0 && ent->client->ps.pm_type == PM_NORMAL && ent->r.linked ) {
		ent->r.contents |= CONTENTS_BODY;
		trap_LinkEntity( ent );
	}
	G_FnQLExtSend( ent->s.number, FNQL_EXT_AFTERLIVE, "afterlive_ghost 0" );
	if (ent->health > 0 && ent->client->ps.pm_type == PM_NORMAL)
		G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_ghost_return %i %i", ent->s.number, level.time));
	G_LogPrintf( "AfterliveGhost: %i end\n", ent->s.number );
}

static void GhostTelefrag( gentity_t *ent ) {
	int contacts[MAX_CLIENTS], i, count;
	vec3_t mins, maxs;

	VectorAdd( ent->client->ps.origin, ent->r.mins, mins );
	VectorAdd( ent->client->ps.origin, ent->r.maxs, maxs );
	count = G_EntitiesInBox( mins, maxs, contacts, level.maxclients );
	for ( i = 0; i < count; ++i ) {
		gentity_t *target = &g_entities[contacts[i]];
		if ( target == ent || !target->client || target->health <= 0
			|| !( target->r.contents & CONTENTS_BODY ) || OnSameTeam( ent, target )
			|| !trap_EntityContact( mins, maxs, target ) ) {
			continue;
		}
		G_Damage( target, ent, ent, NULL, NULL, 100000, DAMAGE_NO_PROTECTION, MOD_TELEFRAG );
		if ( target->health <= 0 ) {
			G_LogPrintf( "AfterliveGhost: %i telefrag %i\n", ent->s.number, target->s.number );
		}
	}
}

qboolean G_AfterliveGhostBlocksDamage( gentity_t *ent, int mod ) {
	if ( !G_AfterliveGhostActive( ent ) || mod == MOD_TELEFRAG
		|| mod == MOD_CRUSH || mod == MOD_TRIGGER_HURT || mod == MOD_SUICIDE ) {
		return qfalse;
	}

	if ( !ent->client->afterliveGhostBlockedDamage ) {
		ent->client->afterliveGhostBlockedDamage = qtrue;
		G_LogPrintf( "AfterliveGhost: %i protected\n", ent->s.number );
	}
	return qtrue;
}

void G_UpdateAfterliveGhost( gentity_t *ent, qboolean attacking ) {
	const qboolean available = GhostAvailable( ent );
	if ( available && ent->client->afterliveGhostUntil && !G_AfterliveGhostActive( ent ) ) {
		GhostTelefrag( ent );
	}
	if ( !available || !G_AfterliveGhostActive( ent ) || attacking ) {
		G_EndAfterliveGhost( ent );
	}
}

void G_AfterliveGhostCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const int active = client->afterliveGhostUntil - level.time;
	const int remaining = client->afterliveAbilityReadyTime - level.time;

	if ( !GhostAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Ghost Walk unavailable.\n\"" );
		return;
	}
	if ( statusOnly || remaining > 0 ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Ghost Walk: %s (%i ms).\n\"",
			active > 0 ? "active" : remaining > 0 ? "cooldown" : "ready",
			active > 0 ? active : remaining > 0 ? remaining : 0 ) );
		if ( !statusOnly && remaining > 0 ) {
			G_LogPrintf( "AfterliveGhost: %i blocked\n", ent->s.number );
		}
		return;
	}
	if ( ent->r.svFlags & SVF_NOCLIENT ) {
		return;
	}

	client->afterliveGhostUntil = level.time + GHOST_DURATION;
	client->afterliveAbilityReadyTime = level.time + GHOST_COOLDOWN;
	client->afterliveGhostBlockedDamage = qfalse;
	ent->r.svFlags |= SVF_NOCLIENT;
	ent->r.contents &= ~CONTENTS_BODY;
	trap_LinkEntity( ent );
	if ( !G_FnQLExtSend( ent->s.number, FNQL_EXT_AFTERLIVE,
		va( "afterlive_ghost %i", client->afterliveGhostUntil ) ) ) {
		trap_SendServerCommand( ent->s.number, "cp \"Ghost Walk\"" );
	}
	G_LogPrintf( "AfterliveGhost: %i start\n", ent->s.number );
}
