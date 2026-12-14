/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

/*
Quake Champions modes.  The factories qcffa, qctdm and qcduel copy FFA, TDM
and Duel and set g_qcMode 1, g_afterliveClasses 1 and the QC weapon values.
With g_qcMode:

  champions  every player is a champion; the qc_* model names are the ones
             shown, so the stock Quake Live models stay untouched.  A choice
             takes effect at the next spawn.  g_qcChampionLock 1 fixes the
             champion from the match start (after warmup) to the end of the
             map.
  arsenal    the reused weapon slots of bg_public.h.  Picking up an upgrade
             (Heavy Machinegun, Super Shotgun, Super Nailgun) replaces the
             starting weapon and takes over its ammo.
  items      Quake Live only weapons and ammo spawn as their QC counterpart.
             Maps made for the BloodRun QC mod carry two item layouts: the
             QC one under its own classnames (weapon_tribolt, ammo_bolts,
             item_protection, item_hourglass) marked "notq3a", the Quake
             one marked "notqc".  The QC modes drop "notqc" entities and
             keep the QC layout; Quake Live ignores "notq3a" anyway.
  stacks     armor comes in containers of 25: light champions hold 75,
             mediums 100, heavies 125 (stats[STAT_ARMOR_TIER] in QC modes).
             Light Armor (green, yellow) restores one container up to the
             maximum, Heavy Armor (red) 100 and a shard 5 up to three
             containers above it; health goes up to the maximum, the Mega
             Health 100 past it.  A map without red armor gets its yellow
             as Heavy Armor.
  hourglass  item_hourglass (holdables too) takes 10 % of the full cooldown
             off the active ability.
  powerups   Quad and Protection (the Battle Suit slot) only, none in Duel.
             Haste, Regeneration, Invisibility and Flight go; on a map with
             no other powerup the first becomes Protection.  The hook and
             the runes go too.
  HMG        a map without one gets it on the bullet box farthest from
             every weapon.
Sources: Church of Quake item page, Season 28 patch notes; see the project
doc claude/qc-karten.md.
*/

#include "g_local.h"

#define QC_ARMOR_LIGHT	75
#define QC_ARMOR_MEDIUM	100
#define QC_ARMOR_HEAVY	125

typedef struct {
	afterliveClassId_t	id;
	const char			*qc;		// QC model, shown in QC modes
	const char			*stock;		// Quake Live name the class table used
	int					maxArmor;	// QC weight: light 75, medium 100, heavy 125
} qcChampion_t;

static const qcChampion_t qcChampions[] = {
	{ AL_CLASS_RANGER, "qc_ranger", "ranger", QC_ARMOR_MEDIUM },
	{ AL_CLASS_VISOR, "qc_visor", "visor", QC_ARMOR_MEDIUM },
	{ AL_CLASS_SORLAG, "qc_sorlag", "sorlag", QC_ARMOR_HEAVY },
	{ AL_CLASS_KEEL, "qc_keel", "keel", QC_ARMOR_HEAVY },
	{ AL_CLASS_NYX, "qc_nyx", "mynx", QC_ARMOR_LIGHT },
	{ AL_CLASS_SLASH, "qc_slash", "slash", QC_ARMOR_LIGHT },
	{ AL_CLASS_SCALEBEARER, "qc_scalebearer", "tankjr", QC_ARMOR_HEAVY },
	{ AL_CLASS_DEATHKNIGHT, "qc_death_knight", NULL, QC_ARMOR_MEDIUM },
	{ AL_CLASS_ANARKI, "qc_anarki", "anarki", QC_ARMOR_LIGHT },
	{ AL_CLASS_ATHENA, "qc_athena", NULL, QC_ARMOR_LIGHT },
	{ AL_CLASS_GALENA, "qc_galena", NULL, QC_ARMOR_MEDIUM },
	{ AL_CLASS_SLAYER, "qc_doom_slayer", "doom", QC_ARMOR_MEDIUM },
	{ AL_CLASS_BJ, "qc_bj", NULL, QC_ARMOR_MEDIUM },
	{ AL_CLASS_EISEN, "qc_eisen", NULL, QC_ARMOR_MEDIUM },
	{ AL_CLASS_CLUTCH, "qc_clutch", NULL, QC_ARMOR_HEAVY },
	{ AL_CLASS_STROGG, "qc_strogg", NULL, QC_ARMOR_MEDIUM }
};

