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
vmCvar_t pmove_noPlayerClip;
gentity_t g_entities[MAX_GENTITIES];
static gclient_t clients[4];
static gentity_t projectile;
static gentity_t extraGlobs[4];
static size_t extras;
static afterliveClass_t immune = { .passive = AL_PASSIVE_ACID_IMMUNE };
static afterliveClass_t sorlag = { .active = AL_ACTIVE_ACID };
static qboolean wall;

const afterliveClass_t *G_AfterliveClass( const gentity_t *ent ) {
	if ( ent == &g_entities[0] ) return &sorlag;
	return ent == &g_entities[2] ? &immune : NULL;
}

void G_Damage( gentity_t *target, gentity_t *inflictor, gentity_t *attacker,
	vec3_t direction, vec3_t point, int damage, int flags, int mod ) {
	CHECK( attacker == &g_entities[0] && inflictor->parent == attacker );
	target->health -= damage;
}

void trap_Trace( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs,
	const vec3_t end, int pass, int mask ) {
	memset( trace, 0, sizeof(*trace) );
	CHECK( mask == MASK_SOLID );
	if ( end[2] < start[2] - 64.0f ) {
		trace->fraction = 0.25f;
		trace->plane.normal[2] = 1.0f;
	} else {
		trace->fraction = wall ? 0.5f : 1.0f;
	}
}

void PM_AngleVectors( const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up ) {
	VectorSet( forward, 1, 0, 0 );
}

void G_SetOrigin( gentity_t *ent, vec3_t origin ) {
	ent->s.pos.trType = TR_STATIONARY;
	VectorCopy( origin, ent->r.currentOrigin );
}
void trap_LinkEntity( gentity_t *ent ) { ent->r.linked = qtrue; }
void trap_SendServerCommand( int slot, const char *message ) { }
void QDECL G_LogPrintf( const char *fmt, ... ) { }
char *QDECL va( const char *fmt, ... ) { static char text[1]; return text; }
gentity_t *G_Spawn( void ) {
	gentity_t *glob = &projectile;
	if ( projectile.inuse ) {
		CHECK( extras < ARRAY_LEN( extraGlobs ) );
		glob = &extraGlobs[extras++];
	}
	memset( glob, 0, sizeof( *glob ) );
	glob->inuse = qtrue;
	return glob;
}
void G_FreeEntity( gentity_t *ent ) { CHECK(ent->inuse); ent->inuse = qfalse; }

int G_FnQLExtBroadcast(unsigned extension, const char *text) { return 0; }

int main( void ) {
	trace_t hit = { .entityNum = 1 };
	int i;

	level.maxclients = ARRAY_LEN( clients );
	level.time = 1000;
	for ( i = 0; i < level.maxclients; ++i ) {
		g_entities[i].s.number = i;
		g_entities[i].client = &clients[i];
		g_entities[i].inuse = g_entities[i].takedamage = qtrue;
		g_entities[i].health = 125;
		clients[i].pers.connected = CON_CONNECTED;
	}
	clients[3].ps.origin[0] = 200.0f; // outside the pool
	G_AfterliveAcidCommand( &g_entities[0], qfalse );
	CHECK( projectile.inuse && projectile.think == G_ExpireAfterliveAcid );
	G_AfterliveAcidCommand( &g_entities[0], qfalse ); // cannot spawn another glob
	for ( i = 0; i < 4; ++i ) {
		level.time = clients[0].afterliveAcidNext;
		G_UpdateAfterliveAcid( &g_entities[0] );
	}
	CHECK( extras == 4 && clients[0].afterliveAcidRemaining == 0 );

	G_AfterliveAcidImpact( &projectile, &hit );
	CHECK( g_entities[1].health == 121 && projectile.think == G_RunAfterliveAcidPool );
	hit.entityNum = ENTITYNUM_WORLD;
	G_AfterliveAcidImpact( &extraGlobs[0], &hit );
	level.time = projectile.nextthink;
	wall = qtrue;
	G_RunAfterliveAcidPool( &projectile );
	CHECK( g_entities[1].health == 121 );
	level.time = projectile.nextthink;
	wall = qfalse;
	G_RunAfterliveAcidPool( &projectile );
	G_RunAfterliveAcidPool( &extraGlobs[0] );
	CHECK( g_entities[1].health == 115 );
	CHECK( g_entities[0].health == 125 && g_entities[2].health == 125 && g_entities[3].health == 125 );

	level.time = projectile.timestamp;
	G_RunAfterliveAcidPool( &projectile );
	CHECK( !projectile.inuse && g_entities[1].health == 115 );

	level.time = clients[0].afterliveAbilityReadyTime;
	G_AfterliveAcidCommand( &g_entities[0], qfalse );
	hit.entityNum = 2; // immunity also applies to direct hits
	G_AfterliveAcidImpact( &projectile, &hit );
	CHECK( g_entities[2].health == 125 );
	++clients[0].pers.enterTime; // slot reused
	G_RunAfterliveAcidPool( &projectile );
	CHECK( !projectile.inuse && g_entities[1].health == 115 );
	return 0;
}
