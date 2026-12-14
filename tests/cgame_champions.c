/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

#include "../code/cgame/cg_local.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
cg_t cg;
cgs_t cgs;
vmCvar_t cg_debugEvents;
static int queries, registrations, now, offset, closed;
static const char *late = "";

const char *CG_ConfigString(int index) {
    CHECK(index >= CS_PLAYERS && index < CS_PLAYERS + MAX_CLIENTS);
    switch (index - CS_PLAYERS) {
    case 0: return "\\model\\qc_ranger/default";
    case 1: return "\\model\\ranger";
    case 2: return "\\model\\qc_athena/blue";
    case 3: return late;
    default: return "";
    }
}

static int Sound(const char *path) {
    if (!strcmp(path, "sound/qc/ranger/step1.wav")) return 1;
    if (!strcmp(path, "sound/qc/ranger/step_mp1.wav")) return 2;
    if (!strcmp(path, "sound/qc/ranger/land1.wav")) return 3;
    if (!strcmp(path, "sound/qc/athena/voice1.wav")) return 4;
    if (!strcmp(path, "sound/qc/visor/jump1.wav")) return 5;
    return 0;
}

sfxHandle_t trap_S_RegisterSound(const char *name, qboolean compressed) {
    CHECK(!compressed && Sound(name));
    ++registrations;
    return Sound(name);
}

int trap_FS_FOpenFile(const char *path, fileHandle_t *file, fsMode_t mode) {
    CHECK(mode == FS_READ);
    ++queries;
    if (file) { CHECK(Sound(path) == 4); *file = 1; offset = 0; }
    return Sound(path) ? 1044 : -1;
}

void trap_FS_Read(void *buffer, int len, fileHandle_t file) {
    /* PCM header for one second of speech. */
    static const byte header[] = {
        'R','I','F','F', 12,4,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0,
        1,0,1,0, 232,3,0,0, 232,3,0,0, 1,0,8,0, 'd','a','t','a', 232,3,0,0
    };
    CHECK(file == 1 && offset + len <= sizeof(header));
    memcpy(buffer, header + offset, len);
    offset += len;
}
int trap_FS_Seek(fileHandle_t file, long skip, fsOrigin_t origin) {
    CHECK(file == 1 && origin == FS_SEEK_CUR);
    offset += skip;
    return 0;
}
void trap_FS_FCloseFile(fileHandle_t file) { CHECK(file == 1); ++closed; }
int trap_Milliseconds(void) { return now; }
void QDECL CG_Printf(const char *fmt, ...) { (void)fmt; }
void QDECL Com_Printf(const char *fmt, ...) { (void)fmt; }
void QDECL Com_Error(int code, const char *fmt, ...) { (void)code; (void)fmt; abort(); }

int main(void) {
    int before, expected;
    CG_RegisterQCActionSounds();
    CHECK(!queries && !registrations);
    cgs.qcActive = qtrue;
    srand(17); expected = rand(); srand(17);
    CG_RegisterQCActionSounds();
    CHECK(expected == rand() && registrations == 5 && closed == 1);
    before = queries;
    CHECK(CG_QCActionSound(0, QCS_STEP) == 1 && CG_QCActionSound(1, QCS_STEP) == 2);
    CHECK(CG_QCActionSound(1, QCS_LAND) == 3 && !CG_QCActionSound(1, QCS_DEATH));
    CHECK(CG_QCActionSound(2, QCS_VOICE) == 4);
    now = 999; CHECK(!CG_QCActionSound(2, QCS_VOICE));
    now = 1000; CHECK(CG_QCActionSound(2, QCS_VOICE) == 4);
    CHECK(queries == before && registrations == 5);
    /* A late join and champion switch must not probe or register new files. */
    late = "\\model\\qc_visor";
    CHECK(CG_QCActionSound(3, QCS_JUMP) == 5 && registrations == 5);
    late = "\\model\\qc_athena/default";
    CHECK(CG_QCActionSound(3, QCS_VOICE) == 4);
    CHECK(!CG_QCActionSound(3, QCS_JUMP) && queries == before && registrations == 5);
    CG_RegisterQCActionSounds();
    CHECK(registrations == 10 && closed == 2 && CG_QCActionSound(2, QCS_VOICE) == 4);
    return 0;
}
