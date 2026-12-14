/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

// Warpath (code/game/g_warpath.c) on a flat test world without bot
// navigation: the loop from the spawn points, the point's lap time, the rune
// half a lap ahead, the demon, the drop with its team lock and kill points.

#include "../code/game/g_local.h"
#include "../code/game/bg_fnql_ext.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

level_locals_t level;
gentity_t g_entities[MAX_GENTITIES];
static gclient_t clients[4];
vmCvar_t g_gametype, g_mapname, g_warpath, g_warpathLapTime, g_warpathRadius, g_warpathKillScore,
	g_warpathDemonTime, g_warpathDemonHealth, g_warpathDemonDamage, g_warpathRuneRespawn;
static gentity_t *spawnedPoint;
static int nextEntity = 64;

static void SetCvar( vmCvar_t *cv, const char *value ) {
	Q_strncpyz( cv->string, value, sizeof( cv->string ) );
	cv->value = (float)atof( value );
	cv->integer = atoi( value );
}

// a floor at z 0 and no walls
void trap_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end,
		int passEntityNum, int contentmask ) {
	const float bottom = start[2] + ( mins ? mins[2] : 0 ), endBottom = end[2] + ( mins ? mins[2] : 0 );
	(void)maxs; (void)passEntityNum; (void)contentmask;
	memset( results, 0, sizeof( *results ) );
	results->fraction = 1.0f;
	VectorCopy( end, results->endpos );
	results->entityNum = ENTITYNUM_NONE;
	if ( bottom < 0 ) { results->startsolid = qtrue; return; }
	if ( endBottom < 0 ) {
		results->fraction = bottom / ( bottom - endBottom );
		VectorSubtract( end, start, results->endpos );
		VectorMA( start, results->fraction, results->endpos, results->endpos );
		results->endpos[2] = mins ? -mins[2] : 0;
		VectorSet( results->plane.normal, 0, 0, 1 );
		results->entityNum = ENTITYNUM_WORLD;
	}
}
qboolean trap_EntityContact(const vec3_t mins, const vec3_t maxs, const gentity_t *e) {
	int i;
	for (i=0;i<3;i++) if (mins[i]>e->r.absmax[i] || maxs[i]<e->r.absmin[i]) return qfalse;
	return qtrue; }
int trap_AAS_Initialized( void ) { return 0; }
int trap_AAS_PointAreaNum( vec3_t point ) { (void)point; return 0; }
int trap_AAS_AreaReachability( int areanum ) { (void)areanum; return 0; }
int trap_AAS_AreaTravelTimeToGoalArea( int a, vec3_t o, int g, int t ) { (void)a; (void)o; (void)g; (void)t; return 0; }
int trap_AAS_PredictRoute( void *r, int a, vec3_t o, int g, int t, int m, int mt, int se, int sc, int st, int sa ) {
	(void)r; (void)a; (void)o; (void)g; (void)t; (void)m; (void)mt; (void)se; (void)sc; (void)st; (void)sa; return 0;
}
static const char *testPath;
int trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode ) { (void)qpath; (void)mode; if ( f ) *f = testPath ? 1 : 0; return testPath ? (int)strlen(testPath) : -1; }
void trap_FS_Read( void *buffer, int len, fileHandle_t f ) { (void)f; memcpy(buffer,testPath,len); }
void trap_FS_Write( const void *buffer, int len, fileHandle_t f ) { (void)buffer; (void)len; (void)f; }
void trap_FS_FCloseFile( fileHandle_t f ) { (void)f; }
int trap_Cvar_VariableIntegerValue( const char *name ) { (void)name; return 0; }
void trap_LinkEntity( gentity_t *ent ) { (void)ent; }
void trap_SendServerCommand( int clientNum, const char *text ) { (void)clientNum; (void)text; }
qboolean G_FnQLExtSend( int clientNum, unsigned extension, const char *text ) { (void)clientNum; (void)extension; (void)text; return qtrue; }
int G_FnQLExtBroadcast( unsigned extension, const char *text ) { (void)extension; (void)text; return 0; }
unsigned G_FnQLExtensions( int clientNum ) { (void)clientNum; return 0; }
void QDECL G_Printf( const char *fmt, ... ) { (void)fmt; }
void QDECL G_LogPrintf( const char *fmt, ... ) { (void)fmt; }
void QDECL Com_Error( int level, const char *error, ... ) { (void)level; fprintf( stderr, "Com_Error: %s\n", error ); exit( 1 ); }
void QDECL Com_Printf( const char *msg, ... ) { (void)msg; }
void *G_Alloc( size_t size ) { return calloc( 1, size ); }
void CalculateRanks( void ) {}
gentity_t *G_Spawn( void ) {
	gentity_t *e = &g_entities[nextEntity];
	memset( e, 0, sizeof( *e ) );
	e->inuse = qtrue;
	e->s.number = nextEntity++;
	if ( nextEntity > level.num_entities ) level.num_entities = nextEntity;
	return e;
}
gentity_t *G_TempEntity( vec3_t origin, int event ) { (void)origin; (void)event; return G_Spawn(); }
void G_SetOrigin( gentity_t *ent, vec3_t origin ) {
	VectorCopy( origin, ent->s.pos.trBase );
	ent->s.pos.trType = TR_STATIONARY;
	VectorCopy( origin, ent->r.currentOrigin );
}
gentity_t *G_SpawnMovingDomPoint( const vec3_t origin, int radius ) {
	spawnedPoint = G_Spawn();
	spawnedPoint->count = radius;
	G_SetOrigin( spawnedPoint, (float *)origin );
	return spawnedPoint;
}

