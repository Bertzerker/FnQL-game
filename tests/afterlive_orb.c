/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

#include "../code/game/g_local.h"
#include "afterlive_sound_fixture.h"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } } while (0)

level_locals_t level;
static gentity_t player, projectile;
static gclient_t client;
static afterliveClass_t playerClass;
static qboolean blocked;
static float ceiling = 256.0f;
static int teleportCount, bursts;
static gentity_t burstEvent;

const afterliveClass_t *G_AfterliveClass( const gentity_t *ent ) { return &playerClass; }
void trap_LinkEntity( gentity_t *ent ) { ent->r.linked = qtrue; }
void trap_SendServerCommand( int slot, const char *message ) { }
void QDECL G_LogPrintf( const char *fmt, ... ) { }
char *QDECL va( const char *fmt, ... ) { static char text[1]; return text; }

gentity_t *G_TempEntity( vec3_t origin, int event ) {
	CHECK( event == EV_MISSILE_MISS );
	++bursts;
	return &burstEvent;
}

gentity_t *G_Spawn( void ) {
	CHECK(!projectile.inuse);
	memset(&projectile, 0, sizeof(projectile));
	projectile.s.number = MAX_CLIENTS + 1;
	projectile.inuse = qtrue;
	return &projectile;
}

void G_FreeEntity( gentity_t *ent ) {
	CHECK(ent == &projectile && ent->inuse);
	ent->inuse = qfalse;
}

void G_SetOrigin( gentity_t *ent, vec3_t origin ) {
	ent->s.pos.trType = TR_STATIONARY;
	VectorCopy(origin, ent->s.pos.trBase);
	VectorCopy(origin, ent->r.currentOrigin);
}

void PM_AngleVectors( const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up ) {
	VectorSet(forward, 1.0f, 0.0f, 0.0f);
}

void BG_EvaluateTrajectory( const trajectory_t *tr, int now, vec3_t result ) {
	VectorMA(tr->trBase, (now - tr->trTime) * 0.001f, tr->trDelta, result);
}

void trap_Trace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
                 const vec3_t end, int pass, int mask ) {
	CHECK(mask == MASK_PLAYERSOLID && pass == player.s.number);
	memset(trace, 0, sizeof(*trace));
	trace->startsolid = blocked;
	trace->fraction = blocked ? 0 : 1;
	VectorCopy(end, trace->endpos);
	if (!blocked && end[2] > start[2] && end[2] + maxs[2] > ceiling) {
		trace->endpos[2] = ceiling - maxs[2];
		trace->fraction = (trace->endpos[2] - start[2]) / (end[2] - start[2]);
	}
}

void G_TeleportWithEffect( gentity_t *ent, vec3_t origin, vec3_t angles, int marker ) {
	CHECK(ent == &player && marker == AFTERLIVE_ORB_MARKER);
	VectorCopy(origin, client.ps.origin);
	client.ps.origin[2] += 1.0f;
	teleportCount++;
}

int G_FnQLExtBroadcast(unsigned extension, const char *text) { return 0; }

int main(void) {
	player.inuse = qtrue;
	player.s.number = 3;
	VectorSet(player.r.mins, -15, -15, -24);
	VectorSet(player.r.maxs, 15, 15, 32);
	client.ps.origin[2] = 24;
	player.health = 100;
	player.client = &client;
	client.pers.connected = CON_CONNECTED;
	client.ps.pm_type = PM_NORMAL;
	client.sess.sessionTeam = TEAM_FREE;
	level.time = 1000;

	// Other classes and spectators cannot create or consume a projectile.
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(!projectile.inuse);
	playerClass.active = AL_ACTIVE_ORB;
	client.sess.sessionTeam = TEAM_SPECTATOR;
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(!projectile.inuse);
	client.sess.sessionTeam = TEAM_FREE;
	G_AfterliveAbilityCommand(&player, qtrue);
	CHECK(!projectile.inuse);

	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(client.afterliveOrb == &projectile && projectile.inuse);
	CHECK(projectile.r.ownerNum == 3 && projectile.r.contents == 0);
	CHECK(projectile.r.currentOrigin[2] > client.ps.origin[2]);
	level.time += 500;
	G_RunAfterliveOrb(&projectile);
	CHECK(projectile.r.currentOrigin[0] == 450.0f);
	blocked = qtrue;
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(!teleportCount && projectile.inuse);
	blocked = qfalse;
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(teleportCount == 1 && client.ps.origin[0] == 450.0f);
	CHECK(!projectile.inuse && !client.afterliveOrb);
	CHECK(bursts == 1 && burstEvent.s.generic1 == AFTERLIVE_ORB_MARKER);
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(!projectile.inuse);

	level.time = client.afterliveAbilityReadyTime;
	// A low ceiling limits the release height to the remaining four units.
	ceiling = client.ps.origin[2] + player.r.maxs[2] + 4;
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(projectile.inuse);
	CHECK(projectile.r.currentOrigin[2] == client.ps.origin[2] + 4);
	level.time = projectile.nextthink;
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(!projectile.inuse && teleportCount == 1);
	CHECK(bursts == 2);

	level.time = client.afterliveAbilityReadyTime;
	G_AfterliveAbilityCommand(&player, qfalse);
	client.afterliveOrb = NULL; // respawn or reconnect clears transient state
	G_RunAfterliveOrb(&projectile);
	CHECK(!projectile.inuse && teleportCount == 1);
	return 0;
}
