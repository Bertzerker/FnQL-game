// Copyright (C) 1999-2000 Id Software, Inc.
//
// cg_players.c -- handle the media and animation for player entities
#include "cg_local.h"

#define	PM_SKIN "pm"

static const char *cg_customSoundNames[ MAX_CUSTOM_SOUNDS ] = {
	"*death1.wav",
	"*death2.wav",
	"*death3.wav",
	"*jump1.wav",
	"*pain25_1.wav",
	"*pain50_1.wav",
	"*pain75_1.wav",
	"*pain100_1.wav",
	"*falling1.wav",
	"*gasp.wav",
	"*drown.wav",
	"*fall1.wav",
	"*taunt.wav"
};


/*
================
CG_CustomSound

================
*/
sfxHandle_t	CG_CustomSound( int clientNum, const char *soundName ) {
	clientInfo_t *ci;
	int			i;

	if ( soundName[0] != '*' ) {
		return trap_S_RegisterSound( soundName, qfalse );
	}

	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		clientNum = 0;
	}
	ci = &cgs.clientinfo[ clientNum ];

	for ( i = 0 ; i < MAX_CUSTOM_SOUNDS && cg_customSoundNames[i] ; i++ ) {
		if ( !strcmp( soundName, cg_customSoundNames[i] ) ) {
			sfxHandle_t qc = 0;
			if (i <= 2) qc = CG_QCActionSound(clientNum, QCS_DEATH);
			else if (i == 3) qc = CG_QCActionSound(clientNum, QCS_JUMP);
			else if (i >= 4 && i <= 7) qc = CG_QCActionSound(clientNum, (qcActionSound_t)(QCS_PAIN25 + i - 4));
			return qc ? qc : ci->sounds[i];
		}
	}

	CG_Error( "Unknown custom sound: %s", soundName );
	return 0;
}



/*
=============================================================================

CLIENT INFO

=============================================================================
*/

/*
======================
CG_ParseAnimationFile

Read a configuration file containing animation counts and rates
models/players/visor/animation.cfg, etc
======================
*/
static qboolean	CG_ParseAnimationFile( const char *filename, clientInfo_t *ci ) {
	char		*text_p, *prev;
	int			len;
	int			i;
	char		*token;
	float		fps;
	int			skip;
	char		text[20000];
	fileHandle_t	f;
	animation_t *animations;

	animations = ci->animations;

	// load the file
	len = trap_FS_FOpenFile( filename, &f, FS_READ );
	if ( f == FS_INVALID_HANDLE ) {
		return qfalse;
	}
	if ( len <= 0 ) {
		trap_FS_FCloseFile( f );
		return qfalse;
	}
	if ( len >= sizeof( text ) - 1 ) {
		CG_Printf( "File %s too long\n", filename );
		return qfalse;
	}
	trap_FS_Read( text, len, f );
	text[len] = '\0';
	trap_FS_FCloseFile( f );

	// parse the text
	text_p = text;
	skip = 0;	// quite the compiler warning

	ci->footsteps = FOOTSTEP_NORMAL;
	VectorClear( ci->headOffset );
	ci->gender = GENDER_MALE;
	ci->fixedlegs = qfalse;
	ci->fixedtorso = qfalse;
	ci->visorDiagonalWalk = strstr( text, "// Visor phase-aligned diagonal walk" ) != NULL;
	ci->rangerDiagonalGait = strstr( text, "// Ranger phase-aligned diagonal gait" ) != NULL;
	ci->rangerBackwardGait = strstr( text, "// Ranger phase-aligned backward gait" ) != NULL;
	ci->galenaBackwardGait = strstr( text, "// Galena retargeted back-right run" ) != NULL;
	ci->galenaBackwardDiagonals = strstr( text, "// Galena phase-aligned backward diagonals" ) != NULL;
	ci->galenaForwardGait = strstr( text, "// Galena phase-aligned forward reversals" ) != NULL;
	ci->galenaForwardDiagonals = strstr( text, "// Galena phase-aligned forward diagonals" ) != NULL;
	ci->galenaStrafeGait = strstr( text, "// Galena phase-aligned strafing" ) != NULL;
	ci->cardinalRunGait = strstr( text, "// IQM phase-aligned cardinal run v1" ) != NULL;
	ci->cardinalBackGait = strstr( text, "// IQM phase-aligned straight back bank 13" ) != NULL;
	ci->backDiagonalRunGait = strstr( text, "// IQM phase-aligned back diagonals 14 15" ) != NULL;
	ci->forwardDiagonalRunGait = strstr( text, "// IQM phase-aligned forward diagonals 9 10" ) != NULL;
	ci->galenaStraightBackGait = strstr( text, "// Galena phase-aligned straight back run" ) != NULL;

	// read optional parameters
	while ( 1 ) {
		prev = text_p;	// so we can unget
		token = COM_Parse( &text_p );
		if ( !token[0] ) {
			break;
		}
		if ( !Q_stricmp( token, "footsteps" ) ) {
			token = COM_Parse( &text_p );
			if ( !token[0] ) {
				break;
			}
			if ( !Q_stricmp( token, "default" ) || !Q_stricmp( token, "normal" ) ) {
				ci->footsteps = FOOTSTEP_NORMAL;
			} else if ( !Q_stricmp( token, "boot" ) ) {
				ci->footsteps = FOOTSTEP_BOOT;
			} else if ( !Q_stricmp( token, "flesh" ) ) {
				ci->footsteps = FOOTSTEP_FLESH;
			} else if ( !Q_stricmp( token, "mech" ) ) {
				ci->footsteps = FOOTSTEP_MECH;
			} else if ( !Q_stricmp( token, "energy" ) ) {
				ci->footsteps = FOOTSTEP_ENERGY;
			} else {
				CG_Printf( "Bad footsteps parm in %s: %s\n", filename, token );
			}
			continue;
		} else if ( !Q_stricmp( token, "headoffset" ) ) {
			for ( i = 0 ; i < 3 ; i++ ) {
				token = COM_Parse( &text_p );
				if ( !token[0] ) {
					break;
				}
				ci->headOffset[i] = atof( token );
			}
			continue;
		} else if ( !Q_stricmp( token, "sex" ) ) {
			token = COM_Parse( &text_p );
			if ( !token[0] ) {
				break;
			}
			if ( token[0] == 'f' || token[0] == 'F' ) {
				ci->gender = GENDER_FEMALE;
			} else if ( token[0] == 'n' || token[0] == 'N' ) {
				ci->gender = GENDER_NEUTER;
			} else {
				ci->gender = GENDER_MALE;
			}
			continue;
		} else if ( !Q_stricmp( token, "fixedlegs" ) ) {
			ci->fixedlegs = qtrue;
			continue;
		} else if ( !Q_stricmp( token, "fixedtorso" ) ) {
			ci->fixedtorso = qtrue;
			continue;
		}

		// if it is a number, start parsing animations
		if ( token[0] >= '0' && token[0] <= '9' ) {
			text_p = prev;	// unget the token
			break;
		}
		Com_Printf( "unknown token '%s' in %s\n", token, filename );
	}

	// read information for each frame
	for ( i = 0 ; i < MAX_ANIMATIONS ; i++ ) {

		token = COM_Parse( &text_p );
		if ( !token[0] ) {
			if( i >= TORSO_GETFLAG && i <= TORSO_NEGATIVE ) {
				animations[i].firstFrame = animations[TORSO_GESTURE].firstFrame;
				animations[i].frameLerp = animations[TORSO_GESTURE].frameLerp;
				animations[i].initialLerp = animations[TORSO_GESTURE].initialLerp;
				animations[i].loopFrames = animations[TORSO_GESTURE].loopFrames;
				animations[i].numFrames = animations[TORSO_GESTURE].numFrames;
				animations[i].reversed = qfalse;
				animations[i].flipflop = qfalse;
				continue;
			}
			break;
		}
		animations[i].firstFrame = atoi( token );
		// leg only frames are adjusted to not count the upper body only frames
		if ( i == LEGS_WALKCR ) {
			skip = animations[LEGS_WALKCR].firstFrame - animations[TORSO_GESTURE].firstFrame;
		}
		if ( i >= LEGS_WALKCR && i<TORSO_GETFLAG) {
			animations[i].firstFrame -= skip;
		}

		token = COM_Parse( &text_p );
		if ( !token[0] ) {
			break;
		}
		animations[i].numFrames = atoi( token );

		animations[i].reversed = qfalse;
		animations[i].flipflop = qfalse;
		// if numFrames is negative the animation is reversed
		if (animations[i].numFrames < 0) {
			animations[i].numFrames = -animations[i].numFrames;
			animations[i].reversed = qtrue;
		}

		token = COM_Parse( &text_p );
		if ( !token[0] ) {
			break;
		}
		animations[i].loopFrames = atoi( token );

		token = COM_Parse( &text_p );
		if ( !token[0] ) {
			break;
		}
		fps = atof( token );
		if ( fps == 0 ) {
			fps = 1;
		}
		animations[i].frameLerp = 1000 / fps;
		animations[i].initialLerp = 1000 / fps;
	}

	if ( i != MAX_ANIMATIONS ) {
		CG_Printf( "Error parsing animation file: %s\n", filename );
		return qfalse;
	}

	// crouch backward animation
	memcpy(&animations[LEGS_BACKCR], &animations[LEGS_WALKCR], sizeof(animation_t));
	animations[LEGS_BACKCR].reversed = qtrue;
	// walk backward animation
	memcpy(&animations[LEGS_BACKWALK], &animations[LEGS_WALK], sizeof(animation_t));
	animations[LEGS_BACKWALK].reversed = qtrue;
	// flag moving fast
	animations[FLAG_RUN].firstFrame = 0;
	animations[FLAG_RUN].numFrames = 16;
	animations[FLAG_RUN].loopFrames = 16;
	animations[FLAG_RUN].frameLerp = 1000 / 15;
	animations[FLAG_RUN].initialLerp = 1000 / 15;
	animations[FLAG_RUN].reversed = qfalse;
	// flag not moving or moving slowly
	animations[FLAG_STAND].firstFrame = 16;
	animations[FLAG_STAND].numFrames = 5;
	animations[FLAG_STAND].loopFrames = 0;
	animations[FLAG_STAND].frameLerp = 1000 / 20;
	animations[FLAG_STAND].initialLerp = 1000 / 20;
	animations[FLAG_STAND].reversed = qfalse;
	// flag speeding up
	animations[FLAG_STAND2RUN].firstFrame = 16;
	animations[FLAG_STAND2RUN].numFrames = 5;
	animations[FLAG_STAND2RUN].loopFrames = 1;
	animations[FLAG_STAND2RUN].frameLerp = 1000 / 15;
	animations[FLAG_STAND2RUN].initialLerp = 1000 / 15;
	animations[FLAG_STAND2RUN].reversed = qtrue;
	//
	// new anims changes
	//
//	animations[TORSO_GETFLAG].flipflop = qtrue;
//	animations[TORSO_GUARDBASE].flipflop = qtrue;
//	animations[TORSO_PATROL].flipflop = qtrue;
//	animations[TORSO_AFFIRMATIVE].flipflop = qtrue;
//	animations[TORSO_NEGATIVE].flipflop = qtrue;
	//
	return qtrue;
}


/*
==========================
CG_FileExists
==========================
*/
static qboolean	CG_FileExists( const char *filename ) {
	int len;
	fileHandle_t	f;

	len = trap_FS_FOpenFile( filename, &f, FS_READ );

	if ( f != FS_INVALID_HANDLE ) {
		trap_FS_FCloseFile( f );
	}

	if ( len > 0 ) {
		return qtrue;
	}

	return qfalse;
}


/* A team folder and a skin suffix can make an optional search path exceed
 * MAX_QPATH. Only pass complete, representable paths to the filesystem. */
static qboolean QDECL CG_TryPlayerFile( char *filename, int length, const char *format, ... ) {
	va_list args;
	int written;

	va_start( args, format );
	written = vsnprintf( filename, length, format, args );
	va_end( args );
	if ( written < 0 || written >= length ) {
		filename[0] = '\0';
		return qfalse;
	}
	return CG_FileExists( filename );
}


/*
==========================
CG_FindClientModelFile
==========================
*/
static qboolean CG_IsPaletteSkin(const char *skin);

static qboolean	CG_FindClientModelFile( char *filename, int length, clientInfo_t *ci, const char *teamName, const char *modelName, const char *skinName, const char *base, const char *ext ) {
	char *team, *charactersFolder;
	int i;

	if ( cgs.gametype >= GT_TEAM ) {
		switch ( ci->team ) {
			case TEAM_BLUE: {
				team = "blue";
				break;
			}
			default: {
				team = "red";
				break;
			}
		}
	}
	else {
		team = "default";
	}

	// colored skins
	if ( ci->coloredSkin && !Q_stricmp( ci->skinName, PM_SKIN ) ) {
		team = PM_SKIN;
	}

	charactersFolder = "";
	while (1) {
		for ( i = 0; i < 2; i++ ) {
			const char *prefix = (i == 0 && teamName) ? teamName : "";
			const char *suffix = cgs.gametype >= GT_TEAM && !(cgs.qcActive && CG_IsPaletteSkin(skinName)) ? team : skinName;
			if ( CG_TryPlayerFile( filename, length, "models/players/%s%s/%s%s_%s_%s.%s",
					charactersFolder, modelName, prefix, base, skinName, team, ext ) ||
				 CG_TryPlayerFile( filename, length, "models/players/%s%s/%s%s_%s.%s",
					charactersFolder, modelName, prefix, base, suffix, ext ) ) {
				return qtrue;
			}
			if ( !*prefix ) {
				break;
			}
		}
		// if tried the heads folder first
		if ( charactersFolder[0] ) {
			break;
		}
		charactersFolder = "characters/";
	}

	return qfalse;
}


/*
==========================
CG_FindClientHeadFile
==========================
*/
static qboolean	CG_FindClientHeadFile( char *filename, int length, clientInfo_t *ci, const char *teamName, const char *headModelName, const char *headSkinName, const char *base, const char *ext ) {
	char *team, *headsFolder;
	int i;

	if ( cgs.gametype >= GT_TEAM ) {
		switch ( ci->team ) {
			case TEAM_RED: {
				team = "red";
				break;
			}
			case TEAM_BLUE: {
				team = "blue";
				break;
			}
			default: {
				team = "default";
				break;
			}
		}
	}
	else {
		team = "default";
	}

	// colored skins
	if ( ci->coloredSkin && !Q_stricmp( ci->headSkinName, PM_SKIN ) ) {
		team = PM_SKIN;
	}

	if ( headModelName[0] == '*' ) {
		headsFolder = "heads/";
		headModelName++;
	}
	else {
		headsFolder = "";
	}
	while (1) {
		for ( i = 0; i < 2; i++ ) {
			const char *prefix = (i == 0 && teamName) ? teamName : "";
			const char *suffix = cgs.gametype >= GT_TEAM && !(cgs.qcActive && CG_IsPaletteSkin(headSkinName)) ? team : headSkinName;
			if ( CG_TryPlayerFile( filename, length, "models/players/%s%s/%s/%s%s_%s.%s",
					headsFolder, headModelName, headSkinName, prefix, base, team, ext ) ||
				 CG_TryPlayerFile( filename, length, "models/players/%s%s/%s%s_%s.%s",
					headsFolder, headModelName, prefix, base, suffix, ext ) ) {
				return qtrue;
			}
			if ( !*prefix ) {
				break;
			}
		}
		// if tried the heads folder first
		if ( headsFolder[0] ) {
			break;
		}
		headsFolder = "heads/";
	}

	return qfalse;
}


/*
==========================
CG_RegisterClientSkin
==========================
*/
static qboolean	CG_RegisterClientSkin( clientInfo_t *ci, const char *teamName, const char *modelName, const char *skinName, const char *headModelName, const char *headSkinName ) {
	char filename[MAX_QPATH];

	/*
	Com_sprintf( filename, sizeof( filename ), "models/players/%s/%slower_%s.skin", modelName, teamName, skinName );
	ci->legsSkin = trap_R_RegisterSkin( filename );
	if (!ci->legsSkin) {
		Com_sprintf( filename, sizeof( filename ), "models/players/characters/%s/%slower_%s.skin", modelName, teamName, skinName );
		ci->legsSkin = trap_R_RegisterSkin( filename );
		if (!ci->legsSkin) {
			Com_Printf( "Leg skin load failure: %s\n", filename );
		}
	}


	Com_sprintf( filename, sizeof( filename ), "models/players/%s/%supper_%s.skin", modelName, teamName, skinName );
	ci->torsoSkin = trap_R_RegisterSkin( filename );
	if (!ci->torsoSkin) {
		Com_sprintf( filename, sizeof( filename ), "models/players/characters/%s/%supper_%s.skin", modelName, teamName, skinName );
		ci->torsoSkin = trap_R_RegisterSkin( filename );
		if (!ci->torsoSkin) {
			Com_Printf( "Torso skin load failure: %s\n", filename );
		}
	}
	*/
	ci->legsSkin = ci->torsoSkin = ci->headSkin = 0;
	if ( CG_FindClientModelFile( filename, sizeof(filename), ci, teamName, modelName, skinName, "lower", "skin" ) ) {
		ci->legsSkin = trap_R_RegisterSkin( filename );
	}
	if (!ci->legsSkin) {
		Com_Printf( "Leg skin load failure: %s\n", filename );
	}

	if ( CG_FindClientModelFile( filename, sizeof(filename), ci, teamName, modelName, skinName, "upper", "skin" ) ) {
		ci->torsoSkin = trap_R_RegisterSkin( filename );
	}
	if (!ci->torsoSkin) {
		Com_Printf( "Torso skin load failure: %s\n", filename );
	}

	if ( CG_FindClientHeadFile( filename, sizeof(filename), ci, teamName, headModelName, headSkinName, "head", "skin" ) ) {
		ci->headSkin = trap_R_RegisterSkin( filename );
	}
	if (!ci->headSkin) {
		Com_Printf( "Head skin load failure: %s\n", filename );
	}

	// if any skins failed to load
	if ( !ci->legsSkin || !ci->torsoSkin || !ci->headSkin ) {
		return qfalse;
	}
	return qtrue;
}


/*
==========================
CG_RegisterClientModelname
==========================
*/
static const char *CG_PlayerModelExtension( const char *modelName ) {
	// Use the same renderer cache key as the champion selection preview.
	return !Q_stricmpn( modelName, "iqm_", 4 ) ? "iqm" : "md3";
}

static qboolean CG_RegisterClientModelMedia( clientInfo_t *ci, const char *modelName, const char *skinName, const char *headModelName, const char *headSkinName, const char *teamName ) {
	char	filename[MAX_QPATH];
	const char		*headName;
	const char *bodyExtension = CG_PlayerModelExtension( modelName );
	char newTeamName[MAX_QPATH];

	if ( headModelName[0] == '\0' ) {
		headName = modelName;
	}
	else {
		headName = headModelName;
	}
	Com_sprintf( filename, sizeof( filename ), "models/players/%s/lower.%s", modelName, bodyExtension );
	ci->legsModel = trap_R_RegisterModel( filename );
	if ( !ci->legsModel ) {
		Com_sprintf( filename, sizeof( filename ), "models/players/characters/%s/lower.%s", modelName, bodyExtension );
		ci->legsModel = trap_R_RegisterModel( filename );
		if ( !ci->legsModel ) {
			Com_Printf( "Failed to load model file %s\n", filename );
			return qfalse;
		}
	}

	Com_sprintf( filename, sizeof( filename ), "models/players/%s/upper.%s", modelName, bodyExtension );
	ci->torsoModel = trap_R_RegisterModel( filename );
	if ( !ci->torsoModel ) {
		Com_sprintf( filename, sizeof( filename ), "models/players/characters/%s/upper.%s", modelName, bodyExtension );
		ci->torsoModel = trap_R_RegisterModel( filename );
		if ( !ci->torsoModel ) {
			Com_Printf( "Failed to load model file %s\n", filename );
			return qfalse;
		}
	}

	if( headName[0] == '*' ) {
		Com_sprintf( filename, sizeof( filename ), "models/players/heads/%s/%s.md3", &headModelName[1], &headModelName[1] );
	}
	else {
		Com_sprintf( filename, sizeof( filename ), "models/players/%s/head.%s", headName,
			CG_PlayerModelExtension( headName ) );
	}
	ci->headModel = trap_R_RegisterModel( filename );
	// if the head model could not be found and we didn't load from the heads folder try to load from there
	if ( !ci->headModel && headName[0] != '*' ) {
		Com_sprintf( filename, sizeof( filename ), "models/players/heads/%s/%s.md3", headModelName, headModelName );
		ci->headModel = trap_R_RegisterModel( filename );
	}
	if ( !ci->headModel ) {
		Com_Printf( "Failed to load model file %s\n", filename );
		return qfalse;
	}

	// if any skins failed to load, return failure
	if ( !CG_RegisterClientSkin( ci, teamName, modelName, skinName, headName, headSkinName ) ) {
		if ( teamName && *teamName) {
			Com_Printf( "Failed to load skin file: %s : %s : %s, %s : %s\n", teamName, modelName, skinName, headName, headSkinName );
			if( ci->team == TEAM_BLUE ) {
				Com_sprintf(newTeamName, sizeof(newTeamName), "%s/", DEFAULT_BLUETEAM_NAME);
			}
			else {
				Com_sprintf(newTeamName, sizeof(newTeamName), "%s/", DEFAULT_REDTEAM_NAME);
			}
			if ( !CG_RegisterClientSkin( ci, newTeamName, modelName, skinName, headName, headSkinName ) ) {
				Com_Printf( "Failed to load skin file: %s : %s : %s, %s : %s\n", newTeamName, modelName, skinName, headName, headSkinName );
				return qfalse;
			}
		} else {
			Com_Printf( "Failed to load skin file: %s : %s, %s : %s\n", modelName, skinName, headName, headSkinName );
			return qfalse;
		}
	}

	// load the animations
	Com_sprintf( filename, sizeof( filename ), "models/players/%s/animation.cfg", modelName );
	if ( !CG_ParseAnimationFile( filename, ci ) ) {
		Com_sprintf( filename, sizeof( filename ), "models/players/characters/%s/animation.cfg", modelName );
		if ( !CG_ParseAnimationFile( filename, ci ) ) {
			Com_Printf( "Failed to load animation file %s\n", filename );
			return qfalse;
		}
	}

	ci->modelIcon = 0;
	if ( CG_FindClientHeadFile( filename, sizeof(filename), ci, teamName, headName, headSkinName, "icon", "skin" ) ) {
		ci->modelIcon = trap_R_RegisterShaderNoMip( filename );
	}
	else if ( CG_FindClientHeadFile( filename, sizeof(filename), ci, teamName, headName, headSkinName, "icon", "png" ) ) {
		ci->modelIcon = trap_R_RegisterShaderNoMip( filename );
	}
	else if ( CG_FindClientHeadFile( filename, sizeof(filename), ci, teamName, headName, headSkinName, "icon", "tga" ) ) {
		ci->modelIcon = trap_R_RegisterShaderNoMip( filename );
	}

	/* IQM outfits share the champion portrait. A missing per-outfit scoreboard
	 * icon must not discard the body, head, animations and skins just loaded. */
	if (!ci->modelIcon && cgs.qcActive && CG_IsPaletteSkin(skinName)) {
		static const char *const extensions[] = { "skin", "png", "tga" };
		int i;
		for (i = 0; i < ARRAY_LEN(extensions) && !ci->modelIcon; i++)
			if (CG_FindClientHeadFile(filename, sizeof(filename), ci, "", headName, "default", "icon", extensions[i]))
				ci->modelIcon = trap_R_RegisterShaderNoMip(filename);
	}
	if ( !ci->modelIcon ) {
		return qfalse;
	}

	ci->cloakedWeapon = !Q_stricmp(modelName, "qc_strogg_stealth") &&
		(!Q_stricmp(skinName, "cloak") || !Q_stricmp(skinName, "stealth"));
	CG_ComputeModelHeightScale( ci, modelName );	// retail 0x1003d5b5..0x1003d5df
	return qtrue;
}

static qboolean CG_RegisterClientModelname( clientInfo_t *ci, const char *modelName, const char *skinName, const char *headModelName, const char *headSkinName, const char *teamName ) {
	static const char visorRig[] = "iqm_visor_rig";
	static const char anarkiRig[] = "iqm_anarki_rig";
	const char *rig = NULL;

	ci->visorIQM = qfalse;
	if ( !Q_stricmp( modelName, "visor" ) ) {
		rig = visorRig;
	} else if ( !Q_stricmp( modelName, "anarki" ) ) {
		rig = anarkiRig;
	}
	if ( rig ) {
		char path[MAX_QPATH];
		fileHandle_t file = 0;
		int length;
		const char *rigHead = ( !headModelName[0] || !Q_stricmp( headModelName, modelName ) ) ? rig : headModelName;
		Com_sprintf( path, sizeof( path ), "models/players/%s/lower.iqm", rig );
		length = trap_FS_FOpenFile( path, &file, FS_READ );
		if ( file ) {
			trap_FS_FCloseFile( file );
		}
		if ( length > 0 && CG_RegisterClientModelMedia( ci, rig, skinName, rigHead, headSkinName, teamName ) ) {
			ci->visorIQM = ( rig == visorRig );
			return qtrue;
		}
	}
	if ( !CG_RegisterClientModelMedia( ci, modelName, skinName, headModelName, headSkinName, teamName ) ) {
		return qfalse;
	}
	ci->visorIQM = !Q_stricmp( modelName, visorRig );
	return qtrue;
}


static qboolean CG_RigHasFile( const cgChampionRig_t *rig, const char *file ) {
	return trap_FS_FOpenFile(va("models/players/%s/%s", rig->model, file), NULL, FS_READ) > 0;
}

static void CG_RegisterFlameSword( const cgChampionRig_t *rig ) {
	qhandle_t *sword = cgs.media.deathKnightFlameSword;
	orientation_t *mount = &cgs.media.deathKnightFlameSwordMount;
	char text[128], *cursor = text;
	fileHandle_t file;
	int length;
	vec3_t grip, angles;

	sword[0] = CG_RigHasFile(rig, "flame_sword.iqm") ?
		trap_R_RegisterModel(va("models/players/%s/flame_sword.iqm", rig->model)) : 0;
	sword[1] = CG_RigHasFile(rig, "flame_sword_fp.iqm") ?
		trap_R_RegisterModel(va("models/players/%s/flame_sword_fp.iqm", rig->model)) : 0;
	if ( !sword[1] ) sword[1] = sword[0];
	cgs.media.deathKnightFlameSwordSkin = CG_RigHasFile(rig, "flame_sword.skin") ?
		trap_R_RegisterSkin(va("models/players/%s/flame_sword.skin", rig->model)) : 0;
	AxisClear(mount->axis);
	VectorClear(mount->origin);

	length = trap_FS_FOpenFile(va("models/players/%s/flame_sword_mount.cfg", rig->model), &file, FS_READ);
	if ( !file ) return;
	if ( length > 0 && length < sizeof(text) ) trap_FS_Read(text, length, file);
	trap_FS_FCloseFile(file);
	if ( length <= 0 || length >= sizeof(text) ) return;
	text[length] = '\0';
	if ( Q_stricmp(COM_Parse(&cursor), "mount1") ) return;
	for (int i = 0; i < 6; ++i) {
		const char *token = COM_Parse(&cursor);
		char *end;
		const float value = strtof(token, &end);
		if ( token == end || *end || !(fabsf(value) <= 360.0f) ) return;
		if ( i < 3 ) grip[i] = value;
		else angles[i - 3] = value;
	}
	VectorCopy(grip, mount->origin);
	AnglesToAxis(angles, mount->axis);
}

enum { QCPOSE_IDLE, QCPOSE_FIRE, QCPOSE_DROP, QCPOSE_RAISE };
enum { DUAL_IDLE, DUAL_RIGHT, DUAL_LEFT, DUAL_DROP, DUAL_RAISE, DUAL_CROUCH };
enum { QC_FLAME_KEYS = 17, QC_FLAME_TIME = 400 };