static void Frame( int msec ) {
	level.msec = msec;
	level.time += msec;
	G_RunWarpath();
}

static gentity_t *Player( int n, int team, const vec3_t origin ) {
	gentity_t *e = &g_entities[n];
	e->inuse = qtrue;
	e->client = &clients[n];
	e->s.number = n;
	e->health = 100;
	clients[n].pers.connected = CON_CONNECTED;
	clients[n].sess.sessionTeam = team;
	clients[n].ps.pm_type = PM_NORMAL;
	clients[n].ps.stats[STAT_HEALTH] = 100;
	VectorCopy( origin, clients[n].ps.origin );
	VectorCopy( origin, e->r.currentOrigin );
	return e;
}

static void TestPortalLap( void ) {
	gentity_t *trigger, *dest, *rune;
	int i, firstJump[2] = {-1,-1}, jumps[2] = {0,0};
	memset(g_entities,0,sizeof(g_entities));
	nextEntity=level.num_entities=MAX_CLIENTS;
	trigger=G_Spawn(); trigger->s.eType=ET_TELEPORT_TRIGGER; trigger->target="exit";
	VectorSet(trigger->r.absmin,190,-10,0); VectorSet(trigger->r.absmax,210,10,64);
	dest=G_Spawn(); dest->targetname="exit"; VectorSet(dest->s.origin,1000,0,24);
	testPath="0 0 24  200 0 24  1000 0 24  1000 400 24  0 400 24";
	G_InitWarpath();
	rune=&g_entities[nextEntity-1]; CHECK(!strcmp(rune->classname,"warpath_rune"));
	Frame(25);
	for (i=1;i<=4000;i++) {
		gentity_t *objects[2]={spawnedPoint,rune};
		vec3_t before[2]; int flags[2], j;
		for(j=0;j<2;j++){VectorCopy(objects[j]->r.currentOrigin,before[j]);flags[j]=objects[j]->s.eFlags;}
		Frame(25);
		for(j=0;j<2;j++){
			const float step=Distance(before[j],objects[j]->r.currentOrigin);
			if(step>5){
				CHECK(fabsf(step-800)<2 && fabsf(before[j][0]-200)<1 && fabsf(objects[j]->r.currentOrigin[0]-1000)<1);
				CHECK((flags[j]^objects[j]->s.eFlags)&EF_TELEPORT_BIT);
				if ( j == 0 ) {
					const vec3_t approach = {180,0,24}, destination = {1000,0,24};
					vec3_t entry;
					CHECK(G_WarpathEscortEntry(spawnedPoint, before[j], approach, entry));
					CHECK(entry[0]==200 && entry[1]==0 && entry[2]==24);
					CHECK(!G_WarpathEscortEntry(spawnedPoint, before[j], destination, entry));
					CHECK(!G_WarpathEscortEntry(spawnedPoint, destination, approach, entry));
					CHECK(!G_WarpathEscortEntry(rune, before[j], approach, entry));
				}
				firstJump[j]=i; ++jumps[j];
			} else CHECK(!((flags[j]^objects[j]->s.eFlags)&EF_TELEPORT_BIT));
		}
	}
	CHECK(jumps[0]==1 && jumps[1]==1 && abs(abs(firstJump[0]-firstJump[1])-2000)<=1);
	{
		const vec3_t approach = {180,0,24};
		CHECK(!G_WarpathEscortEntry(spawnedPoint, approach, approach, NULL));
	}
	testPath=NULL;
}

