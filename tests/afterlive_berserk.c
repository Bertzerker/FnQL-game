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
gentity_t g_entities[MAX_GENTITIES];
static gclient_t clients[2];
static int lastUntil, launched, hits;
static gitem_t health25 = { .classname = "item_health", .pickup_name = "25 Health" };

void trap_SendServerCommand( int slot, const char *message ) { }
void QDECL G_LogPrintf( const char *fmt, ... ) { }
char *QDECL va( const char *fmt, ... ) {
	static char text[128];
	va_list args;
	va_start( args, fmt );
	vsnprintf( text, sizeof( text ), fmt, args );
	va_end( args );
	return text;
}
int G_FnQLExtBroadcast( unsigned extension, const char *text ) {
	int client;
	CHECK( sscanf( text, "afterlive_berserk %d %d", &client, &lastUntil ) == 2 );
	return 1;
}
gentity_t *G_TempEntity( vec3_t origin, int event ) {
	static gentity_t temp;
	memset( &temp, 0, sizeof( temp ) );
	++hits;
	return &temp;
}
gitem_t *BG_FindItem( const char *name ) { return !strcmp( name, "25 Health" ) ? &health25 : NULL; }
void RegisterItem( gitem_t *item ) { }
qboolean G_EntitiesFree( void ) { return qtrue; }
gentity_t *LaunchItem( gitem_t *item, vec3_t origin, vec3_t velocity ) { ++launched; return &g_entities[MAX_CLIENTS]; }

/* This fixture carries only one weapon per QC weapon family. */
void BG_QCMergeWeaponFamilies(playerState_t *ps) { (void)ps; }

int main( void ) {
	gentity_t *slayer = &g_entities[0], *victim = &g_entities[1];
	gclient_t *client = &clients[0];
	const int arsenal = ( 1 << WP_GAUNTLET ) | ( 1 << WP_MACHINEGUN ) | ( 1 << WP_ROCKET_LAUNCHER );
	int i;

	level.time = 1000;
	level.num_entities = MAX_CLIENTS + 1;
	for ( i = 0; i < 2; ++i ) {
		g_entities[i].inuse = qtrue;
		g_entities[i].client = &clients[i];
		g_entities[i].s.number = i;
		g_entities[i].health = 100;
		clients[i].pers.connected = CON_CONNECTED;
		clients[i].ps.pm_type = PM_NORMAL;
	}
	client->ps.stats[STAT_WEAPONS] = arsenal;
	client->ps.weapon = WP_ROCKET_LAUNCHER;

	// Fists only, 0.8 s to raise them, then 3 s of rage at 500 ups.
	G_AfterliveBerserkCommand( slayer, qfalse );
	CHECK( client->afterliveAbilityReadyTime == level.time + 45000 && client->afterliveBerserkUntil == level.time + 3800 );
	CHECK( client->ps.weapon == WP_GAUNTLET && client->ps.weaponTime == 800 && client->ps.stats[STAT_WEAPONS] == ( 1 << WP_GAUNTLET ) );
	CHECK( lastUntil == client->afterliveBerserkUntil && G_AfterliveBerserkActive( slayer ) );
	client->ps.speed = 320;
	G_AfterliveBerserkFrame( slayer );
	CHECK( client->ps.speed == 500 );

	// A punch hits for 75 and resets the rage to 3 s; other weapons are untouched.
	level.time += 3000;
	CHECK( G_AfterliveBerserkDamage( victim, slayer, 50, MOD_GAUNTLET ) == 75 && hits == 1 );
	CHECK( client->afterliveBerserkUntil == level.time + 3000 );
	CHECK( G_AfterliveBerserkDamage( victim, slayer, 100, MOD_ROCKET ) == 100 );
	CHECK( G_AfterliveBerserkDamage( slayer, victim, 50, MOD_GAUNTLET ) == 50 );

	// Blood Punch: a Berserk kill drops two health bubbles; an ordinary kill none.
	G_AfterliveBloodPunch( victim, slayer, MOD_GAUNTLET );
	CHECK( launched == 2 );
	G_AfterliveBloodPunch( victim, slayer, MOD_ROCKET );
	CHECK( launched == 2 );

	// It ends on time and the arsenal comes back.
	level.time += 3000;
	G_AfterliveBerserkFrame( slayer );
	CHECK( !client->afterliveBerserkUntil && client->ps.stats[STAT_WEAPONS] == arsenal && lastUntil == 0 );
	CHECK( G_AfterliveBerserkDamage( victim, slayer, 50, MOD_GAUNTLET ) == 50 );
	G_AfterliveBloodPunch( victim, slayer, MOD_GAUNTLET );
	CHECK( launched == 2 );

	// Cooldown blocks; death ends the rage without returning the arsenal.
	G_AfterliveBerserkCommand( slayer, qfalse );
	CHECK( !client->afterliveBerserkUntil );
	client->afterliveAbilityReadyTime = 0;
	G_AfterliveBerserkCommand( slayer, qfalse );
	client->ps.stats[STAT_WEAPONS] = 1 << WP_GAUNTLET;
	G_ResetAfterliveBerserk( slayer );
	CHECK( !client->afterliveBerserkUntil && client->ps.stats[STAT_WEAPONS] == ( 1 << WP_GAUNTLET ) && lastUntil == 0 );

	puts( "afterlive berserk: ok" );
	return 0;
}