static void CG_ReadQCPoseClips(const cgChampionRig_t *rig, clientInfo_t *ci) {
	fileHandle_t file;
	char text[2048], *cursor = text;
	int len = trap_FS_FOpenFile(va("models/players/%s/qc_pose_clips.cfg",rig->model), &file, FS_READ);
	memset(ci->qcPoseModel, 0, sizeof(ci->qcPoseModel));
	ci->qcAcidHead = 0;
	ci->qcGhostArms = 0;
	memset(ci->qcAcidFirst, 0, sizeof(ci->qcAcidFirst));
	memset(ci->qcTotemFirst, 0, sizeof(ci->qcTotemFirst));
	memset(ci->qcSentryFirst, 0, sizeof(ci->qcSentryFirst));
	memset(ci->qcSwarmFirst, 0, sizeof(ci->qcSwarmFirst));
	memset(ci->qcInjectFirst, 0, sizeof(ci->qcInjectFirst));
	memset(ci->qcTrailFirst, 0, sizeof(ci->qcTrailFirst));
	memset(ci->qcClutchFirst, 0, sizeof(ci->qcClutchFirst));
	memset(ci->qcRushFirst, 0, sizeof(ci->qcRushFirst));
	memset(ci->qcPilotFirst, 0, sizeof(ci->qcPilotFirst));
	memset(ci->qcOrbFirst, 0, sizeof(ci->qcOrbFirst));
	memset(ci->qcSightFirst, 0, sizeof(ci->qcSightFirst));
	ci->qcHookAnimated = qfalse;
	ci->qcDualAnimated = qfalse;
	ci->qcFlameAnimated = qfalse;
	memset(ci->qcBerserkFirst, 0, sizeof(ci->qcBerserkFirst));
	memset(ci->qcFlameFirst, 0, sizeof(ci->qcFlameFirst));
	memset(ci->qcDualFirst, 0, sizeof(ci->qcDualFirst));
	if (!file) return;
	if (len > 0 && len < sizeof(text)) trap_FS_Read(text, len, file);
	trap_FS_FCloseFile(file);
	if (len <= 0 || len >= sizeof(text)) return;
	text[len] = '\0';
	if (strcmp(COM_Parse(&cursor), "qcposes1")) return;
	for (int view=0; view<2; ++view) {
		int next = 0;
		for (int bank=0; bank<11; ++bank) for (int action=0; action<4; ++action) {
			int first = atoi(COM_Parse(&cursor)), count = atoi(COM_Parse(&cursor));
			if (first != next || count < 1 || count > 10000) return;
			ci->qcPoseClips[view][bank][action].first = first;
			ci->qcPoseClips[view][bank][action].count = count;
			next += count;
		}
	}
	ci->qcPoseModel[0] = trap_R_RegisterModel(va("models/players/%s/upper_qc.iqm",rig->model));
	ci->qcPoseModel[1] = trap_R_RegisterModel(va("models/players/%s/arms_qc.iqm",rig->model));
	if (!Q_stricmp(rig->champion,"qc_nyx") && CG_RigHasFile(rig,"ghost_arms.iqm"))
		ci->qcGhostArms = trap_R_RegisterModel(va("models/players/%s/ghost_arms.iqm",rig->model));
	const qboolean dual = !Q_stricmp(rig->champion,"qc_bj");
	const qboolean acid = !Q_stricmp(rig->champion,"qc_sorlag");
	const qboolean totem = !Q_stricmp(rig->champion,"qc_galena");
	const qboolean orb = !Q_stricmp(rig->champion,"qc_ranger");
	const qboolean sight = !Q_stricmp(rig->champion,"qc_visor");
	const qboolean berserk = !Q_stricmp(rig->champion,"qc_doom_slayer");
	const qboolean sentry = !Q_stricmp(rig->champion,"qc_eisen");
	const qboolean swarm = !Q_stricmp(rig->champion,"qc_keel");
	const qboolean rush = !Q_stricmp(rig->champion,"qc_scalebearer");
	const qboolean pilot = !Q_stricmp(rig->champion,"qc_strogg");
	const qboolean inject = !Q_stricmp(rig->champion,"qc_anarki");
	const qboolean trail = !Q_stricmp(rig->champion,"qc_slash");
	const qboolean clutch = !Q_stricmp(rig->champion,"qc_clutch");
	if (ci->hasHookGripPose || dual || ci->flamePoseModel || acid || totem || orb || sight || berserk || sentry || swarm || rush || pilot || inject || trail || clutch) {
		const char *special = dual ? "qc_dual_frames.cfg" :
			clutch ? "qc_clutch_frames.cfg" :
			trail ? "qc_trail_frames.cfg" :
			inject ? "qc_inject_frames.cfg" :
			pilot ? "qc_pilot_frames.cfg" :
			rush ? "qc_rush_frames.cfg" :
			swarm ? "qc_swarm_frames.cfg" :
			sentry ? "qc_sentry_frames.cfg" :
			berserk ? "qc_berserk_frames.cfg" :
			sight ? "qc_sight_frames.cfg" :
			orb ? "qc_orb_frames.cfg" :
			totem ? "qc_totem_frames.cfg" :
			acid ? "qc_acid_frames.cfg" : ci->flamePoseModel ? "qc_flame_frames.cfg" : "qc_hook_frames.cfg";
		int *specialFirst = dual ? ci->qcDualFirst :
			clutch ? ci->qcClutchFirst :
			trail ? ci->qcTrailFirst :
			inject ? ci->qcInjectFirst :
			pilot ? ci->qcPilotFirst :
			rush ? ci->qcRushFirst :
			swarm ? ci->qcSwarmFirst :
			sentry ? ci->qcSentryFirst :
			berserk ? ci->qcBerserkFirst :
			sight ? ci->qcSightFirst :
			orb ? ci->qcOrbFirst :
			totem ? ci->qcTotemFirst :
			acid ? ci->qcAcidFirst : ci->flamePoseModel ? ci->qcFlameFirst : ci->qcHookFirst;
		len = trap_FS_FOpenFile(va("models/players/%s/%s",rig->model,special), &file, FS_READ);
		if (!file) return;
		if (len > 0 && len < sizeof(text)) trap_FS_Read(text, len, file);
		trap_FS_FCloseFile(file);
		if (len <= 0 || len >= sizeof(text)) return;
		text[len] = '\0';
		cursor = text;
		for (int view=0; view<2; ++view) {
			int first = atoi(COM_Parse(&cursor));
			if (first == ci->qcPoseClips[view][10][QCPOSE_RAISE].first +
			             ci->qcPoseClips[view][10][QCPOSE_RAISE].count)
				specialFirst[view] = first;
		}
		if (clutch) {
			specialFirst[2] = atoi(COM_Parse(&cursor));
			if (!specialFirst[0] || !specialFirst[1] || specialFirst[2] != 4206 ||
			    strcmp(COM_Parse(&cursor),"clutch1"))
				memset(ci->qcClutchFirst,0,sizeof(ci->qcClutchFirst));
		}
		if (trail) {
			specialFirst[2] = atoi(COM_Parse(&cursor));
			if (!specialFirst[0] || !specialFirst[1] || specialFirst[2] != 4206 ||
			    strcmp(COM_Parse(&cursor),"trail1"))
				memset(ci->qcTrailFirst,0,sizeof(ci->qcTrailFirst));
		}
		if (pilot) {
			specialFirst[2] = atoi(COM_Parse(&cursor));
			if (!specialFirst[0] || !specialFirst[1] || specialFirst[2] <= 0 ||
			    specialFirst[2] > 65535 - 103 || strcmp(COM_Parse(&cursor),"pilot1"))
				memset(ci->qcPilotFirst,0,sizeof(ci->qcPilotFirst));
		}
		if (rush) {
			specialFirst[2] = atoi(COM_Parse(&cursor));
			if (!specialFirst[0] || !specialFirst[1] || specialFirst[2] <= 0 ||
			    specialFirst[2] > 65535 - 51 || strcmp(COM_Parse(&cursor),"rush1"))
				memset(ci->qcRushFirst,0,sizeof(ci->qcRushFirst));
		}
		if (berserk && (!specialFirst[0] || !specialFirst[1] || strcmp(COM_Parse(&cursor),"berserk1")))
			memset(ci->qcBerserkFirst,0,sizeof(ci->qcBerserkFirst));
		if (ci->flamePoseModel && specialFirst[0] && specialFirst[1])
			ci->qcFlameAnimated = !strcmp(COM_Parse(&cursor),"flame38");
		if (dual && specialFirst[0] && specialFirst[1] && !strcmp(COM_Parse(&cursor),"dual1")) {
			for (int view=0; view<2; ++view) {
				int next = specialFirst[view] + 11 * QC_DUAL_KEYS;
				for (int bank=0; bank<11; ++bank) for (int action=0; action<6; ++action) {
					int count = atoi(COM_Parse(&cursor));
					if (count < 1 || count > 256) return;
					ci->qcDualClips[view][bank][action].first = next;
					ci->qcDualClips[view][bank][action].count = count;
					next += count;
				}
			}
			ci->qcDualAnimated = qtrue;
		}
		if (ci->hasHookGripPose && specialFirst[0] && specialFirst[1])
			ci->qcHookAnimated = CG_RigHasFile(rig,"qc_hook_motion.cfg");
		if (acid && specialFirst[0] && specialFirst[1] && CG_RigHasFile(rig,"acid_head.iqm"))
			ci->qcAcidHead = trap_R_RegisterModel(va("models/players/%s/acid_head.iqm",rig->model));
	}
}

static void CG_ReadQCGripTicks(const cgChampionRig_t *rig, clientInfo_t *ci) {
	fileHandle_t file;
	char text[256], *cursor = text;
	int ticks[ARRAY_LEN(ci->qcGripTicks)];
	memset(ci->qcGripTicks, 0, sizeof(ci->qcGripTicks));
	for (int i=0; i<ARRAY_LEN(ticks); i++) ci->qcGripScale[i]=1;
	int len = trap_FS_FOpenFile(va("models/players/%s/qc_grips.cfg",rig->model), &file, FS_READ);
	if (!file) return;
	if (len > 0 && len < sizeof(text)) trap_FS_Read(text, len, file);
	trap_FS_FCloseFile(file);
	if (len <= 0 || len >= sizeof(text)) return;
	text[len] = '\0';
	for (int i=0; i<ARRAY_LEN(ticks); i++) {
		ticks[i] = atoi(COM_Parse(&cursor));
		if (ticks[i] < 2 || ticks[i] > 10000) return;
	}
	memcpy(ci->qcGripTicks,ticks,sizeof(ticks));
	if (!Q_stricmp(COM_Parse(&cursor),"scale")) {
		float scales[ARRAY_LEN(ticks)];
		for (int i=0; i<ARRAY_LEN(scales); i++) {
			scales[i] = atof(COM_Parse(&cursor));
			if (!(scales[i] > 0.1f && scales[i] <= 4.0f)) return;
		}
		memcpy(ci->qcGripScale,scales,sizeof(scales));
	}
}

/* Stock models with a pm skin, plus installed QC champion skins. */
static qboolean CG_IsKnownModel( const char *modelName ) {

	if ( cgs.qcActive ) {
		const cgChampionRig_t *rig = CG_FindChampionRig(modelName);
		if ( rig && CG_RigHasFile(rig, "head_pm.skin") )
			return qtrue;
	}

	if ( Q_stricmp(modelName, "anarki") &&
		 Q_stricmp(modelName, "biker") &&
		 Q_stricmp(modelName, "bitterman") &&
		 Q_stricmp(modelName, "bones") &&
		 Q_stricmp(modelName, "crash") &&
		 Q_stricmp(modelName, "doom") &&
		 Q_stricmp(modelName, "grunt") &&
		 Q_stricmp(modelName, "hunter") &&
		 Q_stricmp(modelName, "keel") &&
		 Q_stricmp(modelName, "klesk") &&
		 Q_stricmp(modelName, "lucy") &&
		 Q_stricmp(modelName, "major") &&
		 Q_stricmp(modelName, "mynx") &&
		 Q_stricmp(modelName, "orbb") &&
		 Q_stricmp(modelName, "ranger") &&
		 Q_stricmp(modelName, "razor") &&
		 Q_stricmp(modelName, "sarge") &&
		 Q_stricmp(modelName, "slash") &&
		 Q_stricmp(modelName, "sorlag") &&
		 Q_stricmp(modelName, "tankjr") &&
		 Q_stricmp(modelName, "uriel") &&
		 Q_stricmp(modelName, "visor") &&
		 Q_stricmp(modelName, "xaero") )
		return qfalse;
	else
		return qtrue;
}


/*
====================
CG_ColorFromString
====================
*/
static void CG_ColorFromChar( char v, vec3_t color ) {
	int val;

	val = v - '0';

	if ( val < 1 || val > 7 ) {
		VectorSet( color, 1.0f, 1.0f, 1.0f );
	} else {
		VectorClear( color );
		if ( val & 1 ) {
			color[0] = 1.0f;
		}
		if ( val & 2 ) {
			color[1] = 1.0f;
		}
		if ( val & 4 ) {
			color[2] = 1.0f;
		}
	}
}


static void CG_SetColorInfo( const char *color, clientInfo_t *info ) 
{
	VectorSet ( info->headColor, 1.0f, 1.0f, 1.0f );
	VectorSet ( info->bodyColor, 1.0f, 1.0f, 1.0f );
	VectorSet ( info->legsColor, 1.0f, 1.0f, 1.0f );
	
	if ( !color[0] )
		return;
	CG_ColorFromChar( color[0], info->headColor );
	
	if ( !color[1] )
		return;
	CG_ColorFromChar( color[1], info->bodyColor );

	if ( !color[2] )
		return;
	CG_ColorFromChar( color[2], info->legsColor );

	// override color1/color2 if specified
	if ( !color[3] )
		return;
	CG_ColorFromChar( color[3], info->color1 );

	if ( !color[4] )
		return;
	CG_ColorFromChar( color[4], info->color2 );
}


static const char *CG_GetTeamColors( const char *color, team_t team ) {
	static char str[6];

	Q_strncpyz( str, color, sizeof( str ) );

	switch ( team ) {
		case TEAM_RED:  replace1( '?', '1', str ); break;
		case TEAM_BLUE: replace1( '?', '4', str ); break;
		case TEAM_FREE: replace1( '?', '7', str ); break;
		default: break;
    }

	return str;
}


/*
===================
CG_LoadClientInfo

Load it now, taking the disk hits.
This will usually be deferred to a safe time
===================
*/
static void CG_LoadClientInfo( clientInfo_t *ci ) {
	const char	*dir;
	int			i, modelloaded;
	const char	*s;
	int			clientNum;
	char		teamname[MAX_QPATH + 1];
	char		vertexlit[MAX_CVAR_VALUE_STRING];

	teamname[0] = '\0';

	// disable vertexlight for colored skins
	trap_Cvar_VariableStringBuffer( "r_vertexlight", vertexlit, sizeof( vertexlit ) );
	if ( vertexlit[0] && vertexlit[0] != '0' ) {
		trap_Cvar_Set( "r_vertexlight", "0" );
	}

#ifdef MISSIONPACK
	if( cgs.gametype >= GT_TEAM) {
		if( ci->team == TEAM_BLUE ) {
			Q_strncpyz(teamname, cg_blueTeamName.string, MAX_QPATH );
		} else {
			Q_strncpyz(teamname, cg_redTeamName.string, MAX_QPATH );
		}
	}
	if( teamname[0] ) {
		strcat( teamname, "/" );
	}
#endif
	modelloaded = qtrue;
	if ( !CG_RegisterClientModelname( ci, ci->modelName, ci->skinName, ci->headModelName, ci->headSkinName, teamname ) ) {
		if ( cg_buildScript.integer ) {
			CG_Error( "CG_RegisterClientModelname( %s, %s, %s, %s %s ) failed", ci->modelName, ci->skinName, ci->headModelName, ci->headSkinName, teamname );
		}

		// fall back to default team name
		if( cgs.gametype >= GT_TEAM) {
			// keep skin name
			if( ci->team == TEAM_BLUE ) {
				Q_strncpyz(teamname, DEFAULT_BLUETEAM_NAME, sizeof(teamname) );
			} else {
				Q_strncpyz(teamname, DEFAULT_REDTEAM_NAME, sizeof(teamname) );
			}
			if ( !CG_RegisterClientModelname( ci, DEFAULT_MODEL, ci->skinName, DEFAULT_MODEL, ci->skinName, teamname ) ) {
				CG_Error( "DEFAULT_TEAM_MODEL / skin (%s/%s) failed to register", DEFAULT_MODEL, ci->skinName );
			}
		} else {
			if ( !CG_RegisterClientModelname( ci, DEFAULT_MODEL, "default", DEFAULT_MODEL, "default", teamname ) ) {
				CG_Error( "DEFAULT_MODEL (%s) failed to register", DEFAULT_MODEL );
			}
		}
		modelloaded = qfalse;
	}

	ci->newAnims = qfalse;
	if ( ci->torsoModel ) {
		orientation_t tag;
		// if the torso model has the "tag_flag"
		if ( trap_R_LerpTag( &tag, ci->torsoModel, 0, 0, 1, "tag_flag" ) ) {
			ci->newAnims = qtrue;
		}
	}

	// sounds
	dir = ci->modelName;

	for ( i = 0 ; i < MAX_CUSTOM_SOUNDS ; i++ ) {
		s = cg_customSoundNames[i];
		if ( !s ) {
			break;
		}
		ci->sounds[i] = 0;
		// if the model didn't load use the sounds of the default model
		if (modelloaded && (!cgs.qcActive || Q_stricmpn(dir, "iqm_", 4) ||
			trap_FS_FOpenFile(va("sound/player/%s/%s", dir, s + 1), NULL, FS_READ) > 0)) {
			ci->sounds[i] = trap_S_RegisterSound( va("sound/player/%s/%s", dir, s + 1), qfalse );
		}
		if ( !ci->sounds[i] ) {
			ci->sounds[i] = trap_S_RegisterSound( va("sound/player/%s/%s", DEFAULT_MODEL, s + 1), qfalse );
		}
	}

	ci->deferred = qfalse;

	// reset any existing players and bodies, because they might be in bad
	// frames for this new model
	clientNum = ci - cgs.clientinfo;
	for ( i = 0 ; i < MAX_GENTITIES ; i++ ) {
		if ( cg_entities[i].currentState.clientNum == clientNum
			&& cg_entities[i].currentState.eType == ET_PLAYER ) {
			CG_ResetPlayerEntity( &cg_entities[i] );
		}
	}

	// restore vertexlight mode
	if ( vertexlit[0] && vertexlit[0] != '0' ) {
		trap_Cvar_Set( "r_vertexlight", vertexlit );
	}
}


/*
======================
CG_CopyClientInfoModel
======================
*/
static void CG_CopyClientInfoModel( const clientInfo_t *from, clientInfo_t *to ) {
	VectorCopy( from->headOffset, to->headOffset );
	to->footsteps = from->footsteps;
	to->gender = from->gender;

	to->legsModel = from->legsModel;
	to->legsSkin = from->legsSkin;
	to->torsoModel = from->torsoModel;
	to->torsoSkin = from->torsoSkin;
	to->hasGripKickPoses = from->hasGripKickPoses;
	memcpy(to->qcGripTicks, from->qcGripTicks, sizeof(to->qcGripTicks));
	memcpy(to->qcGripScale, from->qcGripScale, sizeof(to->qcGripScale));
	memcpy(to->qcPoseModel, from->qcPoseModel, sizeof(to->qcPoseModel));
	to->sharedAirTracks = from->sharedAirTracks;
	to->connectedBody = from->connectedBody;
	memcpy(to->qcPoseClips, from->qcPoseClips, sizeof(to->qcPoseClips));
	memcpy(to->qcHookFirst, from->qcHookFirst, sizeof(to->qcHookFirst));
	memcpy(to->qcDualFirst, from->qcDualFirst, sizeof(to->qcDualFirst));
	memcpy(to->qcDualClips, from->qcDualClips, sizeof(to->qcDualClips));
	to->qcDualAnimated = from->qcDualAnimated;
	memcpy(to->qcFlameFirst, from->qcFlameFirst, sizeof(to->qcFlameFirst));
	to->qcFlameAnimated = from->qcFlameAnimated;
	memcpy(to->qcBerserkFirst,from->qcBerserkFirst,sizeof(to->qcBerserkFirst));
	memcpy(to->qcAcidFirst, from->qcAcidFirst, sizeof(to->qcAcidFirst));
	memcpy(to->qcTotemFirst, from->qcTotemFirst, sizeof(to->qcTotemFirst));
	memcpy(to->qcSentryFirst, from->qcSentryFirst, sizeof(to->qcSentryFirst));
	memcpy(to->qcSwarmFirst, from->qcSwarmFirst, sizeof(to->qcSwarmFirst));
	memcpy(to->qcInjectFirst, from->qcInjectFirst, sizeof(to->qcInjectFirst));
	memcpy(to->qcTrailFirst, from->qcTrailFirst, sizeof(to->qcTrailFirst));
	memcpy(to->qcClutchFirst, from->qcClutchFirst, sizeof(to->qcClutchFirst));
	memcpy(to->qcRushFirst, from->qcRushFirst, sizeof(to->qcRushFirst));
	memcpy(to->qcPilotFirst, from->qcPilotFirst, sizeof(to->qcPilotFirst));
	memcpy(to->qcOrbFirst, from->qcOrbFirst, sizeof(to->qcOrbFirst));
	memcpy(to->qcSightFirst, from->qcSightFirst, sizeof(to->qcSightFirst));
	to->qcHookAnimated = from->qcHookAnimated;
	to->qcAcidHead = from->qcAcidHead;
	to->qcGhostArms = from->qcGhostArms;
	to->headModel = from->headModel;
	to->headSkin = from->headSkin;
	to->modelIcon = from->modelIcon;
	to->modelHeightScale = from->modelHeightScale;
	to->cloakedWeapon = from->cloakedWeapon;
	to->visorIQM = from->visorIQM;
	to->visorDiagonalWalk = from->visorDiagonalWalk;
	to->rangerDiagonalGait = from->rangerDiagonalGait;
	to->rangerBackwardGait = from->rangerBackwardGait;
	to->galenaBackwardGait = from->galenaBackwardGait;
	to->galenaBackwardDiagonals = from->galenaBackwardDiagonals;
	to->galenaForwardGait = from->galenaForwardGait;
	to->galenaForwardDiagonals = from->galenaForwardDiagonals;
	to->galenaStrafeGait = from->galenaStrafeGait;
	to->cardinalRunGait = from->cardinalRunGait;
	to->cardinalBackGait = from->cardinalBackGait;
	to->backDiagonalRunGait = from->backDiagonalRunGait;
	to->forwardDiagonalRunGait = from->forwardDiagonalRunGait;
	to->galenaStraightBackGait = from->galenaStraightBackGait;

	to->newAnims = from->newAnims;
	to->coloredSkin = from->coloredSkin;

	memcpy( to->animations, from->animations, sizeof( to->animations ) );
	memcpy( to->sounds, from->sounds, sizeof( to->sounds ) );
}


/*
======================
CG_ScanForExistingClientInfo
======================
*/
static qboolean CG_ScanForExistingClientInfo( clientInfo_t *ci ) {
	int		i;
	clientInfo_t	*match;

	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		match = &cgs.clientinfo[ i ];
		if ( !match->infoValid ) {
			continue;
		}
		if ( match->deferred ) {
			continue;
		}
		if ( !Q_stricmp( ci->modelName, match->modelName )
			&& !Q_stricmp( ci->skinName, match->skinName )
			&& !Q_stricmp( ci->headModelName, match->headModelName )
			&& !Q_stricmp( ci->headSkinName, match->headSkinName ) 
			//&& !Q_stricmp( ci->blueTeam, match->blueTeam ) 
			//&& !Q_stricmp( ci->redTeam, match->redTeam )
			&& (cgs.gametype < GT_TEAM || ci->team == match->team) ) {
			// this clientinfo is identical, so use it's handles

			ci->deferred = qfalse;

			CG_CopyClientInfoModel( match, ci );

			return qtrue;
		}
	}

	// nothing matches, so defer the load
	return qfalse;
}


/*
======================
CG_SetDeferredClientInfo

We aren't going to load it now, so grab some other
client's info to use until we have some spare time.
======================
*/
static void CG_SetDeferredClientInfo( clientInfo_t *ci ) {
	int		i;
	clientInfo_t	*match;

	// if someone else is already the same models and skins we
	// can just load the client info
	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		match = &cgs.clientinfo[ i ];
		if ( !match->infoValid || match->deferred ) {
			continue;
		}
		if ( Q_stricmp( ci->skinName, match->skinName ) ||
			 Q_stricmp( ci->modelName, match->modelName ) ||
//			 Q_stricmp( ci->headModelName, match->headModelName ) ||
//			 Q_stricmp( ci->headSkinName, match->headSkinName ) ||
			 (cgs.gametype >= GT_TEAM && ci->team != match->team) ) {
			continue;
		}
		// just load the real info cause it uses the same models and skins
		CG_LoadClientInfo( ci );
		return;
	}

	// if we are in teamplay, only grab a model if the skin is correct
	if ( cgs.gametype >= GT_TEAM ) {
		for ( i = 0 ; i < cgs.maxclients ; i++ ) {
			match = &cgs.clientinfo[ i ];
			if ( !match->infoValid || match->deferred ) {
				continue;
			}
			if ( Q_stricmp( ci->skinName, match->skinName ) ||
				(cgs.gametype >= GT_TEAM && ci->team != match->team) ) {
				continue;
			}
			ci->deferred = qtrue;
			CG_CopyClientInfoModel( match, ci );
			return;
		}
		// load the full model, because we don't ever want to show
		// an improper team skin.  This will cause a hitch for the first
		// player, when the second enters.  Combat shouldn't be going on
		// yet, so it shouldn't matter
		CG_LoadClientInfo( ci );
		return;
	}

	// find the first valid clientinfo and grab its stuff
	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		match = &cgs.clientinfo[ i ];
		if ( !match->infoValid ) {
			continue;
		}

		ci->deferred = qtrue;
		CG_CopyClientInfoModel( match, ci );
		return;
	}

	// we should never get here...
	CG_Printf( "CG_SetDeferredClientInfo: no valid clients!\n" );

	CG_LoadClientInfo( ci );
}


// Keep the champion and its animations. Only the viewing client's choice of
// skin depends on whether this player is a teammate or an opponent.
static qboolean CG_SelectQCViewerSkin( clientInfo_t *info, const char *source, team_t myTeam,
		qboolean applyBright, qboolean setColor, char *model, int modelSize, char *skin, int skinSize ) {
	const char *slash, *choice, *forcedModel;
	const char *legacyModel, *legacyColors;
	char *suffix;
	const cgChampionRig_t *rig;
	// A free camera has no allegiance. Give it a stable blue-team / red-enemy
	// palette until it follows someone or the viewer joins a team.
	team_t paletteTeam = myTeam == TEAM_SPECTATOR ? TEAM_BLUE : myTeam;
	qboolean teammate = cgs.gametype >= GT_TEAM && paletteTeam == info->team;
	const char *legacyMode = teammate ? cg_qcTeamBright.string : cg_qcEnemyBright.string;
	Q_strncpyz(model, source, modelSize);
	suffix = strchr(model, '/');
	if ( suffix ) *suffix++ = '\0';
	rig = CG_FindChampionRig(model);
	if ( !rig ) return qfalse;
	Q_strncpyz(skin, suffix && *suffix ? suffix : "default", skinSize);
	if (!Q_stricmp(skin, "sport")) Q_strncpyz(skin, "default", skinSize);
	if ( !applyBright ) return qtrue;

	choice = teammate ? cg_forceTeamSkin.string : cg_forceEnemySkin.string;
	forcedModel = teammate ? cg_forceTeamModel.string : cg_forceEnemyModel.string;
	if ( !*choice && (slash = strchr(forcedModel, '/')) != NULL ) choice = slash + 1;
	if ( !Q_stricmp(choice, "default") || !Q_stricmp(choice, "sport") ) return qtrue;
	if ( !*choice && !strcmp(legacyMode, "0") ) return qtrue;
	if ( !*choice && !strcmp(legacyMode, "1") ) choice = "bright";
	// Old configs can request the champion's pm skin with palette indices.
	legacyModel = teammate ? cg_teamModel.string : cg_enemyModel.string;
	if ( !*choice && !*forcedModel && !Q_stricmp(legacyModel, PM_SKIN) ) {
		if ( CG_RigHasFile(rig, "head_pm.skin") ) {
			Q_strncpyz(skin, PM_SKIN, skinSize);
			if ( setColor ) {
				legacyColors = teammate ? cg_teamColors.string : cg_enemyColors.string;
				CG_SetColorInfo(CG_GetTeamColors(*legacyColors ? legacyColors : "???", info->team), info);
				info->coloredSkin = qtrue;
			}
		}
		return qtrue;
	}
	if ( !Q_stricmp(choice, "bright") || !Q_stricmp(choice, PM_SKIN) || !Q_stricmp(choice, "fullbright") ) {
		const char *outfit = !Q_stricmp(choice, PM_SKIN) ? "bright" : choice;
		if ( CG_RigHasFile(rig, va("head_%s.skin", outfit)) ) {
			Q_strncpyz(skin, outfit, skinSize);
			info->coloredSkin = qtrue;
			info->qcBrightSide = teammate ? QC_BRIGHT_TEAM : QC_BRIGHT_ENEMY;
		}
	}
	return qtrue;
}

