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
#include <limits.h>
#include <float.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)
level_locals_t level;
gentity_t g_entities[MAX_GENTITIES];
vec3_t vec3_origin;
vmCvar_t g_gametype, g_domScoreRate, g_domCapTime, g_domNeutralFlag, g_domEnableContention;
vmCvar_t g_domTeammateCapScale, g_domDistressThreshold, g_spawnMinDistance;
vmCvar_t g_warpath, g_domKillScore, g_domMaxPoints, g_domAutoPoints, g_domCaptureRadius, g_mapname;
static gclient_t clients[2];
static gentity_t event;
static int freed, randomValue, soundTeamIdx, spawnIndex = 100;
int rand(void) { return randomValue; }
float Com_Clamp(float low, float high, float v) { return v < low ? low : v > high ? high : v; }
int Q_stricmp(const char *a, const char *b) { return strcmp(a,b); }
char *QDECL va(const char *format, ...) {
 static char b[1024]; va_list ap; va_start(ap,format); vsnprintf(b,sizeof(b),format,ap); va_end(ap); return b;
}
int QDECL Com_sprintf(char *dest, int size, const char *fmt, ...) {
 int len; va_list ap; va_start(ap,fmt); len = vsnprintf(dest,size,fmt,ap); va_end(ap); return len;
}
void QDECL G_Printf(const char *format, ...) { (void)format; }
gentity_t *G_Spawn(void) {
 gentity_t *e = &g_entities[spawnIndex++];
 memset(e, 0, sizeof(*e));
 e->inuse = qtrue;
 e->s.number = (int)(e - g_entities);
 if ( spawnIndex > level.num_entities ) level.num_entities = spawnIndex;
 return e;
}
void G_FreeEntity(gentity_t *ent) { ent->inuse=qfalse; freed++; }
void G_SetOrigin(gentity_t *ent, vec3_t origin) { VectorCopy(origin,ent->r.currentOrigin); VectorCopy(origin,ent->s.pos.trBase); VectorCopy(origin,ent->s.origin); }
qboolean G_SpawnInt(const char *key, const char *fallback, int *out) { *out=0; return qfalse; }
int G_SoundIndex(const char *name) { return 1; }
int G_ModelIndex(const char *name) { return 1; }
static qboolean mockFloor = qfalse;
void trap_LinkEntity(gentity_t *ent) { ent->r.linked=qtrue; }
void trap_Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int pass, int mask) {
 memset(tr,0,sizeof(*tr));
 if (mockFloor && end && start && end[2] < start[2]) {
  tr->fraction=0.5f; tr->plane.normal[2]=1.0f; VectorCopy(start, tr->endpos); tr->endpos[2]-=16.0f;
 } else {
  tr->fraction=1;
  if (end) VectorCopy(end, tr->endpos);
 }
}
int trap_PointContents(const vec3_t p, int pass) { (void)p; (void)pass; return 0; }
int trap_FS_FOpenFile(const char *qpath, fileHandle_t *f, fsMode_t mode) { (void)qpath; (void)mode; *f=0; return -1; }
void trap_FS_Read(void *buffer, int len, fileHandle_t f) { (void)buffer; (void)len; (void)f; }
void trap_FS_FCloseFile(fileHandle_t f) { (void)f; }
void trap_SetConfigstring(int index, const char *value) { (void)index; (void)value; }
qboolean trap_InPVS(const vec3_t a, const vec3_t b) { return qtrue; }
gentity_t *G_TempEntity(vec3_t origin, int type) { memset(&event,0,sizeof(event)); event.s.eventParm=0; soundTeamIdx++; return &event; }
void AddScore(gentity_t *ent, vec3_t origin, int score) { ent->client->ps.persistant[PERS_SCORE]+=score; }
static int reportedMedals;
void G_StatsReportMedal(const gentity_t *ent, const char *medal, int total) { (void)ent; (void)medal; (void)total; reportedMedals++; }
void CalculateRanks(void) { }
static int achievementAsks;
qboolean G_SteamAchievementLacks(const gentity_t *ent, int id) { (void)ent; (void)id; achievementAsks++; return qtrue; }
void G_SteamAchievementUnlock(const gentity_t *ent, int id) { (void)ent; (void)id; }
gentity_t *G_Find(gentity_t *from, int field, const char *name) {
 int i=from ? (int)(from-g_entities)+1 : 0;
 for (; i<level.num_entities; ++i) if (g_entities[i].inuse && g_entities[i].classname && !strcmp(g_entities[i].classname,name)) return &g_entities[i];
 return NULL;
}
int main(void) {
 int i, t; vec3_t origin,angles; gentity_t *point=&g_entities[2];
 level.maxclients=2; level.num_entities=40; level.time=1000; level.msec=25;
 g_gametype.integer=GT_DOMINATION; g_domScoreRate.integer=5; g_domCapTime.integer=5;
 g_domTeammateCapScale.value=0.5f;
 for (i=2;i<8;i++) { g_entities[i].inuse=qtrue; SP_team_dom_point(&g_entities[i]); }
 CHECK(level.domPointCount==5 && freed==1 && !g_entities[7].inuse);
 g_gametype.integer=GT_FFA; g_entities[8].inuse=qtrue; SP_team_dom_point(&g_entities[8]);
 CHECK(!g_entities[8].inuse && level.domPointCount==5); g_gametype.integer=GT_DOMINATION;
 point->think(point); CHECK(point->frameThink && point->nextthink==6000);
 for (i=0;i<2;i++) {
  g_entities[i].inuse=qtrue; g_entities[i].client=&clients[i]; g_entities[i].health=100;
  clients[i].pers.connected=CON_CONNECTED; clients[i].sess.sessionTeam=TEAM_RED;
 }
 // Malformed cap times never divide by zero; extreme scales stay bounded.
 g_domCapTime.integer=0; point->frameThink(point); CHECK(point->health==0);
 g_domCapTime.integer=-1; point->frameThink(point); CHECK(point->health==0);
 level.warmupTime=1; clients[0].ps.clientNum=7;
 g_domCapTime.integer=5; g_domTeammateCapScale.value=FLT_MAX; point->frameThink(point);
 CHECK(point->health==-1000 && point->s.modelindex2==TEAM_RED);
 CHECK(event.r.svFlags==(SVF_BROADCAST|SVF_NOTSINGLECLIENT) && event.r.singleClient==7);
 CHECK(clients[0].ps.persistant[PERS_CAPTURES]==1 && clients[1].ps.persistant[PERS_ASSIST_COUNT]==1);
 level.warmupTime=0;
 // Long timers saturate instead of wrapping into immediate repeated ticks.
 level.time=INT_MAX-10; g_domScoreRate.integer=INT_MAX; point->think(point);
 CHECK(point->nextthink==INT_MAX);
 // More than 25 map associations cannot overflow the spawn pool.
 point->classname="team_dom_point"; point->target="owned";
 for (i=9;i<40;i++) {
  g_entities[i].inuse=qtrue; g_entities[i].classname="info_player_deathmatch";
  g_entities[i].targetname="owned"; g_entities[i].r.currentOrigin[0]=1000.0f+i;
  g_entities[i].s.origin[0]=1000.0f+i;
 }
 randomValue=0; CHECK(G_DominationSpawn(&g_entities[0],origin,angles)==&g_entities[9]);
 randomValue=32766; CHECK(G_DominationSpawn(&g_entities[0],origin,angles)==&g_entities[33]);
 randomValue=32767; CHECK(G_DominationSpawn(&g_entities[0],origin,angles)==NULL);

 // Doom-2016 rules: 10s fractional capture accuracy, direct steal flip, kill points, 3-point trim.
 memset(&level, 0, sizeof(level));
 memset(g_entities, 0, sizeof(g_entities));
 level.maxclients = 2; level.num_entities = 10; level.time = 1000; level.msec = 25;
 g_domCapTime.integer = 10; g_domScoreRate.integer = 3; g_domTeammateCapScale.value = 0.5f;
 g_domKillScore.integer = 1; g_domMaxPoints.integer = 3; g_domCaptureRadius.integer = 144;
 for (i=2;i<7;i++) {
  g_entities[i].inuse = qtrue;
  VectorSet(g_entities[i].r.currentOrigin, (float)(i - 4) * 500.0f, 0, 0);
  VectorCopy(g_entities[i].r.currentOrigin, g_entities[i].s.origin);
  SP_team_dom_point(&g_entities[i]);
 }
 G_DominationEnsurePoints();
 CHECK(level.domPointCount == 3);
 CHECK(level.domPoints[0]->count == 144 && level.domPoints[1]->s.powerups == 2 && level.domPoints[2]->s.powerups == 3);
 point = level.domPoints[1]; point->think(point);
 g_entities[0].inuse = qtrue; g_entities[0].client = &clients[0]; g_entities[0].health = 100;
 VectorCopy(point->r.currentOrigin, g_entities[0].r.currentOrigin);
 clients[0].pers.connected = CON_CONNECTED; clients[0].sess.sessionTeam = TEAM_RED;
 for (t = 0; t < 399; ++t) { point->frameThink(point); CHECK(point->s.modelindex2 == TEAM_FREE); }
 point->frameThink(point);
 CHECK(point->s.modelindex2 == TEAM_RED && point->health == -1000);
 // Direct 10s steal from Red to Blue at 125 Hz (8 ms tick, 1250 ticks = 10.0s).
 level.msec = 8;
 g_entities[0].inuse = qfalse;
 g_entities[1].inuse = qtrue; g_entities[1].client = &clients[1]; g_entities[1].health = 100;
 VectorCopy(point->r.currentOrigin, g_entities[1].r.currentOrigin);
 clients[1].pers.connected = CON_CONNECTED; clients[1].sess.sessionTeam = TEAM_BLUE;
 for (t = 0; t < 1249; ++t) { point->frameThink(point); CHECK(point->s.modelindex2 == TEAM_RED); }
 point->frameThink(point);
 CHECK(point->s.modelindex2 == TEAM_BLUE && point->health == 1000);
 // Enemy kill adds +1 to team score; suicide/teamkill adds 0.
 g_entities[0].inuse = qtrue;
 level.teamScores[TEAM_RED] = 0; level.teamScores[TEAM_BLUE] = 0;
 G_DominationPlayerDied(&g_entities[0], &g_entities[1]);
 CHECK(level.teamScores[TEAM_BLUE] == 1 && event.s.eventParm == GTS_BLUETEAM_TOOK_LEAD);
 G_DominationPlayerDied(&g_entities[0], &g_entities[0]);
 CHECK(level.teamScores[TEAM_RED] == 0 && level.teamScores[TEAM_BLUE] == 1);
 // Auto-placement synthesizes 3 separated A/B/C points when a map defines none.
 memset(&level, 0, sizeof(level));
 memset(g_entities, 0, sizeof(g_entities));
 level.maxclients = 2; level.num_entities = MAX_CLIENTS + 5; level.time = 1000; level.msec = 25;
 g_domAutoPoints.integer = 1; g_domMaxPoints.integer = 3; g_domCaptureRadius.integer = 144;
 mockFloor = qtrue;
 {
  const char *classes[5] = { "info_player_deathmatch", "info_player_deathmatch", "weapon_railgun", "item_armor_body", "weapon_rocketlauncher" };
  const float xs[5] = { -1200.0f, 1200.0f, 0.0f, -1100.0f, 1100.0f };
  for (i = 0; i < 5; ++i) {
   gentity_t *e = &g_entities[MAX_CLIENTS + i];
   e->inuse = qtrue;
   e->classname = (char *)classes[i];
   VectorSet(e->s.origin, xs[i], (float)((i % 2) * 150), 24.0f);
   VectorCopy(e->s.origin, e->r.currentOrigin);
  }
 }
 G_DominationEnsurePoints();
 CHECK(level.domPointCount == 3);
 CHECK(level.domPoints[0]->s.powerups == 1 && level.domPoints[1]->s.powerups == 2 && level.domPoints[2]->s.powerups == 3);
 CHECK(level.domPoints[0]->count == 144 && level.domPoints[0]->s.groundEntityNum == 144);
 // The moving Warpath point never passes through DomPlace. Its first
 // frame must already count nearby players, then its own tick must score.
 memset(&level, 0, sizeof(level));
 memset(g_entities, 0, sizeof(g_entities));
 level.maxclients = 1; level.time = 1000; level.msec = 25;
 g_domCapTime.integer = 8; g_domScoreRate.integer = 1;
 point = G_SpawnMovingDomPoint(vec3_origin, 160);
 CHECK(point && point->frameThink && point->think);
 g_entities[0].inuse = qtrue; g_entities[0].client = &clients[0]; g_entities[0].health = 100;
 clients[0].pers.connected = CON_CONNECTED; clients[0].sess.sessionTeam = TEAM_RED;
 for (t = 0; t < 320; ++t) point->frameThink(point);
 CHECK(point->s.modelindex2 == TEAM_RED);
 point->think(point);
 CHECK(level.teamScores[TEAM_RED] == 1);
 puts("Domination bounds OK"); return 0;
}
