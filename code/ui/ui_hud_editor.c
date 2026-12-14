/*
===========================================================================
Copyright (C) 2026 FnQL contributors

This file is part of FnQL.

FnQL is free software; you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "ui_hud_editor.h"

#ifndef HUD_EDITOR_UNIT_TEST
#include "ui_local.h"
#endif

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef CG_AFTERLIVE_ABILITY
#define CG_AFTERLIVE_ABILITY 450
#endif

#define HUD_CUSTOM_MENU_PATH "ui/afterlive_custom_hud.menu"
#define HUD_CUSTOM_TXT_PATH  "ui/afterlive_custom_hud.txt"

typedef struct {
	int ownerDraw;
	const char *symbolName;
	const char *title;
	const char *shortTag;
	float defW;
	float defH;
	float defScale;
	vec4_t defFore;
	vec4_t defBack;
	int defStyle;
} hudPaletteDef_t;

static const hudPaletteDef_t s_palette[] = {
	{ CG_PLAYER_HEALTH,         "CG_PLAYER_HEALTH",         "Health Value",      "HP",     64,  34, 0.56f, { 0.30f, 1.00f, 0.45f, 1.00f }, { 0.06f, 0.09f, 0.12f, 0.55f }, 1 },
	{ CG_PLAYER_HEALTH_BAR_100, "CG_PLAYER_HEALTH_BAR_100", "Health Bar 0-100",  "HP100",  112, 10, 0.25f, { 0.20f, 0.92f, 0.45f, 0.90f }, { 0.08f, 0.12f, 0.16f, 0.70f }, 1 },
	{ CG_PLAYER_HEALTH_BAR_200, "CG_PLAYER_HEALTH_BAR_200", "Health Bar +100",   "HP200",  112,  8, 0.25f, { 0.22f, 0.72f, 1.00f, 0.90f }, { 0.08f, 0.12f, 0.16f, 0.55f }, 1 },
	{ CG_HEALTH_COLORIZED,      "CG_HEALTH_COLORIZED",      "Health Color Box",  "HPBox",  84,  36, 0.25f, { 1.00f, 1.00f, 1.00f, 0.90f }, { 0.10f, 0.14f, 0.18f, 0.65f }, 1 },
	{ CG_PLAYER_ARMOR_VALUE,    "CG_PLAYER_ARMOR_VALUE",    "Armor Value",       "AP",     64,  34, 0.56f, { 1.00f, 0.84f, 0.18f, 1.00f }, { 0.06f, 0.09f, 0.12f, 0.55f }, 1 },
	{ CG_PLAYER_ARMOR_ICON2D,   "CG_PLAYER_ARMOR_ICON2D",   "Armor Icon",        "APIco",  24,  24, 0.25f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.00f, 0.00f, 0.00f, 0.00f }, 0 },
	{ CG_PLAYER_ARMOR_BAR_100,  "CG_PLAYER_ARMOR_BAR_100",  "Armor Bar 0-100",   "AP100",  112, 10, 0.25f, { 1.00f, 0.78f, 0.16f, 0.90f }, { 0.08f, 0.12f, 0.16f, 0.70f }, 1 },
	{ CG_PLAYER_ARMOR_BAR_200,  "CG_PLAYER_ARMOR_BAR_200",  "Armor Bar +100",    "AP200",  112,  8, 0.25f, { 1.00f, 0.32f, 0.24f, 0.90f }, { 0.08f, 0.12f, 0.16f, 0.55f }, 1 },
	{ CG_ARMORTIERED_COLORIZED, "CG_ARMORTIERED_COLORIZED", "Armor Tier Box",    "APBox",  84,  36, 0.25f, { 1.00f, 1.00f, 1.00f, 0.90f }, { 0.10f, 0.14f, 0.18f, 0.65f }, 1 },
	{ CG_PLAYER_AMMO_VALUE,     "CG_PLAYER_AMMO_VALUE",     "Ammo Value",        "Ammo",   56,  34, 0.56f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.06f, 0.09f, 0.12f, 0.55f }, 1 },
	{ CG_PLAYER_AMMO_ICON2D,    "CG_PLAYER_AMMO_ICON2D",    "Weapon Icon",       "Wpn",    26,  26, 0.25f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.00f, 0.00f, 0.00f, 0.00f }, 0 },
	{ CG_AFTERLIVE_ABILITY,     "450",                      "Champion Ability",  "Abil",   44,  44, 0.25f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.00f, 0.00f, 0.00f, 0.00f }, 0 },
	{ CG_LEVELTIMER,            "CG_LEVELTIMER",            "Match Clock",       "Clock",  68,  24, 0.34f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.06f, 0.09f, 0.14f, 0.65f }, 1 },
	{ CG_ROUNDTIMER,            "CG_ROUNDTIMER",            "Round Timer",       "Round",  56,  22, 0.30f, { 1.00f, 0.90f, 0.35f, 1.00f }, { 0.06f, 0.09f, 0.14f, 0.65f }, 1 },
	{ CG_PLAYER_SCORE,          "CG_PLAYER_SCORE",          "My Score",          "Score",  44,  22, 0.28f, { 0.90f, 0.95f, 1.00f, 1.00f }, { 0.08f, 0.12f, 0.16f, 0.65f }, 1 },
	{ CG_RED_SCORE,             "CG_RED_SCORE",             "Red Score",         "Red",    42,  22, 0.28f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.65f, 0.12f, 0.12f, 0.72f }, 1 },
	{ CG_BLUE_SCORE,            "CG_BLUE_SCORE",            "Blue Score",        "Blue",   42,  22, 0.28f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.12f, 0.32f, 0.72f, 0.72f }, 1 },
	{ CG_CAPFRAGLIMIT,          "CG_CAPFRAGLIMIT",          "Score Limit",       "Limit",  36,  20, 0.24f, { 0.85f, 0.92f, 1.00f, 1.00f }, { 0.08f, 0.12f, 0.16f, 0.65f }, 1 },
	{ CG_GAME_TYPE_ICON,        "CG_GAME_TYPE_ICON",        "Mode Badge",        "Mode",   24,  24, 0.25f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.00f, 0.00f, 0.00f, 0.00f }, 0 },
	{ CG_AREA_POWERUP,          "CG_AREA_POWERUP",          "Active Powerups",   "Pwr",    36,  72, 0.24f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.00f, 0.00f, 0.00f, 0.00f }, 0 },
	{ CG_PLAYER_ITEM,           "CG_PLAYER_ITEM",           "Holdable Item",     "Item",   26,  26, 0.25f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.00f, 0.00f, 0.00f, 0.00f }, 0 },
	{ CG_FLAG_STATUS,           "CG_FLAG_STATUS",           "Flag Status",       "Flags",  64,  24, 0.22f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.06f, 0.09f, 0.14f, 0.55f }, 1 },
	{ CG_PLAYER_HASFLAG2D,      "CG_PLAYER_HASFLAG2D",      "Has Flag Icon",     "Flag",   28,  28, 0.25f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.00f, 0.00f, 0.00f, 0.00f }, 0 },
	{ CG_SPEEDOMETER,           "CG_SPEEDOMETER",           "Speedometer (ups)", "Speed",  64,  20, 0.26f, { 0.70f, 0.94f, 1.00f, 1.00f }, { 0.04f, 0.08f, 0.12f, 0.45f }, 1 },
	{ CG_ACC_VERTICAL,          "CG_ACC_VERTICAL",          "Weapon Accuracy",   "Acc",    56, 128, 0.18f, { 0.90f, 0.95f, 1.00f, 0.92f }, { 0.05f, 0.08f, 0.12f, 0.45f }, 1 },
	{ CG_PLAYER_OBIT,           "CG_PLAYER_OBIT",           "Killfeed / Obit",   "Kill",  160,  64, 0.22f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.04f, 0.06f, 0.09f, 0.35f }, 0 },
	{ CG_AREA_NEW_CHAT,         "CG_AREA_NEW_CHAT",         "Chat Area",         "Chat",  220,  64, 0.22f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.04f, 0.06f, 0.09f, 0.40f }, 1 },
	{ CG_TEAM_COLORIZED,        "CG_TEAM_COLORIZED",        "Team Accent Panel", "Team",   96,  42, 0.25f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.20f, 0.48f, 0.90f, 0.42f }, 1 },
	{ CG_FOLLOW_PLAYER_NAME,    "CG_FOLLOW_PLAYER_NAME",    "Spectating Name",   "Spec",  160,  22, 0.24f, { 1.00f, 0.95f, 0.75f, 1.00f }, { 0.04f, 0.06f, 0.10f, 0.60f }, 1 },
	{ -1,                       "-1",                       "SVG / Deco Box",    "Box",   100,  40, 0.22f, { 1.00f, 1.00f, 1.00f, 1.00f }, { 0.06f, 0.10f, 0.15f, 0.65f }, 1 },
};

static const int s_numPalette = (int)( sizeof( s_palette ) / sizeof( s_palette[0] ) );

static const hudPaletteDef_t *HUD_FindPalette( int ownerDraw ) {
	int i;
	for ( i = 0; i < s_numPalette; ++i ) {
		if ( s_palette[i].ownerDraw == ownerDraw ) {
			return &s_palette[i];
		}
	}
	return &s_palette[s_numPalette - 1];
}

const char *HUD_Ed_OwnerDrawTitle( int ownerDraw ) {
	return HUD_FindPalette( ownerDraw )->title;
}

int HUD_Ed_OwnerDrawForPaletteIndex( int paletteIdx ) {
	if ( paletteIdx < 0 || paletteIdx >= s_numPalette ) {
		return CG_PLAYER_HEALTH;
	}
	return s_palette[paletteIdx].ownerDraw;
}

int HUD_Ed_PaletteIndexForOwnerDraw( int ownerDraw ) {
	int i;
	for ( i = 0; i < s_numPalette; ++i ) {
		if ( s_palette[i].ownerDraw == ownerDraw ) {
			return i;
		}
	}
	return s_numPalette - 1;
}

float HUD_Ed_SnapValue( float val, int grid ) {
	if ( grid <= 1 ) {
		return floorf( val + 0.5f );
	}
	return floorf( ( val / (float)grid ) + 0.5f ) * (float)grid;
}

static void HUD_SetDefaultElem( hudEditorElem_t *e, int idx, int ownerDraw,
	float x, float y, float w, float h, int widescreen ) {
	const hudPaletteDef_t *def = HUD_FindPalette( ownerDraw );
	memset( e, 0, sizeof( *e ) );
	Com_sprintf( e->name, sizeof( e->name ), "hud_%d", idx + 1 );
	Q_strncpyz( e->label, def->shortTag, sizeof( e->label ) );
	e->ownerDraw = ownerDraw;
	e->ownerDrawFlags = 0;
	e->widescreen = widescreen;
	e->x = x;
	e->y = y;
	e->w = ( w > 0.0f ) ? w : def->defW;
	e->h = ( h > 0.0f ) ? h : def->defH;
	e->style = def->defStyle;
	Vector4Copy( def->defBack, e->backColor );
	e->border = ( e->style == 1 ) ? 1 : 0;
	e->borderColor[0] = 0.25f;
	e->borderColor[1] = 0.48f;
	e->borderColor[2] = 0.66f;
	e->borderColor[3] = ( e->style == 1 ) ? 0.55f : 0.0f;
	Vector4Copy( def->defFore, e->foreColor );
	e->textScale = def->defScale;
	e->textAlign = ITEM_ALIGN_CENTER;
	e->textStyle = ITEM_TEXTSTYLE_SHADOWED;
	e->visible = qtrue;
	e->locked = qfalse;
}

static void HUD_AddPresetItem( hudEditorDoc_t *doc, int ownerDraw,
	float x, float y, float w, float h, int widescreen, int flags,
	int style, const float *fore, const float *back, float textScale, int textAlign ) {
	hudEditorElem_t *e;
	if ( doc->numElems >= HUD_ED_MAX_ELEMENTS ) {
		return;
	}
	e = &doc->elems[doc->numElems];
	HUD_SetDefaultElem( e, doc->numElems, ownerDraw, x, y, w, h, widescreen );
	e->ownerDrawFlags = flags;
	if ( style >= 0 ) e->style = style;
	if ( fore ) Vector4Copy( fore, e->foreColor );
	if ( back ) Vector4Copy( back, e->backColor );
	if ( textScale > 0.0f ) e->textScale = textScale;
	if ( textAlign >= 0 ) e->textAlign = textAlign;
	if ( e->style == 0 ) e->border = 0;
	++doc->numElems;
}

void HUD_Ed_InitDoc( hudEditorDoc_t *doc ) {
	if ( !doc ) return;
	memset( doc, 0, sizeof( *doc ) );
	doc->selected = -1;
}

void HUD_Ed_LoadPreset( hudEditorDoc_t *doc, int presetId ) {
	static const vec4_t barBg = { 0.06f, 0.09f, 0.13f, 0.68f };
	static const vec4_t cyanCard = { 0.06f, 0.10f, 0.14f, 0.72f };
	static const vec4_t hpGreen = { 0.26f, 0.96f, 0.44f, 1.0f };
	static const vec4_t hpBlue = { 0.26f, 0.76f, 1.0f, 1.0f };
	static const vec4_t apGold = { 1.0f, 0.80f, 0.16f, 1.0f };
	static const vec4_t apRed = { 1.0f, 0.32f, 0.24f, 1.0f };
	static const vec4_t white = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t redBg = { 0.65f, 0.10f, 0.12f, 0.75f };
	static const vec4_t blueBg = { 0.10f, 0.28f, 0.68f, 0.75f };

	if ( !doc ) return;
	HUD_Ed_InitDoc( doc );

	if ( presetId == 1 ) {
		/* Preset 1: Quake Live Classic */
		HUD_AddPresetItem( doc, CG_TEAM_COLORIZED, 12, 424, 152, 46, WIDESCREEN_LEFT, 0, 1, white, cyanCard, 0.25f, 0 );
		HUD_AddPresetItem( doc, CG_PLAYER_HEALTH_BAR_100, 18, 456, 140, 8, WIDESCREEN_LEFT, 0, 1, hpGreen, barBg, 0.25f, 0 );
		HUD_AddPresetItem( doc, CG_PLAYER_HEALTH, 22, 426, 72, 30, WIDESCREEN_LEFT, 0, 0, hpGreen, NULL, 0.56f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_ICON2D, 174, 434, 22, 22, WIDESCREEN_LEFT, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_VALUE, 198, 426, 72, 30, WIDESCREEN_LEFT, 0, 0, apGold, NULL, 0.56f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_BAR_100, 174, 456, 98, 8, WIDESCREEN_LEFT, 0, 1, apGold, barBg, 0.25f, 0 );
		HUD_AddPresetItem( doc, CG_PLAYER_AMMO_ICON2D, 526, 434, 24, 24, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_AMMO_VALUE, 554, 426, 72, 32, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.56f, 1 );
		HUD_AddPresetItem( doc, CG_AFTERLIVE_ABILITY, 298, 392, 44, 44, WIDESCREEN_CENTER, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_GAME_TYPE_ICON, 250, 8, 22, 22, WIDESCREEN_CENTER, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_LEVELTIMER, 276, 6, 88, 24, WIDESCREEN_CENTER, 0, 1, white, barBg, 0.36f, 1 );
		HUD_AddPresetItem( doc, CG_RED_SCORE, 370, 6, 36, 22, WIDESCREEN_CENTER, CG_SHOW_ANYTEAMGAME, 1, white, redBg, 0.28f, 1 );
		HUD_AddPresetItem( doc, CG_BLUE_SCORE, 408, 6, 36, 22, WIDESCREEN_CENTER, CG_SHOW_ANYTEAMGAME, 1, white, blueBg, 0.28f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_SCORE, 370, 6, 44, 22, WIDESCREEN_CENTER, CG_SHOW_ANYNONTEAMGAME, 1, white, barBg, 0.28f, 1 );
		HUD_AddPresetItem( doc, CG_AREA_POWERUP, 594, 150, 34, 120, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.24f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_ITEM, 594, 386, 28, 28, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.24f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_OBIT, 466, 8, 166, 64, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.20f, 2 );
		HUD_AddPresetItem( doc, CG_AREA_NEW_CHAT, 10, 316, 230, 64, WIDESCREEN_LEFT, 0, 1, white, NULL, 0.22f, 0 );
	} else if ( presetId == 2 ) {
		/* Preset 2: Minimal Pro Duel */
		HUD_AddPresetItem( doc, CG_PLAYER_HEALTH, 198, 412, 74, 36, WIDESCREEN_CENTER, 0, 0, hpGreen, NULL, 0.68f, 2 );
		HUD_AddPresetItem( doc, CG_PLAYER_HEALTH_BAR_100, 198, 450, 74, 6, WIDESCREEN_CENTER, 0, 1, hpGreen, barBg, 0.20f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_VALUE, 368, 412, 74, 36, WIDESCREEN_CENTER, 0, 0, apGold, NULL, 0.68f, 0 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_BAR_100, 368, 450, 74, 6, WIDESCREEN_CENTER, 0, 1, apGold, barBg, 0.20f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_AMMO_VALUE, 292, 422, 56, 30, WIDESCREEN_CENTER, 0, 0, white, NULL, 0.54f, 1 );
		HUD_AddPresetItem( doc, CG_AFTERLIVE_ABILITY, 300, 372, 40, 40, WIDESCREEN_CENTER, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_LEVELTIMER, 284, 6, 72, 24, WIDESCREEN_CENTER, 0, 1, white, barBg, 0.36f, 1 );
		HUD_AddPresetItem( doc, CG_ROUNDTIMER, 290, 32, 60, 20, WIDESCREEN_CENTER, CG_SHOW_CLAN_ARENA, 1, apGold, barBg, 0.28f, 1 );
		HUD_AddPresetItem( doc, CG_SPEEDOMETER, 286, 286, 68, 18, WIDESCREEN_CENTER, 0, 0, hpBlue, NULL, 0.24f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_OBIT, 466, 8, 166, 56, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.20f, 2 );
	} else {
		/* Preset 0: AfterLive Vector Pro */
		HUD_AddPresetItem( doc, CG_PLAYER_HEALTH_BAR_100, 168, 444, 110, 10, WIDESCREEN_CENTER, 0, 1, hpGreen, barBg, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_HEALTH_BAR_200, 168, 456, 110, 6, WIDESCREEN_CENTER, 0, 1, hpBlue, barBg, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_HEALTH, 198, 406, 76, 36, WIDESCREEN_CENTER, 0, 0, hpGreen, NULL, 0.62f, 2 );
		HUD_AddPresetItem( doc, CG_ARMORTIERED_COLORIZED, 360, 404, 116, 60, WIDESCREEN_CENTER, 0, 1, white, cyanCard, 0.25f, 0 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_ICON2D, 366, 412, 24, 24, WIDESCREEN_CENTER, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_VALUE, 394, 406, 76, 36, WIDESCREEN_CENTER, 0, 0, apGold, NULL, 0.62f, 0 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_BAR_100, 364, 444, 108, 10, WIDESCREEN_CENTER, 0, 1, apGold, barBg, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_ARMOR_BAR_200, 364, 456, 108, 6, WIDESCREEN_CENTER, 0, 1, apRed, barBg, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_AMMO_ICON2D, 526, 420, 26, 26, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_AMMO_VALUE, 556, 414, 68, 36, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.60f, 1 );
		HUD_AddPresetItem( doc, CG_AFTERLIVE_ABILITY, 298, 398, 44, 44, WIDESCREEN_CENTER, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_GAME_TYPE_ICON, 246, 8, 22, 22, WIDESCREEN_CENTER, 0, 0, white, NULL, 0.25f, 1 );
		HUD_AddPresetItem( doc, CG_LEVELTIMER, 272, 6, 92, 24, WIDESCREEN_CENTER, 0, 1, white, cyanCard, 0.36f, 1 );
		HUD_AddPresetItem( doc, CG_RED_SCORE, 370, 6, 38, 24, WIDESCREEN_CENTER, CG_SHOW_ANYTEAMGAME, 1, white, redBg, 0.28f, 1 );
		HUD_AddPresetItem( doc, CG_BLUE_SCORE, 410, 6, 38, 24, WIDESCREEN_CENTER, CG_SHOW_ANYTEAMGAME, 1, white, blueBg, 0.28f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_SCORE, 370, 6, 44, 24, WIDESCREEN_CENTER, CG_SHOW_ANYNONTEAMGAME, 1, white, cyanCard, 0.28f, 1 );
		HUD_AddPresetItem( doc, CG_FLAG_STATUS, 558, 92, 70, 24, WIDESCREEN_RIGHT, CG_SHOW_CTF, 1, white, cyanCard, 0.22f, 1 );
		HUD_AddPresetItem( doc, CG_AREA_POWERUP, 10, 152, 34, 112, WIDESCREEN_LEFT, 0, 0, white, NULL, 0.24f, 1 );
		HUD_AddPresetItem( doc, CG_PLAYER_ITEM, 594, 370, 28, 28, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.24f, 1 );
		HUD_AddPresetItem( doc, CG_SPEEDOMETER, 286, 290, 68, 18, WIDESCREEN_CENTER, 0, 1, hpBlue, barBg, 0.24f, 1 );
		HUD_AddPresetItem( doc, CG_ACC_VERTICAL, 576, 176, 56, 128, WIDESCREEN_RIGHT, 0, 1, white, barBg, 0.18f, 0 );
		HUD_AddPresetItem( doc, CG_PLAYER_OBIT, 464, 8, 168, 64, WIDESCREEN_RIGHT, 0, 0, white, NULL, 0.20f, 2 );
		HUD_AddPresetItem( doc, CG_AREA_NEW_CHAT, 10, 326, 210, 64, WIDESCREEN_LEFT, 0, 1, white, barBg, 0.22f, 0 );
	}
	doc->selected = doc->numElems > 0 ? 0 : -1;
}