static void CG_SetSkinAndModel( clientInfo_t *newInfo,
		clientInfo_t *curInfo,
		const char *infomodel,
		qboolean allowNativeModel,
		int clientNum, int myClientNum,
		team_t myTeam, qboolean setColor,
		char *modelName, int modelNameSize,
		char *skinName, int skinNameSize ) 
{
	char modelStr[ MAX_QPATH ];
	char newSkin[ MAX_QPATH ];
	char *skin, *slash;
	qboolean	pm_model;
	team_t		team;
	const char	*colors;
	
	team = newInfo->team;
	pm_model = ( Q_stricmp( cg_enemyModel.string, PM_SKIN ) == 0 ) ? qtrue : qfalse;

	// retail 0x1003e133/0x1003e347: a server model (head) override turns off
	// the client's own forced models (heads); the override itself reaches
	// the client through the player's configstring
	if ( ( setColor ? cgs.playerModelOverride[0] : cgs.playerHeadModelOverride[0] ) ) {
		Q_strncpyz( modelName, infomodel, modelNameSize );
		slash = strchr( modelName, '/' );
		if ( !slash ) {
			Q_strncpyz( skinName, "default", skinNameSize );
		} else {
			Q_strncpyz( skinName, slash + 1, skinNameSize );
			*slash = '\0';
		}
		return;
	}

	if ( cgs.qcActive && CG_SelectQCViewerSkin(newInfo, infomodel, myTeam,
			team != TEAM_SPECTATOR && clientNum != myClientNum &&
				(myTeam != TEAM_SPECTATOR || cgs.gametype >= GT_TEAM),
			setColor, modelName, modelNameSize, skinName, skinNameSize) ) return;

	if ( cg_forceModel.integer || cg_enemyModel.string[0] || cg_teamModel.string[0] )
	{
		if ( cgs.gametype >= GT_TEAM )
		{
			// enemy model
			if ( cg_enemyModel.string[0] && team != myTeam && team != TEAM_SPECTATOR ) {
				if ( pm_model )
					Q_strncpyz( modelName, infomodel, modelNameSize );
				else
					Q_strncpyz( modelName, cg_enemyModel.string, modelNameSize );

				skin = strchr( modelName, '/' );
				// force skin
				strcpy( newSkin, PM_SKIN );
				if ( skin )
					*skin = '\0';

				if ( pm_model && !CG_IsKnownModel( modelName ) ) {
					// revert to default model if specified skin is not known
					Q_strncpyz( modelName, "sarge", modelNameSize );
				}
				Q_strncpyz( skinName, newSkin, skinNameSize );

				if ( setColor ) {
					if ( cg_enemyColors.string[0] && myTeam != TEAM_SPECTATOR ) // free-fly?
						colors = CG_GetTeamColors( cg_enemyColors.string, newInfo->team );
					else
						colors = CG_GetTeamColors( "???", newInfo->team );

					CG_SetColorInfo( colors, newInfo );
					newInfo->coloredSkin = qtrue;
				}

			} else if ( cg_teamModel.string[0] && team == myTeam && team != TEAM_SPECTATOR && clientNum != myClientNum ) {
				// teammodel
				pm_model = ( Q_stricmp( cg_teamModel.string, PM_SKIN ) == 0 ) ? qtrue : qfalse;

				if ( pm_model )
					Q_strncpyz( modelName, infomodel, modelNameSize );
				else
					Q_strncpyz( modelName, cg_teamModel.string, modelNameSize );

				skin = strchr( modelName, '/' );
				// force skin
				strcpy( newSkin, PM_SKIN );
				if ( skin )
					*skin = '\0';

				if ( pm_model && !CG_IsKnownModel( modelName ) ) {
					// revert to default model if specified skin is not known
					Q_strncpyz( modelName, "sarge", modelNameSize );
				}
				Q_strncpyz( skinName, newSkin, skinNameSize );

				if ( setColor ) {
					if ( cg_teamColors.string[0] && myTeam != TEAM_SPECTATOR ) // free-fly?
						colors = CG_GetTeamColors( cg_teamColors.string, newInfo->team );
					else
						colors = CG_GetTeamColors( "???", newInfo->team );

					CG_SetColorInfo( colors, newInfo );
					newInfo->coloredSkin = qtrue;
				}

			} else {
				// forcemodel etc.
				if ( cg_forceModel.integer ) {

					trap_Cvar_VariableStringBuffer( "model", modelStr, sizeof( modelStr ) );
					if ( ( skin = strchr( modelStr, '/' ) ) == NULL) {
						skin = "default";
					} else {
						*skin++ = '\0';
					}

					Q_strncpyz( skinName, skin, skinNameSize );
					Q_strncpyz( modelName, modelStr, modelNameSize );

				} else {
					Q_strncpyz( modelName, infomodel, modelNameSize );
					slash = strchr( modelName, '/' );
					if ( !slash ) {
						Q_strncpyz( skinName, "default", skinNameSize );
					} else {
						Q_strncpyz( skinName, slash + 1, skinNameSize );
						*slash = '\0';
					}
				}
			}
		} else { // not team game

			if ( pm_model && myClientNum != clientNum ) {
				Q_strncpyz( modelName, infomodel, modelNameSize );

				// strip skin name from model name
				slash = strchr( modelName, '/' );
				if ( !slash ) {
					Q_strncpyz( skinName, PM_SKIN, skinNameSize );
				} else {
					Q_strncpyz( skinName, PM_SKIN, skinNameSize );
					*slash = '\0';
				}

				if ( !CG_IsKnownModel( modelName ) )
					Q_strncpyz( modelName, "sarge", modelNameSize );

				if ( setColor ) {
					colors = CG_GetTeamColors( cg_enemyColors.string, newInfo->team );
					CG_SetColorInfo( colors, newInfo );
					newInfo->coloredSkin = qtrue;
				}

			} else if ( cg_enemyModel.string[0] && myClientNum != clientNum && !allowNativeModel ) {

				Q_strncpyz( modelName, cg_enemyModel.string, modelNameSize );

				slash = strchr( modelName, '/' );
				if ( !slash ) {
					Q_strncpyz( skinName, PM_SKIN, skinNameSize );
				} else {
					Q_strncpyz( skinName, slash + 1, skinNameSize );
					*slash = '\0';
				}

				if ( setColor ) {
					colors = CG_GetTeamColors( cg_enemyColors.string, newInfo->team );
					CG_SetColorInfo( colors, newInfo );
					newInfo->coloredSkin = qtrue;
				}
			} else { // forcemodel, etc.
				if ( cg_forceModel.integer ) {

					trap_Cvar_VariableStringBuffer( "model", modelStr, sizeof( modelStr ) );
					if ( ( skin = strchr( modelStr, '/' ) ) == NULL ) {
						skin = "default";
					} else {
						*skin++ = '\0';
					}

					Q_strncpyz( skinName, skin, skinNameSize );
					Q_strncpyz( modelName, modelStr, modelNameSize );
				} else {
					Q_strncpyz( modelName, infomodel, modelNameSize );
						slash = strchr( modelName, '/' );
					if ( !slash ) {
						// modelName didn not include a skin name
						Q_strncpyz( skinName, "default", skinNameSize );
					} else {
						Q_strncpyz( skinName, slash + 1, skinNameSize );
						// truncate modelName
						*slash = '\0';
					}
				}
			}
		}
	}
	else // !cg_forcemodel && !cg_enemyModel && !cg_teamModel
	{
		Q_strncpyz( modelName, infomodel, modelNameSize );
		slash = strchr( modelName, '/' );
		if ( !slash ) {
			// modelName didn not include a skin name
			Q_strncpyz( skinName, "default", skinNameSize );
		} else {
			Q_strncpyz( skinName, slash + 1, skinNameSize );
			// truncate modelName
			*slash = '\0';
		}
	}
}


/*
======================
CG_NewClientInfo
======================
*/
static vmCvar_t localPalette;
static qboolean useLocalPalette;

static qboolean CG_IsPaletteSkin(const char *skin) {
	return !Q_stricmp(skin, "color") ||
		!Q_stricmp(skin, "bright") || !Q_stricmp(skin, "fullbright");
}

static void CG_ApplyChampionRig( clientInfo_t *ci ) {
	const cgChampionRig_t *rig = CG_FindChampionRig(ci->modelName);
	if ( !rig || !CG_RigHasFile(rig, rig->marker) )
		return;
	if ( Q_stricmp(ci->skinName, "default") && !CG_IsPaletteSkin(ci->skinName) &&
		(Q_stricmp(ci->skinName, PM_SKIN) || !CG_RigHasFile(rig, "head_pm.skin")) )
		return;

	if ( rig->releaseUpper && (!Q_stricmp(rig->champion, "qc_anarki") || CG_RigHasFile(rig, "upper_release.iqm")) )
		*rig->releaseUpper = trap_R_RegisterModel(va("models/players/%s/upper_release.iqm", rig->model));

	ci->ghostPoseModel = !Q_stricmp(rig->champion, "qc_nyx");
	ci->grenadePoseModel = !Q_stricmp(rig->champion, "qc_keel");
	ci->flamePoseModel = !Q_stricmp(rig->champion, "qc_death_knight");
	ci->pilotPoseModel = !Q_stricmp(rig->champion, "qc_strogg");
	ci->pilotKneelModel = ci->pilotPoseModel && CG_RigHasFile(rig, "pilot_kneel.cfg");
	ci->hasGripKickPoses = CG_RigHasFile(rig, "grip_kick_218.cfg");
	ci->sharedAirTracks = CG_RigHasFile(rig, "shared_air.cfg");
	ci->connectedBody = CG_RigHasFile(rig, "connected_body.cfg");
	ci->hasHookGripPose = !Q_stricmp(rig->champion,"qc_athena") && CG_RigHasFile(rig,"hook_grip_215.cfg");
	if (ci->hasGripKickPoses) {
		CG_ReadQCGripTicks(rig, ci);
		CG_ReadQCPoseClips(rig, ci);
	}
	ci->sentryPoseModel = !Q_stricmp(rig->champion, "qc_eisen");
	ci->totemPoseModel = !Q_stricmp(rig->champion, "qc_galena");
	ci->acidPoseModel = !Q_stricmp(rig->champion, "qc_sorlag");
	ci->trailPoseModel = !Q_stricmp(rig->champion, "qc_slash");
	ci->rushPoseModel = !Q_stricmp(rig->champion, "qc_scalebearer");
	ci->sightPoseModel = !Q_stricmp(rig->champion, "qc_visor");

	if ( ci->flamePoseModel ) CG_RegisterFlameSword(rig);

	if ( !Q_stricmp(rig->champion, "qc_athena") ) {
		cgs.media.athenaHook = trap_R_RegisterModel("models/players/iqm_atw_rig/hook.iqm");
		cgs.media.athenaActiveLegs = trap_R_RegisterModel("models/players/iqm_atw_rig/lower_active.iqm");
		if ( CG_RigHasFile(rig, "upper_hook.iqm") )
			cgs.media.athenaHookUpper = trap_R_RegisterModel("models/players/iqm_atw_rig/upper_hook.iqm");
	}
	if ( ci->pilotPoseModel )
		cgs.media.peekerOptic = trap_R_RegisterShaderNoMip("gfx/afterlive/peeker_optic.tga");
	if ( !Q_stricmp(ci->headModelName, ci->modelName) )
		Q_strncpyz(ci->headModelName, rig->model, sizeof(ci->headModelName));
	Q_strncpyz(ci->modelName, rig->model, sizeof(ci->modelName));
}

team_t CG_ViewerTeam( void ) {
	if ( cg.snap ) {
		if ( cg.snap->ps.pm_flags & PMF_FOLLOW )
			return cgs.clientinfo[cg.snap->ps.clientNum].team;
		return (team_t)cg.snap->ps.persistant[PERS_TEAM];
	}
	// Client models are first registered before the first snapshot arrives.
	const char *team = Info_ValueForKey(CG_ConfigString(CS_PLAYERS + cg.clientNum), "t");
	return *team ? (team_t)atoi(team) : TEAM_SPECTATOR;
}

void CG_NewClientInfo( int clientNum ) {
	clientInfo_t *ci;
	clientInfo_t newInfo;
	const char	*configstring;
	const char	*v;

	// for colored skins
	qboolean	allowNativeModel;
	int			can_defer;
	int			myClientNum;
	team_t		myTeam;
	team_t		team;
	int			len;

	ci = &cgs.clientinfo[clientNum];

	configstring = CG_ConfigString( clientNum + CS_PLAYERS );
	if ( !configstring[0] ) {
		memset( ci, 0, sizeof( *ci ) );
		return;	// player just left
	}

	if ( cgs.qcActive ) {
		myClientNum = cg.snap ? cg.snap->ps.clientNum : cg.clientNum;
		myTeam = CG_ViewerTeam();
	} else if ( cg.snap ) {
		myClientNum = cg.snap->ps.clientNum;
		myTeam = cgs.clientinfo[ myClientNum ].team;
	} else {
		myClientNum = cg.clientNum;
		myTeam = TEAM_SPECTATOR;
	}

	// "join" team if spectating
	if ( !cgs.qcActive && myTeam == TEAM_SPECTATOR && cg.snap ) {
		myTeam = cg.snap->ps.persistant[ PERS_TEAM ];
	}

	allowNativeModel = qfalse;
	if ( cgs.gametype < GT_TEAM ) {
		if ( !cg.snap || ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_FREE && cg.snap->ps.clientNum == clientNum ) ) {
			if ( cg.demoPlayback || ( cg.snap && cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
				allowNativeModel = qtrue;
			}
		}
	}

	// build into a temp buffer so the defer checks can use
	// the old value
	memset( &newInfo, 0, sizeof( newInfo ) );

	// isolate the player's name
	v = Info_ValueForKey( configstring, "n" );
	Q_strncpyz( newInfo.name, v, sizeof( newInfo.name ) );

	// team
	v = Info_ValueForKey( configstring, "t" );
	team = atoi( v );
	if ( (unsigned) team > TEAM_NUM_TEAMS ) {
		team = TEAM_SPECTATOR;
	}
	newInfo.team = team;

	// colors
	v = Info_ValueForKey( configstring, "c1" );
	CG_ColorFromChar( v[0], newInfo.color1 );

	v = Info_ValueForKey( configstring, "c2" );
	CG_ColorFromChar( v[0], newInfo.color2 );

	VectorSet( newInfo.headColor, 1.0, 1.0, 1.0 );
	VectorSet( newInfo.bodyColor, 1.0, 1.0, 1.0 );
	VectorSet( newInfo.legsColor, 1.0, 1.0, 1.0 );

	// bot skill
	v = Info_ValueForKey( configstring, "skill" );
	newInfo.botSkill = atoi( v );

	// handicap
	v = Info_ValueForKey( configstring, "hc" );
	newInfo.handicap = atoi( v );

	// wins
	v = Info_ValueForKey( configstring, "w" );
	newInfo.wins = atoi( v );

	// losses
	v = Info_ValueForKey( configstring, "l" );
	newInfo.losses = atoi( v );

	// spectator-only flag and queue position (retail 0x1003e9f2/0x1003ea0b)
	v = Info_ValueForKey( configstring, "so" );
	newInfo.spectatorOnly = atoi( v );
	v = Info_ValueForKey( configstring, "pq" );
	newInfo.playerQueue = atoi( v );

	// always apply team colors [4] and [5] if specified, this will work in non-team games too
	if ( cg_teamColors.string[0] && team != TEAM_SPECTATOR ) {
		if ( allowNativeModel || ( ( team == TEAM_RED || team == TEAM_BLUE ) && team == myTeam && ( clientNum != myClientNum || cg.demoPlayback ) ) ) {
			v = CG_GetTeamColors( cg_teamColors.string, team );
			len = strlen( v );
			if ( len >= 4 )
				CG_ColorFromChar( v[3], newInfo.color1 );
			if ( len >= 5 )
				CG_ColorFromChar( v[4], newInfo.color2 );
		}
	}

	// team task
	v = Info_ValueForKey( configstring, "tt" );
	newInfo.teamTask = atoi(v);

	// team leader
	v = Info_ValueForKey( configstring, "tl" );
	newInfo.teamLeader = atoi(v);

	// model
	v = Info_ValueForKey( configstring, "model" );
	CG_SetSkinAndModel( &newInfo, ci, v, allowNativeModel, clientNum, myClientNum, myTeam, qtrue, 
		newInfo.modelName, sizeof( newInfo.modelName ),	newInfo.skinName, sizeof( newInfo.skinName ) );

	// head model; without g_allowCustomHeadmodels the head follows the body
	// model (retail 0x1003eb38)
	v = Info_ValueForKey( configstring, cgs.allowCustomHeadmodels ? "hmodel" : "model" );
	CG_SetSkinAndModel( &newInfo, ci, v, allowNativeModel, clientNum, myClientNum, myTeam, qfalse, 
		newInfo.headModelName, sizeof( newInfo.headModelName ),	newInfo.headSkinName, sizeof( newInfo.headSkinName ) );

	if (clientNum == cg.clientNum) {
		useLocalPalette = !cg.demoPlayback && CG_IsPaletteSkin(newInfo.skinName) &&
			!Q_stricmp(newInfo.headModelName, newInfo.modelName) &&
			!Q_stricmp(newInfo.headSkinName, newInfo.skinName) &&
			atoi(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "g_afterliveClasses")) &&
			newInfo.modelName[0] && strspn(newInfo.modelName, "abcdefghijklmnopqrstuvwxyz0123456789_") == strlen(newInfo.modelName);
		if (useLocalPalette) {
			const cgChampionRig_t *rig = CG_FindChampionRig(newInfo.modelName);
			trap_Cvar_Register(&localPalette, va("al_palette_%s", rig ? rig->champion : newInfo.modelName), "", 0);
		}
	}
	if ( cgs.qcActive )
		CG_ApplyChampionRig(&newInfo);

	// allow deferred load at some conditions
	can_defer = cg_deferPlayers.integer == 2 || ( cg_deferPlayers.integer == 1 && myTeam != TEAM_SPECTATOR && team == TEAM_SPECTATOR );
	if (cgs.qcActive && clientNum == cg.clientNum) can_defer = qfalse;

	// scan for an existing clientinfo that matches this modelname
	// so we can avoid loading checks if possible
	if ( !CG_ScanForExistingClientInfo( &newInfo ) ) {
		qboolean	forceDefer;

		forceDefer = trap_MemoryRemaining() < 4000000;

		// if we are defering loads, just have it pick the first valid
		if ( forceDefer || (can_defer && !cg_buildScript.integer && !cg.loading) )  {
			// keep whatever they had if it won't violate team skins
			CG_SetDeferredClientInfo( &newInfo );
			// if we are low on memory, leave them with this model
			if ( forceDefer ) {
				CG_Printf( "Memory is low. Using deferred model.\n" );
				newInfo.deferred = qfalse;
			}
		} else {
			CG_LoadClientInfo( &newInfo );
		}
	}

	// replace whatever was there with the new one
	newInfo.infoValid = qtrue;
	*ci = newInfo;
}


/*
======================
CG_LoadDeferredPlayers

Called each frame when a player is dead
and the scoreboard is up
so deferred players can be loaded
======================
*/
void CG_LoadDeferredPlayers( void ) {
	int		i;
	clientInfo_t	*ci;

	// scan for a deferred player to load
	for ( i = 0, ci = cgs.clientinfo ; i < cgs.maxclients ; i++, ci++ ) {
		if ( ci->infoValid && ci->deferred ) {
			// if we are low on memory, leave it deferred
			if ( trap_MemoryRemaining() < 4000000 ) {
				CG_Printf( "Memory is low.  Using deferred model.\n" );
				ci->deferred = qfalse;
				continue;
			}
			CG_LoadClientInfo( ci );
//			break;
		}
	}
}

/*
=============================================================================

PLAYER ANGLES

=============================================================================
*/

/*
==================
CG_SwingAngles
==================
*/
static void CG_SwingAngles( float destination, float swingTolerance, float clampTolerance,
					float speed, float *angle, qboolean *swinging ) {
	float	swing;
	float	move;
	float	scale;

	if ( !*swinging ) {
		// see if a swing should be started
		swing = AngleSubtract( *angle, destination );
		if ( swing > swingTolerance || swing < -swingTolerance ) {
			*swinging = qtrue;
		}
	}

	if ( !*swinging ) {
		return;
	}
	
	// modify the speed depending on the delta
	// so it doesn't seem so linear
	swing = AngleSubtract( destination, *angle );
	scale = fabs( swing );
	if ( scale < swingTolerance * 0.5 ) {
		scale = 0.5;
	} else if ( scale < swingTolerance ) {
		scale = 1.0;
	} else {
		scale = 2.0;
	}

	// swing towards the destination angle
	if ( swing >= 0 ) {
		move = cg.frametime * scale * speed;
		if ( move >= swing ) {
			move = swing;
			*swinging = qfalse;
		}
		*angle = AngleMod( *angle + move );
	} else {
		move = cg.frametime * scale * -speed;
		if ( move <= swing ) {
			move = swing;
			*swinging = qfalse;
		}
		*angle = AngleMod( *angle + move );
	}

	// clamp to no more than tolerance
	swing = AngleSubtract( destination, *angle );
	if ( swing > clampTolerance ) {
		*angle = AngleMod( destination - (clampTolerance - 1) );
	} else if ( swing < -clampTolerance ) {
		*angle = AngleMod( destination + (clampTolerance - 1) );
	}
}


/*
=================
CG_AddPainTwitch
=================
*/
static void CG_AddPainTwitch( centity_t *cent, vec3_t torsoAngles ) {
	int		t;
	float	f;

	t = cg.time - cent->pe.painTime;
	if ( t >= PAIN_TWITCH_TIME ) {
		return;
	}

	f = 1.0 - (float)t / PAIN_TWITCH_TIME;

	if ( cent->pe.painDirection ) {
		torsoAngles[ROLL] += 20 * f;
	} else {
		torsoAngles[ROLL] -= 20 * f;
	}
}


/*
===============
CG_PlayerAngles

Handles seperate torso motion

  legs pivot based on direction of movement

  head always looks exactly at cent->lerpAngles

  if motion < 20 degrees, show in head only
  if < 45 degrees, also show in torso
===============
*/
static qboolean CG_GalenaBackwardGait( const clientInfo_t *ci ) {
	return ci->galenaBackwardGait && !Q_stricmp(ci->modelName, "iqm_gaw_rig");
}

static void CG_PlayerAngles( centity_t *cent, vec3_t legs[3], vec3_t torso[3], vec3_t head[3],
		const contactGait_t *gait ) {
	vec3_t		legsAngles, torsoAngles, headAngles;
	float		dest;
	static	int	movementOffsets[8] = { 0, 22, 45, -22, 0, 22, -45, -22 };
	vec3_t		velocity;
	float		speed;
	int			dir, clientNum;
clientInfo_t	*ci = NULL;

	VectorCopy( cent->lerpAngles, headAngles );
	headAngles[YAW] = AngleMod( headAngles[YAW] );
	VectorClear( legsAngles );
	VectorClear( torsoAngles );

	// --------- yaw -------------

	// allow yaw to drift a bit
	// retail 0x1003f3d3: only TORSO_STAND over LEGS_IDLE stands still
	if ( ( cent->currentState.legsAnim & ~ANIM_TOGGLEBIT ) != LEGS_IDLE
		|| (cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT) != TORSO_STAND ) {
		// if not standing still, always point all in the same direction
		cent->pe.torso.yawing = qtrue;	// always center
		cent->pe.torso.pitching = qtrue;	// always center
		cent->pe.legs.yawing = qtrue;	// always center
	}

	// adjust legs for movement dir
	if ( cent->currentState.eFlags & EF_DEAD ) {
		// don't let dead bodies twitch
		dir = 0;
	} else {
		dir = cent->currentState.angles2[YAW];
		if ( dir < 0 || dir > 7 ) {
			CG_Error( "Bad player movement angle" );
		}
	}
	legsAngles[YAW] = headAngles[YAW] + movementOffsets[ dir ];
	torsoAngles[YAW] = headAngles[YAW] + 0.25 * movementOffsets[ dir ];

	// torso
	CG_SwingAngles( torsoAngles[YAW], 25, 90, cg_swingSpeed.value, &cent->pe.torso.yawAngle, &cent->pe.torso.yawing );
	CG_SwingAngles( legsAngles[YAW], 40, 90, cg_swingSpeed.value, &cent->pe.legs.yawAngle, &cent->pe.legs.yawing );

	torsoAngles[YAW] = cent->pe.torso.yawAngle;
	legsAngles[YAW] = cent->pe.legs.yawAngle;
	if ( gait && gait->anim ) {
		legsAngles[YAW] = gait->yaw;
	}


	// --------- pitch -------------

	// only show a fraction of the pitch angle in the torso
	if ( headAngles[PITCH] > 180 ) {
		dest = (-360 + headAngles[PITCH]) * 0.75f;
	} else {
		dest = headAngles[PITCH] * 0.75f;
	}
	CG_SwingAngles( dest, 15, 30, 0.1f, &cent->pe.torso.pitchAngle, &cent->pe.torso.pitching );
	torsoAngles[PITCH] = cent->pe.torso.pitchAngle;

	//
	clientNum = cent->currentState.clientNum;
	if ( clientNum >= 0 && clientNum < MAX_CLIENTS ) {
		ci = &cgs.clientinfo[ clientNum ];
		if ( ci->fixedtorso ) {
			torsoAngles[PITCH] = 0.0f;
		}
	}

	// --------- roll -------------


	// lean towards the direction of travel: retail 0x1003f5d4 scales the
	// lean by cg_playerLean, and a frozen player does not lean
	VectorCopy( cent->currentState.pos.trDelta, velocity );
	speed = VectorNormalize( velocity ) * cg_playerLean.value;
	if ( cent->currentState.powerups & ( 1 << PW_FROZEN ) ) {
		speed = 0;
	}
	// The retargeted Galena clip already fixes the loaded sole to the floor.
	if ( speed && !(gait && gait->anim && ci && (gait->cardinal || CG_GalenaBackwardGait(ci))) ) {
		vec3_t	axis[3];
		float	side;

		speed *= 0.05f;

		AnglesToAxis( legsAngles, axis );
		side = speed * DotProduct( velocity, axis[1] );
		legsAngles[ROLL] -= side;

		side = speed * DotProduct( velocity, axis[0] );
		legsAngles[PITCH] += side;
	}

	//
	clientNum = cent->currentState.clientNum;
	if ( clientNum >= 0 && clientNum < MAX_CLIENTS ) {
		ci = &cgs.clientinfo[ clientNum ];
		if ( ci->fixedlegs ) {
			legsAngles[YAW] = torsoAngles[YAW];
			legsAngles[PITCH] = 0.0f;
			legsAngles[ROLL] = 0.0f;
		}
	}

	// pain twitch
	CG_AddPainTwitch( cent, torsoAngles );

	// pull the angles back out of the hierarchial chain
	AnglesSubtract( headAngles, torsoAngles, headAngles );
	AnglesSubtract( torsoAngles, legsAngles, torsoAngles );
	AnglesToAxis( legsAngles, legs );
	AnglesToAxis( torsoAngles, torso );
	AnglesToAxis( headAngles, head );
}


//==========================================================================

/*
===============
CG_HasteTrail
===============
*/
static void CG_HasteTrail( centity_t *cent ) {
	localEntity_t	*smoke;
	vec3_t			origin;
	int				anim;

	if ( cent->trailTime > cg.time ) {
		return;
	}
	anim = cent->pe.legs.animationNumber & ~ANIM_TOGGLEBIT;
	if ( anim != LEGS_RUN && anim != LEGS_BACK ) {
		return;
	}

	cent->trailTime += 100;
	if ( cent->trailTime < cg.time ) {
		cent->trailTime = cg.time;
	}

	// retail 0x1003fa36: cg_smokeRadius_haste, and zero is no puff
	if ( cg_smokeRadius_haste.value == 0.0f ) {
		return;
	}

	VectorCopy( cent->lerpOrigin, origin );
	origin[2] -= 16;

	smoke = CG_SmokePuff( origin, vec3_origin,
				  cg_smokeRadius_haste.value,
				  1, 1, 1, 1,
				  500,
				  cg.time,
				  0,
				  0,
				  cgs.media.hastePuffShader );

	// use the optimized local entity add
	smoke->leType = LE_SCALE_FADE;
}

/*
===============
CG_FlightTrail

Retail 0x1003f8c0, from the flight branch of the powerup effects
(0x1004084c): a puff every 100 ms, cg_smokeRadius_flight wide and a second
long, under the first-person viewer and over anyone seen from outside.
===============
*/
static void CG_FlightTrail( centity_t *cent ) {
	localEntity_t	*smoke;
	vec3_t			origin;

	if ( cent->trailTime > cg.time ) {
		return;
	}
	cent->trailTime += 100;
	if ( cent->trailTime < cg.time ) {
		cent->trailTime = cg.time;
	}
	if ( cg_smokeRadius_flight.value == 0.0f ) {
		return;
	}

	VectorCopy( cent->lerpOrigin, origin );
	if ( cg.snap && cg.snap->ps.clientNum == cent->currentState.clientNum && !cg_thirdPerson.integer ) {
		origin[2] -= 16;
	} else {
		origin[2] += 24;
	}

	smoke = CG_SmokePuff( origin, vec3_origin, cg_smokeRadius_flight.value, 1, 1, 1, 1, 1000, cg.time, 0, 0,
		cgs.media.hastePuffShader );
	smoke->leType = LE_SCALE_FADE;
}


#ifdef MISSIONPACK
/*
===============
CG_BreathPuffs
===============
*/
static void CG_BreathPuffs( centity_t *cent, refEntity_t *head) {
	clientInfo_t *ci;
	vec3_t up, origin;
	int contents;

	ci = &cgs.clientinfo[ cent->currentState.number ];

	if (!cg_enableBreath.integer) {
		return;
	}
	if ( cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson) {
		return;
	}
	if ( cent->currentState.eFlags & EF_DEAD ) {
		return;
	}
	contents = CG_PointContents( head->origin, 0 );
	if ( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
		return;
	}
	if ( ci->breathPuffTime > cg.time ) {
		return;
	}

	VectorSet( up, 0, 0, 8 );
	VectorMA(head->origin, 8, head->axis[0], origin);
	VectorMA(origin, -4, head->axis[2], origin);
	CG_SmokePuff( origin, up, 16, 1, 1, 1, 0.66f, 1500, cg.time, cg.time + 400, LEF_PUFF_DONT_SCALE, cgs.media.shotgunSmokePuffShader );
	ci->breathPuffTime = cg.time + 2000;
}

/*
===============
CG_DustTrail
===============
*/
static void CG_DustTrail( centity_t *cent ) {
	int				anim;
	vec3_t end, vel;
	trace_t tr;

	if (!cg_enableDust.integer)
		return;

	if ( cent->dustTrailTime > cg.time ) {
		return;
	}

	anim = cent->pe.legs.animationNumber & ~ANIM_TOGGLEBIT;
	if ( anim != LEGS_LANDB && anim != LEGS_LAND ) {
		return;
	}

	cent->dustTrailTime += 40;
	if ( cent->dustTrailTime < cg.time ) {
		cent->dustTrailTime = cg.time;
	}

	VectorCopy(cent->currentState.pos.trBase, end);
	end[2] -= 64;
	CG_Trace( &tr, cent->currentState.pos.trBase, NULL, NULL, end, cent->currentState.number, MASK_PLAYERSOLID );

	if ( !(tr.surfaceFlags & SURF_DUST) )
		return;

	VectorCopy( cent->currentState.pos.trBase, end );
	end[2] -= 16;

	// retail 0x1003fb96: cg_smokeRadius_dust, and zero is no puff
	if ( cg_smokeRadius_dust.value == 0.0f ) {
		return;
	}

	VectorSet(vel, 0, 0, -30);
	CG_SmokePuff( end, vel,
				  cg_smokeRadius_dust.value,
				  .8f, .8f, 0.7f, 0.33f,
				  500,
				  cg.time,
				  0,
				  0,
				  cgs.media.dustPuffShader );
}
#endif


