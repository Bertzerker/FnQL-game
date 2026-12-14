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

#ifndef UI_HUD_EDITOR_H
#define UI_HUD_EDITOR_H

#include "../game/q_shared.h"
#include "ui_shared.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AL_HUD_EDITOR_CANVAS 8004
#define AL_HUD_EDITOR_LAYERS 8005

#define HUD_ED_MAX_ELEMENTS 48
#define HUD_ED_UNDO_LEVELS 16

typedef struct {
	char name[32];
	char label[32];
	char background[64];
	int ownerDraw;
	int ownerDrawFlags;
	int widescreen; /* WIDESCREEN_STRETCH..WIDESCREEN_RIGHT */
	float x, y, w, h;
	int style;      /* 0 transparent, 1 filled, 4 shader */
	vec4_t backColor;
	int border;
	vec4_t borderColor;
	vec4_t foreColor;
	float textScale;
	int textAlign;
	int textStyle;
	qboolean visible;
	qboolean locked;
} hudEditorElem_t;

typedef struct {
	hudEditorElem_t elems[HUD_ED_MAX_ELEMENTS];
	int numElems;
	int selected;
} hudEditorDoc_t;

/* Pure layout/preset/serialization API (tested directly by unit tests). */
void HUD_Ed_InitDoc( hudEditorDoc_t *doc );
void HUD_Ed_LoadPreset( hudEditorDoc_t *doc, int presetId );
int HUD_Ed_AddElementByOwnerDraw( hudEditorDoc_t *doc, int ownerDraw );
int HUD_Ed_CloneSelected( hudEditorDoc_t *doc );
int HUD_Ed_DeleteSelected( hudEditorDoc_t *doc );
int HUD_Ed_MoveLayer( hudEditorDoc_t *doc, int delta );
void HUD_Ed_AlignSelected( hudEditorDoc_t *doc, int mode );
float HUD_Ed_SnapValue( float val, int grid );

int HUD_Ed_FormatMenuFile( const hudEditorDoc_t *doc, char *outBuf, int outSize );
int HUD_Ed_FormatTxtFile( const char *menuPath, char *outBuf, int outSize );
int HUD_Ed_ParseMenuBuffer( const char *buf, hudEditorDoc_t *doc );

const char *HUD_Ed_OwnerDrawTitle( int ownerDraw );
int HUD_Ed_OwnerDrawForPaletteIndex( int paletteIdx );
int HUD_Ed_PaletteIndexForOwnerDraw( int ownerDraw );

/* Live UI integration API (used by ui_main.c). */
void UI_LoadAfterliveInGame( void );
void UI_HudEditor_Init( void );
void UI_HudEditor_Open( void );
void UI_HudEditor_DrawCanvas( rectDef_t rect );
void UI_HudEditor_DrawLayerStrip( rectDef_t rect );
qboolean UI_HudEditor_KeyEvent( int key, qboolean down );
qboolean UI_HudEditor_MouseEvent( int cursorX, int cursorY );
qboolean UI_HudEditor_RunScript( const char *scriptName );
void UI_HudEditor_SyncFromCvarsIfDirty( void );
qboolean UI_HudEditor_IsDragging( void );

#ifdef __cplusplus
}
#endif

#endif /* UI_HUD_EDITOR_H */
