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
gentity_t g_entities[MAX_GENTITIES];
static gclient_t clients[4];
static qboolean wall;

void trap_LinkEntity( gentity_t *ent ) { }
void trap_SendServerCommand( int slot, const char *message ) { }
void QDECL G_LogPrintf( const char *fmt, ... ) { }
char *QDECL va( const char *fmt, ... ) { static char text[1]; return text; }
void G_AddEvent( gentity_t *ent, int event, int parm ) { }
int DirToByte( vec3_t direction ) { return 0; }

gentity_t *G_Spawn( void ) {
	gentity_t *ent = &g_entities[level.num_entities++];
	ent->inuse = qtrue;
	return ent;
}
void G_FreeEntity( gentity_t *ent ) { ent->inuse = qfalse; }

void G_SetOrigin( gentity_t *ent, vec3_t origin ) {
	ent->s.pos.trType = TR_STATIONARY;
	VectorCopy( origin, ent->r.currentOrigin );
}

void trap_Trace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, int pass, int mask ) {
	memset( trace, 0, sizeof(*trace) );
	CHECK( mask == MASK_SOLID );
	trace->fraction = wall ? 0.5f : 1.0f;
}

qboolean OnSameTeam( gentity_t *a, gentity_t *b ) {
	return b == &g_entities[2];
}

void G_Damage( gentity_t *target, gentity_t *point, gentity_t *owner,
	vec3_t dir, vec3_t origin, int damage, int flags, int mod ) {
	CHECK( owner == &g_entities[0] );
	target->health -= damage;
}

int G_FnQLExtBroadcast(unsigned extension, const char *text) { return 0; }

int main( void ) {
	gentity_t *player = &g_entities[0];
	gentity_t *enemy = &g_entities[1];
	gentity_t *first = &g_entities[MAX_CLIENTS];
	gentity_t *second = &g_entities[MAX_CLIENTS + 1];
	int i;

	level.num_entities = MAX_CLIENTS;
	level.maxclients = ARRAY_LEN( clients );
	level.time = 1000;
	for ( i = 0; i < level.maxclients; ++i ) {
		g_entities[i].client = &clients[i];
		g_entities[i].inuse = g_entities[i].takedamage = qtrue;
		g_entities[i].health = 100;
		clients[i].pers.connected = CON_CONNECTED;
	}
	clients[3].ps.origin[0] = 200.0f;
	G_AfterliveTrailCommand( player, qfalse );
	CHECK( first->inuse && level.num_entities == MAX_CLIENTS + 1 );
	level.time += 200;
	G_UpdateAfterliveTrail( player );
	CHECK( level.num_entities == MAX_CLIENTS + 1 ); // stationary players don't stack points
	clients[0].ps.origin[0] = 24.0f;
	level.time += 200;
	G_UpdateAfterliveTrail( player );
	CHECK( second->inuse && level.num_entities == MAX_CLIENTS + 2 );

	wall = qtrue;
	G_RunAfterliveTrailPoint( first );
	CHECK( enemy->health == 100 );
	wall = qfalse;
	G_RunAfterliveTrailPoint( first );
	G_RunAfterliveTrailPoint( second );
	CHECK( enemy->health == 92 ); // contact damage shares its hit interval
	G_AfterliveTrailCommand( player, qfalse );
	CHECK( enemy->health == 57 && first->freeAfterEvent && second->freeAfterEvent );
	CHECK( player->health == 100 && g_entities[2].health == 100 && g_entities[3].health == 100 );
	G_AfterliveTrailCommand( player, qfalse );
	CHECK( level.num_entities == MAX_CLIENTS + 2 );
	return 0;
}
