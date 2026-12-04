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
gentity_t g_entities[MAX_GENTITIES];
static gclient_t clients[3];
static int lava, teams[3];
static qboolean occluded;
static qboolean traceSentry;

qboolean OnSameTeam( gentity_t *a, gentity_t *b ) {
	int i = a - g_entities, j = b - g_entities;
	return i >= 0 && i < 3 && j >= 0 && j < 3 && teams[i] && teams[i] == teams[j];
}
void G_Damage( gentity_t *target, gentity_t *inflictor, gentity_t *attacker,
	vec3_t direction, vec3_t point, int damage, int flags, int mod ) {
	target->health -= damage;
}
// The floor is z = 0; nothing else is in the way.
void trap_Trace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, int pass, int mask ) {
	memset( trace, 0, sizeof(*trace) );
	VectorCopy( end, trace->endpos );
	if ( traceSentry ) {
		trace->entityNum = ( g_entities[MAX_CLIENTS].r.contents & mask ) ? MAX_CLIENTS : 2;
		return;
	}
	if ( mask == MASK_SHOT ) {
		trace->entityNum = occluded ? ENTITYNUM_WORLD : 1;
		return;
	}
	trace->fraction = 1.0f;
	trace->entityNum = ENTITYNUM_NONE;
	if ( end[2] < 0.0f && start[2] >= 0.0f ) {
		trace->fraction = start[2] / ( start[2] - end[2] );
		for ( int k = 0; k < 3; ++k ) trace->endpos[k] = start[k] + trace->fraction * ( end[k] - start[k] );
		trace->endpos[2] = 0.0f;
		trace->plane.normal[2] = 1.0f;
		trace->entityNum = ENTITYNUM_WORLD;
	}
}
void trap_TraceCapsule( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, int pass, int mask ) {
	trap_Trace( trace, start, mins, maxs, end, pass, mask );
}
int trap_PointContents( const vec3_t point, int pass ) { return lava ? CONTENTS_LAVA : 0; }
void PM_AngleVectors( const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up ) { VectorSet( forward, 1, 0, 0 ); }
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
			if ( i >= level.num_entities ) level.num_entities = i + 1;
			return &g_entities[i];
		}
	}
	return NULL;
}
void G_FreeEntity( gentity_t *ent ) { CHECK( ent->inuse ); memset( ent, 0, sizeof( *ent ) ); }
gentity_t *G_TempEntity( vec3_t origin, int event ) {
	static gentity_t temp;
	memset( &temp, 0, sizeof( temp ) );
	return &temp;
}


int G_ModelIndex( const char *name ) {
	CHECK( strcmp( name, "models/powerups/qc/eisen_turret/eisen_turret.iqm" ) == 0 );
	return 1;
}
float vectoyaw( const vec3_t v ) { return atan2f( v[1], v[0] ) * (180.0f / 3.14159265358979323846f); }
float AngleNormalize360( float degrees ) {
	degrees = fmodf( degrees, 360.0f );
	return degrees < 0 ? degrees + 360.0f : degrees;
}
int DirToByte( vec3_t dir ) { return 0; }
int G_FnQLExtBroadcast( unsigned extension, const char *text ) { return 0; }
qboolean G_AfterliveGhostActive( const gentity_t *ent ) { return ent->client->afterliveGhostUntil > level.time; }
void G_AddEvent( gentity_t *ent, int event, int parm ) { }

int main( void ) {
	gentity_t *owner = g_entities, *enemy = &g_entities[1], *turret = &g_entities[MAX_CLIENTS];
	level.maxclients = 2;
	level.time = 1000;
	for ( int i = 0; i < 2; ++i ) {
		g_entities[i].inuse = g_entities[i].takedamage = qtrue;
		g_entities[i].client = &clients[i];
		g_entities[i].s.number = i;
		g_entities[i].health = 100;
	}
	clients[0].pers.afterliveClass = AL_CLASS_EISEN;
	clients[0].ps.viewangles[YAW] = 90;
	VectorSet( clients[1].ps.origin, 180, 0, 24 );
	lava = 1;
	G_AfterliveTurretCommand( owner, qfalse );
	CHECK( !turret->inuse && !clients[0].afterliveAbilityReadyTime );
	lava = 0;
	G_AfterliveTurretCommand( owner, qfalse );
	CHECK( turret->inuse && clients[0].afterliveAbilityReadyTime == 46000 );
	CHECK( turret->s.modelindex == 1 && turret->s.generic1 == AFTERLIVE_TURRET_MODEL );
	CHECK( !(turret->r.contents & MASK_PLAYERSOLID) && (turret->r.contents & MASK_SHOT) );
	trace_t shot;
	vec3_t origin = { 0, 0, 24 }, end = { 180, 0, 24 };
	traceSentry = qtrue;
	G_ShotTrace( &shot, origin, NULL, NULL, end, 0, MASK_SHOT, owner, qfalse );
	CHECK( shot.entityNum == 2 && turret->r.contents == CONTENTS_CORPSE );
	G_ShotTrace( &shot, origin, NULL, NULL, end, 0, MASK_SHOT, NULL, qfalse );
	CHECK( shot.entityNum == 2 && turret->r.contents == CONTENTS_CORPSE );
	teams[0] = teams[1] = 1;
	G_ShotTrace( &shot, origin, NULL, NULL, end, 1, MASK_SHOT, enemy, qtrue );
	CHECK( shot.entityNum == 2 && turret->r.contents == CONTENTS_CORPSE );
	teams[0] = teams[1] = 0;
	G_ShotTrace( &shot, origin, NULL, NULL, end, 1, MASK_SHOT, enemy, qtrue );
	CHECK( shot.entityNum == MAX_CLIENTS );
	traceSentry = qfalse;
	turret->think( turret );
	CHECK( enemy->health == 100 );
	level.time += 1000;
	occluded = qtrue;
	turret->think( turret );
	occluded = qfalse;
	teams[0] = teams[1] = 1;
	turret->think( turret );
	CHECK( enemy->health == 100 && G_AfterliveTurretProtected( turret, enemy ) );
	teams[1] = 0;
	clients[1].afterliveGhostUntil = level.time + 1000;
	turret->think( turret );
	CHECK( enemy->health == 100 );
	clients[1].afterliveGhostUntil = 0;
	turret->think( turret );
	turret->think( turret );
	CHECK( enemy->health == 92 && !G_AfterliveTurretProtected( turret, enemy ) );
	CHECK( turret->s.apos.trBase[YAW] == 90 );
	CHECK( turret->s.frame == AFTERLIVE_TURRET_SCAN_FRAMES + AFTERLIVE_TURRET_AIM_FRAMES * 3 / 4 );
	VectorSet( clients[1].ps.origin, 90, 180, 24 );
	turret->think( turret );
	CHECK( turret->s.apos.trBase[YAW] == 90 && turret->s.frame == AFTERLIVE_TURRET_SCAN_FRAMES );
	G_AfterliveSalvage( owner, ARMOR_TIER_RED );
	CHECK( clients[0].afterliveAbilityReadyTime == 39250 );
	turret->die( turret, enemy, enemy, 125, MOD_MACHINEGUN );
	CHECK( !turret->inuse && !turret->s.modelindex );
	return 0;
}