int HUD_Ed_AddElementByOwnerDraw( hudEditorDoc_t *doc, int ownerDraw ) {
	hudEditorElem_t *e;
	if ( !doc || doc->numElems >= HUD_ED_MAX_ELEMENTS ) {
		return -1;
	}
	e = &doc->elems[doc->numElems];
	{
		const hudPaletteDef_t *def = HUD_FindPalette( ownerDraw );
		float x = 320.0f - def->defW * 0.5f + (float)( ( doc->numElems % 5 ) * 12 );
		float y = 240.0f - def->defH * 0.5f + (float)( ( doc->numElems % 4 ) * 12 );
		HUD_SetDefaultElem( e, doc->numElems, ownerDraw, x, y, def->defW, def->defH, WIDESCREEN_CENTER );
	}
	doc->selected = doc->numElems;
	return doc->numElems++;
}

int HUD_Ed_CloneSelected( hudEditorDoc_t *doc ) {
	hudEditorElem_t *dst;
	if ( !doc || doc->selected < 0 || doc->selected >= doc->numElems ||
		doc->numElems >= HUD_ED_MAX_ELEMENTS ) {
		return -1;
	}
	dst = &doc->elems[doc->numElems];
	*dst = doc->elems[doc->selected];
	Com_sprintf( dst->name, sizeof( dst->name ), "hud_%d", doc->numElems + 1 );
	dst->x += 12.0f;
	dst->y += 12.0f;
	dst->locked = qfalse;
	doc->selected = doc->numElems;
	return doc->numElems++;
}

