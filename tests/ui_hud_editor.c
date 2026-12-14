/*
 * Clean-room unit test for the Quake Live In-Game HUD Editor layout model,
 * presets, undo-friendly manipulation, grid snapping, and .menu/.txt roundtrip.
 */

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef HUD_EDITOR_UNIT_TEST
#define HUD_EDITOR_UNIT_TEST
#endif
#include "../code/ui/ui_hud_editor.h"

void QDECL Com_Error( int level, const char *error, ... ) {
	va_list argptr;
	(void)level;
	va_start( argptr, error );
	vfprintf( stderr, error, argptr );
	va_end( argptr );
	abort();
}

void QDECL Com_Printf( const char *msg, ... ) {
	va_list argptr;
	va_start( argptr, msg );
	vfprintf( stdout, msg, argptr );
	va_end( argptr );
}

static void test_presets_and_editing( void ) {
	hudEditorDoc_t doc;
	int countBefore, idx;

	HUD_Ed_LoadPreset( &doc, 0 );
	assert( doc.numElems >= 15 );
	assert( doc.selected == 0 );

	countBefore = doc.numElems;
	idx = HUD_Ed_AddElementByOwnerDraw( &doc, CG_PLAYER_HEALTH );
	assert( idx == countBefore );
	assert( doc.numElems == countBefore + 1 );
	assert( doc.selected == idx );

	HUD_Ed_AlignSelected( &doc, 0 );
	assert( doc.elems[idx].x == 320.0f - doc.elems[idx].w * 0.5f );

	idx = HUD_Ed_CloneSelected( &doc );
	assert( idx == countBefore + 1 );
	assert( doc.numElems == countBefore + 2 );

	assert( HUD_Ed_MoveLayer( &doc, -1 ) == 1 );
	assert( doc.selected == countBefore );

	assert( HUD_Ed_DeleteSelected( &doc ) == 1 );
	assert( doc.numElems == countBefore + 1 );

	assert( HUD_Ed_SnapValue( 103.0f, 8 ) == 104.0f );
	assert( HUD_Ed_SnapValue( 103.0f, 0 ) == 103.0f );
}

static void test_menu_export_and_import_roundtrip( void ) {
	hudEditorDoc_t src, dst;
	char menuBuf[MAX_MENUFILE];
	char txtBuf[256];
	int len, parsed;

	HUD_Ed_LoadPreset( &src, 2 );
	len = HUD_Ed_FormatMenuFile( &src, menuBuf, sizeof( menuBuf ) );
	assert( len > 200 );
	assert( strstr( menuBuf, "#include \"ui/menudef.h\"" ) != NULL );
	assert( strstr( menuBuf, "CG_PLAYER_HEALTH" ) != NULL );
	assert( strstr( menuBuf, "WIDESCREEN_CENTER" ) != NULL );
	assert( strstr( menuBuf, "ownerdraw 450" ) != NULL );

	assert( HUD_Ed_FormatTxtFile( "ui/afterlive_custom_hud.menu", txtBuf, sizeof( txtBuf ) ) > 20 );
	assert( strstr( txtBuf, "loadMenu { \"ui/afterlive_custom_hud.menu\" }" ) != NULL );

	parsed = HUD_Ed_ParseMenuBuffer( menuBuf, &dst );
	assert( parsed >= src.numElems );
	assert( dst.elems[0].ownerDraw == src.elems[0].ownerDraw );
	assert( dst.elems[0].x == src.elems[0].x );
	assert( dst.elems[0].widescreen == src.elems[0].widescreen );
}

int main( void ) {
	test_presets_and_editing();
	test_menu_export_and_import_roundtrip();
	puts( "ui_hud_editor: OK" );
	return 0;
}