// Existing spatial sound events and entity loop slots are understood by both clients.
int G_QCLoopIndex( const char *cue ) {
	return G_SoundIndex(va("sound/qc/%s.wav", cue));
}

void G_QCAbilitySound( const gentity_t *source, const char *cue ) {
	gentity_t *event = G_TempEntity((float *)source->r.currentOrigin, EV_GENERAL_SOUND);
	event->s.eventParm = G_QCLoopIndex(cue);
	event->s.clientNum = source->client ? source->s.number : ENTITYNUM_NONE;
}

enum { QC_LOOP_NONE, QC_LOOP_GHOST, QC_LOOP_SIGHT, QC_LOOP_TRAIL, QC_LOOP_BERSERK,
	QC_LOOP_BARRIER, QC_LOOP_DRILL, QC_LOOP_RUSH };

static int QCActiveLoop( const gentity_t *ent ) {
	const gclient_t *cl = ent->client;
	if (!g_afterliveClasses.integer || ent->health <= 0 || cl->ps.pm_type != PM_NORMAL ||
		cl->sess.sessionTeam == TEAM_SPECTATOR) return QC_LOOP_NONE;
	switch (cl->pers.afterliveClass) {
	case AL_CLASS_NYX: return cl->afterliveGhostUntil > level.time ? QC_LOOP_GHOST : QC_LOOP_NONE;
	case AL_CLASS_VISOR: return cl->afterliveReconUntil > level.time ? QC_LOOP_SIGHT : QC_LOOP_NONE;
	case AL_CLASS_SLASH: return cl->afterliveTrailUntil > level.time ? QC_LOOP_TRAIL : QC_LOOP_NONE;
	case AL_CLASS_SLAYER: return cl->afterliveBerserkUntil > level.time ? QC_LOOP_BERSERK : QC_LOOP_NONE;
	case AL_CLASS_CLUTCH:
		if (cl->drillUntil > level.time) {
			return (cl->pers.cmd.buttons & (BUTTON_ATTACK | BUTTON_TALK)) == BUTTON_ATTACK
				? QC_LOOP_DRILL : QC_LOOP_NONE;
		}
		return cl->barrierUntil > level.time ? QC_LOOP_BARRIER : QC_LOOP_NONE;
	case AL_CLASS_SCALEBEARER:
		return cl->afterliveAbilityReadyTime - level.time > AFTERLIVE_RUSH_COOLDOWN - AFTERLIVE_RUSH_DURATION
			? QC_LOOP_RUSH : QC_LOOP_NONE;
	default: return QC_LOOP_NONE;
	}
}

int G_QCPlayerLoop( gentity_t *ent ) {
	static const struct { const char *start, *loop, *stop; } sounds[] = {
		{NULL, NULL, NULL},
		{"nyx/cast", "nyx/loop", "nyx/stop"},
		{"visor/cast", "visor/loop", "visor/stop"},
		{"slash/cast", "slash/loop", "slash/stop"},
		{"doom_slayer/cast", "doom_slayer/loop", "doom_slayer/stop"},
		{"clutch/cast", "clutch/loop", "clutch/stop"},
		{"clutch/ray", "clutch/drill", "clutch/endray"},
		{"scalebearer/cast", "scalebearer/loop", NULL}
	};
	gclient_t *cl = ent->client;
	int old = cl->qcAbilityLoopMode, next = QCActiveLoop(ent);
	if (old != next) {
		if (sounds[old].stop) G_QCAbilitySound(ent, sounds[old].stop);
		cl->qcAbilityLoopMode = next;
		cl->qcAbilityLoopIndex = next ? G_QCLoopIndex(sounds[next].loop) : 0;
		if (next) G_QCAbilitySound(ent, sounds[next].start);
	}
	return cl->qcAbilityLoopIndex;
}

