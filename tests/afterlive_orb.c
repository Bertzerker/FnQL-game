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
static float wall = 4096.0f;
static qboolean narrowPassage;
static vec3_t aim = { 1, 0, 0 };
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
	VectorCopy(aim, forward);
}

void BG_EvaluateTrajectory( const trajectory_t *tr, int now, vec3_t result ) {
	VectorMA(tr->trBase, (now - tr->trTime) * 0.001f, tr->trDelta, result);
}

// Signed distances from the swept hull to one face of the test room.
static void ClipPlane(trace_t *hit, float from, float to, int axis, int normal) {
	if (from < 0) {
		hit->startsolid = qtrue;
		hit->allsolid |= to < 0;
	} else if (to < 0) {
		float fraction = from / (from - to);
		if (fraction < hit->fraction) {
			hit->fraction = fraction;
			VectorClear(hit->plane.normal);
			hit->plane.normal[axis] = normal;
		}
	}
}

void trap_Trace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
                 const vec3_t end, int pass, int mask ) {
	vec3_t delta;
	CHECK(mask == MASK_PLAYERSOLID && pass == player.s.number);
	memset(trace, 0, sizeof(*trace));
	trace->startsolid = blocked;
	trace->fraction = blocked ? 0 : 1;
	ClipPlane(trace, ceiling - start[2] - maxs[2], ceiling - end[2] - maxs[2], 2, -1);
	ClipPlane(trace, start[2] + mins[2], end[2] + mins[2], 2, 1);
	ClipPlane(trace, wall - start[0] - maxs[0], wall - end[0] - maxs[0], 0, -1);
	// Parallel jambs starting at x=100, with a 24-unit opening around y=0.
	if (narrowPassage && (mins[1] < -12 || maxs[1] > 12)) {
		ClipPlane(trace, 100 - start[0] - maxs[0], 100 - end[0] - maxs[0], 0, -1);
	}
	VectorSubtract(end, start, delta);
	VectorMA(start, trace->fraction, delta, trace->endpos);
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

	// The core fits through the opening, but Ranger cannot teleport into it.
	VectorSet(client.ps.origin, 0, 0, 24);
	ceiling = 256;
	wall = 200;
	narrowPassage = qtrue;
	level.time = client.afterliveAbilityReadyTime;
	G_AfterliveAbilityCommand(&player, qfalse);
	level.time += 150;
	G_RunAfterliveOrb(&projectile);
	CHECK(projectile.s.pos.trType == TR_LINEAR && projectile.r.currentOrigin[0] == 135);
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(projectile.inuse && teleportCount == 1);
	level.time += 150;
	G_RunAfterliveOrb(&projectile);
	CHECK(projectile.s.pos.trType == TR_STATIONARY && projectile.r.currentOrigin[0] == wall - 8.25f);
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(projectile.inuse && teleportCount == 1);
	narrowPassage = qfalse;
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(!projectile.inuse && teleportCount == 2 && client.ps.origin[0] == wall - 15.25f);

	// Floor and ceiling need different amounts of room for the player's feet and head.
	level.time = client.afterliveAbilityReadyTime;
	VectorSet(aim, 0, 0, -1);
	G_AfterliveAbilityCommand(&player, qfalse);
	level.time += 100;
	G_RunAfterliveOrb(&projectile);
	CHECK(projectile.r.currentOrigin[2] == 8.25f);
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(teleportCount == 3 && client.ps.origin[2] == 24.25f);
	level.time = client.afterliveAbilityReadyTime;
	VectorSet(aim, 0, 0, 1);
	G_AfterliveAbilityCommand(&player, qfalse);
	level.time += 500;
	G_RunAfterliveOrb(&projectile);
	CHECK(projectile.r.currentOrigin[2] == ceiling - 8.25f);
	G_AfterliveAbilityCommand(&player, qfalse);
	CHECK(teleportCount == 4 && client.ps.origin[2] == ceiling - 32.25f);
	return 0;
}
