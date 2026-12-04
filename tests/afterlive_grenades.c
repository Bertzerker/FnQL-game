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
static gclient_t client;
static gentity_t player = { .client = &client, .health = 125 };
static gentity_t grenade;
static afterliveClass_t playerClass;
static int launches;

const afterliveClass_t *G_AfterliveClass( const gentity_t *ent ) { return &playerClass; }
void trap_LinkEntity( gentity_t *ent ) { CHECK( ent == &grenade ); }
void trap_SendServerCommand( int slot, const char *message ) { }
void QDECL G_LogPrintf( const char *fmt, ... ) { }
char *QDECL va( const char *fmt, ... ) { static char text[1]; return text; }

void G_ShotTrace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, int pass, int mask, const gentity_t *shooter, qboolean capsule ) {
	trace->fraction = 1.0f;
	VectorCopy( end, trace->endpos );
}
int G_FnQLExtBroadcast( unsigned extension, const char *text ) { return 0; }

void PM_AngleVectors( const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up ) {
	if ( forward ) VectorSet( forward, 1, 0, 0 );
	if ( right ) VectorSet( right, 0, -1, 0 );
	if ( up ) VectorSet( up, 0, 0, 1 );
}

gentity_t *fire_grenade( gentity_t *ent, vec3_t muzzle, vec3_t forward ) {
	CHECK( ent == &player );
	++launches;
	return &grenade;
}

int main( void ) {
	level.time = 1000;
	G_AfterliveGrenadeCommand( &player, qfalse );
	G_AfterliveGrenadeCommand( &player, qfalse );
	CHECK( launches == 1 && client.afterliveAbilityReadyTime == 10000 );

	G_AfterliveStockpile( &player );
	CHECK( client.afterliveAbilityReadyTime == 10000 );
	playerClass.passive = AL_PASSIVE_STOCKPILE;
	G_AfterliveStockpile( &player );
	CHECK( client.afterliveAbilityReadyTime == 9000 );

	for ( int shot = 2; shot <= 3; ++shot ) {
		level.time += 400;
		G_AfterliveGrenadeCommand( &player, qfalse );
		CHECK( launches == shot && client.afterliveGrenadesSpent == shot );
	}
	level.time = 8999;
	G_AfterliveGrenadeCommand( &player, qfalse );
	CHECK( launches == 3 && client.afterliveGrenadesSpent == 3 );

	level.time = 9000;
	G_AfterliveGrenadeCommand( &player, qtrue );
	CHECK( launches == 3 && client.afterliveGrenadesSpent == 2 && client.afterliveAbilityReadyTime == 18000 );
	G_AfterliveGrenadeCommand( &player, qfalse );
	CHECK( launches == 4 && client.afterliveGrenadesSpent == 3 );

	level.time = 17500;
	G_AfterliveStockpile( &player ); // clamps the bonus to the remaining 500 ms
	CHECK( client.afterliveGrenadesSpent == 2 && client.afterliveAbilityReadyTime == 26500 );
	level.time = 35500;
	G_AfterliveGrenadeCommand( &player, qtrue ); // catches up through the remaining charges
	CHECK( launches == 4 && !client.afterliveGrenadesSpent && !client.afterliveAbilityReadyTime );
	return 0;
}
