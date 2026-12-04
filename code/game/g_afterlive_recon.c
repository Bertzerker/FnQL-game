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

#define RECON_DURATION 4000
#define RECON_COOLDOWN 30000
#define RECON_RANGE 900.0f

static qboolean ReconAvailable( const gentity_t *ent ) {
	const afterliveClass_t *cls = G_AfterliveClass( ent );
	const gclient_t *client = ent->client;

	return g_afterliveClasses.integer && cls && cls->active == AL_ACTIVE_RECON
		&& client->pers.connected == CON_CONNECTED && ent->health > 0
		&& client->sess.sessionTeam != TEAM_SPECTATOR && !client->deferredSpawnTime
		&& client->ps.pm_type == PM_NORMAL && !client->noclip
		&& !client->ps.powerups[PW_FROZEN] && !level.timeoutStartTime
		&& !level.intermissionQueued && !level.intermissiontime && !level.restarted;
}

static qboolean ReconTarget( gentity_t *ent, gentity_t *other ) {
	return other != ent && other->inuse && other->client && other->health > 0
		&& other->client->pers.connected == CON_CONNECTED
		&& other->client->sess.sessionTeam != TEAM_SPECTATOR
		&& !other->client->deferredSpawnTime && !OnSameTeam( ent, other )
		&& DistanceSquared( other->client->ps.origin, ent->client->ps.origin ) < RECON_RANGE * RECON_RANGE;
}

static void ReconSight( gentity_t *ent ) {
	char message[MAX_STRING_CHARS];
	int i, count = 0, used;
	const int until = level.time + AFTERLIVE_SIGHT_LEASE < ent->client->afterliveReconUntil
		? level.time + AFTERLIVE_SIGHT_LEASE : ent->client->afterliveReconUntil;

	if ( !ent->client->pers.fnqlExtConfirmed || !( G_FnQLExtensions( ent->s.number ) & FNQL_EXT_AFTERLIVE ) ) {
		return;
	}
	Com_sprintf( message, sizeof( message ), "afterlive_sight %i", until );
	used = strlen( message );
	for ( i = 0; i < level.maxclients && count < AFTERLIVE_SIGHT_MAX_CONTACTS; ++i ) {
		gentity_t *other = &g_entities[i];
		char entry[40];
		const float *origin;
		int length;

		if ( !ReconTarget( ent, other ) ) {
			continue;
		}
		origin = other->client->ps.origin;
		Com_sprintf( entry, sizeof( entry ), " %i %i %i", (int)origin[0], (int)origin[1], (int)origin[2] );
		length = strlen( entry );
		if ( used + length >= sizeof( message ) ) {
			break;
		}
		memcpy( message + used, entry, length + 1 );
		used += length;
		++count;
	}
	G_FnQLExtSend( ent->s.number, FNQL_EXT_AFTERLIVE, message );
}

/*
Snapshot hook (G_NativeCanClientSeeClient, retail export slot 12): while
Recon runs, the Visor's snapshots carry every Recon target even behind walls,
the way Quake Live sends teammates and everyone to spectators.  The cgame then
draws them as normal, interpolated players and outlines them; the
afterlive_sight contact list stays as the fallback marker.
*/
qboolean G_AfterliveReconReveals( int viewerNum, int targetNum ) {
	gentity_t *viewer, *target;

	if ( viewerNum < 0 || viewerNum >= level.maxclients || targetNum < 0 || targetNum >= level.maxclients ) {
		return qfalse;
	}
	viewer = &g_entities[viewerNum];
	target = &g_entities[targetNum];
	if ( !viewer->inuse || !viewer->client || viewer->client->afterliveReconUntil <= level.time ) {
		return qfalse;
	}
	return ReconTarget( viewer, target );
}

void G_UpdateAfterliveRecon( gentity_t *ent ) {
	gclient_t *client = ent->client;

	if ( level.time >= client->afterliveReconUntil || !ReconAvailable( ent ) ) {
		client->afterliveReconUntil = 0;
		G_FnQLExtSend( ent->s.number, FNQL_EXT_AFTERLIVE, "afterlive_sight 0" );
		G_LogPrintf( "AfterliveRecon: %i end\n", ent->s.number );
		return;
	}
	if ( level.time >= client->afterliveSightNext ) {
		client->afterliveSightNext = level.time + AFTERLIVE_SIGHT_INTERVAL;
		ReconSight( ent );
	}
}

void G_AfterliveReconCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const int active = client->afterliveReconUntil - level.time;
	const int remaining = client->afterliveAbilityReadyTime - level.time;

	if ( !ReconAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Recon unavailable.\n\"" );
		return;
	}
	if ( statusOnly || remaining > 0 ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Recon: %s (%i ms).\n\"",
			active > 0 ? "active" : remaining > 0 ? "cooldown" : "ready",
			active > 0 ? active : remaining > 0 ? remaining : 0 ) );
		return;
	}

	client->afterliveReconUntil = level.time + RECON_DURATION;
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_sight_pose %i %i", ent->s.number, level.time ) );
	client->afterliveSightNext = level.time;
	client->afterliveAbilityReadyTime = level.time + RECON_COOLDOWN;
	G_LogPrintf( "AfterliveRecon: %i start\n", ent->s.number );
	G_UpdateAfterliveRecon( ent );
}
