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
#include <math.h>

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } } while (0)

level_locals_t level;
vmCvar_t pmove_noPlayerClip;
gentity_t g_entities[MAX_GENTITIES];
static gclient_t clients[3];
static int damage, events;
static qboolean playerInPath, sameTeam;

const afterliveClass_t *G_AfterliveClass( const gentity_t *ent ) { return NULL; }
qboolean OnSameTeam( gentity_t *a, gentity_t *b ) { return sameTeam; }
void G_Damage( gentity_t *target, gentity_t *inflictor, gentity_t *attacker,
	vec3_t direction, vec3_t point, int amount, int flags, int mod ) {
	CHECK( mod == MOD_GRAPPLE && attacker == &g_entities[0] );
	damage += amount;
	target->health -= amount;
}
// A wall at x = 600; a player at x = 300 when playerInPath.

void G_ShotTrace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, int pass, int mask, const gentity_t *shooter, qboolean capsule ) {
	trap_Trace( trace, start, mins, maxs, end, pass, mask );
}

void trap_Trace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, int pass, int mask ) {
	memset( trace, 0, sizeof(*trace) );
	VectorCopy( end, trace->endpos );
	trace->fraction = 1.0f;
	trace->entityNum = ENTITYNUM_NONE;
	if ( playerInPath && mins && start[0] < 300.0f && end[0] >= 300.0f ) {
		trace->fraction = 0.5f;
		trace->endpos[0] = 300.0f;
		trace->plane.normal[0] = -1.0f;
		trace->entityNum = 1;
	} else if ( end[0] > 600.0f ) {
		trace->fraction = 0.5f;
		trace->endpos[0] = 600.0f;
		trace->plane.normal[0] = -1.0f;
		trace->entityNum = ENTITYNUM_WORLD;
	}
}
void PM_AngleVectors( const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up ) {
	CHECK( angles[0] == 0 && angles[1] == 0 && angles[2] == 0 );
	if ( forward ) VectorSet( forward, 1, 0, 0 );
	if ( right ) VectorSet( right, 0, -1, 0 );
	if ( up ) VectorSet( up, 0, 0, 1 );
}
vec_t VectorNormalize( vec3_t v ) {
	vec_t length = sqrtf( DotProduct( v, v ) );
	if ( length ) VectorScale( v, 1.0f / length, v );
	return length;
}
void BG_EvaluateTrajectory( const trajectory_t *tr, int atTime, vec3_t result ) {
	VectorMA( tr->trBase, ( atTime - tr->trTime ) * 0.001f, tr->trDelta, result );
}
int DirToByte( vec3_t dir ) { return 0; }
void G_SetOrigin( gentity_t *ent, vec3_t origin ) {
	ent->s.pos.trType = TR_STATIONARY;
	VectorCopy( origin, ent->s.pos.trBase );
	VectorCopy( origin, ent->r.currentOrigin );
}
void trap_LinkEntity( gentity_t *ent ) { }
void trap_SendServerCommand( int slot, const char *message ) { }
void QDECL G_LogPrintf( const char *fmt, ... ) { }
char *QDECL va( const char *fmt, ... ) { static char text[1]; return text; }
gentity_t *G_Spawn( void ) {
	int i;
	for ( i = MAX_CLIENTS; i < MAX_GENTITIES; ++i ) {
		if ( !g_entities[i].inuse ) {
			memset( &g_entities[i], 0, sizeof( g_entities[i] ) );
			g_entities[i].inuse = qtrue;
			g_entities[i].s.number = i;
			return &g_entities[i];
		}
	}
	return NULL;
}
void G_FreeEntity( gentity_t *ent ) { CHECK( ent->inuse ); memset( ent, 0, sizeof( *ent ) ); }
gentity_t *G_TempEntity( vec3_t origin, int event ) {
	static gentity_t temp;
	memset( &temp, 0, sizeof( temp ) );
	++events;
	return &temp;
}

static void Frame( gentity_t *ent ) {
	int i;
	level.time += 25;
	for ( i = MAX_CLIENTS; i < MAX_GENTITIES; ++i ) {
		if ( g_entities[i].inuse && g_entities[i].think == G_FreeAfterliveHook ) {
			G_RunAfterliveHook( &g_entities[i] );
		}
	}
	G_UpdateAfterliveHook( ent );
}

