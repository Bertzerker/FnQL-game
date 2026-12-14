/*
===========================================================================
FnQL-game -- Quake Live compatible game modules.
This file is part of FnQL-game. Distributed under the GPL, version 2 or later.
===========================================================================
*/
#include "../code/cgame/cg_local.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
cg_t cg;
vmCvar_t cg_debugEvents;
static refEntity_t drawn;
static int draws, traces;
static const vec3_t modelMins = {-3,-2,-5}, modelMaxs = {49,2,5};
static snapshot_t snapshot;
void BG_EvaluateTrajectory(const trajectory_t *tr, int time, vec3_t result) {
    (void)time; VectorCopy(tr->trBase, result);
}

void QDECL Com_Printf(const char *fmt, ...) { (void)fmt; }
void QDECL Com_Error(int code, const char *fmt, ...) { (void)code; (void)fmt; abort(); }
void QDECL CG_Printf(const char *fmt, ...) { (void)fmt; }
void trap_R_ModelBounds(qhandle_t model, vec3_t mins, vec3_t maxs) {
    CHECK(model == 1); VectorCopy(modelMins, mins); VectorCopy(modelMaxs, maxs);
}
void trap_R_AddRefEntityToScene(const refEntity_t *re) { drawn = *re; ++draws; }

// Sweep the actual requested box through the room x>=0, y>=0, z>=0.
void CG_Trace(trace_t *hit, const vec3_t start, const vec3_t mins, const vec3_t maxs,
              const vec3_t end, int skip, int mask) {
    (void)maxs; (void)skip;
    CHECK(mask == MASK_SOLID); ++traces;
    memset(hit, 0, sizeof(*hit));
    hit->fraction = 1;
    hit->entityNum = ENTITYNUM_NONE;
    for (int i = 0; i < 3; ++i) {
        float a = start[i] + (mins ? mins[i] : 0), b = end[i] + (mins ? mins[i] : 0);
        if (a < 0) { hit->startsolid = qtrue; if (b < 0) hit->allsolid = qtrue; }
        if (a >= 0 && b < 0) {
            float t = a / (a - b);
            if (t <= hit->fraction) {
                hit->fraction = t; VectorClear(hit->plane.normal); hit->plane.normal[i] = 1;
                hit->entityNum = ENTITYNUM_WORLD;
            }
        }
    }
    for (int i = 0; i < 3; i++) hit->endpos[i] = start[i] + hit->fraction * (end[i] - start[i]);
}

static void checkCorners(qboolean grounded) {
    float lowest = 10000;
    for (int i = 0; i < 8; ++i) {
        vec3_t p;
        VectorCopy(drawn.origin, p);
        for (int k = 0; k < 3; ++k)
            VectorMA(p, (i & (1 << k)) ? modelMaxs[k] : modelMins[k], drawn.axis[k], p);
        for (int k = 0; k < 3; ++k) CHECK(p[k] >= -0.001f);
        if (p[2] < lowest) lowest = p[2];
    }
    if (grounded) CHECK(lowest < 0.15f);
}

static void drop(float x, float y, int entity, qboolean firstSeenOnFloor) {
    centity_t cent = {0};
    cent.currentState.number = entity;
    cent.currentState.groundEntityNum = ENTITYNUM_WORLD;
    cent.trailTime = cg.time = 100;
    VectorSet(cent.currentState.pos.trBase, x, y, 35);
    VectorCopy(cent.currentState.pos.trBase, cent.lerpOrigin);
    if (!firstSeenOnFloor) {
        for (int n = 0; n < 20; ++n) {
            cent.currentState.pos.trType = TR_GRAVITY;
            // Each bounce changes the trajectory time of this same pickup.
            cent.currentState.pos.trTime += 30;
            cg.time += 30;
            cent.lerpOrigin[2] = 35 - n;
            int before = draws;
            CG_AfterLiveItemProp(&cent, 1);
            CHECK(draws == before + 1);
            checkCorners(qfalse);
        }
    }
    cent.currentState.pos.trType = TR_STATIONARY;
    cent.lerpOrigin[2] = 16;
    CG_AfterLiveItemProp(&cent, 1);
    CHECK(cent.droppedWeapon.settled);
    checkCorners(qtrue);
    refEntity_t settled = drawn;
    int groundTraces = traces;
    for (int n = 0; n < 150; ++n) {
        cg.time += 17;
        CG_AfterLiveItemProp(&cent, 1);
        CHECK(!memcmp(&settled, &drawn, sizeof(drawn)));
    }
    CHECK(groundTraces == traces);
    int before = draws;
    CG_AfterLiveProps();
    CHECK(draws == before); // no duplicate or ghost from the shell pool
    cent.currentState.pos.trType = TR_GRAVITY;
    cent.lerpOrigin[2] += 30;
    CG_AfterLiveItemProp(&cent, 1);
    CHECK(!cent.droppedWeapon.settled && drawn.lightingOrigin[2] > settled.lightingOrigin[2]);
}

int main(void) {
    cg.snap = &snapshot;
    drop(80, 80, 20, qfalse);   // flat ground
    drop(15, 80, 23, qfalse);   // wall contact
    drop(15, 15, 45, qfalse);   // wall/floor corner
    drop(15, 15, 45, qtrue);    // join a match with an already settled pickup
    return 0;
}