static qboolean ModelBaseIs( const char *model, const char *name ) {
	const size_t length = strcspn( model, "/" );
	return name && strlen( name ) == length && !Q_stricmpn( model, name, (int)length );
}

static const qcChampion_t *ChampionFor( afterliveClassId_t id ) {
	int i;
	for ( i = 0; i < ARRAY_LEN( qcChampions ); ++i ) {
		if ( qcChampions[i].id == id ) {
			return &qcChampions[i];
		}
	}
	return NULL;
}

/* Either name of a champion; AL_CLASS_STOCK for any other model. */
afterliveClassId_t G_QCClassForModel( const char *model ) {
	int i;
	for ( i = 0; i < ARRAY_LEN( qcChampions ); ++i ) {
		if ( ModelBaseIs( model, qcChampions[i].qc ) || ModelBaseIs( model, qcChampions[i].stock ) ) {
			return qcChampions[i].id;
		}
	}
	return AL_CLASS_STOCK;
}

static qboolean ValidSkin( const char *skin ) {
	const char *p;
	if ( !*skin || strlen( skin ) > 32 ) {
		return qfalse;
	}
	for ( p = skin; *p; ++p ) {
		if ( !( ( *p >= 'a' && *p <= 'z' ) || ( *p >= 'A' && *p <= 'Z' ) || ( *p >= '0' && *p <= '9' ) || *p == '_' ) ) {
			return qfalse;
		}
	}
	return qtrue;
}

/* Put the champion's model into the player's configstring right away. */
static void ApplyModel( gentity_t *ent ) {
	char info[MAX_INFO_STRING];
	const int slot = ent - g_entities;

	trap_GetConfigstring( CS_PLAYERS + slot, info, sizeof( info ) );
	if ( !info[0] ) {
		return;
	}
	if ( !Q_stricmp( Info_ValueForKey( info, "model" ), ent->client->pers.qcModel )
		&& !Q_stricmp( Info_ValueForKey( info, "hmodel" ), ent->client->pers.qcModel ) ) {
		return;
	}
	Info_SetValueForKey( info, "model", ent->client->pers.qcModel );
	Info_SetValueForKey( info, "hmodel", ent->client->pers.qcModel );
	trap_SetConfigstring( CS_PLAYERS + slot, info );
}

/*
From ClientSpawn, after the class table chose a class: decide the champion
for this life.  Models that are no champion (bots, stock models) keep the
previous champion or start as Ranger.
*/
void G_QCSpawnChampion( gentity_t *ent, const char *userinfo ) {
	gclient_t *client = ent->client;
	const char *model = Info_ValueForKey( userinfo, "model" );
	const char *skin = strchr( model, '/' );
	afterliveClassId_t wanted = G_QCClassForModel( model );
	const qcChampion_t *champion;

	if ( client->pers.qcChampionLocked && client->pers.qcChampion ) {
		client->pers.afterliveClass = client->pers.qcChampion;
		ApplyModel( ent );
		return;
	}
	if ( wanted == AL_CLASS_STOCK ) {
		wanted = client->pers.qcChampion ? client->pers.qcChampion : AL_CLASS_RANGER;
		skin = NULL;
	}
	champion = ChampionFor( wanted );
	if ( !champion ) {
		return;
	}
	skin = skin && ValidSkin( skin + 1 ) ? skin + 1 : "default";
	Com_sprintf( client->pers.qcModel, sizeof( client->pers.qcModel ), "%s/%s", champion->qc, skin );
	client->pers.qcChampion = wanted;
	client->pers.afterliveClass = wanted;

	// the lock takes the champion of the first spawn in the running match
	if ( g_qcChampionLock.integer && level.warmupTime == 0 && !level.intermissiontime ) {
		client->pers.qcChampionLocked = qtrue;
		trap_SendServerCommand( ent - g_entities, va( "print \"Champion locked for this match: %s\n\"", champion->qc + 3 ) );
	}
	ApplyModel( ent );
}

