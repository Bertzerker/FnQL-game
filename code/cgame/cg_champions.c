/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

#include "cg_local.h"

static const cgChampionRig_t cgChampionRigs[] = {
	{ "qc_nyx", "mynx", "iqm_nyw_rig", "ghost.cfg", &cgs.media.nyxReleaseUpper },
	{ "qc_doom_slayer", "doom", "iqm_dsw_rig", "berserk.cfg", NULL },
	{ "qc_keel", "keel", "iqm_kew_rig", "grenades.cfg", &cgs.media.keelReleaseUpper },
	{ "qc_death_knight", NULL, "iqm_dkw_rig", "flame.cfg", &cgs.media.deathKnightReleaseUpper },
	{ "qc_athena", NULL, "iqm_atw_rig", "hook.iqm", &cgs.media.athenaReleaseUpper },
	{ "qc_strogg", NULL, "iqm_stw_rig", "pilot.cfg", &cgs.media.stroggReleaseUpper },
	{ "qc_eisen", NULL, "iqm_eiw_rig", "sentry.cfg", &cgs.media.eisenReleaseUpper },
	{ "qc_galena", NULL, "iqm_gaw_rig", "totem.cfg", &cgs.media.galenaReleaseUpper },
	{ "qc_sorlag", "sorlag", "iqm_sow_rig", "acid.cfg", &cgs.media.sorlagReleaseUpper },
	{ "qc_slash", "slash", "iqm_slw_rig", "trail.cfg", &cgs.media.slashReleaseUpper },
	{ "qc_scalebearer", "tankjr", "iqm_sbw_rig", "rush.cfg", &cgs.media.scalebearerReleaseUpper },
	{ "qc_visor", "visor", "iqm_viw_rig", "sight.cfg", &cgs.media.visorReleaseUpper },
	{ "qc_anarki", "anarki", "iqm_anw_rig", "injection.cfg", &cgs.media.anarkiReleaseUpper },
	{ "qc_ranger", "ranger", "iqm_rnw_rig", "orb-poses.cfg", &cgs.media.rangerReleaseUpper },
	{ "qc_clutch", NULL, "iqm_clw_rig", "upper.iqm", &cgs.media.clutchReleaseUpper },
	{ "qc_bj", NULL, "iqm_bjw_rig", "upper.iqm", &cgs.media.bjReleaseUpper },
};

const cgChampionRig_t *CG_FindChampionRig( const char *name ) {
	int i;
	for ( i = 0; i < ARRAY_LEN(cgChampionRigs); i++ ) {
		const cgChampionRig_t *rig = &cgChampionRigs[i];
		if ( !Q_stricmp(name, rig->champion) || (rig->stock && !Q_stricmp(name, rig->stock)) )
			return rig;
	}
	return NULL;
}

typedef struct {
	int count;
	sfxHandle_t handles[16];
	qboolean loaded;
} qcSoundPool_t;

static qcSoundPool_t qcSounds[ARRAY_LEN(cgChampionRigs)][QCS_COUNT];
static unsigned athenaVoiceDuration[ARRAY_LEN(qcSounds[0][0].handles)];
static struct {
	unsigned started, duration;
} athenaVoice[MAX_CLIENTS];
static const char *const qcCueNames[QCS_COUNT] = {
	"step", "step_mp", "land", "land_mp", "jump", "jump_mp", "airjump",
	"death", "pain25", "pain50", "pain75", "pain100", "voice"
};