int HUD_Ed_DeleteSelected( hudEditorDoc_t *doc ) {
	int i;
	if ( !doc || doc->selected < 0 || doc->selected >= doc->numElems ) {
		return 0;
	}
	for ( i = doc->selected; i + 1 < doc->numElems; ++i ) {
		doc->elems[i] = doc->elems[i + 1];
	}
	--doc->numElems;
	if ( doc->selected >= doc->numElems ) {
		doc->selected = doc->numElems - 1;
	}
	return 1;
}

int HUD_Ed_MoveLayer( hudEditorDoc_t *doc, int delta ) {
	hudEditorElem_t tmp;
	int target;
	if ( !doc || doc->selected < 0 || doc->selected >= doc->numElems ) {
		return 0;
	}
	target = doc->selected + delta;
	if ( target < 0 || target >= doc->numElems ) {
		return 0;
	}
	tmp = doc->elems[doc->selected];
	doc->elems[doc->selected] = doc->elems[target];
	doc->elems[target] = tmp;
	doc->selected = target;
	return 1;
}

void HUD_Ed_AlignSelected( hudEditorDoc_t *doc, int mode ) {
	hudEditorElem_t *e;
	if ( !doc || doc->selected < 0 || doc->selected >= doc->numElems ) {
		return;
	}
	e = &doc->elems[doc->selected];
	if ( e->locked ) return;
	switch ( mode ) {
	case 0: /* Center X */
		e->x = 320.0f - e->w * 0.5f;
		break;
	case 1: /* Center Y */
		e->y = 240.0f - e->h * 0.5f;
		break;
	case 2: /* Snap Left Edge */
		e->x = 10.0f;
		e->widescreen = WIDESCREEN_LEFT;
		break;
	case 3: /* Snap Right Edge */
		e->x = 630.0f - e->w;
		e->widescreen = WIDESCREEN_RIGHT;
		break;
	default:
		break;
	}
}

static void HUD_AppendStr( char *out, int outSize, int *len, const char *s ) {
	int add = (int)strlen( s );
	if ( *len + add >= outSize ) {
		add = outSize - *len - 1;
	}
	if ( add > 0 ) {
		memcpy( out + *len, s, (size_t)add );
		*len += add;
		out[*len] = '\0';
	}
}

static const char *HUD_FlagSymbolForMask( int mask, char *tmpBuf, int tmpSize ) {
	switch ( mask ) {
	case 0: return NULL;
	case CG_SHOW_ANYTEAMGAME: return "CG_SHOW_ANYTEAMGAME";
	case CG_SHOW_ANYNONTEAMGAME: return "CG_SHOW_ANYNONTEAMGAME";
	case CG_SHOW_DUEL: return "CG_SHOW_DUEL";
	case CG_SHOW_CLAN_ARENA: return "CG_SHOW_CLAN_ARENA";
	case CG_SHOW_CTF: return "CG_SHOW_CTF";
	case CG_SHOW_HEALTHCRITICAL: return "CG_SHOW_HEALTHCRITICAL";
	default:
		Com_sprintf( tmpBuf, tmpSize, "0x%x", (unsigned int)mask );
		return tmpBuf;
	}
}

int HUD_Ed_FormatMenuFile( const hudEditorDoc_t *doc, char *outBuf, int outSize ) {
	static const char *const wsNames[4] = {
		"WIDESCREEN_STRETCH", "WIDESCREEN_LEFT", "WIDESCREEN_CENTER", "WIDESCREEN_RIGHT"
	};
	int len = 0;
	int i;

	if ( !doc || !outBuf || outSize <= 0 ) {
		return 0;
	}
	outBuf[0] = '\0';
	HUD_AppendStr( outBuf, outSize, &len,
		"// Generated by Quake AfterLive In-Game HUD Editor\n"
		"#include \"ui/menudef.h\"\n"
		"{\n"
		"  menuDef {\n"
		"    name \"HUD\"\n"
		"    fullScreen 0\n"
		"    visible 1\n"
		"    rect 0 0 640 480\n" );

	for ( i = 0; i < doc->numElems; ++i ) {
		const hudEditorElem_t *e = &doc->elems[i];
		char line[512];
		char flagBuf[32];
		const char *flagSym = HUD_FlagSymbolForMask( e->ownerDrawFlags, flagBuf, sizeof( flagBuf ) );
		const hudPaletteDef_t *def = HUD_FindPalette( e->ownerDraw );
		int ws = ( e->widescreen >= WIDESCREEN_STRETCH && e->widescreen <= WIDESCREEN_RIGHT ) ? e->widescreen : 0;

		qboolean textOriginOwner = ( e->ownerDraw == CG_LEVELTIMER || e->ownerDraw == CG_ROUNDTIMER ||
			e->ownerDraw == CG_OVERTIME || e->ownerDraw == CG_LOCALTIME ||
			e->ownerDraw == CG_CAPFRAGLIMIT || e->ownerDraw == CG_GAME_TYPE ||
			e->ownerDraw == CG_GAME_STATUS || e->ownerDraw == CG_PLAYER_SCORE ||
			e->ownerDraw == CG_RED_SCORE || e->ownerDraw == CG_BLUE_SCORE ||
			e->ownerDraw == CG_SPEEDOMETER || e->ownerDraw == CG_FOLLOW_PLAYER_NAME );

		if ( !e->visible ) continue;

		/* Text-origin QL ownerdraws use (rect.x, rect.y) directly as text origin/baseline.
		 * If the user gave the widget a visible fill/border box, emit the panel first so
		 * both box and text align cleanly in cgame. */
		if ( textOriginOwner && ( e->style == 1 || e->border ) ) {
			HUD_AppendStr( outBuf, outSize, &len, "    itemDef {\n" );
			Com_sprintf( line, sizeof( line ), "      name \"%s_bg\"\n", e->name[0] ? e->name : va( "hud_%d", i + 1 ) );
			HUD_AppendStr( outBuf, outSize, &len, line );
			Com_sprintf( line, sizeof( line ), "      rect %.1f %.1f %.1f %.1f\n", e->x, e->y, e->w, e->h );
			HUD_AppendStr( outBuf, outSize, &len, line );
			Com_sprintf( line, sizeof( line ), "      widescreen %s\n      visible 1\n      decoration\n", wsNames[ws] );
			HUD_AppendStr( outBuf, outSize, &len, line );
			if ( e->style == 1 ) HUD_AppendStr( outBuf, outSize, &len, "      style WINDOW_STYLE_FILLED\n" );
			if ( e->style == 1 || e->backColor[3] > 0.005f ) {
				Com_sprintf( line, sizeof( line ), "      backcolor %.3f %.3f %.3f %.3f\n",
					e->backColor[0], e->backColor[1], e->backColor[2], e->backColor[3] );
				HUD_AppendStr( outBuf, outSize, &len, line );
			}
			if ( e->border ) {
				Com_sprintf( line, sizeof( line ), "      border 1\n      bordercolor %.3f %.3f %.3f %.3f\n",
					e->borderColor[0], e->borderColor[1], e->borderColor[2], e->borderColor[3] );
				HUD_AppendStr( outBuf, outSize, &len, line );
			}
			HUD_AppendStr( outBuf, outSize, &len, "    }\n" );
		}

		HUD_AppendStr( outBuf, outSize, &len, "    itemDef {\n" );
		Com_sprintf( line, sizeof( line ), "      name \"%s\"\n", e->name[0] ? e->name : va( "hud_%d", i + 1 ) );
		HUD_AppendStr( outBuf, outSize, &len, line );
		if ( textOriginOwner ) {
			float ax = ( e->textAlign == ITEM_ALIGN_CENTER ) ? ( e->w * 0.5f ) :
				( ( e->textAlign == ITEM_ALIGN_RIGHT ) ? ( e->w - 4.0f ) : 4.0f );
			float ay = e->h * 0.78f;
			Com_sprintf( line, sizeof( line ), "      rect %.1f %.1f %.1f %.1f\n", e->x + ax, e->y + ay, e->w, e->h );
		} else {
			Com_sprintf( line, sizeof( line ), "      rect %.1f %.1f %.1f %.1f\n", e->x, e->y, e->w, e->h );
		}
		HUD_AppendStr( outBuf, outSize, &len, line );
		Com_sprintf( line, sizeof( line ), "      widescreen %s\n", wsNames[ws] );
		HUD_AppendStr( outBuf, outSize, &len, line );
		HUD_AppendStr( outBuf, outSize, &len, "      visible 1\n" );

		if ( e->ownerDraw >= 0 ) {
			HUD_AppendStr( outBuf, outSize, &len, "      decoration\n" );
			Com_sprintf( line, sizeof( line ), "      ownerdraw %s\n",
				e->ownerDraw == CG_AFTERLIVE_ABILITY ? "450" : def->symbolName );
			HUD_AppendStr( outBuf, outSize, &len, line );
		} else {
			HUD_AppendStr( outBuf, outSize, &len, "      decoration\n" );
			if ( e->background[0] ) {
				Com_sprintf( line, sizeof( line ), "      background \"%s\"\n", e->background );
				HUD_AppendStr( outBuf, outSize, &len, line );
			} else if ( e->label[0] && Q_stricmp( e->label, "Box" ) != 0 ) {
				Com_sprintf( line, sizeof( line ), "      text \"%s\"\n", e->label );
				HUD_AppendStr( outBuf, outSize, &len, line );
			}
		}
		if ( flagSym ) {
			Com_sprintf( line, sizeof( line ), "      ownerdrawFlag %s\n", flagSym );
			HUD_AppendStr( outBuf, outSize, &len, line );
		}
		if ( !textOriginOwner ) {
			if ( e->background[0] && e->ownerDraw < 0 ) {
				HUD_AppendStr( outBuf, outSize, &len, "      style WINDOW_STYLE_SHADER\n" );
			} else if ( e->style == 1 ) {
				HUD_AppendStr( outBuf, outSize, &len, "      style WINDOW_STYLE_FILLED\n" );
			}
			if ( e->style == 1 || e->backColor[3] > 0.005f ) {
				Com_sprintf( line, sizeof( line ), "      backcolor %.3f %.3f %.3f %.3f\n",
					e->backColor[0], e->backColor[1], e->backColor[2], e->backColor[3] );
				HUD_AppendStr( outBuf, outSize, &len, line );
			}
			if ( e->border ) {
				HUD_AppendStr( outBuf, outSize, &len, "      border 1\n" );
				Com_sprintf( line, sizeof( line ), "      bordercolor %.3f %.3f %.3f %.3f\n",
					e->borderColor[0], e->borderColor[1], e->borderColor[2], e->borderColor[3] );
				HUD_AppendStr( outBuf, outSize, &len, line );
			}
		}
		Com_sprintf( line, sizeof( line ), "      forecolor %.3f %.3f %.3f %.3f\n",
			e->foreColor[0], e->foreColor[1], e->foreColor[2], e->foreColor[3] );
		HUD_AppendStr( outBuf, outSize, &len, line );
		Com_sprintf( line, sizeof( line ), "      textscale %.3f\n", e->textScale );
		HUD_AppendStr( outBuf, outSize, &len, line );
		Com_sprintf( line, sizeof( line ), "      textalign %d\n", e->textAlign );
		HUD_AppendStr( outBuf, outSize, &len, line );
		Com_sprintf( line, sizeof( line ), "      textstyle %d\n", e->textStyle );
		HUD_AppendStr( outBuf, outSize, &len, line );
		HUD_AppendStr( outBuf, outSize, &len, "    }\n" );
	}

	HUD_AppendStr( outBuf, outSize, &len, "  }\n}\n" );
	return len;
}