/* ClientUserinfoChanged: in QC modes the champion of this life is shown. */
void G_QCDisplayModel( gclient_t *client, char *model, int modelSize, char *headModel, int headSize ) {
	const qcChampion_t *champion;
	const char *skin;
	if ( !g_qcMode.integer || !client->pers.qcModel[0] || client->sess.sessionTeam == TEAM_SPECTATOR ) {
		return;
	}
	/* A match lock applies to the champion's abilities, not its outfit. */
	champion = ChampionFor(client->pers.qcChampion);
	if ( champion && G_QCClassForModel(model) == champion->id ) {
		skin = strchr(model, '/');
		if (!skin || ValidSkin(skin + 1))
			Com_sprintf(client->pers.qcModel, sizeof(client->pers.qcModel), "%s/%s",
				champion->qc, skin ? skin + 1 : "default");
	}
	Q_strncpyz( model, client->pers.qcModel, modelSize );
	Q_strncpyz( headModel, client->pers.qcModel, headSize );
}

/* player_die: point at the champion choice while it is still open. */
void G_QCPlayerDied( gentity_t *self ) {
	if ( !g_qcMode.integer || !self->client || ( self->r.svFlags & SVF_BOT ) || self->client->pers.qcChampionLocked ) {
		return;
	}
	trap_SendServerCommand( self - g_entities, "cp \"Change champion: ESC > Characters\n\"" );
}

/*
Per-map QC item layouts: maps/<map>.qcitems holds every item entity of the
map in the QC modes, in the map's own entity syntax ("//" comments allowed).
While one is loaded the map's weapons, ammo, items and holdables stay out
(not item_botroam or the keys) and the file's entities spawn after the map's.
The swaps and G_QCFinishItemSpawns apply to them as to map items.
*/
#define QC_ITEM_FILE_SIZE	32768
static char		qcItemFile[QC_ITEM_FILE_SIZE];
static qboolean	qcItemFileLoaded, qcItemFileSpawning;

static qboolean QC_ItemFileReplaces( const char *classname ) {
	if ( !qcItemFileLoaded || qcItemFileSpawning ) {
		return qfalse;
	}
	if ( !Q_stricmp( classname, "item_botroam" ) || !Q_stricmpn( classname, "item_key_", 9 ) ) {
		return qfalse;
	}
	return !Q_stricmpn( classname, "weapon_", 7 ) || !Q_stricmpn( classname, "ammo_", 5 )
		|| !Q_stricmpn( classname, "item_", 5 ) || !Q_stricmpn( classname, "holdable_", 9 );
}

void G_QCLoadItemFile( void ) {
	char			mapname[MAX_QPATH];
	fileHandle_t	f;
	int				len;

	qcItemFileLoaded = qcItemFileSpawning = qfalse;
	if ( !g_qcMode.integer ) {
		return;
	}
	trap_Cvar_VariableStringBuffer( "mapname", mapname, sizeof( mapname ) );
	len = trap_FS_FOpenFile( va( "maps/%s.qcitems", mapname ), &f, FS_READ );
	if ( len <= 0 ) {
		if ( f ) {
			trap_FS_FCloseFile( f );
		}
		return;
	}
	if ( len >= QC_ITEM_FILE_SIZE ) {
		G_Printf( S_COLOR_YELLOW "maps/%s.qcitems is too large (%i bytes), map items used\n", mapname, len );
		trap_FS_FCloseFile( f );
		return;
	}
	trap_FS_Read( qcItemFile, len, f );
	qcItemFile[len] = 0;
	trap_FS_FCloseFile( f );
	qcItemFileLoaded = qtrue;
	G_Printf( "QC items: maps/%s.qcitems replaces the map items\n", mapname );
}

