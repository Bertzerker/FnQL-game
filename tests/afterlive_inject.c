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
static afterliveClass_t anarki = { .health = 100, .active = AL_ACTIVE_INJECTION };
static int bursts, extinguished, lastUntil, broadcasts;
static gentity_t temp;

const afterliveClass_t *G_AfterliveClass( const gentity_t *ent ) {
	return ent == &g_entities[0] ? &anarki : NULL;
}
void G_AfterliveExtinguish( gentity_t *ent ) { ++extinguished; }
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
	CHECK( extension == FNQL_EXT_AFTERLIVE && sscanf( text, "afterlive_inject %d %d", &client, &lastUntil ) == 2 );
	return ++broadcasts;
}
gentity_t *G_TempEntity( vec3_t origin, int event ) {
	memset( &temp, 0, sizeof( temp ) );
	CHECK( event == EV_MISSILE_MISS );
	++bursts;
	return &temp;
}

int main( void ) {
	gentity_t *ent = &g_entities[0], *other = &g_entities[1];
	gclient_t *client = &clients[0];
	int i;

	level.time = 1000;
	for ( i = 0; i < 2; ++i ) {
		g_entities[i].client = &clients[i];
		g_entities[i].s.number = i;
		g_entities[i].health = 100;
		clients[i].pers.connected = CON_CONNECTED;
		clients[i].ps.pm_type = PM_NORMAL;
		clients[i].pers.maxHealth = clients[i].ps.stats[STAT_MAX_HEALTH] = 100;
	}

	// Heal 50 into overheal, +3 maximum, flush the burn, speed boost, no shooting.
	ent->health = 60;
	G_AfterliveInjectCommand( ent, qfalse );
	CHECK( ent->health == 110 && client->ps.stats[STAT_HEALTH] == 110 );
	CHECK( client->ps.stats[STAT_MAX_HEALTH] == 103 && client->pers.afterliveInjectBonus == 3 );
	CHECK( G_AfterliveHealthBonus( ent ) == 3 && G_AfterliveHealthBonus( other ) == 0 );
	CHECK( extinguished == 1 && bursts == 1 && temp.s.generic1 == AFTERLIVE_INJECT_MARKER );
	CHECK( client->ps.weaponTime >= 1000 && ( client->ps.torsoAnim & ~ANIM_TOGGLEBIT ) == TORSO_DROP );
	CHECK( client->afterliveAbilityReadyTime == level.time + 45000 && lastUntil == level.time + 5000 );

	// Speed x1.2 while boosted, normal afterwards, and clients hear the end.
	client->ps.speed = 320;
	G_AfterliveInjectSpeed( ent );
	CHECK( client->ps.speed == 384 );
	level.time += 5000;
	client->ps.speed = 320;
	G_AfterliveInjectSpeed( ent );
	CHECK( client->ps.speed == 320 && !client->afterliveInjectUntil && lastUntil == 0 );

	// The cooldown blocks a second injection.
	ent->health = 50;
	G_AfterliveInjectCommand( ent, qfalse );
	CHECK( ent->health == 50 && bursts == 1 );

	// Overheal stops at 75 over the maximum.
	client->afterliveAbilityReadyTime = 0;
	ent->health = 160;
	G_AfterliveInjectCommand( ent, qfalse );
	CHECK( client->ps.stats[STAT_MAX_HEALTH] == 106 && ent->health == 181 );

	// Maximum health grows to 150 and no further.
	for ( i = 0; i < 30; ++i ) {
		client->afterliveAbilityReadyTime = 0;
		G_AfterliveInjectCommand( ent, qfalse );
	}
	CHECK( client->ps.stats[STAT_MAX_HEALTH] == 150 && client->pers.afterliveInjectBonus == 50 );

	// Death ends the boost; the bonus stays with the player.
	G_ResetAfterliveInject( ent );
	CHECK( !client->afterliveInjectUntil && lastUntil == 0 && G_AfterliveHealthBonus( ent ) == 50 );

	// Dead or frozen players cannot inject.
	client->afterliveAbilityReadyTime = 0;
	ent->health = 0;
	G_AfterliveInjectCommand( ent, qfalse );
	CHECK( client->afterliveAbilityReadyTime == 0 );

	puts( "afterlive inject: ok" );
	return 0;
}