/*
===============
CG_TrailItem
===============
*/
static void CG_TrailItem( const centity_t *cent, qhandle_t hModel ) {
	refEntity_t		ent;
	vec3_t			angles;
	vec3_t			axis[3];

	VectorCopy( cent->lerpAngles, angles );
	angles[PITCH] = 0;
	angles[ROLL] = 0;
	AnglesToAxis( angles, axis );

	memset( &ent, 0, sizeof( ent ) );
	VectorMA( cent->lerpOrigin, -16, axis[0], ent.origin );
	ent.origin[2] += 16;
	angles[YAW] += 90;
	AnglesToAxis( angles, ent.axis );

	ent.hModel = hModel;
	if ( hModel == cgs.media.redFlagModel ||
		hModel == cgs.media.blueFlagModel ||
		hModel == cgs.media.neutralFlagModel ) {
		float flagScale = CG_ClampWorldIconScale( cg_flagScale.value );
		if ( flagScale != 1.0f ) {
			VectorScale( ent.axis[0], flagScale, ent.axis[0] );
			VectorScale( ent.axis[1], flagScale, ent.axis[1] );
			VectorScale( ent.axis[2], flagScale, ent.axis[2] );
			ent.nonNormalizedAxes = qtrue;
		}
	}
	trap_R_AddRefEntityToScene( &ent );
}


/*
===============
CG_PlayerFlag
===============
*/
static void CG_PlayerFlag( centity_t *cent, qhandle_t hSkin, refEntity_t *torso ) {
	clientInfo_t	*ci;
	refEntity_t	pole;
	refEntity_t	flag;
	vec3_t		angles, dir;
	int			legsAnim, flagAnim, updateangles;
	float		angle, d;

	// show the flag pole model
	memset( &pole, 0, sizeof(pole) );
	pole.hModel = cgs.media.flagPoleModel;
	VectorCopy( torso->lightingOrigin, pole.lightingOrigin );
	pole.shadowPlane = torso->shadowPlane;
	pole.renderfx = torso->renderfx;
	CG_PositionEntityOnTag( &pole, torso, torso->hModel, "tag_flag" );
	trap_R_AddRefEntityToScene( &pole );

	// show the flag model
	memset( &flag, 0, sizeof(flag) );
	flag.hModel = cgs.media.flagFlapModel;
	flag.customSkin = hSkin;
	VectorCopy( torso->lightingOrigin, flag.lightingOrigin );
	flag.shadowPlane = torso->shadowPlane;
	flag.renderfx = torso->renderfx;

	VectorClear(angles);

	updateangles = qfalse;
	legsAnim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
	if( legsAnim == LEGS_IDLE || legsAnim == LEGS_IDLECR ) {
		flagAnim = FLAG_STAND;
	} else if ( legsAnim == LEGS_WALK || legsAnim == LEGS_WALKCR ) {
		flagAnim = FLAG_STAND;
		updateangles = qtrue;
	} else {
		flagAnim = FLAG_RUN;
		updateangles = qtrue;
	}

	if ( updateangles ) {

		VectorCopy( cent->currentState.pos.trDelta, dir );
		// add gravity
		dir[2] += 100;
		VectorNormalize( dir );
		d = DotProduct(pole.axis[2], dir);
		// if there is enough movement orthogonal to the flag pole
		if (fabs(d) < 0.9) {
			//
			d = DotProduct(pole.axis[0], dir);
			if (d > 1.0f) {
				d = 1.0f;
			}
			else if (d < -1.0f) {
				d = -1.0f;
			}
			angle = acos(d);

			d = DotProduct(pole.axis[1], dir);
			if (d < 0) {
				angles[YAW] = 360 - angle * 180 / M_PI;
			}
			else {
				angles[YAW] = angle * 180 / M_PI;
			}
			if (angles[YAW] < 0)
				angles[YAW] += 360;
			if (angles[YAW] > 360)
				angles[YAW] -= 360;

			//vectoangles( cent->currentState.pos.trDelta, tmpangles );
			//angles[YAW] = tmpangles[YAW] + 45 - cent->pe.torso.yawAngle;
			// change the yaw angle
			CG_SwingAngles( angles[YAW], 25, 90, 0.15f, &cent->pe.flag.yawAngle, &cent->pe.flag.yawing );
		}

		/*
		d = DotProduct(pole.axis[2], dir);
		angle = Q_acos(d);

		d = DotProduct(pole.axis[1], dir);
		if (d < 0) {
			angle = 360 - angle * 180 / M_PI;
		}
		else {
			angle = angle * 180 / M_PI;
		}
		if (angle > 340 && angle < 20) {
			flagAnim = FLAG_RUNUP;
		}
		if (angle > 160 && angle < 200) {
			flagAnim = FLAG_RUNDOWN;
		}
		*/
	}

	// set the yaw angle
	angles[YAW] = cent->pe.flag.yawAngle;
	// lerp the flag animation frames
	ci = &cgs.clientinfo[ cent->currentState.clientNum ];
	CG_RunLerpFrame( ci, &cent->pe.flag, flagAnim, 1 );
	flag.oldframe = cent->pe.flag.oldFrame;
	flag.frame = cent->pe.flag.frame;
	flag.backlerp = cent->pe.flag.backlerp;

	AnglesToAxis( angles, flag.axis );
	CG_PositionRotatedEntityOnTag( &flag, &pole, pole.hModel, "tag_flag" );
	{
		float flagScale = CG_ClampWorldIconScale( cg_flagScale.value );
		if ( flagScale != 1.0f ) {
			VectorScale( flag.axis[0], flagScale, flag.axis[0] );
			VectorScale( flag.axis[1], flagScale, flag.axis[1] );
			VectorScale( flag.axis[2], flagScale, flag.axis[2] );
			flag.nonNormalizedAxes = qtrue;
		}
	}

	trap_R_AddRefEntityToScene( &flag );
}


#ifdef MISSIONPACK // bk001204
/*
===============
CG_PlayerTokens
===============
*/
static void CG_PlayerTokens( centity_t *cent, int renderfx ) {
	int			tokens, i, j;
	float		angle;
	refEntity_t	ent;
	vec3_t		dir, origin;
	skulltrail_t *trail;
	trail = &cg.skulltrails[cent->currentState.number];
	tokens = cent->currentState.generic1;
	if ( !tokens ) {
		trail->numpositions = 0;
		return;
	}

	if ( tokens > MAX_SKULLTRAIL ) {
		tokens = MAX_SKULLTRAIL;
	}

	// add skulls if there are more than last time
	for (i = 0; i < tokens - trail->numpositions; i++) {
		for (j = trail->numpositions; j > 0; j--) {
			VectorCopy(trail->positions[j-1], trail->positions[j]);
		}
		VectorCopy(cent->lerpOrigin, trail->positions[0]);
	}
	trail->numpositions = tokens;

	// move all the skulls along the trail
	VectorCopy(cent->lerpOrigin, origin);
	for (i = 0; i < trail->numpositions; i++) {
		VectorSubtract(trail->positions[i], origin, dir);
		if (VectorNormalize(dir) > 30) {
			VectorMA(origin, 30, dir, trail->positions[i]);
		}
		VectorCopy(trail->positions[i], origin);
	}

	memset( &ent, 0, sizeof( ent ) );
	if( cgs.clientinfo[ cent->currentState.clientNum ].team == TEAM_BLUE ) {
		ent.hModel = cgs.media.redCubeModel;
	} else {
		ent.hModel = cgs.media.blueCubeModel;
	}
	ent.renderfx = renderfx;

	VectorCopy(cent->lerpOrigin, origin);
	for (i = 0; i < trail->numpositions; i++) {
		VectorSubtract(origin, trail->positions[i], ent.axis[0]);
		ent.axis[0][2] = 0;
		VectorNormalize(ent.axis[0]);
		VectorSet(ent.axis[2], 0, 0, 1);
		CrossProduct(ent.axis[0], ent.axis[2], ent.axis[1]);

		VectorCopy(trail->positions[i], ent.origin);
		angle = (((cg.time + 500 * MAX_SKULLTRAIL - 500 * i) / 16) & 255) * (M_PI * 2) / 255;
		ent.origin[2] += sin(angle) * 10;
		trap_R_AddRefEntityToScene( &ent );
		VectorCopy(trail->positions[i], origin);
	}
}
#endif


/*
===============
CG_PlayerPowerups
===============
*/
static void CG_PlayerPowerups( centity_t *cent, refEntity_t *torso ) {
	int		powerups;
	clientInfo_t	*ci;

	powerups = cent->currentState.powerups;
	if ( !powerups ) {
		return;
	}

	// quad gives a dlight
	if ( powerups & ( 1 << PW_QUAD ) ) {
		if ( cgs.clientinfo[ cent->currentState.clientNum ].team == TEAM_RED ) {
			trap_R_AddLightToScene( cent->lerpOrigin, ( POWERUP_GLOW_RADIUS + (rand() & POWERUP_GLOW_RADIUS_MOD) ), 1.0f, 0.2f, 0.2f );
		} else {
			trap_R_AddLightToScene( cent->lerpOrigin, ( POWERUP_GLOW_RADIUS + (rand() & POWERUP_GLOW_RADIUS_MOD) ), 0.2f, 0.2f, 1.0f );
		}
	}

	// flight plays a looped sound
	if ( powerups & ( 1 << PW_FLIGHT ) ) {
		trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin, cgs.media.flightSound );
		CG_FlightTrail( cent );
	}

	ci = &cgs.clientinfo[ cent->currentState.clientNum ];
	// redflag
	if ( powerups & ( 1 << PW_REDFLAG ) ) {
		if (ci->newAnims) {
			CG_PlayerFlag( cent, cgs.media.redFlagFlapSkin, torso );
		}
		else {
			CG_TrailItem( cent, cgs.media.redFlagModel );
		}
		trap_R_AddLightToScene( cent->lerpOrigin, ( POWERUP_GLOW_RADIUS + (rand() & POWERUP_GLOW_RADIUS_MOD) ), 1.0f, 0.2f, 0.2f );
	}

	// blueflag
	if ( powerups & ( 1 << PW_BLUEFLAG ) ) {
		if (ci->newAnims){
			CG_PlayerFlag( cent, cgs.media.blueFlagFlapSkin, torso );
		}
		else {
			CG_TrailItem( cent, cgs.media.blueFlagModel );
		}
		trap_R_AddLightToScene( cent->lerpOrigin, ( POWERUP_GLOW_RADIUS + (rand() & POWERUP_GLOW_RADIUS_MOD) ), 0.2f, 0.2f, 1.0f );
	}

	// neutralflag
	if ( powerups & ( 1 << PW_NEUTRALFLAG ) ) {
		if (ci->newAnims) {
			CG_PlayerFlag( cent, cgs.media.neutralFlagFlapSkin, torso );
		}
		else {
			CG_TrailItem( cent, cgs.media.neutralFlagModel );
		}
		trap_R_AddLightToScene( cent->lerpOrigin, ( POWERUP_GLOW_RADIUS + (rand() & POWERUP_GLOW_RADIUS_MOD) ), 1.0f, 1.0f, 1.0f );
	}

	// haste leaves smoke trails
	if ( powerups & ( 1 << PW_HASTE ) ) {
		CG_HasteTrail( cent );
	}
}


/*
===============
CG_PlayerShadow

Returns the Z component of the surface being shadowed

  should it return a full plane instead of a Z?
===============
*/
#define	SHADOW_DISTANCE		128
static qboolean CG_PlayerShadow( centity_t *cent, float *shadowPlane ) {
	vec3_t		end, mins = {-15, -15, 0}, maxs = {15, 15, 2};
	trace_t		trace;
	float		alpha;

	*shadowPlane = 0;

	// Stencil volumes are generated from the mesh and need no floor trace.
	if ( cg_shadows.integer == 0 || cg_shadows.integer == 2 ) {
		return qfalse;
	}

	// no shadows when invisible
	if ( CG_PlayerHasCloakShader(&cent->currentState) ) {
		return qfalse;
	}

	// send a trace down from the player to the ground
	VectorCopy( cent->lerpOrigin, end );
	end[2] -= SHADOW_DISTANCE;

	trap_CM_BoxTrace( &trace, cent->lerpOrigin, end, mins, maxs, 0, MASK_PLAYERSOLID );

	// no shadow if too high
	if ( trace.fraction == 1.0 || trace.startsolid || trace.allsolid ) {
		return qfalse;
	}

	*shadowPlane = trace.endpos[2] + 1;

	if ( cg_shadows.integer != 1 ) {	// no mark for stencil or projection shadows
		return qtrue;
	}

	// fade the shadow out with height
	alpha = 1.0 - trace.fraction;

	// bk0101022 - hack / FPE - bogus planes?
	//assert( DotProduct( trace.plane.normal, trace.plane.normal ) != 0.0f ) 

	// add the mark as a temporary, so it goes directly to the renderer
	// without taking a spot in the cg_marks array
	CG_ImpactMark( cgs.media.shadowMarkShader, trace.endpos, trace.plane.normal, 
		cent->pe.legs.yawAngle, alpha,alpha,alpha,1, qfalse, 24, qtrue );

	return qtrue;
}


/*
===============
CG_PlayerSplash

Draw a mark at the water surface
===============
*/
static void CG_PlayerSplash( const centity_t *cent ) {
	vec3_t		start, end;
	trace_t		trace;
	int			contents;
	polyVert_t	verts[4];

	if ( !cg_shadows.integer ) {
		return;
	}

	VectorCopy( cent->lerpOrigin, end );
	end[2] -= 24;

	// if the feet aren't in liquid, don't make a mark
	// this won't handle moving water brushes, but they wouldn't draw right anyway...
	contents = CG_PointContents( end, 0 );
	if ( !( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) ) {
		return;
	}

	VectorCopy( cent->lerpOrigin, start );
	start[2] += 32;

	// if the head isn't out of liquid, don't make a mark
	contents = CG_PointContents( start, 0 );
	if ( contents & ( CONTENTS_SOLID | CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
		return;
	}

	// trace down to find the surface
	trap_CM_BoxTrace( &trace, start, end, NULL, NULL, 0, ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) );

	if ( trace.fraction == 1.0 ) {
		return;
	}

	// create a mark polygon
	VectorCopy( trace.endpos, verts[0].xyz );
	verts[0].xyz[0] -= 32;
	verts[0].xyz[1] -= 32;
	verts[0].st[0] = 0;
	verts[0].st[1] = 0;
	verts[0].modulate[0] = 255;
	verts[0].modulate[1] = 255;
	verts[0].modulate[2] = 255;
	verts[0].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[1].xyz );
	verts[1].xyz[0] -= 32;
	verts[1].xyz[1] += 32;
	verts[1].st[0] = 0;
	verts[1].st[1] = 1;
	verts[1].modulate[0] = 255;
	verts[1].modulate[1] = 255;
	verts[1].modulate[2] = 255;
	verts[1].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[2].xyz );
	verts[2].xyz[0] += 32;
	verts[2].xyz[1] += 32;
	verts[2].st[0] = 1;
	verts[2].st[1] = 1;
	verts[2].modulate[0] = 255;
	verts[2].modulate[1] = 255;
	verts[2].modulate[2] = 255;
	verts[2].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[3].xyz );
	verts[3].xyz[0] += 32;
	verts[3].xyz[1] -= 32;
	verts[3].st[0] = 1;
	verts[3].st[1] = 0;
	verts[3].modulate[0] = 255;
	verts[3].modulate[1] = 255;
	verts[3].modulate[2] = 255;
	verts[3].modulate[3] = 255;

	trap_R_AddPolyToScene( cgs.media.wakeMarkShader, 4, verts );
}