static unsigned CG_WaveU32( const byte *p ) {
	return p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

// The mixer has no duration query. Read the mounted PCM file once so a
// replacement voice pack gets the same protection as the original clips.
static unsigned CG_PCMVoiceDuration( const char *path ) {
	fileHandle_t file = 0;
	byte header[12];
	unsigned bytesPerSecond = 0, duration = 0;
	int remaining = trap_FS_FOpenFile(path, &file, FS_READ);
	if (!file) return 0;
	if (remaining >= 12) {
		trap_FS_Read(header, 12, file);
		remaining -= 12;
		if (memcmp(header, "RIFF", 4) || memcmp(header + 8, "WAVE", 4)) remaining = 0;
	}
	while (remaining >= 8) {
		unsigned size, skip;
		trap_FS_Read(header, 8, file);
		remaining -= 8;
		size = CG_WaveU32(header + 4);
		if (size > (unsigned)remaining) break;
		if (!memcmp(header, "data", 4) && bytesPerSecond) {
			duration = (unsigned)(((unsigned long long)size * 1000 + bytesPerSecond - 1) / bytesPerSecond);
			break;
		}
		skip = size + (size & 1);
		if (skip > (unsigned)remaining) break;
		remaining -= skip;
		if (!memcmp(header, "fmt ", 4) && size >= 16) {
			trap_FS_Read(header, 12, file);
			if (header[0] != 1 || header[1] != 0) break;
			bytesPerSecond = CG_WaveU32(header + 8);
			skip -= 12;
		}
		if (skip) trap_FS_Seek(file, skip, FS_SEEK_CUR);
	}
	trap_FS_FCloseFile(file);
	return duration;
}

static const cgChampionRig_t *CG_ActionRig( int slot ) {
	char model[MAX_QPATH], *skin;
	const char *info = CG_ConfigString(CS_PLAYERS + slot);
	if (!*info) return NULL;
	Q_strncpyz(model, Info_ValueForKey(info, "model"), sizeof(model));
	skin = strchr(model, '/');
	if (skin) *skin = 0;
	return CG_FindChampionRig(model);
}

static qboolean CG_AthenaVoice( const cgChampionRig_t *rig, qcActionSound_t cue ) {
	return cue == QCS_VOICE && !strcmp(rig->champion, "qc_athena");
}

static qcSoundPool_t *CG_ActionPool( const cgChampionRig_t *rig, qcActionSound_t cue ) {
	char path[MAX_QPATH];
	int i;
	qcSoundPool_t *pool = &qcSounds[rig - cgChampionRigs][cue];
	if (!pool->loaded) {
		pool->loaded = qtrue;
		for (i = 0; i < ARRAY_LEN(pool->handles); ++i) {
			Com_sprintf(path, sizeof(path), "sound/qc/%s/%s%i.wav", rig->champion + 3, qcCueNames[cue], i + 1);
			if (trap_FS_FOpenFile(path, NULL, FS_READ) <= 0) break;
			pool->handles[i] = trap_S_RegisterSound(path, qfalse);
			if (CG_AthenaVoice(rig, cue)) athenaVoiceDuration[i] = CG_PCMVoiceDuration(path);
			pool->count++;
		}
	}
	return pool;
}

void CG_RegisterQCActionSounds( void ) {
	int i, cue;
	memset(qcSounds, 0, sizeof(qcSounds));
	memset(athenaVoice, 0, sizeof(athenaVoice));
	memset(athenaVoiceDuration, 0, sizeof(athenaVoiceDuration));
	if (!cgs.qcActive) return;
	/* Bots can join after map init and players can change champions on respawn.
	 * Warm each rig once, including empty cues, without picking random samples
	 * or consuming voice cooldowns. Only QC matches use this sound bank. */
	for (i = 0; i < ARRAY_LEN(cgChampionRigs); ++i) {
		for (cue = 0; cue < QCS_COUNT; ++cue)
			CG_ActionPool(&cgChampionRigs[i], (qcActionSound_t)cue);
	}
}

sfxHandle_t CG_QCActionSound( int slot, qcActionSound_t cue ) {
	const cgChampionRig_t *rig;
	qcSoundPool_t *pool;
	qboolean hookVoice;
	int i;
	if (!cgs.qcActive || (unsigned)slot >= MAX_CLIENTS || (unsigned)cue >= QCS_COUNT) return 0;
	rig = CG_ActionRig(slot);
	if (!rig) return 0;
	hookVoice = CG_AthenaVoice(rig, cue);
	if (hookVoice && (unsigned)trap_Milliseconds() - athenaVoice[slot].started < athenaVoice[slot].duration)
		return 0;
	if (slot != cg.predictedPlayerState.clientNum && (cue == QCS_STEP || cue == QCS_LAND || cue == QCS_JUMP)) {
		sfxHandle_t remote = CG_QCActionSound(slot, (qcActionSound_t)(cue + 1));
		if (remote) return remote;
	}
	pool = CG_ActionPool(rig, cue);
	if (!pool->count) return 0;
	i = rand() % pool->count;
	if (hookVoice && pool->handles[i]) {
		athenaVoice[slot].started = (unsigned)trap_Milliseconds();
		athenaVoice[slot].duration = athenaVoiceDuration[i];
	}
	if (cg_debugEvents.integer > 1)
		CG_Printf("QC action %i %s %s%i\n", slot, rig->champion, qcCueNames[cue], i + 1);
	return pool->handles[i];
}
