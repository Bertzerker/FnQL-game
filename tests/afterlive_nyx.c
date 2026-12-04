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
#include "lockstep/lockstep_world.h"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } } while (0)

level_locals_t level;
gentity_t g_entities[MAX_GENTITIES];
static int telefrags;
static qboolean overlap;

void trap_SendServerCommand( int slot, const char *message ) { }
void QDECL G_LogPrintf( const char *fmt, ... ) { }
void QDECL Com_Printf( const char *fmt, ... ) { }
void QDECL Com_Error( int level, const char *fmt, ... ) { exit(2); }
qboolean G_FnQLExtSend( int clientNum, unsigned extension, const char *text ) { return qfalse; }
int G_FnQLExtBroadcast( unsigned extension, const char *text ) { return 0; }
void trap_LinkEntity( gentity_t *ent ) { ent->r.linked = qtrue; }
int G_EntitiesInBox( vec3_t mins, vec3_t maxs, int *touch, int maxents ) {
	touch[0] = 1;
	return overlap ? 1 : 0;
}
qboolean trap_EntityContact( const vec3_t mins, const vec3_t maxs, const gentity_t *ent ) { return overlap; }
qboolean OnSameTeam( gentity_t *a, gentity_t *b ) { return qfalse; }
void G_Damage( gentity_t *target, gentity_t *inflictor, gentity_t *attacker,
	vec3_t direction, vec3_t point, int damage, int flags, int mod ) {
	CHECK( target == &g_entities[1] && mod == MOD_TELEFRAG );
	target->health = 0;
	++telefrags;
}

void trap_SnapVector( float *v ) {
	int i;
	for ( i = 0; i < 3; ++i ) {
		v[i] = (float)floor( v[i] + 0.5 );
	}
}

static void CheckGhost( void ) {
	gclient_t client = { 0 }, target = { 0 };
	gentity_t player = { .client = &client, .health = 100, .r.svFlags = SVF_CAPSULE,
		.r.contents = CONTENTS_BODY, .r.linked = qtrue };
	g_entities[1] = (gentity_t){ .client = &target, .health = 100, .r.contents = CONTENTS_BODY };

	client.pers.connected = CON_CONNECTED;
	level.time = 1000;
	G_AfterliveGhostCommand( &player, qfalse );
	CHECK( (player.r.svFlags & SVF_NOCLIENT) && G_AfterliveGhostActive( &player ) );
	CHECK( !(player.r.contents & CONTENTS_BODY) );
	CHECK( G_AfterliveGhostBlocksDamage( &player, MOD_ROCKET ) );
	CHECK( !G_AfterliveGhostBlocksDamage( &player, MOD_CRUSH ) );

	overlap = qtrue;
	G_UpdateAfterliveGhost( &player, qtrue );
	CHECK( !G_AfterliveGhostActive( &player ) && player.r.svFlags == SVF_CAPSULE );
	CHECK( !telefrags && (player.r.contents & CONTENTS_BODY) );
	G_AfterliveGhostCommand( &player, qfalse );
	CHECK( !G_AfterliveGhostActive( &player ) );
	level.time = client.afterliveAbilityReadyTime;
	G_AfterliveGhostCommand( &player, qfalse );
	CHECK( G_AfterliveGhostActive( &player ) );
	level.time = client.afterliveGhostUntil;
	G_UpdateAfterliveGhost( &player, qfalse );
	CHECK( !G_AfterliveGhostBlocksDamage( &player, MOD_ROCKET ) && player.r.svFlags == SVF_CAPSULE );
	CHECK( telefrags == 1 && (player.r.contents & CONTENTS_BODY) );
}

static void CheckWallJump( void ) {
	pmoveSettings_t settings;
	playerState_t ps = { 0 };
	pmove_t pm = { 0 };

	LW_Init();
	BG_DefaultPmoveSettings( &settings );
	pm.ps = &ps;
	pm.trace = LW_Trace;
	pm.pointcontents = LW_PointContents;
	pm.tracemask = MASK_PLAYERSOLID;
	pm.settings = &settings;
	pm.cmd.forwardmove = 127;
	pm.cmd.upmove = 127;
	pm.cmd.serverTime = 1016;
	ps.commandTime = 1000;
	ps.pm_type = PM_NORMAL;
	ps.pm_flags = PMF_AFTERLIVE_WALLJUMP;
	ps.groundEntityNum = ENTITYNUM_NONE;
	ps.speed = 330;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = 100;

	// With Auto-Hop on, a press in empty air cannot turn into a wall jump
	// just by holding it until Nyx reaches the wall.
	VectorSet( ps.origin, 3000, 64, 100 );
	Pmove( &pm );
	CHECK( !ps.doubleJumped && (ps.pm_flags & PMF_JUMP_HELD) );
	VectorSet( ps.origin, 4078, 64, 100 );
	VectorClear( ps.velocity );
	pm.cmd.upmove = 127;
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( !ps.doubleJumped && ps.velocity[2] < 0.0f );
	pm.cmd.upmove = 0;
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( !(ps.pm_flags & PMF_JUMP_HELD) );
	pm.cmd.upmove = 127;
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( ps.doubleJumped && ps.velocity[2] > 200.0f );

	ps.doubleJumped = 0;
	// Even a full-height side wall must not trigger while the feet skim the ground.
	VectorSet( ps.origin, 4078, 64, 39 );
	VectorClear( ps.velocity );
	ps.pm_flags &= ~PMF_JUMP_HELD;
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( !ps.doubleJumped && ps.velocity[2] <= 0 );
	// In open air outside the top landing (x=896, z=138), only the feet reach its lip.
	VectorSet( ps.origin, 914, 64, 150 );
	VectorClear( ps.velocity );
	ps.pm_flags &= ~PMF_JUMP_HELD;
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( !ps.doubleJumped && ps.velocity[2] <= 0 );
	// Straight at the wall: up, and off the wall at the minimum push.
	VectorSet( ps.origin, 4078, 64, 100 );
	ps.pm_flags &= ~PMF_JUMP_HELD;
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( ps.doubleJumped && ps.velocity[0] < -90.0f && ps.velocity[0] > -130.0f && ps.velocity[2] > 200.0f );

	// Running along the wall (view and keys parallel to it): the side trace
	// finds the wall and the momentum along it stays.
	ps.doubleJumped = 0;
	ps.pm_flags &= ~PMF_JUMP_HELD;
	pm.cmd.angles[YAW] = ANGLE2SHORT( 90 );
	VectorSet( ps.origin, 4078, 64, 100 );
	VectorSet( ps.velocity, 0, 400, 0 );
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( ps.doubleJumped && ps.velocity[1] > 395.0f && ps.velocity[0] < -90.0f && ps.velocity[2] > 200.0f );

	// Cooldown: no second wall jump within three seconds in the air ...
	VectorSet( ps.origin, 4078, 64, 100 );
	VectorClear( ps.velocity );
	ps.pm_flags &= ~PMF_JUMP_HELD;
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( ps.doubleJumped && ps.velocity[2] < 0.0f );

	// ... but after them.
	VectorSet( ps.origin, 4078, 64, 100 );
	VectorClear( ps.velocity );
	ps.pm_flags &= ~PMF_JUMP_HELD;
	ps.jumpTime = pm.cmd.serverTime - 3000;
	pm.cmd.serverTime += 16;
	Pmove( &pm );
	CHECK( ps.doubleJumped && ps.velocity[2] > 200.0f );
}

int main( void ) {
	CheckGhost();
	CheckWallJump();
	return 0;
}