/*
=================
CG_LightVerts
=================
*/
int CG_LightVerts( vec3_t normal, int numVerts, polyVert_t *verts )
{
	int				i, j;
	float			incoming;
	vec3_t			ambientLight;
	vec3_t			lightDir;
	vec3_t			directedLight;

	trap_R_LightForPoint( verts[0].xyz, ambientLight, directedLight, lightDir );

	for (i = 0; i < numVerts; i++) {
		incoming = DotProduct (normal, lightDir);
		if ( incoming <= 0 ) {
			verts[i].modulate[0] = ambientLight[0];
			verts[i].modulate[1] = ambientLight[1];
			verts[i].modulate[2] = ambientLight[2];
			verts[i].modulate[3] = 255;
			continue;
		} 
		j = ( ambientLight[0] + incoming * directedLight[0] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[0] = j;

		j = ( ambientLight[1] + incoming * directedLight[1] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[1] = j;

		j = ( ambientLight[2] + incoming * directedLight[2] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[2] = j;

		verts[i].modulate[3] = 255;
	}
	return qtrue;
}


/*
===============
CG_Player
===============
*/

/*
Ability clips whose object appears the moment the server receives the key
press (Dire Orb, Unholy Totem, Sentry Turret). The wind-up up to the release
frame is played within ABILITY_RELEASE_LEAD msec so the hand meets the
object as it shows up; the follow-through takes the rest of the window.
*/
#define ABILITY_RELEASE_LEAD 60
static float CG_AbilityReleasePhase( int elapsed, int duration, float frames, float release ) {
	if ( elapsed <= 0 ) {
		return 0.0f;
	}
	if ( elapsed < ABILITY_RELEASE_LEAD ) {
		return release * elapsed / ABILITY_RELEASE_LEAD;
	}
	return release + ( frames - release ) * ( elapsed - ABILITY_RELEASE_LEAD ) / (float)( duration - ABILITY_RELEASE_LEAD );
}
// The captured IQM rigs have stationary BOTH_DEATH frames. Blend their
// articulated crouch into the fall, pivoting around the feet until impact.
static void CG_RigDeathPose(centity_t *cent, clientInfo_t *ci, refEntity_t *legs, refEntity_t *torso) {
    int anim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
    if (!(cent->currentState.eFlags & EF_DEAD) || anim < BOTH_DEATH1 || anim > BOTH_DEAD3) return;
    float t = (anim & 1) ? 1.f : Com_Clamp(0, 1, (cg.time-cent->pe.legs.animationTime)/1050.f);
    float fall = Com_Clamp(0, 1, (t-.12f)/.78f);
    float settle = sinf(M_PI*Com_Clamp(0, 1, (t-.9f)/.1f));
    float angle = (90.f*fall*fall-3.f*settle)*(M_PI/180.f);
    int axis = anim >= BOTH_DEATH3 ? 1 : 0;
    float sign = anim < BOTH_DEATH2 ? -1.f : 1.f;
    float bend = sinf(M_PI*Com_Clamp(0,1,t/.83f));
    vec3_t horizontal, up;
    VectorCopy(legs->axis[axis], horizontal);
    VectorCopy(legs->axis[2], up);
    for (int i=0;i<3;++i) {
        legs->axis[2][i]=cosf(angle)*up[i]+sign*sinf(angle)*horizontal[i];
        legs->axis[axis][i]=cosf(angle)*horizontal[i]-sign*sinf(angle)*up[i];
        legs->origin[i]+=24.f*(legs->axis[2][i]-up[i])+7.f*fall*up[i];
    }
    legs->oldframe=ci->animations[LEGS_IDLE].firstFrame;
    legs->frame=ci->animations[LEGS_IDLECR].firstFrame;
    legs->backlerp=1.f-(.8f*bend+.2f*t);
    torso->oldframe=ci->animations[TORSO_STAND].firstFrame;
    torso->frame=ci->animations[TORSO_DROP].firstFrame+ci->animations[TORSO_DROP].numFrames-1;
    torso->backlerp=1.f-t;
}

static void CG_QLSkinRGBA( unsigned int packed, int scale, byte rgba[4] ) {
	for ( int i = 0; i < 3; ++i ) {
		int value = ((packed >> (24 - 8*i)) & 255) * scale;
		rgba[i] = value > 255 ? 255 : value;
	}
	rgba[3] = packed & 255;
}

enum {
	GAIT_TURN_MSEC = 72,
	GAIT_GALENA_FORWARD_BANK = 8,
	GAIT_GALENA_FORWARD_LEFT_BANK = 9,
	GAIT_GALENA_FORWARD_RIGHT_BANK = 10,
	GAIT_GALENA_STRAFE_LEFT_BANK = 11,
	GAIT_GALENA_STRAFE_RIGHT_BANK = 12,
	GAIT_CARDINAL_BACK_BANK = 13,
	GAIT_BACK_LEFT_BANK = 14,
	GAIT_BACK_RIGHT_BANK = 15
};
static const float galenaRunSampleTravel = 320.f / 60.f;
// World-space stance travel per frame in Ranger's directional IQM.
static const float rangerRunSampleTravel = 8.f;

static qboolean CG_GaitReversal( int oldBank, int bank, qboolean cardinal ) {
	const int lower = oldBank < bank ? oldBank : bank;
	const int upper = oldBank < bank ? bank : oldBank;
	// Turning against the sideways stride needs the same planted-foot
	// handoff as a forward/backward reversal.
	if ( (lower == GAIT_GALENA_FORWARD_BANK && upper == GAIT_CARDINAL_BACK_BANK) ||
		 (cardinal && lower >= GAIT_GALENA_FORWARD_BANK && lower <= GAIT_GALENA_FORWARD_RIGHT_BANK &&
		  upper >= GAIT_CARDINAL_BACK_BANK && upper <= GAIT_BACK_RIGHT_BANK) ||
		 (cardinal && lower == GAIT_GALENA_FORWARD_LEFT_BANK && upper == GAIT_GALENA_FORWARD_RIGHT_BANK) ||
		 (lower == GAIT_BACK_LEFT_BANK && upper == GAIT_BACK_RIGHT_BANK) ||
		 (cardinal && lower == GAIT_GALENA_STRAFE_LEFT_BANK && upper == GAIT_BACK_RIGHT_BANK) ||
		 (cardinal && lower == GAIT_GALENA_STRAFE_RIGHT_BANK && upper == GAIT_BACK_LEFT_BANK) ||
		 (lower == GAIT_GALENA_STRAFE_LEFT_BANK && upper == GAIT_GALENA_STRAFE_RIGHT_BANK) ||
		 (lower == GAIT_GALENA_FORWARD_LEFT_BANK && upper == GAIT_GALENA_STRAFE_RIGHT_BANK) ||
		 (lower == GAIT_GALENA_FORWARD_RIGHT_BANK && upper == GAIT_GALENA_STRAFE_LEFT_BANK) ) {
		return qtrue;
	}
	return (oldBank >= 5 && oldBank < GAIT_GALENA_FORWARD_BANK) !=
	       (bank >= 5 && bank < GAIT_GALENA_FORWARD_BANK);
}

static int CG_GaitSupportFoot( const contactGait_t *gait, int frames ) {
	const float half = frames * .5f;
	const qboolean right = gait->phase >= half;
	const float phase = right ? gait->phase - half : gait->phase;
	// LEGS_RUN is in flight between its two quarter-cycle contacts.
	if ( gait->anim == LEGS_RUN && phase > half * .5f ) {
		return 0;
	}
	return right ? 2 : 1;
}

static float CG_LimitGaitTurn( const vec3_t foot, const vec3_t target, float turn ) {
	const float preferredOffset = 8.f;
	const float footLength = VectorLength( foot ), targetLength = VectorLength( target );
	float allowance, error;
	if ( footLength < 1 || targetLength < 1 ) {
		return turn;
	}

	// A turn within this arc keeps the ankle inside the placement limit.
	// Leave a margin for the lean and preserve the general travel heading.
	allowance = RAD2DEG( acosf( Com_Clamp( -1, 1,
		(footLength * footLength + targetLength * targetLength - preferredOffset * preferredOffset) /
		(2 * footLength * targetLength) ) ) );
	error = AngleSubtract( RAD2DEG(atan2f(target[1], target[0]) - atan2f(foot[1], foot[0])), turn );
	return turn + Com_Clamp( -30, 30, error - Com_Clamp(-allowance, allowance, error) );
}

static float CG_DiagonalGaitTurn( const contactGait_t *gait, const vec3_t delta,
		const vec3_t axis, float distance, float turn ) {
	vec3_t foot, target;

	VectorSubtract( gait->contact, gait->origin, target );
	target[2] = 0;
	// Start with the previous uncorrected ankle, then advance its linear
	// stance travel before applying the proposed yaw around the pelvis.
	VectorSubtract( target, gait->offset, foot );
	foot[2] = 0;
	VectorAdd( foot, delta, foot );
	VectorMA( foot, -distance, axis, foot );
	return CG_LimitGaitTurn( foot, target, turn );
}

static const animation_t *CG_ContactGaitClip( const clientInfo_t *ci, int anim, qboolean cardinal ) {
	// Galena's forward and backward diagonal banks are baked at 60 Hz.
	static const animation_t galenaRun = {
		.firstFrame = 114, .numFrames = 16, .loopFrames = 16, .frameLerp = 16
	};
	return (cardinal || CG_GalenaBackwardGait(ci)) ? &galenaRun : &ci->animations[anim];
}

static const char *CG_RunAnkle(const clientInfo_t *ci, int foot) {
	if (!Q_stricmp(ci->modelName, "iqm_clw_rig")) return foot == 1 ? "RB-foot.L" : "RB-foot.R";
	return foot == 1 ? "DEF-foot.L" : "DEF-foot.R";
}

static float CG_GalenaGaitTurn( const clientInfo_t *ci, const contactGait_t *gait,
		const animation_t *clip, float phase, float scale, float turn ) {
	const int frame = (int)phase;
	const int first = clip->firstFrame + 256 * gait->bank;
	const float sine = sinf(DEG2RAD(gait->yaw)), cosine = cosf(DEG2RAD(gait->yaw));
	orientation_t joint;
	vec3_t foot, target;

	// Use the ankle in the upcoming IQM pose to bound the turn around its
	// existing contact, even if a wall or a reversal changed the trajectory.
	if ( !trap_R_LerpTag(&joint, ci->legsModel, first + frame,
			first + (frame + 1) % clip->numFrames, phase - frame,
			CG_RunAnkle(ci, gait->support)) ) {
		return turn;
	}
	VectorSet( foot, scale * (joint.origin[0] * cosine - joint.origin[1] * sine),
		scale * (joint.origin[0] * sine + joint.origin[1] * cosine), 0 );
	VectorSubtract( gait->contact, gait->origin, target );
	target[2] = 0;
	return CG_LimitGaitTurn( foot, target, turn );
}

static int CG_GalenaRunBank( const clientInfo_t *ci, int direction ) {
	switch ( direction ) {
	case 0: return ci->galenaBackwardDiagonals && ci->galenaForwardGait ? GAIT_GALENA_FORWARD_BANK : -1;
	case 1:
	case 7:
		return ci->galenaBackwardDiagonals && ci->galenaForwardGait && ci->galenaForwardDiagonals ?
			(direction == 1 ? GAIT_GALENA_FORWARD_LEFT_BANK : GAIT_GALENA_FORWARD_RIGHT_BANK) : -1;
	case 2:
	case 6:
		return ci->galenaBackwardDiagonals && ci->galenaForwardGait && ci->galenaStrafeGait ?
			(direction == 2 ? GAIT_GALENA_STRAFE_LEFT_BANK : GAIT_GALENA_STRAFE_RIGHT_BANK) : -1;
	case 3: return ci->galenaBackwardDiagonals ? 6 : -1;
	case 4: return ci->galenaBackwardDiagonals && ci->galenaForwardGait && ci->galenaStraightBackGait ? 5 : -1;
	case 5: return 7;
	default: return -1;
	}
}

static contactGait_t *CG_UpdateContactGait( centity_t *cent, const clientInfo_t *ci, qboolean activeHook,
		qboolean rangerMotion ) {
	static const float inputYaw[] = { 0, 45, 90, 135, 180, -135, -90, -45 };
	static const float bankYaw[] = { 0, 45, -45, 0, 0, 180, 135, -135, 0, 45, -45, 90, -90, 180, 135, -135 };
	static const int rangerBank[] = { 0, 3, 1, 6, 5, 7, 2, 4 };
	int anim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
	const animation_t *clip;
	contactGait_t *gait = &cent->pe.contactGait;
	const qboolean ranger = ci->rangerDiagonalGait && !Q_stricmp(ci->modelName, "iqm_rnw_rig");
	const int inputDirection = (int)cent->currentState.angles2[YAW];
	int cardinalDirection = inputDirection;
	const qboolean inDiagonalClip = gait->bank == GAIT_GALENA_FORWARD_LEFT_BANK ||
		gait->bank == GAIT_GALENA_FORWARD_RIGHT_BANK || gait->bank == GAIT_BACK_LEFT_BANK ||
		gait->bank == GAIT_BACK_RIGHT_BANK;
	const qboolean passingDiagonal = ((inputDirection == 1 || inputDirection == 7) &&
		(!ci->forwardDiagonalRunGait || !inDiagonalClip)) ||
		(ci->cardinalBackGait && (inputDirection == 3 || inputDirection == 5) &&
		 (!ci->backDiagonalRunGait || !inDiagonalClip));
	const qboolean braking = anim == LEGS_WALK || anim == LEGS_IDLE || (ci->cardinalBackGait && anim == LEGS_BACKWALK);
	// Exchanging keys can produce a brief diagonal, walk or idle snapshot.
	// Preserve the outgoing contact through it and hand sustained inputs
	// back to the regular locomotion controller after the turn interval.
	if (ci->cardinalRunGait && gait->cardinal && gait->anim == LEGS_RUN &&
		(passingDiagonal || braking)) {
		if (!gait->cardinalExitTime) gait->cardinalExitTime = cg.time;
		if (cg.time - gait->cardinalExitTime < GAIT_TURN_MSEC) {
			if (braking) anim = LEGS_RUN;
			if (passingDiagonal) cardinalDirection = gait->bank == GAIT_GALENA_STRAFE_LEFT_BANK ? 2 :
				gait->bank == GAIT_GALENA_FORWARD_LEFT_BANK ? 1 : gait->bank == GAIT_GALENA_FORWARD_RIGHT_BANK ? 7 :
				gait->bank == GAIT_GALENA_STRAFE_RIGHT_BANK ? 6 :
					gait->bank == GAIT_CARDINAL_BACK_BANK ? 4 :
					gait->bank == GAIT_BACK_LEFT_BANK ? 3 : gait->bank == GAIT_BACK_RIGHT_BANK ? 5 : 0;
		}
	} else {
		gait->cardinalExitTime = 0;
	}
	const qboolean cardinal = ci->cardinalRunGait && !activeHook &&
		(anim == LEGS_RUN || (ci->cardinalBackGait && anim == LEGS_BACK)) &&
		(cardinalDirection == 0 || cardinalDirection == 2 || cardinalDirection == 6 ||
		 (ci->cardinalBackGait && cardinalDirection == 4) ||
		 (ci->backDiagonalRunGait && (cardinalDirection == 3 || cardinalDirection == 5)) ||
		 (ci->forwardDiagonalRunGait && (cardinalDirection == 1 || cardinalDirection == 7)));
	const qboolean galena = CG_GalenaBackwardGait(ci);
	const qboolean aligned = galena || cardinal;
	const qboolean galenaDiagonals = cardinal || (galena && ci->galenaBackwardDiagonals);
	const qboolean galenaForward = cardinal || (galenaDiagonals && ci->galenaForwardGait);
	const qboolean backward = ranger && ci->rangerBackwardGait;
	vec3_t delta, velocity, axis;
	float heading, aimYaw, distance, travel, step, yawLimit, turn, speedSquared, scale = 1;
	int direction, galenaRunBank, wantedBank, yawBank, half;
	qboolean diagonal, newSupport, reversing;

	if (gait->cardinal != cardinal) {
		memset(gait, 0, sizeof(*gait));
		gait->cardinal = cardinal;
	}
	if ( (!ranger && !aligned && Q_stricmp(ci->modelName, "iqm_viw_rig")) || (cent->currentState.eFlags & EF_DEAD) ) {
		memset( gait, 0, sizeof( *gait ) );
		return NULL;
	}
	gait->sampleTravel = cardinal && rangerMotion ? rangerRunSampleTravel : galenaRunSampleTravel;
	gait->elapsed = cg.time - gait->time;
	gait->time = cg.time;
	VectorSubtract( cent->lerpOrigin, gait->origin, delta );
	VectorCopy( cent->lerpOrigin, gait->origin );
	delta[2] = 0;
	distance = VectorLength( delta );
	// A second presentation at the same game time can follow a prediction
	// correction. A displaced origin at zero elapsed time has no stride travel.
	if ( gait->elapsed < 0 || gait->elapsed > 100 || distance > 64 ||
		 (galenaDiagonals && !gait->elapsed && distance > 8) ) {
		gait->anim = 0;
		gait->turnStart = 0;
		gait->support = 0;
		gait->elapsed = 0;
		VectorClear( gait->offset );
	}
	direction = cent->currentState.angles2[YAW];
	galenaRunBank = cardinal ? (cardinalDirection == 0 ? GAIT_GALENA_FORWARD_BANK :
		cardinalDirection == 1 ? GAIT_GALENA_FORWARD_LEFT_BANK : cardinalDirection == 7 ? GAIT_GALENA_FORWARD_RIGHT_BANK :
		cardinalDirection == 4 ? GAIT_CARDINAL_BACK_BANK :
		cardinalDirection == 3 ? GAIT_BACK_LEFT_BANK : cardinalDirection == 5 ? GAIT_BACK_RIGHT_BANK :
		cardinalDirection == 2 ? GAIT_GALENA_STRAFE_LEFT_BANK : GAIT_GALENA_STRAFE_RIGHT_BANK) :
		galena ? CG_GalenaRunBank(ci, direction) : -1;
	if ( backward || aligned ) {
		if ( anim == LEGS_BACK ) anim = LEGS_RUN;
		if ( anim == LEGS_BACKWALK ) anim = LEGS_WALK;
	}
	// PM briefly reports a walk or idle while reversing at low speed.
	// Keep the outgoing running foot through that part of braking.
	if ( galenaForward && gait->anim == LEGS_RUN && (anim == LEGS_WALK || anim == LEGS_IDLE) &&
		 galenaRunBank >= 0 && CG_GaitReversal(gait->bank, galenaRunBank, cardinal) ) {
		anim = LEGS_RUN;
	}
	if ( (anim != LEGS_RUN && anim != LEGS_WALK) || direction < 0 || direction > 7 ||
		 (aligned ? galenaRunBank < 0 || anim != LEGS_RUN : !backward && direction >= 3 && direction <= 5) ||
		 ci->fixedlegs || cg_noPlayerAnims.integer ||
		 !cg_animSpeed.integer || cent->currentState.groundEntityNum == ENTITYNUM_NONE ||
		 (cent->currentState.powerups & (1 << PW_FROZEN)) ) {
		gait->anim = 0;
		gait->turnStart = 0;
		return gait;
	}
	VectorCopy( cent->currentState.pos.trDelta, velocity );
	velocity[2] = 0;
	speedSquared = VectorLengthSquared(velocity);
	// The movement code briefly reports LEGS_WALK at the bottom of a run reversal.
	// Keep the existing step until the player reaches walking speed or stops.
	if ( gait->anim == LEGS_RUN && anim == LEGS_WALK && speedSquared < 64 * 64 ) {
		anim = LEGS_RUN;
	}
	clip = CG_ContactGaitClip(ci, anim, gait->cardinal);
	// Older packages use different frame timing and stance poses.
	if ( !aligned && ((anim == LEGS_RUN && (clip->numFrames != 8 || clip->frameLerp != 33)) ||
		 (anim == LEGS_WALK && (clip->numFrames != 12 || clip->frameLerp != 25))) ) {
		gait->anim = 0;
		gait->turnStart = 0;
		return gait;
	}

	aimYaw = cent->lerpAngles[YAW];
	wantedBank = direction == 2 ? 1 : direction == 6 ? 2 : 0;
	diagonal = ranger || aligned || (ci->visorDiagonalWalk && anim == LEGS_WALK);
	if ( diagonal && (direction == 1 || direction == 7) ) {
		wantedBank = direction == 1 ? 3 : 4;
	}
	if ( backward ) {
		wantedBank = rangerBank[direction];
	}
	if ( aligned ) {
		wantedBank = galenaRunBank;
	}
	if ( (ranger || (diagonal && (wantedBank >= 3 || (gait->anim == LEGS_WALK && gait->bank >= 3)))) &&
		 cg_scalePlayerModelsToBB.integer && ci->modelHeightScale > 0 ) {
		scale = ci->modelHeightScale;
	}
	heading = speedSquared >= 64 ? RAD2DEG( atan2f( velocity[1], velocity[0] ) ) : aimYaw + inputYaw[direction];
	if ( diagonal && gait->anim == anim && gait->bank >= 3 && speedSquared < 64 ) {
		heading = gait->yaw + bankYaw[gait->bank];
	}
	if ( gait->anim != anim ) {
		gait->anim = anim;
		gait->bank = wantedBank;
		gait->phase = clip->numFrames * .125f;
		gait->yaw = galenaForward && fabsf(AngleSubtract(heading, aimYaw + inputYaw[direction])) >= 65 ?
			aimYaw : heading - bankYaw[wantedBank];
		gait->turnStart = 0;
		gait->support = 0;
		return gait;
	}
	if ( !gait->elapsed ) {
		return gait;
	}
	reversing = (backward || galenaForward) && CG_GaitReversal(gait->bank, wantedBank, cardinal);
	axis[0] = cosf( DEG2RAD( gait->yaw + bankYaw[gait->bank] ) );
	axis[1] = sinf( DEG2RAD( gait->yaw + bankYaw[gait->bank] ) );
	axis[2] = 0;
	travel = distance;
	if ( reversing ) {
		travel = Com_Clamp(0, distance, DotProduct(delta, axis));
	} else if ( galenaDiagonals && gait->bank != wantedBank && gait->support ) {
		// Do not retract the loaded foot by the sideways part of the turn.
		travel = Com_Clamp(distance * .35f, distance, DotProduct(delta, axis));
	} else if ( ranger && anim == LEGS_WALK && gait->bank >= 3 && gait->support ) {
		// During a diagonal turn only displacement along the current step
		// retracts the planted foot. Keep the phase moving through a pivot.
		travel = Com_Clamp( distance * .35f, distance, DotProduct(delta, axis) );
	}
	step = travel / (scale * (aligned ? gait->sampleTravel :
		clip->frameLerp * (anim == LEGS_RUN ? .320f : .320f * 64 / 127)));
	half = clip->numFrames / 2;
	newSupport = fmodf(gait->phase, half) + step >= half;

	// Keep the outgoing bank through braking, then lift into a pivot when
	// the new direction takes over. A sharp turn can also use the same bank.
	if ( galenaDiagonals && !reversing ) {
		// Within each direction family the clips share both touchdowns. Finish the
		// outgoing stance and carry the fractional phase into the new bank.
		if ( gait->bank != wantedBank && newSupport ) {
			// Ranger's centered backward stride has its own touchdown pose.
			if ( rangerMotion && cardinal && (gait->bank == GAIT_CARDINAL_BACK_BANK || wantedBank == GAIT_CARDINAL_BACK_BANK) ) {
				gait->previousBank = gait->bank;
				gait->previousFrame = (int)(gait->phase + .5f) % clip->numFrames;
				gait->turnStart = cg.time;
				gait->support = 0;
			}
			if ( cg_debugAnim.integer > 1 && cent->currentState.number == cg.clientNum ) {
				CG_Printf( "%s gait switch %d dir %d bank %d to %d phase %.2f foot %d\n", cardinal ? ci->modelName : "Galena",
					cg.time, direction, gait->bank, wantedBank, gait->phase, gait->support );
			}
			gait->bank = wantedBank;
		}
	} else if ( reversing && !gait->turnStart && speedSquared >= 16 * 16 &&
		 fabsf(AngleSubtract(heading, aimYaw + inputYaw[direction])) < 65 ) {
		const int support = CG_GaitSupportFoot(gait, clip->numFrames);

		gait->previousBank = gait->bank;
		gait->previousFrame = (int)(gait->phase + .5f) % clip->numFrames;
		if ( support != gait->support ) {
			gait->support = 0;
		}
		// The first pose keeps the outgoing contact. The incoming pose
		// brings the other foot down while the outgoing foot lifts.
		gait->phase = (gait->phase >= half ? 0 : half) + (anim == LEGS_RUN ? 0 : 2);
		gait->bank = wantedBank;
		// The cardinal IQM clips share their touchdown poses. If rounding
		// the outgoing sample already lands on the incoming touchdown,
		// start its stance now: blending two identical poses would leave
		// the grounded foot travelling with the player during the blend.
		const qboolean sameTouchdown = cardinal && gait->previousFrame == (int)gait->phase &&
			!(rangerMotion && (gait->previousBank == GAIT_CARDINAL_BACK_BANK || wantedBank == GAIT_CARDINAL_BACK_BANK));
		gait->turnStart = sameTouchdown ? 0 : cg.time;
		if ( cg_debugAnim.integer > 1 && cent->currentState.number == cg.clientNum ) {
			CG_Printf( "%s gait reverse %d dir %d bank %d to %d foot %d\n",
				cardinal ? ci->modelName : galenaForward ? "Galena" : "Ranger", cg.time, direction,
				gait->previousBank, gait->bank, gait->support );
		}
	} else if ( !reversing && !gait->turnStart && fabsf(AngleSubtract(heading, aimYaw + inputYaw[direction])) < 65 ) {
		const float turn = fabsf( AngleSubtract(heading, gait->yaw + bankYaw[gait->bank]) );
		const qboolean lifting = !CG_GaitSupportFoot(gait, clip->numFrames);
		const qboolean sharedContact = (gait->bank >= 3 && wantedBank >= 3 && gait->bank < 5 && wantedBank < 5) ||
			(ranger && gait->bank != wantedBank && gait->bank < 5 && wantedBank < 5 &&
			 (!gait->bank || gait->bank >= 3) && (!wantedBank || wantedBank >= 3));
		if ( sharedContact && newSupport ) {
			// These banks meet at the same contact pose every half-cycle.
			gait->bank = wantedBank;
		} else if ( !sharedContact &&
				((wantedBank != gait->bank && (lifting || newSupport || DotProduct(velocity, axis) < 0)) || turn > 58) ) {
			gait->previousBank = gait->bank;
			gait->previousFrame = (int)(gait->phase + .5f) % clip->numFrames;
			gait->bank = wantedBank;
			gait->phase = (gait->phase >= half ? half : 0) + (anim == LEGS_RUN ? 3 : 4);
			gait->turnStart = cg.time;
			if ( cg_debugAnim.integer > 1 && cent->currentState.number == cg.clientNum ) {
				CG_Printf( "%s gait pivot %d dir %d bank %d to %d\n",
				galena ? "Galena" : ranger ? "Ranger" : "Visor", cg.time, direction, gait->previousBank, gait->bank );
			}
		}
	}
	yawLimit = gait->elapsed * 1.1f;
	if ( reversing && gait->bank != wantedBank ) {
		heading = gait->yaw + bankYaw[gait->bank];
	}
	yawBank = gait->bank;
	if ( galenaDiagonals && !reversing && !CG_GaitSupportFoot(gait, clip->numFrames) ) {
		// Start facing into the next stride in flight, before that foot lands.
		yawBank = wantedBank;
	}
	heading = aimYaw + Com_Clamp( -75, 75, AngleSubtract(heading - bankYaw[yawBank], aimYaw) );
	turn = AngleSubtract( heading, gait->yaw );
	if ( galenaForward && gait->support && gait->turnStart && gait->turnStart == cg.time ) {
		// Keep the outgoing leg axis for the last rendered contact.
		turn = 0;
	} else if ( !gait->turnStart && !newSupport && gait->bank >= 3 && gait->support ) {
		if ( galenaForward ) {
			if ( fmodf(gait->phase, half) + step <= half * .5f ) {
				turn = CG_GalenaGaitTurn( ci, gait, clip, gait->phase + step, scale, turn );
			}
		} else {
			turn = CG_DiagonalGaitTurn( gait, delta, axis, travel, turn );
		}
	}
	gait->yaw = AngleNormalize360( gait->yaw + Com_Clamp(-yawLimit, yawLimit, turn) );
	if ( gait->turnStart ) {
		if ( cg.time - gait->turnStart >= GAIT_TURN_MSEC ) {
			gait->turnStart = 0;
		}
		return gait;
	}
	// Advance by displacement. At the pivot the cycle slows with the body.
	gait->phase = fmodf( gait->phase + step, clip->numFrames );
	return gait;
}

static void CG_GaitFrames( const contactGait_t *gait, const animation_t *clip, refEntity_t *legs ) {
	const int frame = (int)gait->phase;
	if ( gait->turnStart ) {
		const float t = (gait->time - gait->turnStart) / (float)GAIT_TURN_MSEC;
		legs->oldframe = clip->firstFrame + gait->previousFrame + 256 * gait->previousBank;
		legs->frame = clip->firstFrame + frame + 256 * gait->bank;
		legs->backlerp = 1 - t * t * (3 - 2 * t);
		return;
	}
	legs->oldframe = clip->firstFrame + frame + 256 * gait->bank;
	legs->frame = clip->firstFrame + (frame + 1) % clip->numFrames + 256 * gait->bank;
	legs->backlerp = 1 - (gait->phase - frame);
}

// The wheel line follows the rendered skate even as the legs turn.
static void CG_SkateRollAxis(const refEntity_t *legs, int foot, const orientation_t *ankle, vec3_t roll) {
	orientation_t toe;
	VectorCopy(legs->axis[0], roll);
	if (trap_R_LerpTag(&toe, legs->hModel, legs->oldframe, legs->frame, 1-legs->backlerp,
			foot==1 ? "DEF-toe.L" : "DEF-toe.R")) {
		VectorClear(roll);
		for (int i=0; i<3; ++i) VectorMA(roll, toe.origin[i]-ankle->origin[i], legs->axis[i], roll);
	}
	roll[2] = 0;
	VectorNormalize(roll);
}

static void CG_PlantGaitFoot( const centity_t *cent, const clientInfo_t *ci, contactGait_t *gait, refEntity_t *legs ) {
	orientation_t joint;
	const qboolean galena = CG_GalenaBackwardGait(ci);
	const qboolean releasing = gait->turnStart && gait->time == gait->turnStart &&
		CG_GaitReversal(gait->previousBank, gait->bank, gait->cardinal);
	const int foot = releasing ? gait->support :
		gait->anim && !gait->turnStart ? CG_GaitSupportFoot(gait, CG_ContactGaitClip(ci, gait->anim, gait->cardinal)->numFrames) : 0;
	// Galena has four stance intervals. Allow one extra sample of travel for
	// the rendered frame that straddles an abrupt change in prediction.
	const float maxOffset = gait->cardinal || (galena && ci->galenaForwardGait) ? 5 * gait->sampleTravel :
		gait->bank >= 3 || (releasing && gait->previousBank >= 3) ? 14.f : 7.f;
	vec3_t position, residual;
	float length;
	int i;

	if ( !foot || !trap_R_LerpTag(&joint, legs->hModel, legs->oldframe, legs->frame,
			1 - legs->backlerp, CG_RunAnkle(ci, foot)) ) {
		gait->support = 0;
		VectorScale( gait->offset, Com_Clamp(0, 1, 1 - gait->elapsed / 62.f), gait->offset );
		VectorAdd( legs->origin, gait->offset, legs->origin );
		return;
	}
	VectorCopy( legs->origin, position );
	for ( i = 0; i < 3; i++ ) {
		VectorMA( position, joint.origin[i], legs->axis[i], position );
	}
	if ( foot != gait->support ) {
		VectorAdd( position, gait->offset, gait->contact );
		gait->support = foot;
	}
	VectorSubtract( gait->contact, position, gait->offset );
	if (gait->cardinal && !Q_stricmp(ci->modelName, "iqm_slw_rig")) {
		vec3_t roll;
		CG_SkateRollAxis(legs, foot, &joint, roll);
		VectorMA(gait->contact, -DotProduct(gait->offset, roll), roll, gait->contact);
		VectorSubtract(gait->contact, position, gait->offset);
	}
	// A diagonal walk turn can sweep the hip across the width of the stance
	// around the planted foot. Bound that motion and keep the vertical limit.
	length = sqrtf( gait->offset[0] * gait->offset[0] + gait->offset[1] * gait->offset[1] );
	if ( length > maxOffset ) {
		gait->offset[0] *= maxOffset / length;
		gait->offset[1] *= maxOffset / length;
	}
	gait->offset[2] = Com_Clamp( -3, 3, gait->offset[2] );
	VectorAdd( legs->origin, gait->offset, legs->origin );
	if ( cg_debugAnim.integer > 1 && cent->currentState.number == cg.clientNum ) {
		const float vx = cent->currentState.pos.trDelta[0], vy = cent->currentState.pos.trDelta[1];
		VectorAdd( position, gait->offset, residual );
		VectorSubtract( gait->contact, residual, residual );
		CG_Printf( "%s gait %d dir %d bank %d foot %d raw %.2f residual %.2f height %.2f phase %.2f speed %.0f\n",
			gait->cardinal ? ci->modelName : galena ? "Galena" : ci->rangerDiagonalGait ? "Ranger" : "Visor", cg.time,
			(int)cent->currentState.angles2[YAW], gait->bank, foot, length,
			sqrtf(residual[0] * residual[0] + residual[1] * residual[1]), residual[2], gait->phase,
			sqrtf(vx * vx + vy * vy) );
	}
}

// IQM takes two keyframes. Finish the displayed fractional pose at its
// nearest key before blending to the first key of the incoming animation.
static qboolean CG_TransitionPose( poseTransition_t *transition, refEntity_t *part,
		int key, int targetFrame, int duration, float *fraction ) {
	qboolean active;

	if ( !part->hModel || transition->model != part->hModel || cg.time < transition->time ||
			cg.time - transition->time > 150 ) {
		transition->endTime = 0;
	} else if ( transition->key != key ) {
		transition->from = transition->last;
		transition->startTime = cg.time;
		transition->endTime = cg.time + duration;
		transition->targetFrame = targetFrame;
	}
	transition->model = part->hModel;
	transition->key = key;
	transition->time = cg.time;

	*fraction = 1;
	active = transition->endTime != 0;
	if ( active ) {
		const poseSample_t *from = &transition->from;
		const qboolean useOld = from->backlerp >= .5f;
		const float endpoint = useOld ? 1.f : 0.f;
		const int settle = from->oldFrame != from->frame && from->backlerp != endpoint ? 20 : 0;
		const int elapsed = cg.time - transition->startTime;
		const float t = Com_Clamp( 0, 1, (float)(elapsed - settle) / (duration - settle) );

		*fraction = t * t * (3 - 2 * t);
		if ( elapsed < settle ) {
			part->oldframe = from->oldFrame;
			part->frame = from->frame;
			part->backlerp = from->backlerp + (endpoint - from->backlerp) * elapsed / settle;
		} else {
			part->oldframe = useOld ? from->oldFrame : from->frame;
			part->frame = transition->targetFrame;
			part->backlerp = 1 - *fraction;
		}
		if ( cg.time >= transition->endTime ) {
			transition->endTime = 0;
		}
	}

	transition->last.oldFrame = part->oldframe;
	transition->last.frame = part->frame;
	transition->last.backlerp = part->backlerp;
	return active;
}

static void CG_HoldPoseKey( lerpFrame_t *lf, int frame ) {
	lf->oldFrame = lf->frame = frame;
	lf->oldFrameTime = lf->frameTime = lf->animationTime = cg.time;
	lf->backlerp = 0;
}

static void CG_PresentGait( centity_t *cent, const clientInfo_t *ci, contactGait_t *gait,
		refEntity_t *legs, qboolean playLanding ) {
	playerEntity_t *pe = &cent->pe;
	poseTransition_t *transition = &pe->gaitTransition;
	const animation_t *clip = gait->anim ? CG_ContactGaitClip( ci, gait->anim, gait->cardinal ) : NULL;
	const int key = gait->anim + (gait->cardinal ? MAX_TOTALANIMATIONS : 0);
	const int target = clip ? clip->firstFrame + gait->bank * 256 + (int)gait->phase :
		pe->legs.animation ? pe->legs.animation->firstFrame : legs->frame;
	vec3_t baseOrigin, angles;
	float fraction;

	VectorCopy( legs->origin, baseOrigin );
	vectoangles( legs->axis[0], angles );
	if ( playLanding ) {
		// Record the landing pose for the next gait blend while its clip keeps advancing.
		transition->model = 0;
	}
	if ( cent->currentState.groundEntityNum == ENTITYNUM_NONE || cg_noPlayerAnims.integer ||
			!cg_animSpeed.integer ) {
		transition->model = 0;
		CG_PlantGaitFoot( cent, ci, gait, legs );
	} else if ( CG_TransitionPose( transition, legs, key, target, 104, &fraction ) ) {
		// Hold the destination playhead until the transition reaches it.
		// Foot planting starts again from the blended position.
		if ( transition->startTime == cg.time ) {
			VectorCopy( pe->gaitPoseOffset, pe->gaitBlendOffset );
			pe->gaitBlendYaw = pe->gaitPoseYaw;
		}
		if ( clip ) {
			const int sample = transition->targetFrame - clip->firstFrame;
			gait->bank = sample / 256;
			gait->phase = sample % 256;
			gait->turnStart = 0;
		} else {
			CG_HoldPoseKey( &pe->legs, transition->targetFrame );
		}
		gait->support = 0;
		VectorScale( pe->gaitBlendOffset, 1 - fraction, gait->offset );
		VectorAdd( legs->origin, gait->offset, legs->origin );

		const float yaw = LerpAngle( pe->gaitBlendYaw, angles[YAW], fraction );
		const float turn = DEG2RAD( yaw - angles[YAW] );
		const float sine = sinf( turn ), cosine = cosf( turn );
		for ( int i = 0; i < 3; i++ ) {
			const float x = legs->axis[i][0], y = legs->axis[i][1];
			legs->axis[i][0] = x * cosine - y * sine;
			legs->axis[i][1] = x * sine + y * cosine;
		}
		angles[YAW] = yaw;
	} else {
		CG_PlantGaitFoot( cent, ci, gait, legs );
	}
	VectorSubtract( legs->origin, baseOrigin, pe->gaitPoseOffset );
	pe->gaitPoseYaw = angles[YAW];
}

// Both rigs listen to the same gameplay events. Each uses its own clip lengths,
// so the five-key beam cycle outside can run beside the 160-key ego performance.
// The server owns charge duration and contacts. A new action interrupts recovery.
static int CG_RushTime(const centity_t *cent, const clientInfo_t *ci) {
	const int until = cg.rushPoseUntil[cent->currentState.clientNum];
	const int elapsed = cg.time - until + AFTERLIVE_RUSH_DURATION;
	if (!ci->qcRushFirst[0] || !until || elapsed < 0 || cg.time-until >= 800 ||
	    (cent->currentState.eFlags & EF_DEAD) || cg_noPlayerAnims.integer || !cg_animSpeed.integer) return -1;
	if (cg.time >= until) {
		const int anim = cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT;
		if (cent->muzzleFlashTime >= until || anim == TORSO_DROP || anim == TORSO_RAISE ||
		    (cent->currentState.eFlags & EF_FIRING)) return -1;
	}
	return elapsed;
}

static void CG_RushSample(refEntity_t *part, int slot, int elapsed, int first, int view) {
	const int strike = cg.time - cg.rushStrikeAt[slot];
	const int count = view ? 19 : 13;
	float sample;
	if (elapsed >= AFTERLIVE_RUSH_DURATION) {
		first += 2*count;
		sample = (elapsed - AFTERLIVE_RUSH_DURATION) * (view ? 9.f : 24.f) / 800.f;
	} else if (cg.rushStrikeAt[slot] >= 0 && strike >= 0 && strike < 400) {
		first += count;
		sample = strike * (count-1) / 400.f;
	} else {
		// Six body strides and four camera cycles both finish on the stop key.
		sample = fmodf(elapsed * (view ? 4.f : 6.f) / AFTERLIVE_RUSH_DURATION, 1.f) * (count-1);
	}
	part->oldframe = first + (int)sample;
	part->frame = part->oldframe + 1;
	part->backlerp = 1 - (sample - (int)sample);
}

// Body and legs share the Index sequence IN (28), IDLE (53), OUT (22).
static void CG_PilotSample(const playerEntity_t *pe, int first, refEntity_t *part) {
	float t = (cg.time - pe->pilotStarted) * .03f;
	if (pe->pilotReleased) {
		first += 81;
		t = (cg.time - pe->pilotReleased) * .03f;
	} else if (t >= 27) {
		first += 28;
		t = fmodf(t - 27,52);
	}
	part->oldframe = first + (int)t;
	part->frame = part->oldframe + 1;
	part->backlerp = 1 - (t - (int)t);
}

static void CG_SlashSlide(playerEntity_t *pe, refEntity_t *part, int first, int layer, qboolean active) {
	float fraction;
	if (active) {
		float key = fmodf((cg.time-pe->qcSlideStarted)*.03f,50.f);
		part->oldframe = first + (int)key;
		part->frame = part->oldframe+1;
		part->backlerp = 1-(key-(int)key);
	}
	CG_TransitionPose(&pe->qcSlideTransition[layer],part,active,part->frame,110,&fraction);
}

static void CG_ClutchPose(centity_t *cent, refEntity_t *part, int view, int first, int action) {
	const int slot = cent->currentState.clientNum;
	const int shield = cg.barrierUntil[slot]-cg.time;
	const int drill = cg.drillUntil[slot]-cg.time;
	int mode = 0;
	float tick = 0, fraction;
	if (shield>0 && shield<=5000 && action==QCPOSE_IDLE) {
		mode = 1;
		tick = (5000-shield)*.03f;
		if (tick>=25) tick = view ? 26+fmodf(tick-25,5) : 25;
	} else if (drill>0 && drill<=3000) {
		const int elapsed = 3000-drill;
		mode = 2;
		// FP starts in 250 ms, when the server enables the beam. The
		// external rig only has a cycle, so blend directly into its pose.
		if (view && elapsed<250) tick = 32 + elapsed*20.f/250;
		else {
			const float cycle = cg.drillBeam[slot].until>cg.time ?
			    fmodf(elapsed*.03f,view ? 60.f : 10.f) : 0;
			tick = (view ? 53 : 26) + cycle;
		}
	} else if (view && cg.drillUntil[slot] && drill<=0 && drill>-500 && action==QCPOSE_IDLE) {
		mode = 3;
		tick = 114-drill*.03f;
	}
	if (mode) {
		part->oldframe = first+(int)tick;
		part->frame = part->oldframe+(tick>(int)tick);
		part->backlerp = 1-(tick-(int)tick);
	}
	CG_TransitionPose(&cent->pe.qcClutchTransition[view],part,mode,part->frame,
	    !view && mode==2 ? 210 : 80,&fraction);
}

static qboolean CG_IndexWeaponPose(centity_t *cent, const clientInfo_t *ci, refEntity_t *torso, refEntity_t *arms,
                                  qboolean activeHook) {
	playerEntity_t *pe = &cent->pe;
	int weapon = cent->currentState.weapon;
	int anim = cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT;
	int phase = torso->frame % 256;
	const int oldPhase = torso->oldframe % 256;
	const float legacyBacklerp = torso->backlerp;
	const qboolean hookBank = ci->qcHookFirst[0] && ci->qcHookFirst[1];
	const qboolean dualBank = ci->qcDualFirst[0] && ci->qcDualFirst[1];
	const qboolean dual = cg.afterliveDualUntil[cent->currentState.clientNum] > cg.time &&
	    weapon != WP_GRAPPLING_HOOK;
	const qboolean windingUp = anim == TORSO_ATTACK2 && (weapon != WP_GAUNTLET ||
	    (cent == &cg.predictedPlayerEntity && cg.predictedPlayerState.torsoTimer > 0));
	const qboolean hook = hookBank && (activeHook || windingUp);
	if (ci->qcHookAnimated) {
		if (hook && (!pe->qcHookPlaying || cg.time < pe->qcHookStarted)) {
			pe->qcHookStarted = cg.time;
			pe->qcHookReleased = 0;
		} else if (!hook && pe->qcHookPlaying) {
			pe->qcHookReleased = cg.time;
		}
		pe->qcHookPlaying = hook;
	}
	const qboolean hookReturn = ci->qcHookAnimated && !hook && pe->qcHookReleased > 0 &&
		cg.time >= pe->qcHookReleased && cg.time - pe->qcHookReleased < 567 &&
		cent->muzzleFlashTime <= pe->qcHookReleased && anim != TORSO_DROP && anim != TORSO_RAISE;
	const int slot = cent->currentState.clientNum;
	const int flameRemaining = cg.flamePoseUntil[slot] - cg.time;
	if (ci->qcBerserkFirst[0] && CG_BerserkVisible(slot) &&
	    ci->qcPoseModel[0] && ci->qcPoseModel[1] && !(cent->currentState.eFlags & EF_DEAD) &&
	    !cg_noPlayerAnims.integer && cg_animSpeed.integer) {
		for (int view=0; view<2; ++view) {
			refEntity_t *part = view ? arms : torso;
			float fraction;
			part->hModel = ci->qcPoseModel[view];
			CG_IndexBerserkFrames(cent,view,ci->qcBerserkFirst[view],part);
			CG_TransitionPose(&pe->qcBerserkTransition[view],part,1,part->frame,view ? 100 : 600,&fraction);
		}
		pe->qcPoseWeapon = 0;
		return qtrue;
	}
	const int flameElapsed = QC_FLAME_TIME - flameRemaining;
	const qboolean flame = ci->qcFlameFirst[0] && ci->qcFlameFirst[1] &&
		cg.flamePoseUntil[slot] && flameElapsed >= 0 &&
		(ci->qcFlameAnimated ? (flameElapsed < 1234 && anim != TORSO_DROP && anim != TORSO_RAISE &&
			cent->muzzleFlashTime <= cg.time - flameElapsed) : flameRemaining > 0);
	const int acidRemaining = cg.acidPoseUntil[cent->currentState.clientNum] - cg.time;
	const qboolean acid = ci->qcAcidFirst[0] && ci->qcAcidFirst[1] && acidRemaining > 0 && acidRemaining <= 750;
	const int totemRemaining = cg.totemPoseUntil[cent->currentState.clientNum] - cg.time;
	const qboolean totem = ci->qcTotemFirst[0] && ci->qcTotemFirst[1] && totemRemaining > 0 && totemRemaining <= 750;
	const int sentryRemaining = cg.sentryPoseUntil[slot] - cg.time;
	const int swarmRemaining = cg.grenadePoseUntil[slot] - cg.time;
	const int injectRemaining = cg.injectionPoseUntil[slot] - cg.time;
	// The trail persists for four seconds. Only the initial gesture lasts one.
	const int blast = cg.trailBlastUntil[slot];
	const int trailDuration = blast ? 600 : 1000;
	const int trailElapsed = cg.time - (blast ? blast-600 : cg.trailUntil[slot]-4000);
	const qboolean trail = ci->qcTrailFirst[0] && trailElapsed >= 0 && trailElapsed < trailDuration;
	const qboolean inject = ci->qcInjectFirst[0] && ci->qcInjectFirst[1] && injectRemaining > 0 && injectRemaining <= 1000;
	const int rushTime = CG_RushTime(cent,ci);
	if (ci->qcPilotFirst[0] && (pe->pilotStarted || pe->pilotReleased) &&
	    ci->qcPoseModel[0] && ci->qcPoseModel[1] && weapon > WP_NONE && weapon < WP_NUM_WEAPONS) {
		int grip = CG_QCGripBank(weapon);
		torso->hModel = ci->qcPoseModel[0];
		CG_PilotSample(pe,ci->qcPilotFirst[0]+103*grip,torso);
		if (pe->pilotStarted) {
			float t = Com_Clamp(0,29,(cg.time-pe->pilotStarted)*.03f);
			arms->hModel = ci->qcPoseModel[1];
			arms->oldframe = ci->qcPilotFirst[1]+30*grip+(int)t;
			arms->frame = arms->oldframe + (t < 29);
			arms->backlerp = 1 - (t - (int)t);
		} else {
			arms->hModel = ci->qcPoseModel[1];
			arms->frame = arms->oldframe = ci->qcPoseClips[1][grip][QCPOSE_IDLE].first;
			arms->backlerp = 0;
		}
		pe->qcPoseWeapon = 0;
		return qtrue;
	}
	const qboolean swarm = ci->qcSwarmFirst[0] && ci->qcSwarmFirst[1] && swarmRemaining > 0 && swarmRemaining <= 400;
	const qboolean sentry = ci->qcSentryFirst[0] && ci->qcSentryFirst[1] && sentryRemaining > 0 && sentryRemaining <= 750;
	const qboolean teleport = cg.orbPoseFrame[slot] == 176;
	const int sightStart = cg.sightPoseUntil[slot] - 800;
	const int sightElapsed = cg.time - sightStart;
	const qboolean sight = ci->qcSightFirst[0] && ci->qcSightFirst[1] && cg.sightPoseUntil[slot] &&
		sightElapsed >= 0 && sightElapsed < 1000 && cent->muzzleFlashTime <= sightStart &&
		anim != TORSO_DROP && anim != TORSO_RAISE;
	// The existing event deadline includes 500 ms for legacy models.
	const int orbElapsed = cg.time - (cg.orbPoseUntil[slot] - 500);
	const qboolean orb = ci->qcOrbFirst[0] && ci->qcOrbFirst[1] && cg.orbPoseUntil[slot] &&
		orbElapsed >= 0 && orbElapsed < (teleport ? 967 : 900) &&
		anim != TORSO_DROP && anim != TORSO_RAISE && cent->muzzleFlashTime <= cg.time - orbElapsed;
	if (!ci->qcPoseModel[0] || !ci->qcPoseModel[1] || !ci->qcGripTicks[0] ||
	    weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS || (cent->currentState.eFlags & EF_DEAD) ||
	    cg_noPlayerAnims.integer || !cg_animSpeed.integer || (dual && !dualBank) ||
	    (rushTime < 0 && !hook && !hookReturn && !flame && !acid && !totem && !sentry && !swarm && !inject && !trail && !orb && !sight && (phase < 134 || phase > 156)) ||
	    (anim != TORSO_STAND && anim != TORSO_STAND2 && anim != TORSO_ATTACK && anim != TORSO_ATTACK2 &&
	     anim != TORSO_DROP && anim != TORSO_RAISE)) {
		pe->qcPoseWeapon = 0;
		pe->qcHookBlend = 0;
		return qfalse;
	}
	CG_RegisterWeapon(weapon);
	if (!cg_weapons[weapon].qcDefaultWeapon && !flame) {
		pe->qcPoseWeapon = 0;
		pe->qcHookBlend = 0;
		return qfalse;
	}
	int bank = CG_QCGripBank(weapon);
	if (pe->qcPoseWeapon != weapon || cg.time < pe->qcPoseStarted) {
		pe->qcPoseWeapon = weapon;
		pe->qcPoseTorsoAnim = -1;
		pe->qcEquipStarted = cg.time;
		pe->qcTriggerStarted = -1;
		pe->qcTriggerReleased = -1;
		pe->qcTriggerHeld = qfalse;
		pe->qcHookBlend = 0;
		for (int view=0; view<2; ++view)
			pe->qcHookHoldKey[view] = ci->qcPoseClips[view][bank][QCPOSE_IDLE].first;
		memset(pe->qcDualTransition,0,sizeof(pe->qcDualTransition));
	}
	float previousHook = pe->qcHookBlend;
	if (hookBank && !ci->qcHookAnimated) {
		float step = Com_Clamp(0, 80, cg.time-pe->qcHookPoseTime);
		pe->qcHookPoseTime = cg.time;
		pe->qcHookBlend = Com_Clamp(0, 1, previousHook + step * (hook ? 1.f/110 : -1.f/160));
	}
	if (pe->qcPoseTorsoAnim != cent->currentState.torsoAnim) {
		pe->qcPoseTorsoAnim = cent->currentState.torsoAnim;
		pe->qcPoseStarted = cg.time;
	}
	qboolean continuous = weapon == WP_LIGHTNING || weapon == WP_GAUNTLET;
	qboolean held = continuous && (cent->currentState.eFlags & EF_FIRING);
	if (held && !pe->qcTriggerHeld) pe->qcTriggerStarted = cg.time;
	if (!held && pe->qcTriggerHeld) pe->qcTriggerReleased = cg.time;
	pe->qcTriggerHeld = held;
	int shot = continuous ? pe->qcTriggerStarted : cent->muzzleFlashTime;
	for (int view=0; view<2; ++view) {
		refEntity_t *part = view ? arms : torso;
		int action = QCPOSE_IDLE;
		int fireCount = ci->qcPoseClips[view][bank][QCPOSE_FIRE].count;
		float tick = (cg.time - pe->qcEquipStarted) * .03f;
		float fireTick = (cg.time - shot) * .03f;
		qboolean loop = qtrue;
		if (anim == TORSO_DROP || anim == TORSO_RAISE) {
			action = anim == TORSO_DROP ? QCPOSE_DROP : QCPOSE_RAISE;
			int duration = action == QCPOSE_DROP ? cgs.pmoveSettings.weaponDropTime : cgs.pmoveSettings.weaponRaiseTime;
			int count = ci->qcPoseClips[view][bank][action].count;
			tick = duration > 0 ? (cg.time-pe->qcPoseStarted) * (count-1.0f) / duration : count-1;
			loop = qfalse;
		} else if (shot > 0 && shot >= pe->qcEquipStarted && fireTick >= 0 &&
		           (held || (fireTick < fireCount && (!continuous || weapon == WP_GAUNTLET)))) {
			action = QCPOSE_FIRE;
			tick = fireTick;
			loop = held;
		}
		int first = ci->qcPoseClips[view][bank][action].first;
		int count = ci->qcPoseClips[view][bank][action].count;
		tick = loop ? fmodf(tick, count) : Com_Clamp(0, count-1, tick);
		int key = (int)tick;
		part->oldframe = first + key;
		part->frame = first + (loop ? (key+1)%count : (key+1<count ? key+1 : key));
		part->backlerp = 1 - (tick-key);
		part->hModel = ci->qcPoseModel[view];
		if (ci->qcClutchFirst[view])
			CG_ClutchPose(cent,part,view,ci->qcClutchFirst[view]+bank*(view ? 130 : 37),action);
		if (sight) {
			// Both VIZOR tracks have 31 samples at 30 Hz.
			const float sample = sightElapsed * .03f;
			const int step = (int)sample;
			part->oldframe = ci->qcSightFirst[view] + bank * 31 + step;
			part->frame = part->oldframe + 1;
			part->backlerp = 1 - (sample - step);
		}
		if (orb) {
			// Each grip contains the throw followed by the teleport, sampled at 30 Hz.
			const int throwCount = view ? 28 : 22;
			const int teleportCount = view ? 30 : 19;
			const int count = teleport ? teleportCount : throwCount;
			const int start = ci->qcOrbFirst[view] + bank * (throwCount + teleportCount) +
				(teleport ? throwCount : 0);
			const float sample = Com_Clamp(0, count - 1, orbElapsed * .03f);
			const int step = (int)sample;
			part->oldframe = start + step;
			part->frame = part->oldframe + (step + 1 < count);
			part->backlerp = 1 - (sample - step);
		}
		if (rushTime >= 0) {
			CG_RushSample(part,slot,rushTime,ci->qcRushFirst[view]+bank*(view ? 48 : 51),view);
			if (rushTime < 100) {
				part->oldframe = ci->qcPoseClips[view][bank][QCPOSE_IDLE].first;
				part->backlerp = 1 - rushTime * .01f;
			}
		}
		if (ci->qcTrailFirst[0]) {
			const int first = ci->qcTrailFirst[view] + bank*(view ? 31 : 79);
			if (trail) {
				const float key = trailElapsed*(view ? 30.f : 27.f)/trailDuration;
				part->oldframe = first+(int)key;
				part->frame = part->oldframe+1;
				part->backlerp = 1-(key-(int)key);
			}
			if (!view) CG_SlashSlide(pe,part,first+28,1,pe->qcSlideStarted && !trail && action==QCPOSE_IDLE);
		}
		if (inject) {
			// Both views use the game's one-second injection window.
			const int count = view ? 56 : 46;
			const float sample = (1000-injectRemaining)*(count-1)*.001f;
			part->oldframe = ci->qcInjectFirst[view] + bank*count + (int)sample;
			part->frame = part->oldframe + 1;
			part->backlerp = 1 - (sample - (int)sample);
		}
		if (swarm) {
			// Each grip has the left and right 17-key shoulder tracks in server order.
			const float sample = (400 - swarmRemaining) * .04f;
			const int track = bank * 2 + (cg.grenadeRight[slot] ? 1 : 0);
			part->oldframe = ci->qcSwarmFirst[view] + track * 17 + (int)sample;
			part->frame = part->oldframe + 1;
			part->backlerp = 1 - (sample - (int)sample);
		}
		if (totem || sentry) {
			// Both Index deployments have 27 body samples and 30 camera samples.
			const int count = view ? 30 : 27;
			const int remaining = sentry ? sentryRemaining : totemRemaining;
			const float cast = (750 - remaining) * (count - 1.0f) / 750;
			const int step = (int)cast;
			part->oldframe = (sentry ? ci->qcSentryFirst[view] : ci->qcTotemFirst[view]) + bank * count + step;
			part->frame = part->oldframe + 1;
			part->backlerp = 1 - (cast - step);
		}
		if (acid) {
			float cast = (750-acidRemaining)*30.0f/750;
			int step = (int)cast;
			part->oldframe = ci->qcAcidFirst[view] + bank*31 + step;
			part->frame = part->oldframe+1;
			part->backlerp = 1 - (cast-step);
		}
		if (flame) {
			// The Index animation includes the return to the weapon after the cast.
			const int keys = ci->qcFlameAnimated ? 38 : QC_FLAME_KEYS;
			float cast = ci->qcFlameAnimated ? flameElapsed * .03f :
				flameElapsed * (keys-1.0f) / QC_FLAME_TIME;
			int step = (int)cast;
			part->oldframe = ci->qcFlameFirst[view] + bank*keys + step;
			part->frame = part->oldframe + (step + 1 < keys);
			part->backlerp = 1 - (cast-step);
		}
		if (dualBank) {
			int dualFirst = ci->qcDualFirst[view] + bank*QC_DUAL_KEYS;
			int anchor = ci->qcPoseClips[view][bank][QCPOSE_IDLE].first;
			if (dual && ci->qcDualAnimated) {
				const int remaining = cg.afterliveDualUntil[slot] - cg.time;
				const int elapsed = 5000 - remaining;
				const int fire = cg.afterliveLeftShot[slot] ? DUAL_LEFT : DUAL_RIGHT;
				const int legs = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
				int stage = (legs == LEGS_IDLECR || legs == LEGS_WALKCR) ? DUAL_CROUCH : DUAL_IDLE;
				float sample = fmodf(elapsed * .03f, ci->qcDualClips[view][bank][stage].count);
				if (action == QCPOSE_DROP || action == QCPOSE_RAISE) {
					stage = action == QCPOSE_DROP ? DUAL_DROP : DUAL_RAISE;
					sample = tick * (ci->qcDualClips[view][bank][stage].count-1) / (count > 1 ? count-1 : 1);
				} else if (shot > 0 && shot >= cg.time - elapsed && fireTick >= 0 &&
				           (held || fireTick < ci->qcDualClips[view][bank][fire].count)) {
					stage = fire;
					sample = fmodf(fireTick, ci->qcDualClips[view][bank][fire].count);
				} else if (view && elapsed < 827) {
					stage = DUAL_RAISE;
					sample = (elapsed - 160) * .03f;
				} else if (view && remaining <= 167) {
					stage = DUAL_DROP;
					sample = (167 - remaining) * .03f;
				}
				int length = ci->qcDualClips[view][bank][stage].count;
				sample = Com_Clamp(0,length-1,sample);
				part->oldframe = ci->qcDualClips[view][bank][stage].first + (int)sample;
				part->frame = part->oldframe + ((int)sample+1 < length);
				part->backlerp = 1 - (sample - (int)sample);
				anchor = ci->qcDualClips[view][bank][view ? DUAL_RAISE : DUAL_IDLE].first;
			} else if (dual) {
				anchor = dualFirst + (weapon==WP_GAUNTLET ? 156 : 155)-QC_DUAL_FIRST_LEGACY_KEY;
				part->oldframe = dualFirst + (int)Com_Clamp(0,QC_DUAL_KEYS-1,oldPhase-QC_DUAL_FIRST_LEGACY_KEY);
				part->frame = dualFirst + phase-QC_DUAL_FIRST_LEGACY_KEY;
				part->backlerp = legacyBacklerp;
			}
			float fraction;
			CG_TransitionPose(&pe->qcDualTransition[view],part,dual,anchor,160,&fraction);
		}
		if (ci->qcHookAnimated && (hook || hookReturn)) {
			// Eleven legacy single-frame grips precede the Index tracks.
			const int start = ci->qcHookFirst[view] + 11 + bank * (view ? 30 : 91);
			const float elapsed = (cg.time - pe->qcHookStarted) * .03f;
			const float releaseKey = Com_Clamp(0,12,(pe->qcHookReleased - pe->qcHookStarted) * .03f);
			const float sample = hook ? Com_Clamp(0,12,elapsed) :
				releaseKey + (29 - releaseKey) * (cg.time - pe->qcHookReleased) / 567.0f;
			const int step = (int)sample;
			part->oldframe = start + step;
			part->frame = part->oldframe + (step < 29);
			part->backlerp = 1 - (sample - step);
			if (!view && hook && elapsed >= 12) {
				const float hold = fmodf(elapsed - 12, 60);
				part->oldframe = start + 30 + (int)hold;
				part->frame = part->oldframe + 1;
				part->backlerp = 1 - (hold - (int)hold);
			}
		} else if (pe->qcHookBlend > 0 || previousHook > 0) {
			float blend = pe->qcHookBlend;
			part->oldframe = pe->qcHookHoldKey[view];
			part->frame = ci->qcHookFirst[view] + bank;
			part->backlerp = 1 - blend*blend*(3-2*blend);
		} else {
			pe->qcHookHoldKey[view] = part->backlerp >= .5f ? part->oldframe : part->frame;
		}
	}
	if (ci->qcBerserkFirst[0]) {
		for (int view=0; view<2; ++view) {
			refEntity_t *part = view ? arms : torso;
			float fraction;
			CG_TransitionPose(&pe->qcBerserkTransition[view],part,0,part->frame,120,&fraction);
		}
	}
	if (rushTime >= 0 || flame || acid || totem || sentry || swarm || inject || trail || orb || sight || hookReturn) pe->qcEquipStarted = cg.time;
	return qtrue;
}

static qboolean CG_PresentGrip( centity_t *cent, refEntity_t *torso ) {
	playerEntity_t *pe = &cent->pe;
	const int bank = CG_QCGripBank( cent->currentState.weapon );
	float fraction;

	// Ability and recoil poses have their own presentation and timing.
	if ( (cent->currentState.eFlags & EF_DEAD) || cg_noPlayerAnims.integer ||
			!cg_animSpeed.integer || !pe->torso.animation ||
			torso->oldframe < 0 || torso->oldframe >= 11 * 256 || torso->frame < 0 ||
			torso->frame / 256 != bank || torso->frame % 256 >= 160 ) {
		pe->gripTransition.model = 0;
		return qfalse;
	}
	if ( !CG_TransitionPose( &pe->gripTransition, torso, bank,
			bank * 256 + pe->torso.animation->firstFrame, 100, &fraction ) ) {
		return qfalse;
	}
	CG_HoldPoseKey( &pe->torso, pe->gripTransition.targetFrame - bank * 256 );
	pe->supportFrame = torso->backlerp >= .5f ? torso->oldframe : torso->frame;
	return qtrue;
}

// Sample the rendered ankles independently of the gait controller. Anarki's
// contact surface moves with the board, so report its local coordinates.
static void CG_TraceRunContacts(const centity_t *cent, const clientInfo_t *ci, const refEntity_t *legs) {
	orientation_t ankle, board;
	vec3_t point[2], delta;
	vec3_t roll[2] = {{0}};
	const qboolean riding = !Q_stricmp(ci->modelName, "iqm_anw_rig");
	if (riding && !trap_R_LerpTag(&board, legs->hModel, legs->oldframe, legs->frame, 1-legs->backlerp, "DEF-board")) return;
	for (int side=0; side<2; ++side) {
		if (!trap_R_LerpTag(&ankle, legs->hModel, legs->oldframe, legs->frame, 1-legs->backlerp,
				CG_RunAnkle(ci, side+1))) return;
		if (riding) {
			VectorSubtract(ankle.origin, board.origin, delta);
			for (int i=0; i<3; ++i) point[side][i] = DotProduct(delta, board.axis[i]);
		} else {
			VectorCopy(legs->origin, point[side]);
			for (int i=0; i<3; ++i) VectorMA(point[side], ankle.origin[i], legs->axis[i], point[side]);
			if (!Q_stricmp(ci->modelName, "iqm_slw_rig")) CG_SkateRollAxis(legs, side+1, &ankle, roll[side]);
		}
	}
	CG_Printf("runcontact %s %d %d %d %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.6f %.6f %.6f %.6f\n",
		ci->modelName, cg.time, (int)cent->currentState.angles2[YAW], legs->oldframe, legs->frame,
		1-legs->backlerp, point[0][0], point[0][1], point[0][2], point[1][0], point[1][1], point[1][2],
		roll[0][0], roll[0][1], roll[1][0], roll[1][1]);
}

void CG_TraceSupportHand(const refEntity_t *part, int view, int weapon) {
    orientation_t hand, tag;
    vec3_t delta;
    float t = 1 - part->backlerp;
    if (cg_debugAnim.integer != 4) return;
    if ((!trap_R_LerpTag(&hand,part->hModel,part->oldframe,part->frame,t,"DEF-hand.L") &&
         !trap_R_LerpTag(&hand,part->hModel,part->oldframe,part->frame,t,"RB-hand.L")) ||
        !trap_R_LerpTag(&tag,part->hModel,part->oldframe,part->frame,t,"tag_weapon")) return;
    VectorSubtract(hand.origin,tag.origin,delta);
    CG_Printf("SupportHand %d %d %d %d %d %.4f %.4f %.4f %.4f\n",cg.time,view,weapon,
              part->oldframe,part->frame,t,DotProduct(delta,tag.axis[0]),
              DotProduct(delta,tag.axis[1]),DotProduct(delta,tag.axis[2]));
    if (trap_R_LerpTag(&hand,part->hModel,part->oldframe,part->frame,t,"DEF-hand.R") ||
        trap_R_LerpTag(&hand,part->hModel,part->oldframe,part->frame,t,"RB-hand.R")) {
        VectorSubtract(hand.origin,tag.origin,delta);
        CG_Printf("GripHandR %d %d %d %d %d %.4f %.4f %.4f %.4f\n",cg.time,view,weapon,
                  part->oldframe,part->frame,t,DotProduct(delta,tag.axis[0]),
                  DotProduct(delta,tag.axis[1]),DotProduct(delta,tag.axis[2]));
    }
}

// The IQM renderer interpolates two frame indices. A held special can
// finish between snapshots, including when Berserk restores another bank.
static void CG_SupportTransition(centity_t *cent, const clientInfo_t *ci, refEntity_t *part) {
    playerEntity_t *pe = &cent->pe;
    int phase = part->frame % 256;
    int mode = phase == 215 && ci->hasHookGripPose ? 1 :
               part->frame >= 11*256 ? 2 :
               !Q_stricmp(ci->modelName,"iqm_dsw_rig") && CG_BerserkVisible(cent->currentState.clientNum) ? 3 :
               ci->pilotPoseModel && phase >= 160 && phase <= 172 ? 4 :
               !Q_stricmp(ci->modelName,"iqm_rnw_rig") && phase >= 176 && phase <= 191 ? 5 :
               (ci->sentryPoseModel || ci->totemPoseModel || !Q_stricmp(ci->modelName,"iqm_rnw_rig")) &&
               phase >= 160 && phase <= 190 ? 6 :
               ci->trailPoseModel && phase >= 201 && phase <= 213 ? 6 : 0;
    int target = part->backlerp > .5f ? part->oldframe : part->frame;
    if (pe->supportModel != part->hModel || cg.time < pe->supportTime ||
        cg.time-pe->supportTime > 150 || (cent->currentState.eFlags & EF_DEAD)) {
        pe->supportUntil = 0;
    } else if (pe->supportMode != mode ||
               ((pe->supportUntil > cg.time || (target/256==2 && pe->supportFrame%256==155)) &&
                !Q_stricmp(ci->modelName,"iqm_dsw_rig") &&
                pe->supportBank != target/256)) {
        pe->supportFrom = pe->supportFrame;
        pe->supportStart = cg.time;
        pe->supportUntil = cg.time + (mode==6 || pe->supportMode==6 ? 90 : 200);
    }
    pe->supportMode = mode;
    pe->supportBank = target/256;
    pe->supportModel = part->hModel;
    pe->supportTime = cg.time;
    // A baked recoil pose has already put Strogg's hand back on the grip.
    // Finish the Peeker return here so it cannot resume between shots.
    if (ci->pilotPoseModel && phase >= 218) {
        pe->supportUntil = 0;
    }
    if (pe->supportUntil > cg.time && phase < 218) {
        float t = (float)(cg.time-pe->supportStart)/(pe->supportUntil-pe->supportStart);
        part->oldframe = pe->supportFrom;
        part->frame = target;
        part->backlerp = 1-t*t*(3-2*t);
    }
    pe->supportFrame = part->backlerp > .5f ? part->oldframe : part->frame;
}

static qboolean CG_UsingHookLegs(const centity_t *cent, const clientInfo_t *ci) {
	if (!cgs.media.athenaActiveLegs || Q_stricmp(ci->modelName, "iqm_atw_rig")) return qfalse;
	for (int i=0; i<cg.snap->numEntities; ++i) {
		const entityState_t *s = &cg.snap->entities[i];
		if (s->eType==ET_MISSILE && s->generic1==AFTERLIVE_HOOK_MARKER &&
			s->otherEntityNum==cent->currentState.clientNum) return qtrue;
	}
	return qfalse;
}

static qhandle_t CG_RangerOutfitSkin( const char *path, qhandle_t fallback, qhandle_t *skin, qboolean *tried ) {
	if ( !*tried ) {
		*tried = qtrue;
		*skin = trap_R_RegisterSkin( path );
	}
	return *skin ? *skin : fallback;
}

static void CG_RangerDirectionalJump( centity_t *cent, const clientInfo_t *ci, refEntity_t *legs ) {
	const entityState_t *state = &cent->currentState;
	playerEntity_t *pe = &cent->pe;
	const int anim = state->legsAnim & ~ANIM_TOGGLEBIT;
	const animation_t *jump = &ci->animations[LEGS_JUMP];
	const animation_t *land = &ci->animations[LEGS_LAND];
	const int end = land->firstFrame + land->numFrames;

	// Lock the bank on takeoff. Steering in midair keeps the original pose and recovery.
	if ( state->legsAnim != pe->rangerJumpAnim && (anim == LEGS_JUMP || anim == LEGS_JUMPB) ) {
		const int direction = state->angles2[YAW];
		pe->rangerJumpBank = 0;
		if ( anim == LEGS_JUMP && state->pos.trDelta[2] > 0 ) {
			// The Ranger IQM stores left and right jumps at the standard 256-frame bank offsets.
			pe->rangerJumpBank = direction == 2 ? 256 : direction == 6 ? 512 : 0;
		}
	}
	pe->rangerJumpAnim = state->legsAnim;
	if ( legs->oldframe >= jump->firstFrame && legs->oldframe < end ) {
		legs->oldframe += pe->rangerJumpBank;
	}
	if ( legs->frame >= jump->firstFrame && legs->frame < end ) {
		legs->frame += pe->rangerJumpBank;
	}
}

typedef struct {
	int first, count, denseFirst;
} rangerAirTrack_t;

static const rangerAirTrack_t *CG_RangerAirTrack( int frame ) {
	// Matches the eight tracks appended by bake_ranger_air_detail.py.
	static const rangerAirTrack_t tracks[] = {
		{ 143, 9, 3970 }, { 152, 8, 4003 },
		{ 160, 8, 4032 }, { 168, 6, 4061 },
		{ 399, 9, 4082 }, { 408, 8, 4115 },
		{ 655, 9, 4144 }, { 664, 8, 4177 }
	};
	for ( int i = 0; i < ARRAY_LEN( tracks ); ++i ) {
		if ( frame >= tracks[i].first && frame < tracks[i].first + tracks[i].count ) {
			return &tracks[i];
		}
	}
	return NULL;
}

static void CG_RangerRefineAirPose( refEntity_t *legs ) {
	const rangerAirTrack_t *from = CG_RangerAirTrack( legs->oldframe );
	const rangerAirTrack_t *to = CG_RangerAirTrack( legs->frame );
	const int subdivisions = 4;

	if ( from && from == to ) {
		const int last = (to->count - 1) * subdivisions;
		const float phase = Com_Clamp( 0, last, subdivisions *
			(legs->frame - to->first + (legs->oldframe - legs->frame) * legs->backlerp) );
		const int key = (int)phase;
		legs->oldframe = to->denseFirst + key;
		legs->frame = legs->oldframe + (key < last);
		legs->backlerp = 1 - (phase - key);
		return;
	}
	// Crossfades between different clips keep their selected endpoint and blend fraction.
	if ( from ) {
		legs->oldframe = from->denseFirst + subdivisions * (legs->oldframe - from->first);
	}
	if ( to ) {
		legs->frame = to->denseFirst + subdivisions * (legs->frame - to->first);
	}
}

static void CG_AlignEgoLegs( refEntity_t *legs, const centity_t *cent, qboolean keepFootContact ) {
	vec3_t poseOffset;
	VectorSubtract( legs->origin, cent->lerpOrigin, poseOffset );
	vec3_t legsAngles;
	vectoangles( legs->axis[0], legsAngles );
	const float turn = DEG2RAD( AngleSubtract( cg.refdefViewAngles[YAW], legsAngles[YAW] ) );
	const float sine = sinf(turn), cosine = cosf(turn);

	for ( int i = 0; i < 3; ++i ) {
		const float x = legs->axis[i][0], y = legs->axis[i][1];
		legs->axis[i][0] = x * cosine - y * sine;
		legs->axis[i][1] = x * sine + y * cosine;
	}
	// Preserve the backward stance correction in the new yaw basis.
	if ( keepFootContact ) {
		const float x = poseOffset[0], y = poseOffset[1];
		poseOffset[0] = x * cosine - y * sine;
		poseOffset[1] = x * sine + y * cosine;
	} else {
		poseOffset[0] = poseOffset[1] = 0;
	}
	VectorAdd( cg.egoBodyOrigin, poseOffset, legs->origin );
	VectorCopy( legs->origin, legs->oldorigin );

	if ( cg_debugAnim.integer == 7 ) {
		vec3_t egoAngles;
		vectoangles( legs->axis[0], egoAngles );
		CG_Printf( "ego_sync %d %.2f %.2f %.2f %.3f %.3f\n", cg.time,
			AngleNormalize360( cg.refdefViewAngles[YAW] ), legsAngles[YAW], egoAngles[YAW],
			legs->origin[0] - cg.egoBodyOrigin[0], legs->origin[1] - cg.egoBodyOrigin[1] );
	}
}

// Frame the near hip armor while keeping each vertex on the sole plane fixed.
// Only the camera-facing copy uses this transform. Its Z always matches the rig.
static void CG_FrameEgoLegs( refEntity_t *ego, float pitch, qboolean rangerMotion ) {
	const vec3_t yawAngles = { 0, cg.refdefViewAngles[YAW], 0 };
	const float down = Com_Clamp( 0, 1, (pitch - 20.f) / 60.f );
	const float soleZ = cg.egoBodyOrigin[2] + MINS_Z;
	float framing = cg_animEyeLookForward.value * down /
		(cg.predictedPlayerState.viewheight - MINS_Z);
	vec3_t forward;
	if ( !cg_afterliveEgoCamera.integer || cg.zoomed || !framing ) return;
	AngleVectors( yawAngles, forward, NULL, NULL );
	// Backward momentum and the visible waist persist across takeoff.
	if ( rangerMotion ) {
		const float speed = -DotProduct( cg.predictedPlayerState.velocity, forward );
		const float bottomAngle = DEG2RAD( pitch + .5f * cg.refdef.fov_y );
		orientation_t waist;
		if ( speed > 0 && bottomAngle > M_PI * .5f &&
				trap_R_LerpTag( &waist, ego->hModel, ego->oldframe, ego->frame,
					1 - ego->backlerp, "tag_torso" ) ) {
			vec3_t relative;
			VectorSubtract( ego->origin, cg.refdef.vieworg, relative );
			for ( int i = 0; i < 3; ++i ) {
				VectorMA( relative, waist.origin[i], ego->axis[i], relative );
			}
			const float aboveSole = relative[2] + cg.refdef.vieworg[2] - soleZ;
			if ( aboveSole > 1.f ) {
				// Keep the front rim of Ranger's open waist behind the lower screen edge.
				const float rimRadius = 12.f;
				const float edge = -relative[2] / tanf( bottomAngle );
				const float needed = (DotProduct( relative, forward ) + rimRadius - edge) / aboveSole;
				const float weight = Com_Clamp( 0, 1, speed / 160.f ) * down;
				if ( needed > framing ) framing += weight * (needed - framing);
			}
		}
	}
	VectorMA( ego->origin, -(ego->origin[2] - soleZ) * framing, forward, ego->origin );
	VectorCopy( ego->origin, ego->oldorigin );
	for ( int i = 0; i < 3; ++i ) {
		VectorMA( ego->axis[i], -ego->axis[i][2] * framing, forward, ego->axis[i] );
	}
	ego->nonNormalizedAxes = qtrue;
}

/* Share aim pitch between waist and pelvis around the existing support foot. */
static void CG_LeanConnectedPelvis( const centity_t *cent, const clientInfo_t *ci,
		const contactGait_t *gait, refEntity_t *legs ) {
	vec3_t localPivot = { 0, 0, 0 }, right, axis[3];
	int count = 0;
	float pitch = Com_Clamp( -7, 7, AngleNormalize180( cent->pe.torso.pitchAngle ) * .16f );
	if ( fabsf( pitch ) < .01f || cent->currentState.groundEntityNum == ENTITYNUM_NONE ) {
		return;
	}
	for ( int foot = 1; foot <= 2; ++foot ) {
		orientation_t ankle;
		if ( gait && gait->support && gait->support != foot ) {
			continue;
		}
		if ( trap_R_LerpTag( &ankle, legs->hModel, legs->oldframe, legs->frame,
				1 - legs->backlerp, CG_RunAnkle( ci, foot ) ) ) {
			VectorAdd( localPivot, ankle.origin, localPivot );
			++count;
		}
	}
	if ( !count || !VectorNormalize2( legs->axis[1], right ) ) {
		return;
	}
	VectorScale( localPivot, 1.f / count, localPivot );
	for ( int i = 0; i < 3; ++i ) {
		vec3_t difference;
		RotatePointAroundVector( axis[i], right, legs->axis[i], pitch );
		VectorSubtract( legs->axis[i], axis[i], difference );
		VectorMA( legs->origin, localPivot[i], difference, legs->origin );
	}
	AxisCopy( axis, legs->axis );
}

void CG_Player( centity_t *cent ) {
	refEntity_t unleanedLegs;
	clientInfo_t	*ci;
	refEntity_t		legs;
	refEntity_t		torso;
	refEntity_t		head;
	int				clientNum;
	int				renderfx;
	qboolean		shadow;
	float			shadowPlane;
#ifdef MISSIONPACK
	refEntity_t		skull;
	refEntity_t		powerup;
	int				t;
	float			c;
	float			angle;
	vec3_t			dir, angles;
#endif
	qboolean		darken;
	byte			deadColor[4];
	qboolean palette;
	qboolean rigifyTracks;
	qboolean localRangerOutfit;
	qhandle_t rangerMotionModel = 0;
	contactGait_t *gait;
	int hues[3], paletteScale = 1;

	// the client number is stored in clientNum.  It can't be derived
	// from the entity number, because a single client may have
	// multiple corpses on the level using the same clientinfo
	clientNum = cent->currentState.clientNum;
	if ( (unsigned) clientNum >= MAX_CLIENTS ) {
		CG_Error( "Bad clientNum on player entity" );
	}
	ci = &cgs.clientinfo[ clientNum ];

	// it is possible to see corpses from disconnected players that may
	// not have valid clientinfo
	if ( !ci->infoValid ) {
		return;
	}
	localRangerOutfit = cgs.qcActive && cent->currentState.number == cg.clientNum &&
		!Q_stricmp(ci->modelName, "iqm_rnw_rig");
	if ( localRangerOutfit && cg_afterliveRangerMotion.integer ) {
		if ( !cgs.media.rangerMotionLegsTried ) {
			cgs.media.rangerMotionLegsTried = qtrue;
			cgs.media.rangerMotionLegs = trap_R_RegisterModel(
				"models/players/iqm_rnw_rig/lower_qc_air_detail.iqm" );
			cgs.media.rangerAirDetailAvailable = cgs.media.rangerMotionLegs != 0;
			if ( !cgs.media.rangerMotionLegs ) {
				cgs.media.rangerMotionLegs = trap_R_RegisterModel(
					"models/players/iqm_rnw_rig/lower_qc_directions.iqm" );
			}
		}
		rangerMotionModel = cgs.media.rangerMotionLegs;
	}

	// get the player model information
	renderfx = 0;
	if ( cent->currentState.number == cg.snap->ps.clientNum) {
		if (!cg.renderingThirdPerson) {
			renderfx = RF_THIRD_PERSON;			// only draw in mirrors
		} else {
			if (cg_cameraMode.integer) {
				return;
			}
		}
	}

	if ( cg_deadBodyDarken.integer && cent->currentState.eFlags & EF_DEAD )
		darken = qtrue;
	else
		darken = qfalse;
	// retail 0x10041ab6: a dead body takes cg_deadBodyColor (0xRRGGBBAA);
	// the colour bytes are doubled (to 255) unless r_colorCorrectActive is
	// set, the alpha byte is used as is
	if ( darken ) {
		const int color = cg_deadBodyColor.integer;
		const int scale = trap_Cvar_VariableValue( "r_colorCorrectActive" ) == 0 ? 2 : 1;
		int channel;
		for ( channel = 0; channel < 3; channel++ ) {
			const int value = ( ( color >> ( 24 - 8 * channel ) ) & 0xff ) * scale;
			deadColor[channel] = (byte)( value > 255 ? 255 : value );
		}
		deadColor[3] = (byte)( color & 0xff );
	}

	palette = useLocalPalette && !darken && cent->currentState.number == cg.clientNum;
	if ( ci->qcBrightSide ) {
		paletteScale = trap_Cvar_VariableValue("r_colorCorrectActive") == 0 ? 2 : 1;
	}
	if (palette) {
		trap_Cvar_Update(&localPalette);
		palette = localPalette.string[0] != 0;
	}
	if (palette) {
		Q_ParsePlayerPalette(localPalette.string, hues);
		paletteScale = trap_Cvar_VariableValue("r_colorCorrectActive") == 0 ? 2 : 1;
	}

	memset( &legs, 0, sizeof(legs) );
	memset( &torso, 0, sizeof(torso) );
	memset( &head, 0, sizeof(head) );

	// get the rotation information
	const qboolean activeHook = CG_UsingHookLegs(cent, ci);
	qboolean abilityPose = activeHook || cg.barrierUntil[clientNum] > cg.time || cg.drillUntil[clientNum] > cg.time;
	gait = CG_UpdateContactGait( cent, ci, activeHook, rangerMotionModel != 0 || ci->sharedAirTracks );
	CG_PlayerAngles( cent, legs.axis, torso.axis, head.axis, gait );
	
	// get the animation state (after rotation, to allow feet shuffle)
	CG_PlayerAnimation( cent, &legs.oldframe, &legs.frame, &legs.backlerp,
		 &torso.oldframe, &torso.frame, &torso.backlerp );

	// The optional Visor IQM has additional pose tracks at 256-frame offsets.
	// Select them for rendering only, keeping the shared animation state intact.
	if ( ci->visorIQM ) {
		const int direction = cent->currentState.angles2[YAW];
		const int stance = ( direction == 2 ) ? 256 : ( direction == 6 ) ? 512 : 0;
		legs.oldframe += stance;
		legs.frame += stance;
		if ( cent->currentState.weapon == WP_RAILGUN ) {
			torso.oldframe += 256;
			torso.frame += 256;
		}
	}
	rigifyTracks = !Q_stricmp( ci->modelName, "iqm_rnf_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_slf_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_sof_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_stf_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_vsf_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_bjn_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_cln_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_dkn_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_dsn_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_ein_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_gan_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_viw_rig" ) || !Q_stricmp( ci->modelName, "iqm_stw_rig" ) || !Q_stricmp( ci->modelName, "iqm_sow_rig" ) || !Q_stricmp( ci->modelName, "iqm_slw_rig" ) || !Q_stricmp( ci->modelName, "iqm_sbw_rig" ) || !Q_stricmp( ci->modelName, "iqm_rnw_rig" ) || !Q_stricmp( ci->modelName, "iqm_nyw_rig" ) || !Q_stricmp( ci->modelName, "iqm_kew_rig" ) || !Q_stricmp( ci->modelName, "iqm_gaw_rig" ) || !Q_stricmp( ci->modelName, "iqm_eiw_rig" ) || !Q_stricmp( ci->modelName, "iqm_dsw_rig" ) || !Q_stricmp( ci->modelName, "iqm_dkw_rig" ) || !Q_stricmp( ci->modelName, "iqm_clw_rig" ) || !Q_stricmp( ci->modelName, "iqm_atw_rig" ) || !Q_stricmp( ci->modelName, "iqm_bjw_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_anw_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_anq_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_stn_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_sor_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_slh_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_sbn_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_nyx_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_ken_rig" ) ||
		!Q_stricmp( ci->modelName, "iqm_atf_rig" );
	if ( rigifyTracks ) {
		const int anim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
		if ( anim == LEGS_WALK || anim == LEGS_RUN ) {
			const int direction = cent->currentState.angles2[YAW];
			const int bank = direction == 2 ? 256 : direction == 6 ? 512 : 0;
			legs.oldframe += bank;
			legs.frame += bank;
		}
	}
	if ( gait && gait->anim ) {
		CG_GaitFrames( gait, CG_ContactGaitClip(ci, gait->anim, gait->cardinal), &legs );
	}
	if ( !Q_stricmp( ci->modelName, "iqm_anw_rig" ) || !Q_stricmp( ci->modelName, "iqm_viw_rig" ) || !Q_stricmp( ci->modelName, "iqm_stw_rig" ) || !Q_stricmp( ci->modelName, "iqm_sow_rig" ) || !Q_stricmp( ci->modelName, "iqm_slw_rig" ) || !Q_stricmp( ci->modelName, "iqm_sbw_rig" ) || !Q_stricmp( ci->modelName, "iqm_rnw_rig" ) || !Q_stricmp( ci->modelName, "iqm_nyw_rig" ) || !Q_stricmp( ci->modelName, "iqm_kew_rig" ) || !Q_stricmp( ci->modelName, "iqm_gaw_rig" ) || !Q_stricmp( ci->modelName, "iqm_eiw_rig" ) || !Q_stricmp( ci->modelName, "iqm_dsw_rig" ) || !Q_stricmp( ci->modelName, "iqm_dkw_rig" ) || !Q_stricmp( ci->modelName, "iqm_clw_rig" ) || !Q_stricmp( ci->modelName, "iqm_atw_rig" ) || !Q_stricmp( ci->modelName, "iqm_bjw_rig" ) ) {
        int offset = 256 * CG_QCGripBank(cent->currentState.weapon);
        if (!Q_stricmp(ci->modelName,"iqm_bjw_rig") && cent->currentState.weapon != WP_GRAPPLING_HOOK &&
            cg.afterliveDualUntil[cent->currentState.clientNum] > cg.time) offset += 11 * 256;
        if (!(ci->qcOrbFirst[0] && ci->qcOrbFirst[1]) &&
            !Q_stricmp(ci->modelName,"iqm_rnw_rig") && !(cent->currentState.eFlags & EF_DEAD)) {
            int slot=cent->currentState.clientNum;
            int remaining=cg.orbPoseUntil[slot]-cg.time;
            if (remaining>0 && remaining<=500) {
                float phase=cg.orbPoseFrame[slot]==160 ? CG_AbilityReleasePhase(500-remaining,500,15.0f,6.0f)
                    : (500-remaining)*0.03f;
                int step=(int)phase;
                torso.oldframe=cg.orbPoseFrame[slot]+step;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-step);
            }
        }
        if (!Q_stricmp(ci->modelName,"iqm_anw_rig") && !(ci->qcInjectFirst[0] && ci->qcInjectFirst[1]) && !(cent->currentState.eFlags & EF_DEAD)) {
            int remaining=cg.injectionPoseUntil[cent->currentState.clientNum]-cg.time;
            if (remaining>0 && remaining<=1000) {
                float phase=(1000-remaining)*0.03f;
                int frame=(int)phase;
                torso.oldframe=160+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->sightPoseModel && !(ci->qcSightFirst[0] && ci->qcSightFirst[1]) &&
            !(cent->currentState.eFlags & EF_DEAD)) {
            int remaining=cg.sightPoseUntil[cent->currentState.clientNum]-cg.time;
            if (remaining>0 && remaining<=800) {
                float phase=(800-remaining)*0.03f;
                int frame=(int)phase;
                torso.oldframe=160+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->ghostPoseModel && !(cent->currentState.eFlags & EF_DEAD)) {
            int slot=cent->currentState.clientNum;
            int remaining=cg.ghostPoseUntil[slot]-cg.time;
            float phase=-1.0f;
            if (slot==cg.snap->ps.clientNum && cg.afterliveGhostUntil>cg.time)
                phase=Com_Clamp(0,12,(2500-(cg.afterliveGhostUntil-cg.time))*.03f);
            else if (slot==cg.snap->ps.clientNum && cg.afterliveGhostUntil>0 &&
                     cg.time-cg.afterliveGhostUntil<400)
                phase=(400-(cg.time-cg.afterliveGhostUntil))*.03f;
            else if (remaining>0 && remaining<=400)
                phase=remaining*.03f;
            if (phase>=0) {
                int frame=(int)phase;
                torso.oldframe=160+frame;
                torso.frame=torso.oldframe+(frame<12);
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->grenadePoseModel && !(cent->currentState.eFlags & EF_DEAD)) {
            int remaining=cg.grenadePoseUntil[cent->currentState.clientNum]-cg.time;
            if (remaining>0 && remaining<=400) {
                float phase=(400-remaining)*16.0f/400;
                int frame=(int)phase;
                torso.oldframe=(cg.grenadeRight[cent->currentState.clientNum] ? 177 : 160)+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->flamePoseModel && !ci->qcFlameAnimated && !(cent->currentState.eFlags & EF_DEAD)) {
            int remaining=cg.flamePoseUntil[cent->currentState.clientNum]-cg.time;
            if (remaining>0 && remaining<=400) {
                float phase=(400-remaining)*16.0f/400;
                int frame=(int)phase;
                torso.oldframe=160+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->sentryPoseModel && !(cent->currentState.eFlags & EF_DEAD)) {
            int remaining=cg.sentryPoseUntil[cent->currentState.clientNum]-cg.time;
            if (remaining>0 && remaining<=750) {
                float phase=CG_AbilityReleasePhase(750-remaining,750,30.0f,9.0f);
                int frame=(int)phase;
                torso.oldframe=160+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->totemPoseModel && !(cent->currentState.eFlags & EF_DEAD)) {
            int remaining=cg.totemPoseUntil[cent->currentState.clientNum]-cg.time;
            if (remaining>0 && remaining<=750) {
                float phase=CG_AbilityReleasePhase(750-remaining,750,30.0f,6.0f);
                int frame=(int)phase;
                torso.oldframe=160+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->acidPoseModel && !(cent->currentState.eFlags & EF_DEAD)) {
            int remaining=cg.acidPoseUntil[cent->currentState.clientNum]-cg.time;
            if (remaining>0 && remaining<=750) {
                float phase=(750-remaining)*30.0f/750;
                int frame=(int)phase;
                torso.oldframe=160+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->rushPoseModel && !(cent->currentState.eFlags & EF_DEAD)) {
            int remaining=cg.rushPoseUntil[cent->currentState.clientNum]-cg.time;
            if (remaining>0 && remaining<=AFTERLIVE_RUSH_DURATION) {
                float phase=(AFTERLIVE_RUSH_DURATION-remaining)*50.0f/AFTERLIVE_RUSH_DURATION;
                int frame=(int)phase;
                torso.oldframe=160+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
            }
        }
        if (ci->trailPoseModel && !ci->qcTrailFirst[0] && !(cent->currentState.eFlags & EF_DEAD)) {
            int slot=cent->currentState.clientNum;
            qboolean blast=cg.trailBlastUntil[slot]!=0;
            int duration=blast ? 600 : 4000;
            int remaining=(blast ? cg.trailBlastUntil[slot] : cg.trailUntil[slot])-cg.time;
            if (remaining>0 && remaining<=duration) {
                int elapsed=duration-remaining;
                float phase=elapsed*(blast ? .02f : .01f);
                int frame=(int)phase;
                torso.oldframe=(blast ? 201 : 160)+frame;
                torso.frame=torso.oldframe+1;
                torso.backlerp=1.0f-(phase-frame);
                if (blast && elapsed<100) {
                    int prior=cg.trailBlastUntil[slot]-600-(cg.trailUntil[slot]-4000);
                    torso.oldframe=160+(int)Com_Clamp(0,40,prior*.01f);
                    torso.backlerp=1.0f-elapsed*.01f;
                }
            }
        }
        if (!Q_stricmp(ci->modelName,"iqm_dsw_rig") && CG_BerserkVisible(cent->currentState.clientNum) && !(cent->currentState.eFlags & EF_DEAD))
            CG_BerserkFrames(cent->currentState.clientNum,&torso);
        if (ci->pilotPoseModel && !(cent->currentState.eFlags & EF_DEAD)) {
            playerEntity_t *pe = &cent->pe;
            int started = cent->currentState.time2;
            // The locally predicted player has no replicated entity fields.
            if (!started && cent->currentState.clientNum == cg.snap->ps.clientNum) {
                for (int i = 0; i < cg.snap->numEntities; ++i) {
                    const entityState_t *s = &cg.snap->entities[i];
                    if (s->eType == ET_GENERAL && s->generic1 == AFTERLIVE_PILOTED_PEEKER &&
                        s->otherEntityNum == cent->currentState.clientNum) {
                        started = s->time - PEEKER_FLIGHT_MSEC;
                        break;
                    }
                }
            }
            if (ci->qcPilotFirst[0]) {
                if (started > 0 && started <= cg.time) {
                    pe->pilotStarted = started;
                    pe->pilotReleased = 0;
                } else if (pe->pilotStarted) {
                    pe->pilotReleased = cg.time;
                    pe->pilotStarted = 0;
                }
                if (pe->pilotReleased && (cg.time < pe->pilotReleased || cg.time-pe->pilotReleased >= 700 ||
                    cent->muzzleFlashTime >= pe->pilotReleased || (cent->currentState.eFlags & EF_FIRING) ||
                    (cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT) == TORSO_DROP))
                    pe->pilotReleased = 0;
            } else if (started > 0) {
                float phase = Com_Clamp(0, 12, (cg.time - started) * .024f);
                int frame = (int)phase;
                torso.oldframe = 160 + frame;
                torso.frame = torso.oldframe + (frame < 12);
                torso.backlerp = 1 - (phase - frame);
                if (ci->pilotKneelModel) {
                    // The lower IQM stores the pilot clip after its movement banks.
                    legs.oldframe = 928 + frame;
                    legs.frame = legs.oldframe + (frame < 12);
                    legs.backlerp = torso.backlerp;
                    pe->pilotKneelFrame = legs.backlerp > .5f ? legs.oldframe : legs.frame;
                    pe->pilotKneelTime = cg.time;
                }
            } else if (ci->pilotKneelModel && pe->pilotKneelFrame &&
                       cg.time >= pe->pilotKneelTime && cg.time - pe->pilotKneelTime < 200) {
                float t = (cg.time - pe->pilotKneelTime) / 200.0f;
                legs.oldframe = pe->pilotKneelFrame;
                legs.backlerp = 1 - t*t*(3 - 2*t);
            }
        }
        // The legacy special tracks sit beyond the weapon's 134–156 frames.
        abilityPose |= torso.frame >= 160 || offset >= 11 * 256;
        torso.oldframe += offset;
        torso.frame += offset;
    } else if ( cent->currentState.weapon == WP_RAILGUN &&
		( !Q_stricmp( ci->modelName, "iqm_eif_rig" ) ||
		  !Q_stricmp( ci->modelName, "iqm_gaf_rig" ) ||
		  !Q_stricmp( ci->modelName, "iqm_clf_rig" ) ||
		  !Q_stricmp( ci->modelName, "iqm_bjf_rig" ) ||
		  rigifyTracks ) ) {
		torso.oldframe += 256;
		torso.frame += 256;
	}

	// add the talk baloon or disconnect icon
	CG_PlayerSprites( cent );

	// retail 0x10042bc3: objective markers for the snapshot player
	CG_ObjectiveMarkers( cent );

	// add the shadow
	shadow = CG_PlayerShadow( cent, &shadowPlane );

	// add a water splash if partially in and out of water
	CG_PlayerSplash( cent );

	if ( cg_shadows.integer == 3 && shadow ) {
		renderfx |= RF_SHADOW_PLANE;
	}
	renderfx |= RF_LIGHTING_ORIGIN;			// use the same origin for all
#ifdef MISSIONPACK
	if( cgs.gametype == GT_HARVESTER ) {
		CG_PlayerTokens( cent, renderfx );
	}
#endif
	//
	// add the legs
	//
	legs.hModel = rangerMotionModel ? rangerMotionModel : ci->legsModel;
	if (activeHook) {
		legs.hModel = cgs.media.athenaActiveLegs;
		// Hold the fully extended left arm throughout the pull.
		torso.frame = torso.oldframe = ci->animations[TORSO_ATTACK2].firstFrame +
			ci->animations[TORSO_ATTACK2].numFrames / 2 + 256 * CG_QCGripBank(cent->currentState.weapon);
		torso.backlerp = 0;
	}
	legs.customSkin = ci->legsSkin;
	if ( localRangerOutfit && cg_afterliveRangerLegs.integer ) {
		legs.customSkin = CG_RangerOutfitSkin( "models/players/iqm_rnw_rig/lower_proleague.skin",
			legs.customSkin, &cgs.media.rangerProLeagueLegs, &cgs.media.rangerProLeagueLegsTried );
	}

	VectorCopy( cent->lerpOrigin, legs.origin );

	VectorCopy( cent->lerpOrigin, legs.lightingOrigin );
	legs.shadowPlane = shadowPlane;
	legs.renderfx = renderfx;
	// retail 0x10041d31: with cg_scalePlayerModelsToBB a model whose height
	// differs from the bounding box is scaled (torso and head follow through
	// the tags) and lowered by 24 - 24 * scale; the lighting origin stays
	if ( cg_scalePlayerModelsToBB.integer && ci->modelHeightScale != 1.0f && ci->modelHeightScale != 0.0f ) {
		const float s = ci->modelHeightScale;
		int axis, component;
		legs.nonNormalizedAxes = qtrue;
		legs.origin[2] = cent->lerpOrigin[2] - ( 24 - 24 * s );
		for ( axis = 0; axis < 3; axis++ ) {
			for ( component = 0; component < 3; component++ ) {
				legs.axis[axis][component] *= s;
			}
		}
	}
	const qboolean sharedMotion = !activeHook && (rangerMotionModel != 0 || ci->sharedAirTracks);
	const qboolean airDetail = sharedMotion && (ci->sharedAirTracks || (rangerMotionModel &&
		cgs.media.rangerAirDetailAvailable && cg_afterliveRangerAirDetail.integer));
	const int legsAnim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
	if ( gait ) {
		CG_PresentGait( cent, ci, gait, &legs,
			airDetail && (legsAnim == LEGS_LAND || legsAnim == LEGS_LANDB) );
	} else {
		cent->pe.gaitTransition.model = 0;
	}
	if ( sharedMotion ) {
		CG_RangerDirectionalJump( cent, ci, &legs );
		if ( airDetail ) {
			CG_RangerRefineAirPose( &legs );
		}
	} else if ( localRangerOutfit ) {
		cent->pe.rangerJumpAnim = 0;
		cent->pe.rangerJumpBank = 0;
	}
	if (activeHook && ci->qcHookAnimated) {
		const float sample = cent->pe.qcHookPlaying ?
			fmodf(Com_Clamp(0, 60000, cg.time - cent->pe.qcHookStarted - 400) * .03f, 60) : 0;
		legs.oldframe = (int)sample;
		legs.frame = legs.oldframe + 1;
		legs.backlerp = 1 - (sample - legs.oldframe);
	}
	if (ci->qcClutchFirst[2] && legs.hModel==ci->legsModel && !(cent->currentState.eFlags & EF_DEAD) &&
	    !cg_noPlayerAnims.integer && cg_animSpeed.integer) {
		const int left = cg.clutchDodge[clientNum].until-cg.time;
		const int dir = cg.clutchDodge[clientNum].direction;
		const qboolean active = left>0 && left<=230 && cent->currentState.groundEntityNum!=ENTITYNUM_NONE;
		float fraction;
		if (active) {
			const float key = (230-left)*30.f/230;
			legs.oldframe = ci->qcClutchFirst[2]+31*dir+(int)key;
			legs.frame = legs.oldframe+1;
			legs.backlerp = 1-(key-(int)key);
		}
		CG_TransitionPose(&cent->pe.qcClutchTransition[2],&legs,active ? dir+1 : 0,legs.frame,55,&fraction);
	}
	if (ci->qcTrailFirst[2] && legs.hModel == ci->legsModel && !(cent->currentState.eFlags & EF_DEAD) &&
	    !cg_noPlayerAnims.integer && cg_animSpeed.integer) {
		const playerState_t *ps = &cg.predictedPlayerState;
		const qboolean local = cent == &cg.predictedPlayerEntity;
		// Remote snapshots expose crouch and velocity, but no slide timer.
		const qboolean sliding = cent->currentState.groundEntityNum != ENTITYNUM_NONE &&
			(local ? ((ps->pm_flags & PMF_DUCKED) && ps->crouchSlideTime > 0) :
			 (legsAnim == LEGS_WALKCR && VectorLengthSquared(cent->currentState.pos.trDelta) > 250*250));
		if (!sliding) cent->pe.qcSlideStarted = 0;
		else if (!cent->pe.qcSlideStarted || cent->pe.qcSlideStarted > cg.time) cent->pe.qcSlideStarted = cg.time;
		CG_SlashSlide(&cent->pe,&legs,ci->qcTrailFirst[2],0,sliding);
	} else cent->pe.qcSlideStarted = 0;
	if (!ci->qcPilotFirst[0] || (cent->currentState.eFlags & EF_DEAD) || cg_noPlayerAnims.integer || !cg_animSpeed.integer) {
		cent->pe.pilotStarted = cent->pe.pilotReleased = 0;
	} else if (legs.hModel == ci->legsModel && (cent->pe.pilotStarted || cent->pe.pilotReleased)) {
		CG_PilotSample(&cent->pe,ci->qcPilotFirst[2],&legs);
	}
	if (ci->qcRushFirst[2] && legs.hModel == ci->legsModel && cent->currentState.groundEntityNum != ENTITYNUM_NONE) {
		const int elapsed = CG_RushTime(cent,ci);
		if (elapsed >= 0 && (elapsed < AFTERLIVE_RUSH_DURATION || legsAnim == LEGS_IDLE))
			CG_RushSample(&legs,cent->currentState.clientNum,elapsed,ci->qcRushFirst[2],0);
	}
	const qboolean connectedBody = ci->connectedBody &&
		!( cent->currentState.eFlags & EF_DEAD ) &&
		( cent->currentState.number != cg.clientNum || cg.renderingThirdPerson );
	if ( connectedBody ) {
		unleanedLegs = legs;
		CG_LeanConnectedPelvis( cent, ci, gait, &legs );
	}
	if (ci->sharedAirTracks && cent->currentState.number == cg.clientNum && cg_debugAnim.integer == 5)
		CG_Printf("SharedMotion %s %d %d %d\n", ci->modelName, legsAnim, legs.oldframe, legs.frame);
	if (cg_debugAnim.integer == 3 && cent->currentState.number == cg.clientNum &&
		cent->currentState.groundEntityNum != ENTITYNUM_NONE) CG_TraceRunContacts(cent, ci, &legs);
	qboolean rangerRagdoll=cg_rangerRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_rnw_rig");
	qboolean anarkiRagdoll=cg_anarkiRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_anw_rig");
	qboolean athenaRagdoll=cg_athenaRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_atw_rig");
	qboolean bjRagdoll=cg_bjRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_bjw_rig");
	qboolean clutchRagdoll=cg_clutchRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_clw_rig");
	qboolean deathKnightRagdoll=cg_deathknightRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_dkw_rig");
	qboolean doomRagdoll=cg_doomslayerRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_dsw_rig");
	qboolean galenaRagdoll=cg_galenaRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_gaw_rig");
	qboolean keelRagdoll=cg_keelRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_kew_rig");
	qboolean nyxRagdoll=cg_nyxRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_nyw_rig");
	qboolean scalebearerRagdoll=cg_scalebearerRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_sbw_rig");
	qboolean slashRagdoll=cg_slashRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_slw_rig");
	qboolean sorlagRagdoll=cg_sorlagRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_sow_rig");
	qboolean stroggRagdoll=cg_stroggRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_stw_rig");
	qboolean visorRagdoll=cg_visorRagdoll.integer && !Q_stricmp(ci->modelName,"iqm_viw_rig");
	if (visorRagdoll || stroggRagdoll || sorlagRagdoll || slashRagdoll || scalebearerRagdoll || nyxRagdoll || keelRagdoll || galenaRagdoll || doomRagdoll || deathKnightRagdoll || clutchRagdoll || bjRagdoll || athenaRagdoll || anarkiRagdoll || rangerRagdoll || (cg_eisenRagdoll.integer && !Q_stricmp(ci->modelName, "iqm_eiw_rig"))) {
		refEntity_t upper = torso;
		upper.hModel = ci->torsoModel;
		upper.customSkin = ci->torsoSkin;
		CG_PositionRotatedEntityOnTag(&upper, &legs, legs.hModel, "tag_torso");
		refEntity_t face = head;
		face.hModel = ci->headModel;
		face.customSkin = ci->headSkin;
		CG_PositionRotatedEntityOnTag(&face, &upper, upper.hModel, "tag_head");
		if (!cg.demoPlayback) {
			face.origin[2] -= 24 * (1 - cgs.playerHeadScaleOffset);
			for (int i=0;i<3;i++) VectorScale(face.axis[i],cgs.playerHeadScale,face.axis[i]);
		}
		if (CG_ChampionRagdoll(cent, &legs, &upper, &face, visorRagdoll ? RD_VISOR : stroggRagdoll ? RD_STROGG : sorlagRagdoll ? RD_SORLAG : slashRagdoll ? RD_SLASH : scalebearerRagdoll ? RD_SCALEBEARER : nyxRagdoll ? RD_NYX : keelRagdoll ? RD_KEEL : galenaRagdoll ? RD_GALENA : doomRagdoll ? RD_DOOM : deathKnightRagdoll ? RD_DEATH_KNIGHT : clutchRagdoll ? RD_CLUTCH : bjRagdoll ? RD_BJ : athenaRagdoll ? RD_ATHENA : anarkiRagdoll ? RD_ANARKI : (rangerRagdoll ? RD_RANGER : RD_EISEN)))
			return;
	}
	if (rigifyTracks || ci->visorIQM || !Q_stricmp(ci->modelName,"anarki") || !Q_stricmp(ci->modelName,"iqm_anarki_rig"))
		CG_RigDeathPose(cent,ci,&legs,&torso);
	VectorCopy (legs.origin, legs.oldorigin);	// don't positionally lerp at all

	// colored skin
	if ( darken ) {
		memcpy( legs.shaderRGBA, deadColor, sizeof( deadColor ) );
	} else if (palette) {
		Q_PlayerPaletteRGBA(hues[2], paletteScale, legs.shaderRGBA);
	} else if (ci->qcBrightSide) {
		CG_QLSkinRGBA(ci->qcBrightSide == QC_BRIGHT_TEAM ? cg_teamLowerColor.integer : cg_enemyLowerColor.integer, paletteScale, legs.shaderRGBA);
	} else {
		legs.shaderRGBA[0] = ci->legsColor[0] * 255;
		legs.shaderRGBA[1] = ci->legsColor[1] * 255;
		legs.shaderRGBA[2] = ci->legsColor[2] * 255;
		legs.shaderRGBA[3] = 255;
	}

	const float viewPitch = AngleNormalize180( cg.refdefViewAngles[PITCH] );
	qboolean drawEgoLegs = qfalse;
	if ( cg_afterliveEgoLegs.integer && cgs.qcActive && rigifyTracks && !cg.renderingThirdPerson &&
			cent == &cg.predictedPlayerEntity && cent->currentState.number == cg.clientNum &&
			cg.predictedPlayerState.pm_type == PM_NORMAL &&
			!(cg.predictedPlayerState.pm_flags & PMF_FOLLOW) && !(cent->currentState.eFlags & EF_DEAD) &&
			legs.hModel ) {
		// The shadow caster and its attached torso share the visible legs' transform.
		const qboolean backwardStance = rangerMotionModel && gait && gait->anim == LEGS_RUN &&
			gait->bank == (gait->cardinal ? GAIT_CARDINAL_BACK_BANK : 5);
		CG_AlignEgoLegs( &legs, cent, backwardStance );
		if ( viewPitch > 35.f ) {
			refEntity_t ego = legs;
			CG_FrameEgoLegs( &ego, viewPitch, rangerMotionModel != 0 );
			ego.renderfx = (ego.renderfx & ~RF_THIRD_PERSON) | RF_FIRST_PERSON | RF_NOSHADOW;
			CG_AddRefEntityWithPowerups( &ego, &cent->currentState, ci->team );
			drawEgoLegs = qtrue;
		}
	}
	if ( localRangerOutfit && cg_debugAnim.integer == 7 ) {
		CG_Printf( "ranger_ego %d %.1f %d %d %d\n", cg.renderingThirdPerson,
			viewPitch, drawEgoLegs, legs.oldframe, legs.frame );
	}
	CG_AddRefEntityWithPowerups( &legs, &cent->currentState, ci->team );

	// if the model failed, allow the default nullmodel to be displayed
	if (!legs.hModel) {
		return;
	}

	//
	// add the torso
	//
	torso.hModel = ci->torsoModel;
	if (cgs.media.athenaHookUpper && legs.hModel == cgs.media.athenaActiveLegs) {
		int bank = CG_QCGripBank(cent->currentState.weapon);
		if (ci->hasHookGripPose) {
			torso.oldframe = torso.frame = bank*256+215;
		} else {
			torso.hModel = cgs.media.athenaHookUpper;
			torso.oldframe = torso.frame = bank;
		}
	}
	if (!torso.hModel) {
		return;
	}

	qboolean gripTransition = qfalse;
	refEntity_t qcArms = {0};
	if (torso.hModel == ci->torsoModel && CG_IndexWeaponPose(cent, ci, &torso, &qcArms, activeHook)) {
		if (ci->qcHookAnimated || ci->qcDualAnimated || ci->qcBerserkFirst[0] || ci->qcRushFirst[0] || ci->qcPilotFirst[0] ||
		    (ci->qcSentryFirst[0] && ci->qcSentryFirst[1] && torso.oldframe >= ci->qcSentryFirst[0]) ||
		    (ci->qcSwarmFirst[0] && ci->qcSwarmFirst[1] && torso.oldframe >= ci->qcSwarmFirst[0]) ||
		    (ci->qcTotemFirst[0] && torso.oldframe >= ci->qcTotemFirst[0]))
			abilityPose = qfalse; // Keep the connected waist and aim-driven head during the cast.
		abilityPose |= ci->hasHookGripPose && cent->pe.qcHookBlend > 0;
		cent->pe.gripTransition.model = 0;
		cent->pe.supportModel = 0;
	} else if ( ci->hasGripKickPoses && torso.hModel == ci->torsoModel ) {
		CG_ApplyGripKick( &torso, cent );
		CG_SupportTransition( cent, ci, &torso );
		gripTransition = CG_PresentGrip( cent, &torso );
		// The weapon entity has already switched models here. Keep the
		// lowering/raising phase, but sample both hands on the displayed grip.
		// Interpolating from the Gauntlet's free arm to a rifle's grip would
		// otherwise leave its fore-end unsupported for the first 100 ms.
		if (ci->qcGripTicks[0] && cg_weapons[cent->currentState.weapon].qcDefaultWeapon &&
		    torso.frame >= 0 && torso.oldframe >= 0 &&
		    torso.frame < 11*256 && torso.oldframe < 11*256 &&
		    torso.frame%256 >= 134 && torso.frame%256 <= 156 &&
		    torso.oldframe%256 >= 134 && torso.oldframe%256 <= 156) {
			int equipped = 256 * CG_QCGripBank(cent->currentState.weapon);
			torso.oldframe = equipped + torso.oldframe%256;
			torso.frame = equipped + torso.frame%256;
		}
	} else {
		cent->pe.gripTransition.model = 0;
	}
    torso.customSkin = ci->torsoSkin;
	if ( localRangerOutfit && cg_afterliveRangerTorso.integer ) {
		torso.customSkin = CG_RangerOutfitSkin( "models/players/iqm_rnw_rig/upper_proleague.skin",
			torso.customSkin, &cgs.media.rangerProLeagueTorso, &cgs.media.rangerProLeagueTorsoTried );
	}

	VectorCopy( cent->lerpOrigin, torso.lightingOrigin );

	if ( connectedBody ) {
		refEntity_t aimingTorso = torso;
		/* Apply the large-angle bend around the player's lateral axis in
		   world space. The animated waist tag can already be turned for
		   the weapon stance; pitching in its frame produces a side bend. */
		vec3_t relativeAngles, heading = { 0, cent->lerpAngles[YAW], 0 }, aimAxis[3];
		float pitch = AngleNormalize180( cent->pe.torso.pitchAngle );
		vectoangles( torso.axis[0], relativeAngles );
		if ( !abilityPose ) {
			relativeAngles[PITCH] = AngleSubtract( relativeAngles[PITCH], pitch );
			relativeAngles[ROLL] = RAD2DEG( atan2f( torso.axis[1][2], torso.axis[2][2] ) );
			AnglesToAxis( relativeAngles, aimingTorso.axis );
		}
		CG_PositionRotatedEntityOnTag( &aimingTorso, &unleanedLegs, legs.hModel, "tag_torso" );
		CG_PositionRotatedEntityOnTag( &torso, &legs, legs.hModel, "tag_torso" );
		AxisCopy( aimingTorso.axis, torso.axis );
		if ( !abilityPose ) {
			AnglesToAxis( heading, aimAxis );
			float bend = Com_Clamp( -22, 30, pitch * .65f );
			for ( int i = 0; i < 3; ++i ) {
				RotatePointAroundVector( torso.axis[i], aimAxis[1], aimingTorso.axis[i], bend );
			}
		}
	} else {
		CG_PositionRotatedEntityOnTag( &torso, &legs,
			rangerMotionModel ? rangerMotionModel : ci->legsModel, "tag_torso" );
	}
	if (cgs.media.athenaActiveLegs && legs.hModel == cgs.media.athenaActiveLegs)
		CG_RecordHookHand(cent->currentState.clientNum, &torso);

	torso.shadowPlane = shadowPlane;
	torso.renderfx = renderfx;

	// colored skin
	if ( darken ) {
		memcpy( torso.shaderRGBA, deadColor, sizeof( deadColor ) );
	} else if (palette) {
		Q_PlayerPaletteRGBA(hues[1], paletteScale, torso.shaderRGBA);
	} else if (ci->qcBrightSide) {
		CG_QLSkinRGBA(ci->qcBrightSide == QC_BRIGHT_TEAM ? cg_teamUpperColor.integer : cg_enemyUpperColor.integer, paletteScale, torso.shaderRGBA);
	} else {
		torso.shaderRGBA[0] = ci->bodyColor[0] * 255;
		torso.shaderRGBA[1] = ci->bodyColor[1] * 255;
		torso.shaderRGBA[2] = ci->bodyColor[2] * 255;
		torso.shaderRGBA[3] = 255;
	}

	if (cent->currentState.number == cg.clientNum) CG_TraceSupportHand(&torso,0,cent->currentState.weapon);
	CG_AddRefEntityWithPowerups( &torso, &cent->currentState, ci->team );
	if ( cg_debugAnim.integer == 4 && cg.renderingThirdPerson && cent->currentState.number == cg.clientNum ) {
		CG_Printf("RosterPose %d 0 %s %d %d %d %d %d %d %d %d\n", cg.time, ci->modelName,
			legs.frame, legsAnim, cent->currentState.weapon, torso.hModel, torso.oldframe, torso.frame,
			torso.hModel == ci->qcPoseModel[0], abilityPose);
	}
	if (cent == &cg.predictedPlayerEntity && !cg.renderingThirdPerson) {
		cg.viewTorso = torso;
		cg.viewQCArms = qcArms;
		cg.viewQCHook = activeHook;
		cg.viewTorsoFrame = cg.clientFrame;
		cg.viewRosterLegsFrame = legs.frame;
		cg.viewRosterAbility = abilityPose;
		cg.viewGripTransition = gripTransition;
	}

#ifdef MISSIONPACK
	if ( cent->currentState.eFlags & EF_KAMIKAZE ) {

		memset( &skull, 0, sizeof(skull) );

		VectorCopy( cent->lerpOrigin, skull.lightingOrigin );
		skull.shadowPlane = shadowPlane;
		skull.renderfx = renderfx;

		if ( cent->currentState.eFlags & EF_DEAD ) {
			// one skull bobbing above the dead body
			angle = ((cg.time / 7) & 255) * (M_PI * 2) / 255;
			if (angle > M_PI * 2)
				angle -= (float)M_PI * 2;
			dir[0] = sin(angle) * 20;
			dir[1] = cos(angle) * 20;
			angle = ((cg.time / 4) & 255) * (M_PI * 2) / 255;
			dir[2] = 15 + sin(angle) * 8;
			VectorAdd(torso.origin, dir, skull.origin);
			
			dir[2] = 0;
			VectorCopy(dir, skull.axis[1]);
			VectorNormalize(skull.axis[1]);
			VectorSet(skull.axis[2], 0, 0, 1);
			CrossProduct(skull.axis[1], skull.axis[2], skull.axis[0]);

			skull.hModel = cgs.media.kamikazeHeadModel;
			trap_R_AddRefEntityToScene( &skull );
			skull.hModel = cgs.media.kamikazeHeadTrail;
			trap_R_AddRefEntityToScene( &skull );
		}
		else {
			// three skulls spinning around the player
			angle = ((cg.time / 4) & 255) * (M_PI * 2) / 255;
			dir[0] = cos(angle) * 20;
			dir[1] = sin(angle) * 20;
			dir[2] = cos(angle) * 20;
			VectorAdd(torso.origin, dir, skull.origin);

			angles[0] = sin(angle) * 30;
			angles[1] = (angle * 180 / M_PI) + 90;
			if (angles[1] > 360)
				angles[1] -= 360;
			angles[2] = 0;
			AnglesToAxis( angles, skull.axis );

			/*
			dir[2] = 0;
			VectorInverse(dir);
			VectorCopy(dir, skull.axis[1]);
			VectorNormalize(skull.axis[1]);
			VectorSet(skull.axis[2], 0, 0, 1);
			CrossProduct(skull.axis[1], skull.axis[2], skull.axis[0]);
			*/

			skull.hModel = cgs.media.kamikazeHeadModel;
			trap_R_AddRefEntityToScene( &skull );
			// flip the trail because this skull is spinning in the other direction
			VectorInverse(skull.axis[1]);
			skull.hModel = cgs.media.kamikazeHeadTrail;
			trap_R_AddRefEntityToScene( &skull );

			angle = ((cg.time / 4) & 255) * (M_PI * 2) / 255 + M_PI;
			if (angle > M_PI * 2)
				angle -= (float)M_PI * 2;
			dir[0] = sin(angle) * 20;
			dir[1] = cos(angle) * 20;
			dir[2] = cos(angle) * 20;
			VectorAdd(torso.origin, dir, skull.origin);

			angles[0] = cos(angle - 0.5 * M_PI) * 30;
			angles[1] = 360 - (angle * 180 / M_PI);
			if (angles[1] > 360)
				angles[1] -= 360;
			angles[2] = 0;
			AnglesToAxis( angles, skull.axis );

			/*
			dir[2] = 0;
			VectorCopy(dir, skull.axis[1]);
			VectorNormalize(skull.axis[1]);
			VectorSet(skull.axis[2], 0, 0, 1);
			CrossProduct(skull.axis[1], skull.axis[2], skull.axis[0]);
			*/

			skull.hModel = cgs.media.kamikazeHeadModel;
			trap_R_AddRefEntityToScene( &skull );
			skull.hModel = cgs.media.kamikazeHeadTrail;
			trap_R_AddRefEntityToScene( &skull );

			angle = ((cg.time / 3) & 255) * (M_PI * 2) / 255 + 0.5 * M_PI;
			if (angle > M_PI * 2)
				angle -= (float)M_PI * 2;
			dir[0] = sin(angle) * 20;
			dir[1] = cos(angle) * 20;
			dir[2] = 0;
			VectorAdd(torso.origin, dir, skull.origin);
			
			VectorCopy(dir, skull.axis[1]);
			VectorNormalize(skull.axis[1]);
			VectorSet(skull.axis[2], 0, 0, 1);
			CrossProduct(skull.axis[1], skull.axis[2], skull.axis[0]);

			skull.hModel = cgs.media.kamikazeHeadModel;
			trap_R_AddRefEntityToScene( &skull );
			skull.hModel = cgs.media.kamikazeHeadTrail;
			trap_R_AddRefEntityToScene( &skull );
		}
	}

	if ( cent->currentState.powerups & ( 1 << PW_GUARD ) ) {
		memcpy(&powerup, &torso, sizeof(torso));
		powerup.hModel = cgs.media.guardPowerupModel;
		powerup.frame = 0;
		powerup.oldframe = 0;
		powerup.customSkin = 0;
		trap_R_AddRefEntityToScene( &powerup );
	}
	if ( cent->currentState.powerups & ( 1 << PW_SCOUT ) ) {
		memcpy(&powerup, &torso, sizeof(torso));
		powerup.hModel = cgs.media.scoutPowerupModel;
		powerup.frame = 0;
		powerup.oldframe = 0;
		powerup.customSkin = 0;
		trap_R_AddRefEntityToScene( &powerup );
	}
	if ( cent->currentState.powerups & ( 1 << PW_DOUBLER ) ) {
		memcpy(&powerup, &torso, sizeof(torso));
		powerup.hModel = cgs.media.doublerPowerupModel;
		powerup.frame = 0;
		powerup.oldframe = 0;
		powerup.customSkin = 0;
		trap_R_AddRefEntityToScene( &powerup );
	}
	if ( cent->currentState.powerups & ( 1 << PW_ARMORREGEN ) ) {
		memcpy(&powerup, &torso, sizeof(torso));
		powerup.hModel = cgs.media.ammoRegenPowerupModel;
		powerup.frame = 0;
		powerup.oldframe = 0;
		powerup.customSkin = 0;
		trap_R_AddRefEntityToScene( &powerup );
	}
	if ( cent->currentState.powerups & ( 1 << PW_INVULNERABILITY ) ) {
		if ( !ci->invulnerabilityStartTime ) {
			ci->invulnerabilityStartTime = cg.time;
		}
		ci->invulnerabilityStopTime = cg.time;
	}
	else {
		ci->invulnerabilityStartTime = 0;
	}
	if ( (cent->currentState.powerups & ( 1 << PW_INVULNERABILITY ) ) ||
		cg.time - ci->invulnerabilityStopTime < 250 ) {

		memcpy(&powerup, &torso, sizeof(torso));
		powerup.hModel = cgs.media.invulnerabilityPowerupModel;
		powerup.customSkin = 0;
		// always draw
		powerup.renderfx &= ~RF_THIRD_PERSON;
		VectorCopy(cent->lerpOrigin, powerup.origin);

		if ( cg.time - ci->invulnerabilityStartTime < 250 ) {
			c = (float) (cg.time - ci->invulnerabilityStartTime) / 250;
		}
		else if (cg.time - ci->invulnerabilityStopTime < 250 ) {
			c = (float) (250 - (cg.time - ci->invulnerabilityStopTime)) / 250;
		}
		else {
			c = 1;
		}
		VectorSet( powerup.axis[0], c, 0, 0 );
		VectorSet( powerup.axis[1], 0, c, 0 );
		VectorSet( powerup.axis[2], 0, 0, c );
		trap_R_AddRefEntityToScene( &powerup );
	}

	t = cg.time - ci->medkitUsageTime;
	if ( ci->medkitUsageTime && t < 500 ) {
		memcpy(&powerup, &torso, sizeof(torso));
		powerup.hModel = cgs.media.medkitUsageModel;
		powerup.customSkin = 0;
		// always draw
		powerup.renderfx &= ~RF_THIRD_PERSON;
		VectorClear(angles);
		AnglesToAxis(angles, powerup.axis);
		VectorCopy(cent->lerpOrigin, powerup.origin);
		powerup.origin[2] += -24 + (float) t * 80 / 500;
		if ( t > 400 ) {
			c = (float) (t - 1000) * 0xff / 100;
			powerup.shaderRGBA[0] = 0xff - c;
			powerup.shaderRGBA[1] = 0xff - c;
			powerup.shaderRGBA[2] = 0xff - c;
			powerup.shaderRGBA[3] = 0xff - c;
		}
		else {
			powerup.shaderRGBA[0] = 0xff;
			powerup.shaderRGBA[1] = 0xff;
			powerup.shaderRGBA[2] = 0xff;
			powerup.shaderRGBA[3] = 0xff;
		}
		trap_R_AddRefEntityToScene( &powerup );
	}
#endif // MISSIONPACK

	//
	// add the head
	//
	head.hModel = ci->headModel;
	if (!head.hModel) {
		return;
	}
	head.customSkin = ci->headSkin;
	if (ci->qcAcidHead && torso.hModel == ci->qcPoseModel[0] && abilityPose) {
		int first = ci->qcAcidFirst[0] + CG_QCGripBank(cent->currentState.weapon)*31;
		if (torso.oldframe >= first && torso.frame < first+31 && torso.frame >= first && torso.oldframe < first+31) {
			head.hModel = ci->qcAcidHead;
			head.oldframe = torso.oldframe-first;
			head.frame = torso.frame-first;
			head.backlerp = torso.backlerp;
			if (cg_debugAnim.integer == 4 && cg.renderingThirdPerson && cent->currentState.number == cg.clientNum)
				CG_Printf("RosterAcidJaw %d %d\n", head.oldframe, head.frame);
		}
	}

	// Local AfterLive prototype. Keep the existing body animations and tag_head.
	if ( localRangerOutfit && cg_afterliveRangerHelmet.integer ) {
		if ( !cgs.media.rangerSwapHelmetTried ) {
			cgs.media.rangerSwapHelmetTried = qtrue;
			cgs.media.rangerSwapHelmet = trap_R_RegisterModel(
				"models/players/iqm_rnw_rig/afterlive_helmet.iqm" );
		}
		if ( cgs.media.rangerSwapHelmet ) {
			head.hModel = cgs.media.rangerSwapHelmet;
			head.customSkin = 0;
		}
	}

	VectorCopy( cent->lerpOrigin, head.lightingOrigin );

	CG_PositionRotatedEntityOnTag( &head, &torso, torso.hModel, "tag_head");
	if ( connectedBody && !abilityPose ) {
		/* The animated tag supplies the collar position. The aim supplies heading. */
		const float scale = VectorLength( torso.axis[0] );
		vec3_t aim = { Com_Clamp( -52, 60, AngleNormalize180( cent->lerpAngles[PITCH] ) ),
			cent->lerpAngles[YAW], 0 };
		AnglesToAxis( aim, head.axis );
		for ( int i = 0; i < 3; ++i ) {
			VectorScale( head.axis[i], scale, head.axis[i] );
		}
	}
	if ( connectedBody && torso.hModel == ci->qcPoseModel[0] ) {
		orientation_t collar, offset;
		if ( trap_R_LerpTag( &offset, torso.hModel, 0, 0, 0, "tag_sorlag_head_offset" ) &&
		     trap_R_LerpTag( &collar, torso.hModel, torso.oldframe, torso.frame,
				1 - torso.backlerp, "tag_sorlag_collar" ) ) {
			VectorCopy( torso.origin, head.origin );
			for ( int i = 0; i < 3; ++i ) {
				VectorMA( head.origin, collar.origin[i], torso.axis[i], head.origin );
				VectorMA( head.origin, -offset.origin[i], head.axis[i], head.origin );
			}
		}
	}
	if ( localRangerOutfit && cg_debugAnim.integer == 5 ) {
		CG_Printf( "ranger_motion %d %d %d %d %d %d %d %d\n",
			cg.time, cent->currentState.groundEntityNum,
			cent->currentState.legsAnim & ~ANIM_TOGGLEBIT, legs.oldframe, legs.frame,
			head.hModel == cgs.media.rangerSwapHelmet, torso.customSkin == cgs.media.rangerProLeagueTorso,
			legs.customSkin == cgs.media.rangerProLeagueLegs );
		CG_Printf( "ranger_travel %d %d %d %d\n", cg.time, (int)cent->currentState.angles2[YAW],
			(int)sqrtf(Square(cent->currentState.pos.trDelta[0]) + Square(cent->currentState.pos.trDelta[1])),
			rangerMotionModel != 0 );
	}

	// retail 0x10042a83: outside demos the server's head scale applies,
	// lowering the head by 24 * (1 - g_playerheadScaleOffset)
	if ( !cg.demoPlayback ) {
		int i, j;
		head.nonNormalizedAxes = qtrue;
		head.origin[2] = (float)( head.origin[2] - ( cgs.playerHeadScaleOffset * -24.0 + 24.0 ) );
		for ( i = 0; i < 3; i++ ) {
			for ( j = 0; j < 3; j++ ) {
				head.axis[i][j] *= cgs.playerHeadScale;
			}
		}
	}

	head.shadowPlane = shadowPlane;
	head.renderfx = renderfx;

	// colored skin
	if ( darken ) {
		memcpy( head.shaderRGBA, deadColor, sizeof( deadColor ) );
	} else if (palette) {
		Q_PlayerPaletteRGBA(hues[0], paletteScale, head.shaderRGBA);
	} else if (ci->qcBrightSide) {
		CG_QLSkinRGBA(ci->qcBrightSide == QC_BRIGHT_TEAM ? cg_teamHeadColor.integer : cg_enemyHeadColor.integer, paletteScale, head.shaderRGBA);
	} else {
		head.shaderRGBA[0] = ci->headColor[0] * 255;
		head.shaderRGBA[1] = ci->headColor[1] * 255;
		head.shaderRGBA[2] = ci->headColor[2] * 255;
		head.shaderRGBA[3] = 255;
	}
	
	CG_AddRefEntityWithPowerups( &head, &cent->currentState, ci->team );

#ifdef MISSIONPACK
	CG_BreathPuffs(cent, &head);

	CG_DustTrail(cent);
#endif

	//
	// add the gun / barrel / flash
	//
	CG_ClutchShield( cent );
	CG_AddPlayerWeapon( &torso, NULL, cent, ci->team );

	// add powerups floating behind the player
	CG_PlayerPowerups( cent, &torso );
}


//=====================================================================

/*
===============
CG_ResetPlayerEntity

A player just came into view or teleported, so reset all animation info
===============
*/
void CG_ResetPlayerEntity( centity_t *cent ) {
	cent->errorTime = -99999;		// guarantee no error decay added
	cent->extrapolated = qfalse;	

	CG_ClearLerpFrame( &cgs.clientinfo[ cent->currentState.clientNum ], &cent->pe.legs, cent->currentState.legsAnim );
	CG_ClearLerpFrame( &cgs.clientinfo[ cent->currentState.clientNum ], &cent->pe.torso, cent->currentState.torsoAnim );

	BG_EvaluateTrajectory( &cent->currentState.pos, cg.time, cent->lerpOrigin );
	BG_EvaluateTrajectory( &cent->currentState.apos, cg.time, cent->lerpAngles );

	VectorCopy( cent->lerpOrigin, cent->rawOrigin );
	VectorCopy( cent->lerpAngles, cent->rawAngles );

	memset( &cent->pe.legs, 0, sizeof( cent->pe.legs ) );
	memset( &cent->pe.contactGait, 0, sizeof( cent->pe.contactGait ) );
	cent->pe.gaitTransition.model = 0;
	cent->pe.gripTransition.model = 0;
	cent->pe.legs.yawAngle = cent->rawAngles[YAW];
	cent->pe.legs.yawing = qfalse;
	cent->pe.legs.pitchAngle = 0;
	cent->pe.legs.pitching = qfalse;

	memset( &cent->pe.torso, 0, sizeof( cent->pe.torso ) );
	cent->pe.torso.yawAngle = cent->rawAngles[YAW];
	cent->pe.torso.yawing = qfalse;
	cent->pe.torso.pitchAngle = cent->rawAngles[PITCH];
	cent->pe.torso.pitching = qfalse;

	if ( cg_debugPosition.integer ) {
		CG_Printf("%i ResetPlayerEntity yaw=%f\n", cent->currentState.number, cent->pe.torso.yawAngle );
	}
}