int main( void ) {
	const vec3_t far = { 5000, 5000, 24 };
	gentity_t *rune = NULL, *red, *blue, *red2;
	vec3_t start, moved;
	float expected, travelled;
	int i;

	level.clients = clients;
	level.maxclients = 4;
	level.num_entities = 64;
	SetCvar( &g_gametype, va( "%i", GT_DOMINATION ) );
	SetCvar( &g_mapname, "testworld" );
	SetCvar( &g_warpath, "1" );
	SetCvar( &g_warpathLapTime, "100" );
	SetCvar( &g_warpathRadius, "160" );
	SetCvar( &g_warpathKillScore, "1" );
	SetCvar( &g_warpathDemonTime, "60" );
	SetCvar( &g_warpathDemonHealth, "300" );
	SetCvar( &g_warpathDemonDamage, "2" );
	SetCvar( &g_warpathRuneRespawn, "30" );

	// eight spawn points on a circle of 900 u
	for ( i = 0; i < 8; ++i ) {
		gentity_t *spot = G_Spawn();
		spot->classname = "info_player_deathmatch";
		VectorSet( spot->s.origin, 900 * cosf( i * M_PI / 4 ), 900 * sinf( i * M_PI / 4 ), 40 );
	}
	red = Player( 0, TEAM_RED, far );
	blue = Player( 1, TEAM_BLUE, far );
	red2 = Player( 2, TEAM_RED, far );

	G_InitWarpath();
	CHECK( G_WarpathActive() );
	for ( i = 0; i < 70 && !spawnedPoint; ++i ) Frame( 50 );	// no navigation: the anchor fallback after 3 s
	CHECK( spawnedPoint );
	for ( i = 64; i < level.num_entities; ++i ) {
		if ( g_entities[i].classname && !strcmp( g_entities[i].classname, "warpath_rune" ) ) rune = &g_entities[i];
	}
	CHECK( rune && rune->s.generic1 == AFTERLIVE_RUNE_MARKER && rune->s.eType == ET_MISSILE );

	// one second moves the point a hundredth of the lap (lap 100 s)
	VectorCopy( spawnedPoint->r.currentOrigin, start );
	for ( i = 0; i < 20; ++i ) Frame( 50 );
	VectorCopy( spawnedPoint->r.currentOrigin, moved );
	travelled = Distance( start, moved );
	expected = VectorLength( spawnedPoint->s.pos.trDelta );	// u/s
	CHECK( expected > 20 && fabsf( travelled - expected ) < expected * 0.1f );
	CHECK( spawnedPoint->s.pos.trType == TR_LINEAR );
	// the rune is on the far side of the loop
	CHECK( Distance( rune->r.currentOrigin, spawnedPoint->r.currentOrigin ) > 1200 );
	CHECK( !( rune->r.svFlags & SVF_NOCLIENT ) );

	// touching the rune makes a demon: health, damage, shield
	VectorCopy( rune->r.currentOrigin, red->client->ps.origin );
	Frame( 50 );
	CHECK( red->client->warpathDemonUntil > level.time && red->health == 300 );
	CHECK( rune->r.svFlags & SVF_NOCLIENT );
	CHECK( G_WarpathScaleDamage( blue, red, 50 ) == 100 );
	CHECK( G_WarpathScaleDamage( red, blue, 60 ) == 20 );		// a third in the first 3 s
	for ( i = 0; i < 70; ++i ) Frame( 50 );
	CHECK( G_WarpathScaleDamage( red, blue, 60 ) == 60 );

	// kill points: enemies only
	level.teamScores[TEAM_RED] = level.teamScores[TEAM_BLUE] = 0;
	G_WarpathPlayerDied( blue, red );
	CHECK( level.teamScores[TEAM_RED] == 1 && level.teamScores[TEAM_BLUE] == 0 );
	G_WarpathPlayerDied( red2, red );			// team kill
	G_WarpathPlayerDied( blue, blue );			// suicide
	CHECK( level.teamScores[TEAM_RED] == 1 && level.teamScores[TEAM_BLUE] == 0 );
	level.warmupTime = 1;						// nothing in warmup
	G_WarpathPlayerDied( blue, red );
	CHECK( level.teamScores[TEAM_RED] == 1 );
	level.warmupTime = 0;

	// the demon dies: the rune lies there, its team waits 5 s, the enemy may take it
	VectorSet( red->client->ps.origin, 300, 300, 24 );
	G_WarpathPlayerDied( red, blue );
	CHECK( !red->client->warpathDemonUntil && level.teamScores[TEAM_BLUE] == 1 );
	CHECK( !( rune->r.svFlags & SVF_NOCLIENT ) && rune->s.time2 == 1 );
	CHECK( fabsf( rune->r.currentOrigin[0] - 300 ) < 1 && fabsf( rune->r.currentOrigin[1] - 300 ) < 1 );
	VectorCopy( rune->r.currentOrigin, red2->client->ps.origin );
	Frame( 50 );
	CHECK( !red2->client->warpathDemonUntil );	// locked for the demon's team
	VectorCopy( rune->r.currentOrigin, blue->client->ps.origin );
	blue->health = 100;
	Frame( 50 );
	CHECK( blue->client->warpathDemonUntil > level.time );

	// the time runs out: human again, the rune comes back after 30 s
	for ( i = 0; i < 61 * 20; ++i ) Frame( 50 );
	CHECK( !blue->client->warpathDemonUntil && ( rune->r.svFlags & SVF_NOCLIENT ) );
	for ( i = 0; i < 31 * 20; ++i ) Frame( 50 );
	CHECK( !( rune->r.svFlags & SVF_NOCLIENT ) && rune->s.time2 == 0 );

	TestPortalLap();
	printf( "Warpath: anchor loop, lap speed, rune opposite, demon, drop lock and kill points OK\n" );
	return 0;
}