/* G_ParseSpawnVars for the item file. */
static qboolean QC_ParseItemSpawnVars( char **p ) {
	char		keyname[MAX_TOKEN_CHARS];
	const char	*token;

	level.numSpawnVars = 0;
	level.numSpawnVarChars = 0;
	token = COM_Parse( p );
	if ( !token[0] ) {
		return qfalse;
	}
	if ( token[0] != '{' ) {
		G_Error( "QC item file: found %s when expecting {", token );
	}
	while ( 1 ) {
		token = COM_Parse( p );
		if ( !token[0] ) {
			G_Error( "QC item file: EOF without closing brace" );
		}
		if ( token[0] == '}' ) {
			break;
		}
		Q_strncpyz( keyname, token, sizeof( keyname ) );
		token = COM_Parse( p );
		if ( !token[0] || token[0] == '}' ) {
			G_Error( "QC item file: key %s without value", keyname );
		}
		if ( level.numSpawnVars == MAX_SPAWN_VARS ) {
			G_Error( "QC item file: MAX_SPAWN_VARS" );
		}
		level.spawnVars[level.numSpawnVars][0] = G_AddSpawnVarToken( keyname );
		level.spawnVars[level.numSpawnVars][1] = G_AddSpawnVarToken( token );
		level.numSpawnVars++;
	}
	return qtrue;
}

void G_QCSpawnItemFile( void ) {
	char	*p = qcItemFile;
	int		count = 0;

	if ( !qcItemFileLoaded ) {
		return;
	}
	qcItemFileSpawning = qtrue;
	while ( QC_ParseItemSpawnVars( &p ) ) {
		G_SpawnGEntityFromSpawnVars();
		count++;
	}
	qcItemFileSpawning = qfalse;
	G_Printf( "QC items: %i entities from the item file\n", count );
}

