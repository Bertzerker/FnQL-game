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
#include "../code/game/bg_fnql_ext.h"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } } while (0)

level_locals_t level;
void trap_SendServerCommand( int slot, const char *message ) { }
void QDECL G_LogPrintf( const char *fmt, ... ) { }
char *QDECL va( const char *fmt, ... ) { return ""; }
static int broadcasts;
int G_FnQLExtBroadcast( unsigned extension, const char *text ) {
	CHECK( extension == FNQL_EXT_AFTERLIVE );
	return ++broadcasts;
}

int main( void ) {
	gclient_t client = { 0 };
	gentity_t ent = { .client = &client, .health = 41 };
	client.ps.stats[STAT_MAX_HEALTH] = 100;
	client.regenDamageTime = 1000;
	level.time = 3999;
	G_AfterliveBlockRegen( &ent );
	CHECK( ent.health == 41 );
	level.time++;
	G_AfterliveBlockRegen( &ent );
	CHECK( ent.health == 46 );
	G_AfterliveBlockRegen( &ent );
	G_AfterliveBlockRegen( &ent );
	CHECK( ent.health == 50 && client.ps.stats[STAT_HEALTH] == 50 );
	ent.health = 110;
	G_AfterliveBlockRegen( &ent );
	CHECK( ent.health == 110 );
	G_AfterliveDualCommand( &ent, qtrue );
	CHECK( broadcasts == 0 );
	G_AfterliveDualCommand( &ent, qfalse );
	CHECK( broadcasts == 1 && client.afterliveDualUntil == 9000 );
	G_AfterliveDualCommand( &ent, qfalse );
	CHECK( broadcasts == 1 && client.afterliveAbilityReadyTime == 49000 );
	G_ResetAfterliveDual( &ent );
	CHECK( broadcasts == 2 && client.afterliveDualUntil == 0 );
	return 0;
}