int HUD_Ed_FormatTxtFile( const char *menuPath, char *outBuf, int outSize ) {
	if ( !menuPath || !outBuf || outSize <= 0 ) return 0;
	Com_sprintf( outBuf, outSize, "{\n  loadMenu { \"%s\" }\n}\n", menuPath );
	return (int)strlen( outBuf );
}

static const char *HUD_SkipWSComments( const char *p ) {
	while ( p && *p ) {
		if ( (unsigned char)*p <= ' ' ) {
			++p;
			continue;
		}
		if ( p[0] == '/' && p[1] == '/' ) {
			while ( *p && *p != '\n' ) ++p;
			continue;
		}
		if ( p[0] == '/' && p[1] == '*' ) {
			p += 2;
			while ( *p && !( p[0] == '*' && p[1] == '/' ) ) ++p;
			if ( *p ) p += 2;
			continue;
		}
		if ( *p == '#' ) {
			while ( *p && *p != '\n' ) ++p;
			continue;
		}
		break;
	}
	return p;
}

static const char *HUD_NextToken( const char *p, char *tok, int tokSize ) {
	int i = 0;
	p = HUD_SkipWSComments( p );
	if ( !p || !*p ) {
		tok[0] = '\0';
		return NULL;
	}
	if ( *p == '{' || *p == '}' ) {
		tok[0] = *p++;
		tok[1] = '\0';
		return p;
	}
	if ( *p == '"' ) {
		++p;
		while ( *p && *p != '"' ) {
			if ( i + 1 < tokSize ) tok[i++] = *p;
			++p;
		}
		if ( *p == '"' ) ++p;
		tok[i] = '\0';
		return p;
	}
	while ( *p && (unsigned char)*p > ' ' && *p != '{' && *p != '}' ) {
		if ( i + 1 < tokSize ) tok[i++] = *p;
		++p;
	}
	tok[i] = '\0';
	return p;
}

static int HUD_ResolveIntOrSymbol( const char *tok ) {
	int i;
	if ( !tok || !tok[0] ) return 0;
	if ( ( tok[0] >= '0' && tok[0] <= '9' ) || tok[0] == '-' ) {
		return (int)strtol( tok, NULL, 0 );
	}
	for ( i = 0; i < s_numPalette; ++i ) {
		if ( !Q_stricmp( tok, s_palette[i].symbolName ) ) {
			return s_palette[i].ownerDraw;
		}
	}
	if ( !Q_stricmp( tok, "CG_AFTERLIVE_ABILITY" ) ) return CG_AFTERLIVE_ABILITY;
	if ( !Q_stricmp( tok, "WIDESCREEN_STRETCH" ) ) return WIDESCREEN_STRETCH;
	if ( !Q_stricmp( tok, "WIDESCREEN_LEFT" ) ) return WIDESCREEN_LEFT;
	if ( !Q_stricmp( tok, "WIDESCREEN_CENTER" ) ) return WIDESCREEN_CENTER;
	if ( !Q_stricmp( tok, "WIDESCREEN_RIGHT" ) ) return WIDESCREEN_RIGHT;
	if ( !Q_stricmp( tok, "WINDOW_STYLE_FILLED" ) ) return 1;
	if ( !Q_stricmp( tok, "WINDOW_STYLE_SHADER" ) ) return 4;
	if ( !Q_stricmp( tok, "CG_SHOW_ANYTEAMGAME" ) ) return CG_SHOW_ANYTEAMGAME;
	if ( !Q_stricmp( tok, "CG_SHOW_ANYNONTEAMGAME" ) ) return CG_SHOW_ANYNONTEAMGAME;
	if ( !Q_stricmp( tok, "CG_SHOW_DUEL" ) ) return CG_SHOW_DUEL;
	if ( !Q_stricmp( tok, "CG_SHOW_CLAN_ARENA" ) ) return CG_SHOW_CLAN_ARENA;
	if ( !Q_stricmp( tok, "CG_SHOW_CTF" ) ) return CG_SHOW_CTF;
	if ( !Q_stricmp( tok, "CG_SHOW_HEALTHCRITICAL" ) ) return CG_SHOW_HEALTHCRITICAL;
	if ( !Q_stricmp( tok, "ITEM_ALIGN_CENTER" ) ) return ITEM_ALIGN_CENTER;
	if ( !Q_stricmp( tok, "ITEM_ALIGN_RIGHT" ) ) return ITEM_ALIGN_RIGHT;
	if ( !Q_stricmp( tok, "ITEM_TEXTSTYLE_SHADOWED" ) ) return ITEM_TEXTSTYLE_SHADOWED;
	if ( !Q_stricmp( tok, "ITEM_TEXTSTYLE_OUTLINED" ) ) return ITEM_TEXTSTYLE_OUTLINED;
	return 0;
}

int HUD_Ed_ParseMenuBuffer( const char *buf, hudEditorDoc_t *doc ) {
	const char *p = buf;
	char tok[256];
	int imported = 0;

	if ( !buf || !doc ) return 0;
	HUD_Ed_InitDoc( doc );

	while ( ( p = HUD_NextToken( p, tok, sizeof( tok ) ) ) != NULL ) {
		if ( !Q_stricmp( tok, "itemDef" ) ) {
			hudEditorElem_t elem;
			int depth = 0;
			qboolean hasRect = qfalse;
			qboolean hasOwner = qfalse;

			HUD_SetDefaultElem( &elem, doc->numElems, -1, 0, 0, 64, 24, WIDESCREEN_STRETCH );
			elem.style = 0;
			elem.border = 0;
			p = HUD_NextToken( p, tok, sizeof( tok ) );
			if ( !p || tok[0] != '{' ) continue;
			depth = 1;

			while ( depth > 0 && ( p = HUD_NextToken( p, tok, sizeof( tok ) ) ) != NULL ) {
				if ( tok[0] == '{' ) {
					++depth;
				} else if ( tok[0] == '}' ) {
					--depth;
				} else if ( depth == 1 ) {
					if ( !Q_stricmp( tok, "name" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) Q_strncpyz( elem.name, tok, sizeof( elem.name ) );
					} else if ( !Q_stricmp( tok, "text" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) Q_strncpyz( elem.label, tok, sizeof( elem.label ) );
					} else if ( !Q_stricmp( tok, "background" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) Q_strncpyz( elem.background, tok, sizeof( elem.background ) );
					} else if ( !Q_stricmp( tok, "rect" ) ) {
						char a[32], b[32], c[32], d[32];
						p = HUD_NextToken( p, a, sizeof( a ) );
						p = p ? HUD_NextToken( p, b, sizeof( b ) ) : NULL;
						p = p ? HUD_NextToken( p, c, sizeof( c ) ) : NULL;
						p = p ? HUD_NextToken( p, d, sizeof( d ) ) : NULL;
						if ( p ) {
							elem.x = (float)atof( a );
							elem.y = (float)atof( b );
							elem.w = (float)atof( c );
							elem.h = (float)atof( d );
							hasRect = qtrue;
						}
					} else if ( !Q_stricmp( tok, "ownerdraw" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) {
							elem.ownerDraw = HUD_ResolveIntOrSymbol( tok );
							Q_strncpyz( elem.label, HUD_FindPalette( elem.ownerDraw )->shortTag, sizeof( elem.label ) );
							hasOwner = qtrue;
						}
					} else if ( !Q_stricmp( tok, "ownerdrawFlag" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) elem.ownerDrawFlags = HUD_ResolveIntOrSymbol( tok );
					} else if ( !Q_stricmp( tok, "widescreen" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) elem.widescreen = HUD_ResolveIntOrSymbol( tok );
					} else if ( !Q_stricmp( tok, "style" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) elem.style = HUD_ResolveIntOrSymbol( tok );
					} else if ( !Q_stricmp( tok, "border" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) elem.border = atoi( tok );
					} else if ( !Q_stricmp( tok, "forecolor" ) || !Q_stricmp( tok, "backcolor" ) || !Q_stricmp( tok, "bordercolor" ) ) {
						char r[32], g[32], b[32], a[32];
						float *dst = !Q_stricmp( tok, "forecolor" ) ? elem.foreColor :
							(!Q_stricmp( tok, "backcolor" ) ? elem.backColor : elem.borderColor);
						p = HUD_NextToken( p, r, sizeof( r ) );
						p = p ? HUD_NextToken( p, g, sizeof( g ) ) : NULL;
						p = p ? HUD_NextToken( p, b, sizeof( b ) ) : NULL;
						p = p ? HUD_NextToken( p, a, sizeof( a ) ) : NULL;
						if ( p ) {
							dst[0] = (float)atof( r );
							dst[1] = (float)atof( g );
							dst[2] = (float)atof( b );
							dst[3] = (float)atof( a );
						}
					} else if ( !Q_stricmp( tok, "textscale" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) elem.textScale = (float)atof( tok );
					} else if ( !Q_stricmp( tok, "textalign" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) elem.textAlign = HUD_ResolveIntOrSymbol( tok );
					} else if ( !Q_stricmp( tok, "textstyle" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) elem.textStyle = HUD_ResolveIntOrSymbol( tok );
					} else if ( !Q_stricmp( tok, "visible" ) ) {
						p = HUD_NextToken( p, tok, sizeof( tok ) );
						if ( p ) elem.visible = atoi( tok ) != 0;
					}
				}
			}

			if ( hasRect && ( hasOwner || elem.style != 0 || elem.background[0] ) &&
				elem.w > 0.0f && elem.h > 0.0f && doc->numElems < HUD_ED_MAX_ELEMENTS ) {
				doc->elems[doc->numElems++] = elem;
				++imported;
			}
		}
	}

	if ( doc->numElems > 0 ) {
		doc->selected = 0;
	}
	return imported;
}

#ifndef HUD_EDITOR_UNIT_TEST

typedef enum {
	DRAG_NONE = 0,
	DRAG_MOVE = 1,
	DRAG_NW = 2,
	DRAG_N  = 3,
	DRAG_NE = 4,
	DRAG_E  = 5,
	DRAG_SE = 6,
	DRAG_S  = 7,
	DRAG_SW = 8,
	DRAG_W  = 9
} hudDragMode_t;

static struct {
	hudEditorDoc_t doc;
	hudEditorDoc_t undoStack[HUD_ED_UNDO_LEVELS];
	int undoCount;
	qboolean initialized;
	qboolean syncingToCvars;

	rectDef_t canvasRect;
	rectDef_t layersRect;
	hudDragMode_t dragMode;
	int dragStartCursorX;
	int dragStartCursorY;
	hudEditorElem_t dragStartElem;
	float snapGuideX;
	float snapGuideY;
	qboolean hasSnapX;
	qboolean hasSnapY;

	char statusMsg[96];
} s_ed;

static void UI_HudEditor_PushUndo( void ) {
	if ( s_ed.undoCount >= HUD_ED_UNDO_LEVELS ) {
		memmove( &s_ed.undoStack[0], &s_ed.undoStack[1],
			sizeof( hudEditorDoc_t ) * ( HUD_ED_UNDO_LEVELS - 1 ) );
		s_ed.undoCount = HUD_ED_UNDO_LEVELS - 1;
	}
	s_ed.undoStack[s_ed.undoCount++] = s_ed.doc;
}

