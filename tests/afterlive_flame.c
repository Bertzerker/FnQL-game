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
#include <math.h>

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } } while (0)

level_locals_t level;
vmCvar_t pmove_noPlayerClip;
gentity_t g_entities[MAX_GENTITIES];
static gclient_t clients[4];
static afterliveClass_t knight = { .passive = AL_PASSIVE_FORGED_SKIN, .active = AL_ACTIVE_FLAME };
static int spawned, events, lastEventMarker, broadcasts, lastBurnUntil;
static qboolean wall, sameTeam;

const afterliveClass_t *G_AfterliveClass( const gentity_t *ent ) {
	return ent == &g_entities[0] || ent == &g_entities[3] ? &knight : NULL;
}

qboolean OnSameTeam( gentity_t *a, gentity_t *b ) { return sameTeam && a != b; }

void G_Damage( gentity_t *target, gentity_t *inflictor, gentity_t *attacker,
	vec3_t direction, vec3_t point, int damage, int flags, int mod ) {
	int absorbed = target->client->ps.stats[STAT_ARMOR] < damage / 3 ? target->client->ps.stats[STAT_ARMOR] : damage / 3;
	CHECK( inflictor && attacker );
	target->client->ps.stats[STAT_ARMOR] -= absorbed;
	target->health -= damage - absorbed;
}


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
	if ( end[2] < start[2] - 32.0f ) {		// the floor probe under a fireball
		trace->fraction = 0.5f;
		trace->endpos[2] = start[2] - 40.0f;
		trace->plane.normal[2] = 1.0f;
		trace->entityNum = ENTITYNUM_WORLD;
	} else if ( wall && mins && end[0] > 300.0f ) {	// a wall at x = 300 for moving fireballs
		trace->fraction = 0.5f;
		trace->endpos[0] = 300.0f;
		trace->plane.normal[0] = -1.0f;
		trace->entityNum = ENTITYNUM_WORLD;
	}
}