int main( void ) {
	gentity_t *ent = &g_entities[0], *victim = &g_entities[1];
	gclient_t *client = &clients[0];
	int i;

	level.time = 1000;
	level.maxclients = 3;
	for ( i = 0; i < 3; ++i ) {
		g_entities[i].inuse = qtrue;
		g_entities[i].client = &clients[i];
		g_entities[i].s.number = i;
		g_entities[i].health = 100;
		g_entities[i].takedamage = qtrue;
		clients[i].pers.connected = CON_CONNECTED;
		clients[i].ps.pm_type = PM_NORMAL;
		clients[i].ps.viewheight = 26;
	}
	VectorSet( victim->r.currentOrigin, 300, 0, 0 );

	// Throw after 0.1 s, fly, bite the wall, pull.
	G_AfterliveHookCommand( ent, qfalse );
	CHECK( client->afterliveHooksSpent == 1 && !client->afterliveHook && client->ps.weaponTime >= 500 );
	CHECK( client->afterliveAbilityReadyTime == level.time + 15000 );
	for ( i = 0; i < 4; ++i ) Frame( ent );
	CHECK( client->afterliveHook && client->afterliveHook->s.pos.trType == TR_LINEAR );
	for ( i = 0; i < 16 && client->afterliveHook->s.pos.trType != TR_STATIONARY; ++i ) Frame( ent );
	CHECK( client->afterliveHook->s.pos.trType == TR_STATIONARY && client->afterliveHook->r.currentOrigin[0] > 598.0f );
	CHECK( ( client->ps.pm_flags & PMF_GRAPPLE_PULL ) && client->ps.grapplePoint[0] > 598.0f && events == 1 );

	// A second press lets go; the velocity from the pull stays.
	VectorSet( client->ps.velocity, 800, 0, 0 );
	G_AfterliveHookCommand( ent, qfalse );
	CHECK( !client->afterliveHook && !( client->ps.pm_flags & PMF_GRAPPLE_PULL ) && client->ps.velocity[0] == 800 );
	CHECK( client->afterliveHooksSpent == 1 );

	// Arriving inside the 68 u dead zone lets go by itself.
	G_AfterliveHookCommand( ent, qfalse );
	for ( i = 0; i < 20; ++i ) Frame( ent );
	CHECK( client->afterliveHook && ( client->ps.pm_flags & PMF_GRAPPLE_PULL ) );
	VectorSet( client->ps.origin, 560, 0, 0 );
	Frame( ent );
	CHECK( !client->afterliveHook && !( client->ps.pm_flags & PMF_GRAPPLE_PULL ) );
	VectorClear( client->ps.origin );

	// Three hooks, then none until the first recharges 15 s after the first throw.
	G_AfterliveHookCommand( ent, qfalse );
	Frame( ent ); Frame( ent ); Frame( ent ); Frame( ent );
	G_AfterliveHookCommand( ent, qfalse );	// release
	CHECK( client->afterliveHooksSpent == 3 );
	G_AfterliveHookCommand( ent, qfalse );
	CHECK( client->afterliveHooksSpent == 3 && !client->afterliveHookThrowAt );
	level.time = 1000 + 15000;
	G_RefreshAfterliveHooks( ent );
	CHECK( client->afterliveHooksSpent == 2 && client->afterliveAbilityReadyTime == 1000 + 30000 );
	level.time = 1000 + 45000;
	G_RefreshAfterliveHooks( ent );
	CHECK( client->afterliveHooksSpent == 0 && client->afterliveAbilityReadyTime == 0 );

	// A player in the path takes 25 and Athena is pulled after them.
	playerInPath = qtrue;
	G_AfterliveHookCommand( ent, qfalse );
	for ( i = 0; i < 12 && ( !client->afterliveHook || client->afterliveHook->s.pos.trType != TR_STATIONARY ); ++i ) Frame( ent );
	CHECK( damage == 25 && victim->health == 75 && client->afterliveHook && client->afterliveHook->enemy == victim );
	VectorSet( victim->r.currentOrigin, 350, 40, 0 );
	Frame( ent );
	CHECK( client->ps.grapplePoint[0] == 350 && client->ps.grapplePoint[1] == 40 );
	// The hook lets go when the player dies.
	victim->health = 0;
	Frame( ent );
	CHECK( !client->afterliveHook );
	playerInPath = qfalse;

	// Death and respawn clear everything.
	G_AfterliveHookCommand( ent, qfalse );
	G_ResetAfterliveHook( ent );
	for ( i = 0; i < 10; ++i ) Frame( ent );
	CHECK( !client->afterliveHook && !client->afterliveHookThrowAt );

	puts( "afterlive hook: ok" );
	return 0;
}