static void UI_HudEditor_Undo( void ) {
	if ( s_ed.undoCount <= 0 ) {
		Q_strncpyz( s_ed.statusMsg, "Nothing to undo", sizeof( s_ed.statusMsg ) );
		return;
	}
	s_ed.doc = s_ed.undoStack[--s_ed.undoCount];
	Q_strncpyz( s_ed.statusMsg, "Undid last change", sizeof( s_ed.statusMsg ) );
}

static int UI_HudEditor_ModeFlagIndex( int mask ) {
	switch ( mask ) {
	case 0: return 0;
	case CG_SHOW_ANYTEAMGAME: return 1;
	case CG_SHOW_ANYNONTEAMGAME: return 2;
	case CG_SHOW_DUEL: return 3;
	case CG_SHOW_CLAN_ARENA: return 4;
	case CG_SHOW_CTF: return 5;
	case CG_SHOW_HEALTHCRITICAL: return 6;
	default: return 0;
	}
}

static int UI_HudEditor_MaskForModeFlagIndex( int idx ) {
	static const int masks[7] = {
		0, CG_SHOW_ANYTEAMGAME, CG_SHOW_ANYNONTEAMGAME,
		CG_SHOW_DUEL, CG_SHOW_CLAN_ARENA, CG_SHOW_CTF, CG_SHOW_HEALTHCRITICAL
	};
	if ( idx < 0 || idx >= 7 ) return 0;
	return masks[idx];
}

static int UI_HudEditor_BgPresetIndex( const char *bg ) {
	if ( !bg || !bg[0] ) return 0;
	if ( !Q_stricmp( bg, "ui/assets/hud/health" ) ) return 1;
	if ( !Q_stricmp( bg, "ui/assets/hud/armor" ) ) return 2;
	if ( !Q_stricmp( bg, "ui/assets/hud/weaplit2" ) ) return 3;
	if ( !Q_stricmp( bg, "ui/assets/statusbar/selectedhealth" ) ) return 4;
	if ( !Q_stricmp( bg, "gfx/afterlive/hud/ring" ) ) return 5;
	if ( !Q_stricmp( bg, "icons/iconw_rocket" ) ) return 6;
	if ( !Q_stricmp( bg, "icons/iconw_railgun" ) ) return 7;
	return 0;
}

static const char *UI_HudEditor_BgPresetPath( int idx ) {
	static const char *const paths[8] = {
		"",
		"ui/assets/hud/health",
		"ui/assets/hud/armor",
		"ui/assets/hud/weaplit2",
		"ui/assets/statusbar/selectedhealth",
		"gfx/afterlive/hud/ring",
		"icons/iconw_rocket",
		"icons/iconw_railgun"
	};
	if ( idx < 0 || idx >= 8 ) return "";
	return paths[idx];
}

static void UI_HudEditor_PushSelectedToCvars( void ) {
	const hudEditorElem_t *e;
	s_ed.syncingToCvars = qtrue;
	if ( s_ed.doc.selected < 0 || s_ed.doc.selected >= s_ed.doc.numElems ) {
		trap_Cvar_Set( "ui_heHasSel", "0" );
		trap_Cvar_Set( "ui_heSelTitle", "None selected" );
		s_ed.syncingToCvars = qfalse;
		return;
	}
	e = &s_ed.doc.elems[s_ed.doc.selected];
	trap_Cvar_Set( "ui_heHasSel", "1" );
	trap_Cvar_Set( "ui_heSelTitle", va( "#%d %s", s_ed.doc.selected + 1, HUD_Ed_OwnerDrawTitle( e->ownerDraw ) ) );
	trap_Cvar_SetValue( "ui_heType", (float)HUD_Ed_PaletteIndexForOwnerDraw( e->ownerDraw ) );
	trap_Cvar_SetValue( "ui_heX", e->x );
	trap_Cvar_SetValue( "ui_heY", e->y );
	trap_Cvar_SetValue( "ui_heW", e->w );
	trap_Cvar_SetValue( "ui_heH", e->h );
	trap_Cvar_SetValue( "ui_heWidescreen", (float)e->widescreen );
	trap_Cvar_SetValue( "ui_heFill", (float)( e->style ? 1 : 0 ) );
	trap_Cvar_SetValue( "ui_heBorder", (float)( e->border ? 1 : 0 ) );
	trap_Cvar_SetValue( "ui_heBackR", e->backColor[0] );
	trap_Cvar_SetValue( "ui_heBackG", e->backColor[1] );
	trap_Cvar_SetValue( "ui_heBackB", e->backColor[2] );
	trap_Cvar_SetValue( "ui_heBackA", e->backColor[3] );
	trap_Cvar_SetValue( "ui_heForeR", e->foreColor[0] );
	trap_Cvar_SetValue( "ui_heForeG", e->foreColor[1] );
	trap_Cvar_SetValue( "ui_heForeB", e->foreColor[2] );
	trap_Cvar_SetValue( "ui_heForeA", e->foreColor[3] );
	trap_Cvar_SetValue( "ui_heScale", e->textScale );
	trap_Cvar_SetValue( "ui_heAlign", (float)e->textAlign );
	trap_Cvar_SetValue( "ui_heTextStyle", (float)e->textStyle );
	trap_Cvar_SetValue( "ui_heModeFlag", (float)UI_HudEditor_ModeFlagIndex( e->ownerDrawFlags ) );
	trap_Cvar_SetValue( "ui_heBgPreset", (float)UI_HudEditor_BgPresetIndex( e->background ) );
	trap_Cvar_SetValue( "ui_heLocked", (float)( e->locked ? 1 : 0 ) );
	trap_Cvar_SetValue( "ui_heVisible", (float)( e->visible ? 1 : 0 ) );
	s_ed.syncingToCvars = qfalse;
}

static qboolean HUD_Near( float a, float b ) {
	return fabsf( a - b ) > 0.002f;
}

void UI_HudEditor_SyncFromCvarsIfDirty( void ) {
	hudEditorElem_t *e;
	qboolean changed = qfalse;
	int palIdx, ws, fill, border, align, tstyle, modeIdx, bgIdx;
	qboolean locked, vis;
	float nx, ny, nw, nh, sc;
	vec4_t nBack, nFore;

	if ( s_ed.syncingToCvars || s_ed.dragMode != DRAG_NONE ) return;
	if ( s_ed.doc.selected < 0 || s_ed.doc.selected >= s_ed.doc.numElems ) return;

	e = &s_ed.doc.elems[s_ed.doc.selected];
	nx = Com_Clamp( -120.0f, 760.0f, trap_Cvar_VariableValue( "ui_heX" ) );
	ny = Com_Clamp( -40.0f, 520.0f, trap_Cvar_VariableValue( "ui_heY" ) );
	nw = Com_Clamp( 4.0f, 640.0f, trap_Cvar_VariableValue( "ui_heW" ) );
	nh = Com_Clamp( 4.0f, 480.0f, trap_Cvar_VariableValue( "ui_heH" ) );
	ws = (int)Com_Clamp( 0, 3, trap_Cvar_VariableValue( "ui_heWidescreen" ) );
	fill = (int)trap_Cvar_VariableValue( "ui_heFill" ) ? 1 : 0;
	border = (int)trap_Cvar_VariableValue( "ui_heBorder" ) ? 1 : 0;
	nBack[0] = Com_Clamp( 0.0f, 1.0f, trap_Cvar_VariableValue( "ui_heBackR" ) );
	nBack[1] = Com_Clamp( 0.0f, 1.0f, trap_Cvar_VariableValue( "ui_heBackG" ) );
	nBack[2] = Com_Clamp( 0.0f, 1.0f, trap_Cvar_VariableValue( "ui_heBackB" ) );
	nBack[3] = Com_Clamp( 0.0f, 1.0f, trap_Cvar_VariableValue( "ui_heBackA" ) );
	nFore[0] = Com_Clamp( 0.0f, 1.0f, trap_Cvar_VariableValue( "ui_heForeR" ) );
	nFore[1] = Com_Clamp( 0.0f, 1.0f, trap_Cvar_VariableValue( "ui_heForeG" ) );
	nFore[2] = Com_Clamp( 0.0f, 1.0f, trap_Cvar_VariableValue( "ui_heForeB" ) );
	nFore[3] = Com_Clamp( 0.0f, 1.0f, trap_Cvar_VariableValue( "ui_heForeA" ) );
	sc = Com_Clamp( 0.10f, 1.60f, trap_Cvar_VariableValue( "ui_heScale" ) );
	align = (int)Com_Clamp( 0, 2, trap_Cvar_VariableValue( "ui_heAlign" ) );
	tstyle = (int)trap_Cvar_VariableValue( "ui_heTextStyle" );
	modeIdx = (int)trap_Cvar_VariableValue( "ui_heModeFlag" );
	bgIdx = (int)trap_Cvar_VariableValue( "ui_heBgPreset" );
	locked = (int)trap_Cvar_VariableValue( "ui_heLocked" ) != 0;
	vis = (int)trap_Cvar_VariableValue( "ui_heVisible" ) != 0;
	palIdx = (int)trap_Cvar_VariableValue( "ui_heType" );

	if ( HUD_Near( nx, e->x ) || HUD_Near( ny, e->y ) || HUD_Near( nw, e->w ) || HUD_Near( nh, e->h ) ) {
		if ( !e->locked ) {
			e->x = nx; e->y = ny; e->w = nw; e->h = nh;
			changed = qtrue;
		}
	}
	if ( e->widescreen != ws ) { e->widescreen = ws; changed = qtrue; }
	if ( e->style != fill ) { e->style = fill; changed = qtrue; }
	if ( e->border != border ) { e->border = border; changed = qtrue; }
	if ( HUD_Near( nBack[0], e->backColor[0] ) || HUD_Near( nBack[1], e->backColor[1] ) ||
		HUD_Near( nBack[2], e->backColor[2] ) || HUD_Near( nBack[3], e->backColor[3] ) ) {
		Vector4Copy( nBack, e->backColor );
		changed = qtrue;
	}
	if ( HUD_Near( nFore[0], e->foreColor[0] ) || HUD_Near( nFore[1], e->foreColor[1] ) ||
		HUD_Near( nFore[2], e->foreColor[2] ) || HUD_Near( nFore[3], e->foreColor[3] ) ) {
		Vector4Copy( nFore, e->foreColor );
		changed = qtrue;
	}
	if ( HUD_Near( sc, e->textScale ) ) { e->textScale = sc; changed = qtrue; }
	if ( e->textAlign != align ) { e->textAlign = align; changed = qtrue; }
	if ( e->textStyle != tstyle ) { e->textStyle = tstyle; changed = qtrue; }
	if ( e->ownerDrawFlags != UI_HudEditor_MaskForModeFlagIndex( modeIdx ) ) {
		e->ownerDrawFlags = UI_HudEditor_MaskForModeFlagIndex( modeIdx );
		changed = qtrue;
	}
	if ( bgIdx != UI_HudEditor_BgPresetIndex( e->background ) ) {
		Q_strncpyz( e->background, UI_HudEditor_BgPresetPath( bgIdx ), sizeof( e->background ) );
		changed = qtrue;
	}
	if ( e->locked != locked ) { e->locked = locked; changed = qtrue; }
	if ( e->visible != vis ) { e->visible = vis; changed = qtrue; }
	{
		int wantOd = HUD_Ed_OwnerDrawForPaletteIndex( palIdx );
		if ( wantOd != e->ownerDraw ) {
			e->ownerDraw = wantOd;
			Q_strncpyz( e->label, HUD_FindPalette( wantOd )->shortTag, sizeof( e->label ) );
			changed = qtrue;
		}
	}
	if ( changed ) {
		UI_HudEditor_PushSelectedToCvars();
	}
}