void PM_AngleVectors( const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up ) {
	const float yaw = DEG2RAD( angles[YAW] );
	if ( forward ) VectorSet( forward, cosf( yaw ), sinf( yaw ), 0 );
	if ( right ) VectorSet( right, sinf( yaw ), -cosf( yaw ), 0 );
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
void trap_LinkEntity( gentity_t *ent ) { ent->r.linked = qtrue; }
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
	int poseTime;
	CHECK( extension == FNQL_EXT_AFTERLIVE );
	if ( sscanf( text, "afterlive_flame_pose %d %d", &client, &poseTime ) == 2 ) return 1;
	CHECK( sscanf( text, "afterlive_burn %d %d", &client, &lastBurnUntil ) == 2 );
	return ++broadcasts;
}
gentity_t *G_Spawn( void ) {
	int i;
	for ( i = MAX_CLIENTS; i < MAX_GENTITIES; ++i ) {
		if ( !g_entities[i].inuse ) {
			memset( &g_entities[i], 0, sizeof( g_entities[i] ) );
			g_entities[i].inuse = qtrue;
			g_entities[i].s.number = i;
			++spawned;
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

static int CountLive( gentity_t *owner, void (*think)( gentity_t * ) ) {
	int i, n = 0;
	for ( i = MAX_CLIENTS; i < MAX_GENTITIES; ++i ) {
		n += g_entities[i].inuse && g_entities[i].think == think && g_entities[i].parent == owner;
	}
	return n;
}

static void RunFrames( int msec ) {
	int end = level.time + msec, i;
	while ( level.time < end ) {
		level.time += 25;
		for ( i = MAX_CLIENTS; i < MAX_GENTITIES; ++i ) {
			gentity_t *e = &g_entities[i];
			if ( !e->inuse ) continue;
			if ( e->think == G_ExpireAfterliveFlame ) {
				G_RunAfterliveFlame( e );
			} else if ( e->think && e->nextthink && e->nextthink <= level.time ) {
				e->think( e );
			}
		}
		for ( i = 0; i < level.maxclients; ++i ) {
			if ( g_entities[i].client ) G_UpdateAfterliveFlame( &g_entities[i] );
		}
	}
}

static void Reset( void ) {
	int i;
	memset( g_entities, 0, sizeof( g_entities ) );
	memset( clients, 0, sizeof( clients ) );
	level.maxclients = ARRAY_LEN( clients );
	for ( i = 0; i < level.maxclients; ++i ) {
		g_entities[i].inuse = qtrue;
		g_entities[i].s.number = i;
		g_entities[i].client = &clients[i];
		g_entities[i].health = 100;
		g_entities[i].takedamage = qtrue;
		clients[i].pers.connected = CON_CONNECTED;
		clients[i].pers.enterTime = 10 + i;
		clients[i].ps.pm_type = PM_NORMAL;
		clients[i].ps.viewheight = 26;
		VectorSet( clients[i].ps.origin, 2000.0f + 500.0f * i, 0, 0 );
		VectorCopy( clients[i].ps.origin, g_entities[i].r.currentOrigin );
	}
	wall = sameTeam = qfalse;
	spawned = events = broadcasts = 0;
}

int main( void ) {
	gentity_t *dk = &g_entities[0], *victim = &g_entities[1], *mate = &g_entities[2], *otherDk = &g_entities[3];
	int armorBefore;

	level.time = 1000;
	Reset();
	VectorSet( dk->client->ps.origin, 0, 0, 0 );

	// Cast: the swing starts now, the fireballs leave after the 125 ms windup.
	G_AfterliveFlameCommand( dk, qfalse );
	CHECK( dk->client->afterliveAbilityReadyTime == level.time + 45000 );
	CHECK( ( dk->client->ps.torsoAnim & ~ANIM_TOGGLEBIT ) == TORSO_ATTACK2 && dk->client->ps.torsoTimer > 0 );
	CHECK( CountLive( dk, G_ExpireAfterliveFlame ) == 0 );
	RunFrames( 150 );
	CHECK( CountLive( dk, G_ExpireAfterliveFlame ) == 3 );
	// The fan: the side balls fly at a small yaw angle off the centre ball.
	CHECK( dk->client->afterliveFlames[0]->s.pos.trDelta[1] < 0 && dk->client->afterliveFlames[2]->s.pos.trDelta[1] > 0 );
	CHECK( fabsf( dk->client->afterliveFlames[1]->s.pos.trDelta[1] ) < 1.0f );

	// Fire drops behind the flight, and fireballs fizzle at the end of their range.
	RunFrames( 400 );
	CHECK( CountLive( dk, G_RunAfterliveFire ) >= 9 );
	RunFrames( 1200 );
	CHECK( CountLive( dk, G_ExpireAfterliveFlame ) == 0 );
	// Ground fire lasts three seconds.
	RunFrames( 3100 );
	CHECK( CountLive( dk, G_RunAfterliveFire ) == 0 );

	// Cooldown blocks a second cast; nothing is in flight to merge.
	G_AfterliveFlameCommand( dk, qfalse );
	CHECK( dk->client->afterliveFlameLaunchAt == 0 && CountLive( dk, G_ExpireAfterliveFlame ) == 0 );

	// Second press while in flight: one blast, the fireballs are gone.
	dk->client->afterliveAbilityReadyTime = 0;
	G_AfterliveFlameCommand( dk, qfalse );
	RunFrames( 150 );
	CHECK( CountLive( dk, G_ExpireAfterliveFlame ) == 3 );
	VectorSet( victim->client->ps.origin, 60.0f + 900.0f * 0.025f * 1, 0, 0 );
	events = 0;
	G_AfterliveFlameCommand( dk, qfalse );
	RunFrames( 100 );
	CHECK( CountLive( dk, G_ExpireAfterliveFlame ) == 3 && events == 0 );
	RunFrames( 25 );
	CHECK( CountLive( dk, G_ExpireAfterliveFlame ) == 0 && events == 1 );

	// The wall splash deals instant damage. Only contact with the trail ignites.
	Reset();
	VectorSet( dk->client->ps.origin, 0, 0, 0 );
	wall = qtrue;
	VectorSet( victim->client->ps.origin, 290, 0, 0 );		// 10 u from the wall impact
	VectorSet( mate->client->ps.origin, 2000, 0, 0 );
	G_AfterliveFlameCommand( dk, qfalse );
	RunFrames( 600 );
	CHECK( victim->health < 100 && victim->health >= 100 - 3 * 25 );
	CHECK( !victim->client->afterliveBurnUntil );
	// Tempered Steel: the Death Knight gained armor from the fire damage.
	CHECK( dk->client->ps.stats[STAT_ARMOR] > 0 );

	// A single ignition ticks ten times, including at the expiry deadline.
	{
		VectorSet( victim->client->ps.origin, 2000, 0, 0 );
		const int health = victim->health = 150;
		G_AfterliveCharring( victim, dk, MOD_GAUNTLET );
		victim->client->ps.stats[STAT_ARMOR] = 0;
		RunFrames( 10025 );
		CHECK( health - victim->health == 100 );
		CHECK( !victim->client->afterliveBurnUntil && lastBurnUntil == 0 );
	}

	// Forged Skin: fire and lava never hurt a Death Knight; health puts fire out.
	victim->health = 100;
	CHECK( G_AfterliveFireBlocksDamage( otherDk, MOD_LAVA ) && !G_AfterliveFireBlocksDamage( victim, MOD_LAVA ) );
	G_AfterliveCharring( otherDk, dk, MOD_GAUNTLET );
	CHECK( !otherDk->client->afterliveBurnUntil );
	G_AfterliveCharring( victim, dk, MOD_GAUNTLET );
	CHECK( victim->client->afterliveBurnUntil == level.time + 10000 );
	G_AfterliveCharring( mate, dk, MOD_ROCKET );
	CHECK( !mate->client->afterliveBurnUntil );
	G_AfterliveCleanse( victim );
	CHECK( !victim->client->afterliveBurnUntil && lastBurnUntil == 0 );

	// Teammates neither burn nor take splash.
	sameTeam = qtrue;
	G_AfterliveCharring( mate, dk, MOD_GAUNTLET );
	CHECK( !mate->client->afterliveBurnUntil );
	sameTeam = qfalse;

	// Tempered Steel stops at 100 armor.
	dk->client->ps.stats[STAT_ARMOR] = 99;
	armorBefore = victim->health;
	G_AfterliveCharring( victim, dk, MOD_GAUNTLET );
	victim->client->afterliveBurnNextTick = level.time;
	RunFrames( 25 );
	CHECK( victim->health < armorBefore && dk->client->ps.stats[STAT_ARMOR] == 100 );

	// Death and respawn clear a pending cast and the burn.
	dk->client->afterliveAbilityReadyTime = 0;
	G_AfterliveFlameCommand( dk, qfalse );
	G_ResetAfterliveFlame( dk );
	G_ResetAfterliveFlame( victim );
	RunFrames( 200 );
	CHECK( CountLive( dk, G_ExpireAfterliveFlame ) == 0 && !victim->client->afterliveBurnUntil );

	puts( "afterlive flame: ok" );
	return 0;
}
