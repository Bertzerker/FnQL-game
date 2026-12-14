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
static afterliveClass_t galena = { .active = AL_ACTIVE_TOTEM };
static int lava, teams[3];
static gentity_t *cleansed;
void G_AfterliveCleanse( gentity_t *ent ) { cleansed = ent; }

const afterliveClass_t *G_AfterliveClass( const gentity_t *ent ) { return ent == &g_entities[0] ? &galena : NULL; }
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
int trap_PointContents( const vec3_t point, int pass ) { return lava ? CONTENTS_LAVA : 0; }
void PM_AngleVectors( const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up ) { VectorSet( forward, 1, 0, 0 ); }
void BG_EvaluateTrajectory( const trajectory_t *tr, int atTime, vec3_t result ) {
	const float t = ( atTime - tr->trTime ) * 0.001f;
	VectorMA( tr->trBase, t, tr->trDelta, result );
	if ( tr->trType == TR_GRAVITY ) result[2] -= 400.0f * t * t;
}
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

static gentity_t *Totems( int *count ) {
	static gentity_t *last;
	int i;
	*count = 0;
	last = NULL;
	for ( i = MAX_CLIENTS; i < level.num_entities; ++i ) {
		if ( g_entities[i].inuse && g_entities[i].s.generic1 == AFTERLIVE_TOTEM_MARKER ) {
			++*count;
			last = &g_entities[i];
		}
	}
	return last;
}

static void Run( int msec ) {
	const int end = level.time + msec;
	int i;
	while ( level.time < end ) {
		level.time += 25;
		for ( i = MAX_CLIENTS; i < level.num_entities; ++i ) {
			gentity_t *e = &g_entities[i];
			if ( !e->inuse ) continue;
			if ( e->think == G_ExpireAfterliveTotem ) G_RunAfterliveTotemFlight( e );
			else if ( e->think && e->nextthink && e->nextthink <= level.time ) e->think( e );
		}
	}
}

static gentity_t *Place( gentity_t *owner ) {
	int count;
	owner->client->afterliveAbilityReadyTime = 0;
	G_AfterliveTotemCommand( owner, qfalse );
	Run( 1000 );
	return Totems( &count );
}

int G_FnQLExtBroadcast(unsigned extension, const char *text) { return 0; }

char *vtos(const vec3_t position) { return va("(%g %g %g)", position[0], position[1], position[2]); }

