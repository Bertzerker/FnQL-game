/* FnQL-game, Copyright (C) 2026 contributors. GPL-2.0-or-later. */
#include <stdint.h>
#include "../code/game/g_local.h"
#include "../code/game/g_native.h"

extern void QDECL dllEntry( void **exports, const void *imports, int *apiVersion );

int main( void ) {
	typedef const char *(QDECL *connectFn_t)( int, qboolean, qboolean );
	void *exports = NULL;
	int version = 0;
	connectFn_t connectClient;
	const char *reason;

	dllEntry( &exports, NULL, &version );
	if ( !exports || version != GAME_NATIVE_API_VERSION ) return 1;
	connectClient = (connectFn_t)((void **)exports)[GAME_NATIVE_EXPORT_CLIENT_CONNECT];
	if ( !connectClient ) return 2;

	// A slot outside the server limit is rejected before any engine imports.
	// Read the actual reason through the same export and vmMain as a password
	// rejection. A 32-bit temporary there used to truncate this pointer on x64.
	reason = connectClient( MAX_CLIENTS, qtrue, qfalse );
	if ( !reason ) return 3;
	if ( sizeof( intptr_t ) > 4 && (uintptr_t)exports > UINT32_MAX &&
	     (intptr_t)reason == (intptr_t)(int32_t)(intptr_t)reason ) {
		fprintf( stderr, "ClientConnect returned a truncated rejection pointer\n" );
		return 4;
	}
	return strcmp( reason, "Bad connection slot." ) != 0;
}