static qboolean ClassnameIn( const char *classname, const char *const *list, int count ) {
	int i;
	for ( i = 0; i < count; ++i ) {
		if ( !Q_stricmp( classname, list[i] ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
G_SpawnGEntityFromSpawnVars: entities a map marks as not for QC modes, what
the QC arsenal has no place for, and the powerups in Duel.  Outside the QC
modes the hourglass of BloodRun QC maps stays out, as it always did.
*/
qboolean G_QCSpawnFiltered( void ) {
	static const char *const removed[] = {
		"weapon_grapplinghook", "item_scout", "item_guard", "item_doubler", "item_ammoregen"
	};
	static const char *const powerups[] = {
		"item_quad", "item_enviro", "item_protection", "item_haste", "item_regen", "item_invis", "item_flight"
	};
	char *classname;
	int notqc;

	G_SpawnString( "classname", "", &classname );
	if ( !g_qcMode.integer ) {
		return !Q_stricmp( classname, "item_hourglass" ) || !Q_stricmp( classname, "item_health_special" );
	}
	if ( QC_ItemFileReplaces( classname ) ) {
		return qtrue;
	}
	G_SpawnInt( "notqc", "0", &notqc );
	if ( notqc || ClassnameIn( classname, removed, ARRAY_LEN( removed ) ) ) {
		return qtrue;
	}
	// QC Duel has no powerups
	return g_gametype.integer == GT_TOURNAMENT && ClassnameIn( classname, powerups, ARRAY_LEN( powerups ) );
}

/*
G_CallSpawn: the map's Quake Live weapons and ammo become the QC item for
the same spot.  The starting weapons (Machinegun, Shotgun, Nailgun) are not
placed on QC maps, so their spawns hold the upgrades.  The BloodRun QC
classnames land on their slots; Protection stands in as the Battle Suit
until it has an item of its own.
*/
const char *G_QCSpawnClassname( const char *classname ) {
	static const char *const remap[][2] = {
		{ "weapon_tribolt", "weapon_grenadelauncher" },
		{ "ammo_bolts", "ammo_grenades" },
		{ "item_protection", "item_enviro" },
		{ "holdable_medkit", "item_hourglass" },
		{ "holdable_teleporter", "item_hourglass" },
		{ "holdable_kamikaze", "item_hourglass" },
		{ "holdable_invulnerability", "item_hourglass" },
		{ "holdable_portal", "item_hourglass" },
		{ "weapon_machinegun", "weapon_hmg" },
		{ "weapon_chaingun", "weapon_hmg" },
		{ "weapon_nailgun", "weapon_plasmagun" },
		{ "weapon_prox_launcher", "weapon_grenadelauncher" },
		{ "weapon_bfg", "weapon_rocketlauncher" },
		{ "ammo_belt", "ammo_bullets" },
		{ "ammo_hmg", "ammo_bullets" },
		{ "ammo_mines", "ammo_grenades" },
		{ "ammo_bfg", "ammo_rockets" }
	};
	int i;

	if ( !g_qcMode.integer || !classname ) {
		return classname;
	}
	for ( i = 0; i < ARRAY_LEN( remap ); ++i ) {
		if ( !strcmp( classname, remap[i][0] ) ) {
			return remap[i][1];
		}
	}
	return classname;
}

int G_QCAmmoWeapon( const playerState_t *ps, int weapon ) {
	return g_qcMode.integer ? BG_QCAmmoWeapon( ps, weapon ) : weapon;
}

/*
ClientSpawn, after the armor is set: in QC modes stats[STAT_ARMOR_TIER]
carries the champion's maximum armor for the shared pickup rules.
*/
void G_QCApplyStacks( gentity_t *ent ) {
	const qcChampion_t *champion;

	if ( !g_qcMode.integer || !ent->client ) {
		return;
	}
	champion = ChampionFor( ent->client->pers.afterliveClass );
	ent->client->ps.stats[STAT_ARMOR_TIER] = champion ? champion->maxArmor : QC_ARMOR_MEDIUM;
}

static gitem_t *QC_FindItem( const char *classname ) {
	gitem_t *item;
	for ( item = bg_itemlist + 1; item->classname; item++ ) {
		if ( !strcmp( item->classname, classname ) ) {
			return item;
		}
	}
	G_Error( "QC_FindItem: no item %s", classname );
	return NULL;
}

/* Before the first think, so FinishSpawningItem takes the new model. */
static void QC_SetItem( gentity_t *ent, const char *classname ) {
	gitem_t *item = QC_FindItem( classname );

	ent->item = item;
	ent->classname = (char *)item->classname;
	ent->count = 0;
	RegisterItem( item );
}

static qboolean QC_MapItem( const gentity_t *ent ) {
	return ent->inuse && ent->item && ent->tag != TAG_DONTSPAWN && !( ent->flags & FL_DROPPED_ITEM );
}

/*
G_InitGame, right after the map's entities: what needs the whole item list.
A map without red armor gets its yellow as Heavy Armor; Haste, Regeneration,
Invisibility and Flight go (the first becomes Protection when the map has no
Quad and no Protection); a map without a Heavy Machinegun gets one on the
bullet box farthest from every weapon, or any ammo box when it has none.
*/
void G_QCFinishItemSpawns( void ) {
	gentity_t	*ent, *other, *box = NULL;
	qboolean	heavy = qfalse, hmg = qfalse, major = qfalse, bullets = qfalse;
	float		boxScore = -1.0f;
	int			i, j, heavied = 0, dropped = 0;

	if ( !g_qcMode.integer ) {
		return;
	}
	for ( i = MAX_CLIENTS, ent = &g_entities[i]; i < level.num_entities; i++, ent++ ) {
		if ( !QC_MapItem( ent ) ) {
			continue;
		}
		if ( ent->item->giType == IT_ARMOR && ent->item->giTag == ARMOR_TIER_RED ) {
			heavy = qtrue;
		} else if ( ent->item->giType == IT_WEAPON && ent->item->giTag == WP_HEAVY_MACHINEGUN ) {
			hmg = qtrue;
		} else if ( ent->item->giType == IT_POWERUP
			&& ( ent->item->giTag == PW_QUAD || ent->item->giTag == PW_BATTLESUIT ) ) {
			major = qtrue;
		} else if ( ent->item->giType == IT_AMMO && ent->item->giTag == WP_MACHINEGUN ) {
			bullets = qtrue;
		}
	}

	for ( i = MAX_CLIENTS, ent = &g_entities[i]; i < level.num_entities; i++, ent++ ) {
		if ( !QC_MapItem( ent ) ) {
			continue;
		}
		if ( !heavy && ent->item->giType == IT_ARMOR && ent->item->giTag == ARMOR_TIER_YELLOW ) {
			QC_SetItem( ent, "item_armor_body" );
			heavied++;
		} else if ( ent->item->giType == IT_POWERUP && ent->item->giTag != PW_QUAD
			&& ent->item->giTag != PW_BATTLESUIT ) {
			if ( !major ) {
				QC_SetItem( ent, "item_enviro" );
				major = qtrue;
			} else {
				G_FreeEntity( ent );
				dropped++;
			}
		} else if ( !hmg && ent->item->giType == IT_AMMO && ( !bullets || ent->item->giTag == WP_MACHINEGUN ) ) {
			// the box whose nearest weapon is farthest away
			float nearest = 1e9f;
			for ( j = MAX_CLIENTS, other = &g_entities[j]; j < level.num_entities; j++, other++ ) {
				if ( QC_MapItem( other ) && other->item->giType == IT_WEAPON ) {
					const float d = Distance( ent->s.origin, other->s.origin );
					if ( d < nearest ) {
						nearest = d;
					}
				}
			}
			if ( nearest > boxScore ) {
				boxScore = nearest;
				box = ent;
			}
		}
	}
	if ( box ) {
		QC_SetItem( box, "weapon_hmg" );
	}
	if ( heavied ) {
		G_Printf( "QC items: %i yellow armor as Heavy Armor\n", heavied );
	}
	if ( dropped ) {
		G_Printf( "QC items: %i minor powerups removed\n", dropped );
	}
	if ( box ) {
		G_Printf( "QC items: Heavy Machinegun at %.0f %.0f %.0f\n", box->s.origin[0], box->s.origin[1], box->s.origin[2] );
	} else if ( !hmg ) {
		G_Printf( "QC items: no ammo box for a Heavy Machinegun\n" );
	}
}

/* The full cooldown of each active ability (the *_COOLDOWN defines of the
   g_afterlive_*.c files; Keel and Athena count one charge). */
static int QC_ActiveCooldown( int active ) {
	switch ( active ) {
	case AL_ACTIVE_ORB: case AL_ACTIVE_RECON: case AL_ACTIVE_ACID:
	case AL_ACTIVE_TRAIL: case AL_ACTIVE_RUSH: case AL_ACTIVE_PEEKER:
		return 30000;
	case AL_ACTIVE_GHOST:
		return 35000;
	case AL_ACTIVE_GRENADES:
		return 9000;
	case AL_ACTIVE_HOOK:
		return 15000;
	case AL_ACTIVE_NONE:
		return 0;
	default:	// flame, injection, totem, berserk, dual wield, turret, barrier
		return 45000;
	}
}

#define QC_HOURGLASS_RESPAWN	30	// seconds

static int *QC_HourglassDeadline( gclient_t *client, int active ) {
	return active == AL_ACTIVE_PEEKER ? &client->pers.peekerReadyTime : &client->afterliveAbilityReadyTime;
}

int G_QCHourglassMissingCharges( gentity_t *other ) {
	const afterliveClass_t *cls = G_AfterliveClass( other );
	if ( !cls || cls->active == AL_ACTIVE_NONE ) return 1;
	if ( cls->active == AL_ACTIVE_HOOK ) {
		G_RefreshAfterliveHooks( other );
		return other->client->afterliveHooksSpent;
	}
	if ( cls->active == AL_ACTIVE_GRENADES ) {
		G_RefreshAfterliveGrenades( other );
		return other->client->afterliveGrenadesSpent;
	}
	return *QC_HourglassDeadline( other->client, cls->active ) > level.time;
}

/* Touch_Item: the hourglass takes its share of the full cooldown off. */
int G_QCPickupHourglass( gentity_t *ent, gentity_t *other, int missing ) {
	const afterliveClass_t *cls = G_AfterliveClass( other );
	gclient_t *client = other->client;
	int *ready, cut;

	if ( cls ) {
		ready = QC_HourglassDeadline( client, cls->active );
		cut = QC_ActiveCooldown( cls->active ) * ent->item->quantity / 100;
		if ( cut > 0 && *ready > level.time ) {
			// With another charge queued, its timer starts at the adjusted
			// deadline, even if the pickup moves that deadline into the past.
			if ( missing <= 1 && cut > *ready - level.time ) cut = *ready - level.time;
			*ready -= cut;
			G_LogPrintf( "QCHourglass: %i %i\n", other->s.number, cut );
		}
	}
	return QC_HOURGLASS_RESPAWN;
}