int main( void ) {
	gentity_t *galenaEnt = &g_entities[0], *enemy = &g_entities[1], *ally = &g_entities[2];
	gentity_t *totem;
	int i, count, ready;

	level.time = 1000;
	level.maxclients = 3;
	level.num_entities = MAX_CLIENTS;
	for ( i = 0; i < 3; ++i ) {
		g_entities[i].inuse = qtrue;
		g_entities[i].client = &clients[i];
		g_entities[i].s.number = i;
		g_entities[i].health = 100;
		g_entities[i].takedamage = qtrue;
		clients[i].pers.connected = CON_CONNECTED;
		clients[i].pers.enterTime = 5;
		clients[i].ps.pm_type = PM_NORMAL;
		clients[i].ps.viewheight = 26;
		clients[i].ps.stats[STAT_MAX_HEALTH] = 125;
		VectorSet( clients[i].ps.origin, 0, 2000 + 1000 * i, 24 );
	}
	VectorSet( galenaEnt->client->ps.origin, 0, 0, 24 );

	// Thrown in an arc, it lands, then arms after a second.
	G_AfterliveTotemCommand( galenaEnt, qfalse );
	CHECK( galenaEnt->client->afterliveAbilityReadyTime == level.time + 45000 );
	Run( 1000 );
	totem = Totems( &count );
	CHECK( count == 1 && totem->s.pos.trType == TR_STATIONARY && totem->r.currentOrigin[0] > 100.0f );
	CHECK( totem->takedamage && totem->health == 75 && totem->r.contents == CONTENTS_CORPSE );
	G_AfterliveTotemCommand( galenaEnt, qfalse );	// cooldown
	Totems( &count );
	CHECK( count == 1 );

	// Galena herself is healed 50, once; the totem stays.
	galenaEnt->health = 40;
	VectorCopy( totem->r.currentOrigin, galenaEnt->client->ps.origin );
	Run( 1200 );
	CHECK( galenaEnt->health == 90 && cleansed == galenaEnt );
	Run( 500 );
	CHECK( galenaEnt->health == 90 && Totems( &count ) && count == 1 );

	// An enemy sets it off: 40 damage, half of it heals Galena.
	VectorCopy( totem->r.currentOrigin, enemy->client->ps.origin );
	enemy->client->ps.origin[0] += 60;
	Run( 200 );
	CHECK( enemy->health == 60 && galenaEnt->health == 110 );
	Totems( &count );
	CHECK( count == 0 );
	VectorSet( enemy->client->ps.origin, 0, 2000, 24 );

	// Three totems are empowered; a fourth pushes out the oldest.
	// (each one out of the others' reach)
	VectorSet( galenaEnt->client->ps.origin, -2000, 0, 24 );
	Place( galenaEnt ); Run( 1000 );
	galenaEnt->client->ps.origin[1] = 400;
	Place( galenaEnt ); Run( 1000 );
	galenaEnt->client->ps.origin[1] = 800;
	totem = Place( galenaEnt ); Run( 1100 );
	Totems( &count );
	CHECK( count == 3 );
	galenaEnt->client->ps.origin[1] = 1200;
	Place( galenaEnt ); Run( 1100 );
	VectorSet( galenaEnt->client->ps.origin, -2000, -2000, 24 );
	Totems( &count );
	CHECK( count == 3 && Totems( &count )->s.time2 == 1 );
	// an empowered totem heals 75 and hits for 50
	teams[0] = teams[2] = 1;
	ally->health = 20;
	totem = Totems( &count );
	VectorCopy( totem->r.currentOrigin, ally->client->ps.origin );
	Run( 200 );
	CHECK( ally->health == 95 && cleansed == ally );
	enemy->health = 100;
	VectorCopy( totem->r.currentOrigin, enemy->client->ps.origin );
	Run( 200 );
	CHECK( enemy->health == 50 );
	VectorSet( enemy->client->ps.origin, 0, 2000, 24 );
	VectorSet( ally->client->ps.origin, 0, 3000, 24 );

	// Own and teammates' shots never break a totem; enemies' do.
	totem = Totems( &count );
	CHECK( G_AfterliveTotemBlocksDamage( totem, galenaEnt ) && G_AfterliveTotemBlocksDamage( totem, ally ) );
	CHECK( !G_AfterliveTotemBlocksDamage( totem, enemy ) && !G_AfterliveTotemBlocksDamage( enemy, galenaEnt ) );
	// it regenerates 5 a second after 5 s without damage
	totem->health = 50;
	totem->pain( totem, enemy, 25 );
	Run( 4000 );
	CHECK( totem->health == 50 );
	Run( 3000 );
	CHECK( totem->health > 50 && totem->health <= 75 );
	totem->die( totem, enemy, enemy, 75, MOD_ROCKET );
	CHECK( totem->s.eType == ET_GENERAL && !totem->takedamage );
	Run( 50 );
	CHECK( !totem->inuse );

	// Channeling: 5 % per health pickup, 20 % for Mega Health.
	galenaEnt->client->afterliveAbilityReadyTime = level.time + 40000;
	ready = galenaEnt->client->afterliveAbilityReadyTime;
	G_AfterliveChanneling( galenaEnt, qfalse );
	CHECK( galenaEnt->client->afterliveAbilityReadyTime == ready - 2250 );
	G_AfterliveChanneling( galenaEnt, qtrue );
	CHECK( galenaEnt->client->afterliveAbilityReadyTime == ready - 2250 - 9000 );
	G_AfterliveChanneling( enemy, qtrue );
	CHECK( enemy->client->afterliveAbilityReadyTime == 0 );

	// A totem thrown into lava refunds 80 % of the cooldown.
	lava = 1;
	galenaEnt->client->afterliveAbilityReadyTime = 0;
	for ( i = MAX_CLIENTS; i < level.num_entities; ++i ) if ( g_entities[i].inuse ) G_FreeEntity( &g_entities[i] );
	G_AfterliveTotemCommand( galenaEnt, qfalse );
	Run( 1000 );
	Totems( &count );
	CHECK( count == 0 && galenaEnt->client->afterliveAbilityReadyTime - level.time < 10000 );
	lava = 0;

	puts( "afterlive totem: ok" );
	return 0;
}