void UI_HudEditor_Init( void ) {
	if ( s_ed.initialized ) return;
	s_ed.initialized = qtrue;
	trap_Cvar_Register( NULL, "ui_heTab", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heGrid", "8", 0 );
	trap_Cvar_Register( NULL, "ui_hePreviewBg", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heAddType", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heHasSel", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heSelTitle", "", 0 );
	trap_Cvar_Register( NULL, "ui_heType", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heX", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heY", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heW", "64", 0 );
	trap_Cvar_Register( NULL, "ui_heH", "32", 0 );
	trap_Cvar_Register( NULL, "ui_heWidescreen", "2", 0 );
	trap_Cvar_Register( NULL, "ui_heFill", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heBorder", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heBackR", "0.08", 0 );
	trap_Cvar_Register( NULL, "ui_heBackG", "0.12", 0 );
	trap_Cvar_Register( NULL, "ui_heBackB", "0.16", 0 );
	trap_Cvar_Register( NULL, "ui_heBackA", "0.65", 0 );
	trap_Cvar_Register( NULL, "ui_heForeR", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heForeG", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heForeB", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heForeA", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heScale", "0.40", 0 );
	trap_Cvar_Register( NULL, "ui_heAlign", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heTextStyle", "3", 0 );
	trap_Cvar_Register( NULL, "ui_heModeFlag", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heBgPreset", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heLocked", "0", 0 );
	trap_Cvar_Register( NULL, "ui_heVisible", "1", 0 );
	trap_Cvar_Register( NULL, "ui_heStatus", "Drag elements to move, drag white handles to resize", 0 );

	HUD_Ed_LoadPreset( &s_ed.doc, 0 );
	UI_HudEditor_PushSelectedToCvars();
}

static qboolean UI_HudEditor_ImportFile( const char *menuPath ) {
	fileHandle_t f;
	int len;
	static char buf[MAX_MENUFILE];
	hudEditorDoc_t parsed;

	len = trap_FS_FOpenFile( menuPath, &f, FS_READ );
	if ( !f || len <= 0 ) {
		if ( f ) trap_FS_FCloseFile( f );
		Com_sprintf( s_ed.statusMsg, sizeof( s_ed.statusMsg ), "Could not open %s", menuPath );
		trap_Cvar_Set( "ui_heStatus", s_ed.statusMsg );
		return qfalse;
	}
	if ( len >= (int)sizeof( buf ) ) len = (int)sizeof( buf ) - 1;
	trap_FS_Read( buf, len, f );
	buf[len] = '\0';
	trap_FS_FCloseFile( f );

	if ( HUD_Ed_ParseMenuBuffer( buf, &parsed ) <= 0 ) {
		Com_sprintf( s_ed.statusMsg, sizeof( s_ed.statusMsg ), "No HUD items parsed in %s", menuPath );
		trap_Cvar_Set( "ui_heStatus", s_ed.statusMsg );
		return qfalse;
	}
	UI_HudEditor_PushUndo();
	s_ed.doc = parsed;
	UI_HudEditor_PushSelectedToCvars();
	Com_sprintf( s_ed.statusMsg, sizeof( s_ed.statusMsg ), "Imported %d items from %s", parsed.numElems, menuPath );
	trap_Cvar_Set( "ui_heStatus", s_ed.statusMsg );
	return qtrue;
}

void UI_HudEditor_Open( void ) {
	UI_HudEditor_Init();
	{
		fileHandle_t f = 0;
		int len = trap_FS_FOpenFile( HUD_CUSTOM_MENU_PATH, &f, FS_READ );
		if ( f ) {
			trap_FS_FCloseFile( f );
			if ( len > 0 ) {
				UI_HudEditor_ImportFile( HUD_CUSTOM_MENU_PATH );
				return;
			}
		}
	}
	UI_HudEditor_PushSelectedToCvars();
}

static void UI_HudEditor_SaveAndApply( void ) {
	static char menuBuf[MAX_MENUFILE];
	char txtBuf[256];
	fileHandle_t f;
	int mLen, tLen, i;
	qboolean hasAbility = qfalse;

	mLen = HUD_Ed_FormatMenuFile( &s_ed.doc, menuBuf, sizeof( menuBuf ) );
	tLen = HUD_Ed_FormatTxtFile( HUD_CUSTOM_MENU_PATH, txtBuf, sizeof( txtBuf ) );

	trap_FS_FOpenFile( HUD_CUSTOM_MENU_PATH, &f, FS_WRITE );
	if ( !f ) {
		Q_strncpyz( s_ed.statusMsg, "Failed to write " HUD_CUSTOM_MENU_PATH, sizeof( s_ed.statusMsg ) );
		trap_Cvar_Set( "ui_heStatus", s_ed.statusMsg );
		return;
	}
	trap_FS_Write( menuBuf, mLen, f );
	trap_FS_FCloseFile( f );

	trap_FS_FOpenFile( HUD_CUSTOM_TXT_PATH, &f, FS_WRITE );
	if ( f ) {
		trap_FS_Write( txtBuf, tLen, f );
		trap_FS_FCloseFile( f );
	}

	for ( i = 0; i < s_ed.doc.numElems; ++i ) {
		if ( s_ed.doc.elems[i].visible && s_ed.doc.elems[i].ownerDraw == CG_AFTERLIVE_ABILITY ) {
			hasAbility = qtrue;
			break;
		}
	}

	trap_Cvar_Set( "cg_hudFiles", HUD_CUSTOM_TXT_PATH );
	trap_Cvar_Set( "cg_abilityHud", hasAbility ? "0" : "1" );
	trap_Cmd_ExecuteText( EXEC_APPEND, "loadhud\n" );

	Com_sprintf( s_ed.statusMsg, sizeof( s_ed.statusMsg ),
		"Saved & applied %s (%d items)", HUD_CUSTOM_MENU_PATH, s_ed.doc.numElems );
	trap_Cvar_Set( "ui_heStatus", s_ed.statusMsg );
}

static void UI_HudEditor_DrawChecker( rectDef_t rect ) {
	static const vec4_t c0 = { 0.12f, 0.15f, 0.20f, 1.0f };
	static const vec4_t c1 = { 0.22f, 0.26f, 0.32f, 1.0f };
	int step = 16;
	float y, x;
	int row = 0;
	for ( y = rect.y; y < rect.y + rect.h; y += step, ++row ) {
		int col = 0;
		float ch = ( y + step > rect.y + rect.h ) ? ( rect.y + rect.h - y ) : (float)step;
		for ( x = rect.x; x < rect.x + rect.w; x += step, ++col ) {
			float cw = ( x + step > rect.x + rect.w ) ? ( rect.x + rect.w - x ) : (float)step;
			UI_FillRect( x, y, cw, ch, ( ( row + col ) & 1 ) ? c1 : c0 );
		}
	}
}

static void UI_HudEditor_DrawMiniPreview( const hudEditorElem_t *e, float sx, float sy, float sw, float sh, float scale ) {
	vec4_t col;
	Vector4Copy( e->foreColor, col );
	if ( col[3] <= 0.01f ) col[3] = 0.85f;

	switch ( e->ownerDraw ) {
	case CG_PLAYER_HEALTH:
		Text_Paint( sx + sw * 0.5f - 10 * scale, sy + sh * 0.72f,
			Com_Clamp( 0.14f, 0.42f, e->textScale * scale ), col, "100", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	case CG_PLAYER_ARMOR_VALUE:
		Text_Paint( sx + sw * 0.5f - 10 * scale, sy + sh * 0.72f,
			Com_Clamp( 0.14f, 0.42f, e->textScale * scale ), col, "100", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	case CG_PLAYER_AMMO_VALUE:
		Text_Paint( sx + sw * 0.5f - 8 * scale, sy + sh * 0.72f,
			Com_Clamp( 0.14f, 0.42f, e->textScale * scale ), col, "25", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	case CG_PLAYER_HEALTH_BAR_100:
	case CG_PLAYER_HEALTH_BAR_200:
	case CG_PLAYER_ARMOR_BAR_100:
	case CG_PLAYER_ARMOR_BAR_200:
		UI_FillRect( sx + 1, sy + 1, ( sw - 2 ) * 0.78f, sh > 2 ? sh - 2 : sh, col );
		break;
	case CG_PLAYER_ARMOR_ICON2D: {
		qhandle_t shd = trap_R_RegisterShaderNoMip( "icons/iconr_yellow" );
		if ( shd ) { trap_R_SetColor( col ); UI_DrawHandlePic( sx, sy, sw, sh, shd ); trap_R_SetColor( NULL ); }
		break;
	}
	case CG_PLAYER_AMMO_ICON2D: {
		qhandle_t shd = trap_R_RegisterShaderNoMip( "icons/iconw_rocket" );
		if ( shd ) { trap_R_SetColor( col ); UI_DrawHandlePic( sx, sy, sw, sh, shd ); trap_R_SetColor( NULL ); }
		break;
	}
	case CG_AFTERLIVE_ABILITY: {
		qhandle_t ring = trap_R_RegisterShaderNoMip( "gfx/afterlive/hud/ring.png" );
		qhandle_t icon = trap_R_RegisterShaderNoMip( "gfx/afterlive/hud/ranger.png" );
		trap_R_SetColor( col );
		if ( ring ) UI_DrawHandlePic( sx, sy, sw, sh, ring );
		if ( icon ) UI_DrawHandlePic( sx + sw * 0.18f, sy + sh * 0.18f, sw * 0.64f, sh * 0.64f, icon );
		trap_R_SetColor( NULL );
		break;
	}
	case CG_GAME_TYPE_ICON: {
		qhandle_t shd = trap_R_RegisterShaderNoMip( "ui/assets/hud/ffa" );
		if ( shd ) { trap_R_SetColor( col ); UI_DrawHandlePic( sx, sy, sw, sh, shd ); trap_R_SetColor( NULL ); }
		break;
	}
	case CG_AREA_POWERUP: {
		qhandle_t shd = trap_R_RegisterShaderNoMip( "gfx/2d/powerup/quad" );
		if ( shd ) { trap_R_SetColor( col ); UI_DrawHandlePic( sx + 2, sy + 2, sw - 4, sw - 4, shd ); trap_R_SetColor( NULL ); }
		break;
	}
	case CG_PLAYER_ITEM: {
		qhandle_t shd = trap_R_RegisterShaderNoMip( "icons/medkit" );
		if ( shd ) { trap_R_SetColor( col ); UI_DrawHandlePic( sx, sy, sw, sh, shd ); trap_R_SetColor( NULL ); }
		break;
	}
	case CG_LEVELTIMER:
		Text_Paint( sx + 4, sy + sh * 0.72f, 0.20f, col, "12:45", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	case CG_ROUNDTIMER:
		Text_Paint( sx + 4, sy + sh * 0.72f, 0.18f, col, "1:15", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	case CG_RED_SCORE:
	case CG_BLUE_SCORE:
	case CG_PLAYER_SCORE:
		Text_Paint( sx + 5, sy + sh * 0.72f, 0.18f, col, "12", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	case CG_SPEEDOMETER:
		Text_Paint( sx + 3, sy + sh * 0.76f, 0.15f, col, "640 ups", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	case CG_HEALTH_COLORIZED:
	case CG_ARMORTIERED_COLORIZED:
	case CG_TEAM_COLORIZED:
		break;
	case CG_FLAG_STATUS: {
		static const vec4_t rCol = { 0.92f, 0.22f, 0.22f, 0.92f };
		static const vec4_t bCol = { 0.22f, 0.56f, 0.96f, 0.92f };
		float sz = ( sh < sw * 0.4f ? sh : sw * 0.4f ) - 4.0f;
		if ( sz > 4.0f ) {
			UI_FillRect( sx + 4, sy + ( sh - sz ) * 0.5f, sz, sz, rCol );
			UI_FillRect( sx + sw - sz - 4, sy + ( sh - sz ) * 0.5f, sz, sz, bCol );
		}
		break;
	}
	case CG_ACC_VERTICAL:
		Text_Paint( sx + 4, sy + 11, 0.12f, col, "RL 52%", 0, 0, 0 );
		Text_Paint( sx + 4, sy + 21, 0.12f, col, "LG 44%", 0, 0, 0 );
		Text_Paint( sx + 4, sy + 31, 0.12f, col, "RG 68%", 0, 0, 0 );
		break;
	case CG_PLAYER_OBIT:
		Text_Paint( sx + 4, sy + 11, 0.12f, col, "Ranger -> Orb", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	case CG_AREA_NEW_CHAT:
		Text_Paint( sx + 4, sy + sh - 6, 0.12f, col, "Bert: gl hf", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	default:
		if ( e->background[0] ) {
			qhandle_t shd = trap_R_RegisterShaderNoMip( e->background );
			if ( shd ) {
				trap_R_SetColor( col );
				UI_DrawHandlePic( sx, sy, sw, sh, shd );
				trap_R_SetColor( NULL );
				break;
			}
		}
		Text_Paint( sx + 3, sy + 10, 0.14f, col, e->label[0] ? e->label : "HUD", 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		break;
	}
}

void UI_HudEditor_DrawCanvas( rectDef_t rect ) {
	int bgMode = (int)trap_Cvar_VariableValue( "ui_hePreviewBg" );
	int grid = (int)trap_Cvar_VariableValue( "ui_heGrid" );
	float scale = rect.w / 640.0f;
	static const vec4_t bgArena = { 0.09f, 0.13f, 0.17f, 1.0f };
	static const vec4_t bgDark = { 0.03f, 0.04f, 0.06f, 1.0f };
	static const vec4_t gridCol = { 1.0f, 1.0f, 1.0f, 0.06f };
	static const vec4_t centerCol = { 0.35f, 0.75f, 1.0f, 0.22f };
	static const vec4_t snapCol = { 0.20f, 0.96f, 1.0f, 0.85f };
	static const vec4_t selBorder = { 0.32f, 0.88f, 1.0f, 1.0f };
	static const vec4_t dimBorder = { 0.55f, 0.70f, 0.85f, 0.32f };
	static const vec4_t handleFill = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t skyTint = { 0.16f, 0.26f, 0.36f, 0.65f };
	static const vec4_t floorTint = { 0.07f, 0.09f, 0.12f, 0.88f };
	int i;

	UI_HudEditor_Init();
	UI_HudEditor_SyncFromCvarsIfDirty();
	s_ed.canvasRect = rect;

	if ( bgMode == 2 ) {
		UI_HudEditor_DrawChecker( rect );
	} else if ( bgMode == 1 ) {
		UI_FillRect( rect.x, rect.y, rect.w, rect.h, bgDark );
	} else {
		UI_FillRect( rect.x, rect.y, rect.w, rect.h, bgArena );
		UI_FillRect( rect.x, rect.y, rect.w, rect.h * 0.45f, skyTint );
		UI_FillRect( rect.x, rect.y + rect.h * 0.45f, rect.w, rect.h * 0.55f, floorTint );
	}

	if ( grid >= 4 ) {
		float gx, gy;
		for ( gx = (float)grid; gx < 640.0f; gx += (float)grid ) {
			UI_FillRect( rect.x + gx * scale, rect.y, 1.0f, rect.h, gridCol );
		}
		for ( gy = (float)grid; gy < 480.0f; gy += (float)grid ) {
			UI_FillRect( rect.x, rect.y + gy * scale, rect.w, 1.0f, gridCol );
		}
	}

	/* Center axis crosshair & safe guides */
	UI_FillRect( rect.x + 320.0f * scale, rect.y, 1.0f, rect.h, centerCol );
	UI_FillRect( rect.x, rect.y + 240.0f * scale, rect.w, 1.0f, centerCol );

	/* Draw HUD elements in layer order */
	for ( i = 0; i < s_ed.doc.numElems; ++i ) {
		const hudEditorElem_t *e = &s_ed.doc.elems[i];
		float sx = rect.x + e->x * scale;
		float sy = rect.y + e->y * scale;
		float sw = e->w * scale;
		float sh = e->h * scale;
		if ( !e->visible ) continue;
		if ( e->style == 1 && e->backColor[3] > 0.005f ) {
			UI_FillRect( sx, sy, sw, sh, e->backColor );
		}
		if ( e->border && e->borderColor[3] > 0.005f ) {
			UI_DrawRect( sx, sy, sw, sh, e->borderColor );
		}
		UI_HudEditor_DrawMiniPreview( e, sx, sy, sw, sh, scale );
		UI_DrawRect( sx, sy, sw, sh, ( i == s_ed.doc.selected ) ? selBorder : dimBorder );
	}

	/* Snap alignment guide rails while dragging */
	if ( s_ed.hasSnapX ) {
		UI_FillRect( rect.x + s_ed.snapGuideX * scale, rect.y, 1.0f, rect.h, snapCol );
	}
	if ( s_ed.hasSnapY ) {
		UI_FillRect( rect.x, rect.y + s_ed.snapGuideY * scale, rect.w, 1.0f, snapCol );
	}

	/* Draw 8 resize handles for selected item */
	if ( s_ed.doc.selected >= 0 && s_ed.doc.selected < s_ed.doc.numElems ) {
		const hudEditorElem_t *sel = &s_ed.doc.elems[s_ed.doc.selected];
		float sx = rect.x + sel->x * scale;
		float sy = rect.y + sel->y * scale;
		float sw = sel->w * scale;
		float sh = sel->h * scale;
		float hx[8], hy[8];
		int k;
		hx[0] = sx;            hy[0] = sy;
		hx[1] = sx + sw * 0.5f; hy[1] = sy;
		hx[2] = sx + sw;       hy[2] = sy;
		hx[3] = sx + sw;       hy[3] = sy + sh * 0.5f;
		hx[4] = sx + sw;       hy[4] = sy + sh;
		hx[5] = sx + sw * 0.5f; hy[5] = sy + sh;
		hx[6] = sx;            hy[6] = sy + sh;
		hx[7] = sx;            hy[7] = sy + sh * 0.5f;
		for ( k = 0; k < 8; ++k ) {
			UI_FillRect( hx[k] - 2.5f, hy[k] - 2.5f, 5.0f, 5.0f, handleFill );
			UI_DrawRect( hx[k] - 2.5f, hy[k] - 2.5f, 5.0f, 5.0f, selBorder );
		}
	}
}

void UI_HudEditor_DrawLayerStrip( rectDef_t rect ) {
	static const vec4_t stripBg = { 0.045f, 0.070f, 0.098f, 1.0f };
	static const vec4_t pillBg = { 0.11f, 0.17f, 0.23f, 1.0f };
	static const vec4_t pillSel = { 0.22f, 0.45f, 0.65f, 1.0f };
	static const vec4_t pillHidden = { 0.08f, 0.10f, 0.13f, 0.80f };
	static const vec4_t pillTxt = { 0.92f, 0.96f, 1.0f, 1.0f };
	static const vec4_t pillDim = { 0.55f, 0.65f, 0.72f, 0.90f };
	int cols = 6;
	float pw = ( rect.w - 8.0f ) / (float)cols;
	float ph = 18.0f;
	int i;

	s_ed.layersRect = rect;
	UI_FillRect( rect.x, rect.y, rect.w, rect.h, stripBg );
	for ( i = 0; i < s_ed.doc.numElems && i < 24; ++i ) {
		const hudEditorElem_t *e = &s_ed.doc.elems[i];
		int r = i / cols;
		int c = i % cols;
		float px = rect.x + 4.0f + (float)c * pw;
		float py = rect.y + 4.0f + (float)r * ( ph + 3.0f );
		if ( py + ph > rect.y + rect.h ) break;
		vec4_t txtCol;
		Vector4Copy( e->visible ? pillTxt : pillDim, txtCol );
		UI_FillRect( px, py, pw - 4.0f, ph,
			( i == s_ed.doc.selected ) ? pillSel : ( e->visible ? pillBg : pillHidden ) );
		Text_Paint( px + 4.0f, py + 13.0f, 0.17f,
			txtCol,
			va( "%d:%s%s", i + 1, e->label, e->locked ? "*" : "" ),
			0, 9, 0 );
	}
}

static qboolean UI_HudEditor_IsOpen( void ) {
	menuDef_t *menu = Menu_GetFocused();
	return ( menu && !Q_stricmp( menu->window.name, "afterlive_hud_editor" ) );
}

qboolean UI_HudEditor_IsDragging( void ) {
	return s_ed.dragMode != DRAG_NONE;
}

static hudDragMode_t UI_HudEditor_HitHandles( const hudEditorElem_t *e, float cx, float cy ) {
	float scale = s_ed.canvasRect.w / 640.0f;
	float sx = s_ed.canvasRect.x + e->x * scale;
	float sy = s_ed.canvasRect.y + e->y * scale;
	float sw = e->w * scale;
	float sh = e->h * scale;
	float hx[8], hy[8];
	int k;
	hx[0] = sx;            hy[0] = sy;
	hx[1] = sx + sw * 0.5f; hy[1] = sy;
	hx[2] = sx + sw;       hy[2] = sy;
	hx[3] = sx + sw;       hy[3] = sy + sh * 0.5f;
	hx[4] = sx + sw;       hy[4] = sy + sh;
	hx[5] = sx + sw * 0.5f; hy[5] = sy + sh;
	hx[6] = sx;            hy[6] = sy + sh;
	hx[7] = sx;            hy[7] = sy + sh * 0.5f;
	for ( k = 0; k < 8; ++k ) {
		if ( fabsf( cx - hx[k] ) <= 5.5f && fabsf( cy - hy[k] ) <= 5.5f ) {
			return (hudDragMode_t)( DRAG_NW + k );
		}
	}
	return DRAG_NONE;
}

qboolean UI_HudEditor_KeyEvent( int key, qboolean down ) {
	if ( !UI_HudEditor_IsOpen() ) {
		s_ed.dragMode = DRAG_NONE;
		s_ed.hasSnapX = s_ed.hasSnapY = qfalse;
		return qfalse;
	}

	if ( key == K_MOUSE1 ) {
		float cx = (float)uiInfo.uiDC.cursorx;
		float cy = (float)uiInfo.uiDC.cursory;

		if ( !down ) {
			if ( s_ed.dragMode != DRAG_NONE ) {
				s_ed.dragMode = DRAG_NONE;
				s_ed.hasSnapX = s_ed.hasSnapY = qfalse;
				UI_HudEditor_PushSelectedToCvars();
				return qtrue;
			}
			return qfalse;
		}

		/* Click inside layer strip picks element */
		if ( Rect_ContainsPoint( &s_ed.layersRect, cx, cy ) ) {
			int cols = 6;
			float pw = ( s_ed.layersRect.w - 8.0f ) / (float)cols;
			float ph = 21.0f;
			int c = (int)( ( cx - ( s_ed.layersRect.x + 4.0f ) ) / pw );
			int r = (int)( ( cy - ( s_ed.layersRect.y + 4.0f ) ) / ph );
			int idx = r * cols + c;
			if ( c >= 0 && c < cols && r >= 0 && idx >= 0 && idx < s_ed.doc.numElems ) {
				s_ed.doc.selected = idx;
				UI_HudEditor_PushSelectedToCvars();
				return qtrue;
			}
		}

		if ( Rect_ContainsPoint( &s_ed.canvasRect, cx, cy ) ) {
			float scale = s_ed.canvasRect.w / 640.0f;
			float vx = ( cx - s_ed.canvasRect.x ) / scale;
			float vy = ( cy - s_ed.canvasRect.y ) / scale;
			int i;

			/* 1. Check resize handles on already-selected item first */
			if ( s_ed.doc.selected >= 0 && s_ed.doc.selected < s_ed.doc.numElems ) {
				const hudEditorElem_t *sel = &s_ed.doc.elems[s_ed.doc.selected];
				hudDragMode_t hm = UI_HudEditor_HitHandles( sel, cx, cy );
				if ( hm != DRAG_NONE && !sel->locked ) {
					UI_HudEditor_PushUndo();
					s_ed.dragMode = hm;
					s_ed.dragStartCursorX = (int)cx;
					s_ed.dragStartCursorY = (int)cy;
					s_ed.dragStartElem = *sel;
					return qtrue;
				}
			}

			/* 2. Top-to-bottom hit test for selection & drag-move */
			for ( i = s_ed.doc.numElems - 1; i >= 0; --i ) {
				const hudEditorElem_t *e = &s_ed.doc.elems[i];
				if ( !e->visible ) continue;
				if ( vx >= e->x && vx <= e->x + e->w && vy >= e->y && vy <= e->y + e->h ) {
					s_ed.doc.selected = i;
					UI_HudEditor_PushSelectedToCvars();
					if ( !e->locked ) {
						UI_HudEditor_PushUndo();
						s_ed.dragMode = DRAG_MOVE;
						s_ed.dragStartCursorX = (int)cx;
						s_ed.dragStartCursorY = (int)cy;
						s_ed.dragStartElem = *e;
					}
					return qtrue;
				}
			}
		}
		return qfalse;
	}

	/* Keyboard shortcuts while HUD editor has focus */
	if ( down && s_ed.doc.selected >= 0 && s_ed.doc.selected < s_ed.doc.numElems &&
		!Display_KeyBindPending() ) {
		hudEditorElem_t *sel = &s_ed.doc.elems[s_ed.doc.selected];
		float step = trap_Cvar_VariableValue( "ui_heGrid" );
		if ( step < 1.0f ) step = 1.0f;
		if ( !sel->locked ) {
			if ( key == K_LEFTARROW )  { UI_HudEditor_PushUndo(); sel->x -= step; UI_HudEditor_PushSelectedToCvars(); return qtrue; }
			if ( key == K_RIGHTARROW ) { UI_HudEditor_PushUndo(); sel->x += step; UI_HudEditor_PushSelectedToCvars(); return qtrue; }
			if ( key == K_UPARROW )    { UI_HudEditor_PushUndo(); sel->y -= step; UI_HudEditor_PushSelectedToCvars(); return qtrue; }
			if ( key == K_DOWNARROW )  { UI_HudEditor_PushUndo(); sel->y += step; UI_HudEditor_PushSelectedToCvars(); return qtrue; }
		}
		if ( key == K_DEL ) {
			UI_HudEditor_PushUndo();
			HUD_Ed_DeleteSelected( &s_ed.doc );
			UI_HudEditor_PushSelectedToCvars();
			return qtrue;
		}
	}
	return qfalse;
}

qboolean UI_HudEditor_MouseEvent( int cursorX, int cursorY ) {
	float scale, dx, dy;
	int grid;
	hudEditorElem_t *e;

	if ( s_ed.dragMode == DRAG_NONE ) return qfalse;
	if ( !UI_HudEditor_IsOpen() || s_ed.doc.selected < 0 || s_ed.doc.selected >= s_ed.doc.numElems ||
		s_ed.canvasRect.w <= 0.0f ) {
		s_ed.dragMode = DRAG_NONE;
		return qfalse;
	}

	e = &s_ed.doc.elems[s_ed.doc.selected];
	scale = s_ed.canvasRect.w / 640.0f;
	dx = ( (float)( cursorX - s_ed.dragStartCursorX ) ) / scale;
	dy = ( (float)( cursorY - s_ed.dragStartCursorY ) ) / scale;
	grid = (int)trap_Cvar_VariableValue( "ui_heGrid" );
	s_ed.hasSnapX = s_ed.hasSnapY = qfalse;

	if ( s_ed.dragMode == DRAG_MOVE ) {
		float nx = HUD_Ed_SnapValue( s_ed.dragStartElem.x + dx, grid );
		float ny = HUD_Ed_SnapValue( s_ed.dragStartElem.y + dy, grid );
		/* VisualHUD-style center snap guides */
		if ( fabsf( ( nx + e->w * 0.5f ) - 320.0f ) <= 4.0f ) {
			nx = 320.0f - e->w * 0.5f;
			s_ed.hasSnapX = qtrue;
			s_ed.snapGuideX = 320.0f;
		}
		if ( fabsf( ( ny + e->h * 0.5f ) - 240.0f ) <= 4.0f ) {
			ny = 240.0f - e->h * 0.5f;
			s_ed.hasSnapY = qtrue;
			s_ed.snapGuideY = 240.0f;
		}
		e->x = Com_Clamp( -120.0f, 760.0f, nx );
		e->y = Com_Clamp( -40.0f, 520.0f, ny );
	} else {
		float left = s_ed.dragStartElem.x;
		float top = s_ed.dragStartElem.y;
		float right = s_ed.dragStartElem.x + s_ed.dragStartElem.w;
		float bottom = s_ed.dragStartElem.y + s_ed.dragStartElem.h;

		if ( s_ed.dragMode == DRAG_NW || s_ed.dragMode == DRAG_W || s_ed.dragMode == DRAG_SW ) {
			left = HUD_Ed_SnapValue( left + dx, grid );
			if ( right - left < 8.0f ) left = right - 8.0f;
		}
		if ( s_ed.dragMode == DRAG_NE || s_ed.dragMode == DRAG_E || s_ed.dragMode == DRAG_SE ) {
			right = HUD_Ed_SnapValue( right + dx, grid );
			if ( right - left < 8.0f ) right = left + 8.0f;
		}
		if ( s_ed.dragMode == DRAG_NW || s_ed.dragMode == DRAG_N || s_ed.dragMode == DRAG_NE ) {
			top = HUD_Ed_SnapValue( top + dy, grid );
			if ( bottom - top < 6.0f ) top = bottom - 6.0f;
		}
		if ( s_ed.dragMode == DRAG_SW || s_ed.dragMode == DRAG_S || s_ed.dragMode == DRAG_SE ) {
			bottom = HUD_Ed_SnapValue( bottom + dy, grid );
			if ( bottom - top < 6.0f ) bottom = top + 6.0f;
		}
		e->x = left;
		e->y = top;
		e->w = right - left;
		e->h = bottom - top;
	}

	UI_HudEditor_PushSelectedToCvars();
	return qtrue;
}

qboolean UI_HudEditor_RunScript( const char *scriptName ) {
	if ( !scriptName || !scriptName[0] ) return qfalse;

	if ( !Q_stricmp( scriptName, "hudEdPreset0" ) ||
		!Q_stricmp( scriptName, "hudEdPreset1" ) ||
		!Q_stricmp( scriptName, "hudEdPreset2" ) ) {
		UI_HudEditor_PushUndo();
		HUD_Ed_LoadPreset( &s_ed.doc, scriptName[11] - '0' );
		UI_HudEditor_PushSelectedToCvars();
		Q_strncpyz( s_ed.statusMsg, "Loaded HUD preset", sizeof( s_ed.statusMsg ) );
		trap_Cvar_Set( "ui_heStatus", s_ed.statusMsg );
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdAdd" ) ) {
		int palIdx = (int)trap_Cvar_VariableValue( "ui_heAddType" );
		UI_HudEditor_PushUndo();
		HUD_Ed_AddElementByOwnerDraw( &s_ed.doc, HUD_Ed_OwnerDrawForPaletteIndex( palIdx ) );
		UI_HudEditor_PushSelectedToCvars();
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdUndo" ) ) {
		UI_HudEditor_Undo();
		UI_HudEditor_PushSelectedToCvars();
		trap_Cvar_Set( "ui_heStatus", s_ed.statusMsg );
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdClone" ) ) {
		UI_HudEditor_PushUndo();
		HUD_Ed_CloneSelected( &s_ed.doc );
		UI_HudEditor_PushSelectedToCvars();
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdDelete" ) ) {
		UI_HudEditor_PushUndo();
		HUD_Ed_DeleteSelected( &s_ed.doc );
		UI_HudEditor_PushSelectedToCvars();
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdLayerUp" ) ) {
		UI_HudEditor_PushUndo();
		HUD_Ed_MoveLayer( &s_ed.doc, 1 );
		UI_HudEditor_PushSelectedToCvars();
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdLayerDown" ) ) {
		UI_HudEditor_PushUndo();
		HUD_Ed_MoveLayer( &s_ed.doc, -1 );
		UI_HudEditor_PushSelectedToCvars();
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdCenterX" ) || !Q_stricmp( scriptName, "hudEdCenterY" ) ||
		!Q_stricmp( scriptName, "hudEdEdgeLeft" ) || !Q_stricmp( scriptName, "hudEdEdgeRight" ) ) {
		int m = !Q_stricmp( scriptName, "hudEdCenterX" ) ? 0 :
			(!Q_stricmp( scriptName, "hudEdCenterY" ) ? 1 :
			(!Q_stricmp( scriptName, "hudEdEdgeLeft" ) ? 2 : 3));
		UI_HudEditor_PushUndo();
		HUD_Ed_AlignSelected( &s_ed.doc, m );
		UI_HudEditor_PushSelectedToCvars();
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdSave" ) ) {
		UI_HudEditor_SaveAndApply();
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdResetStock" ) ) {
		trap_Cvar_Set( "cg_hudFiles", "ui/hud.txt" );
		trap_Cvar_Set( "cg_abilityHud", "1" );
		trap_Cmd_ExecuteText( EXEC_APPEND, "loadhud\n" );
		Q_strncpyz( s_ed.statusMsg, "Restored stock Quake Live HUD", sizeof( s_ed.statusMsg ) );
		trap_Cvar_Set( "ui_heStatus", s_ed.statusMsg );
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdImportStock" ) ) {
		if ( !UI_HudEditor_ImportFile( "ui/hud.menu" ) ) {
			UI_HudEditor_ImportFile( HUD_CUSTOM_MENU_PATH );
		}
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdImportComp" ) ) {
		UI_HudEditor_ImportFile( "ui/comp_hud.menu" );
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdImportMin" ) ) {
		UI_HudEditor_ImportFile( "ui/min_hud.menu" );
		return qtrue;
	}
	if ( !Q_stricmp( scriptName, "hudEdImportCustom" ) ) {
		UI_HudEditor_ImportFile( HUD_CUSTOM_MENU_PATH );
		return qtrue;
	}
	return qfalse;
}

#endif /* HUD_EDITOR_UNIT_TEST */
