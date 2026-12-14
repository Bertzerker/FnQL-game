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
Quake AfterLive: Warpath presentation (server side in g_warpath.c).

  warpath_path <first> <total> x y z ...   the loop, in chunks
  warpath_ents <point> <rune> <radius>     entity numbers of the moving
                                           Domination point and the rune
  afterlive_demon <client> <until>         a Demon Rune carrier (0 ends it)

The loop is marked on the floor with arrows in the direction of travel, in
the colour of the point's owner and brighter just ahead of the point.  The
point gets a ring of its capture radius with the capture progress, the rune a
glowing sigil, a demon a red shell.  Markers above the point, the rune and
the demon show through walls; a status line names the point's state.
*/

#include "cg_local.h"
#include "../game/bg_fnql_ext.h"

#define WP_MAX_POINTS	512
#define WP_ARROW_STEP	80.0f
#define WP_ARROW_SIZE	15.0f
#define WP_ARROW_RANGE	2200.0f
#define WP_RING_SEGS	32

static struct {
	vec3_t		point[WP_MAX_POINTS], floor[WP_MAX_POINTS];
	qboolean	portalAfter[WP_MAX_POINTS];
	float		along[WP_MAX_POINTS + 1];
	int			count, received, total;
	float		length;
	qboolean	ready;
	int			pointEnt, runeEnt;
	float		radius;
	int			demonUntil[MAX_CLIENTS];
	qhandle_t	arrow, ring, rune, glow, shell, iconPoint, iconRune;
} wp = { .pointEnt = -1, .runeEnt = -1 };

static const vec4_t wpNeutral = { 1.0f, 0.86f, 0.55f, 1.0f };
static const vec4_t wpRed = { 1.0f, 0.22f, 0.16f, 1.0f };
static const vec4_t wpBlue = { 0.22f, 0.45f, 1.0f, 1.0f };
static const vec4_t wpDemon = { 1.0f, 0.12f, 0.05f, 1.0f };

static const float *WP_TeamColor( int team ) {
	return team == TEAM_RED ? wpRed : team == TEAM_BLUE ? wpBlue : wpNeutral;
}

void CG_RegisterWarpath( void ) {
	wp.arrow = trap_R_RegisterShader( "afterlive/warpath_arrow" );
	wp.ring = trap_R_RegisterShader( "afterlive/warpath_ring" );
	wp.rune = trap_R_RegisterShader( "afterlive/warpath_rune" );
	wp.glow = trap_R_RegisterShader( "afterlive/warpath_glow" );
	wp.shell = trap_R_RegisterShader( "afterlive/demon_shell" );
	wp.iconPoint = trap_R_RegisterShaderNoMip( "gfx/afterlive/warpath/point_icon.png" );
	wp.iconRune = trap_R_RegisterShaderNoMip( "gfx/afterlive/warpath/rune_icon.png" );
}

// ----------------------------------------------------------------------------
// server commands
// ----------------------------------------------------------------------------

static void WP_Finish( void ) {
	trace_t tr;
	vec3_t end;
	int i;
	for ( i = 0; i < wp.count; ++i ) {		// arrows lie on the floor below the standing origins
		VectorCopy( wp.point[i], end );
		end[2] -= 64;
		CG_Trace( &tr, wp.point[i], vec3_origin, vec3_origin, end, ENTITYNUM_NONE, MASK_SOLID );
		VectorCopy( tr.fraction < 1.0f ? tr.endpos : end, wp.floor[i] );
		wp.floor[i][2] += tr.fraction < 1.0f ? 1.5f : 41.5f;
	}
	wp.along[0] = 0;
	for ( i = 0; i < wp.count; ++i ) {
		wp.along[i + 1] = wp.along[i] + (wp.portalAfter[i] ? 0 : Distance( wp.floor[i], wp.floor[( i + 1 ) % wp.count] ));
	}
	wp.length = wp.along[wp.count];
	wp.ready = wp.count >= 4 && wp.length > 1.0f;
}

qboolean CG_WarpathCommand( const char *cmd ) {
	const qboolean portals = !strcmp(cmd, "warpath_portalpath");
	const qboolean path = portals || !strcmp( cmd, "warpath_path" ), ents = !strcmp( cmd, "warpath_ents" );
	if ( !path && !ents && strcmp( cmd, "afterlive_demon" ) ) {
		return qfalse;
	}
	if ( !( CG_FnQLExtensions() & FNQL_EXT_AFTERLIVE ) ) {
		return qtrue;
	}
	if ( path ) {
		const int first = atoi( CG_Argv( 1 ) ), total = atoi( CG_Argv( 2 ) );
		const int stride = portals ? 4 : 3;
		int i, n = ( trap_Argc() - 3 ) / stride;
		if ( total < 0 || total > WP_MAX_POINTS || first < 0 ) return qtrue;
		if ( first == 0 ) {		// a new loop, or the same after a restart
			wp.ready = qfalse;
			wp.received = 0;
			wp.total = total;
			memset( wp.demonUntil, 0, sizeof( wp.demonUntil ) );
		}
		for ( i = 0; i < n && first + i < total; ++i ) {
			int axis;
			for ( axis = 0; axis < 3; ++axis ) {
				wp.point[first + i][axis] = (float)atof( CG_Argv( 3 + stride * i + axis ) );
			}
			wp.portalAfter[first+i] = portals && atoi(CG_Argv(3 + stride*i + 3));
			++wp.received;
		}
		if ( wp.received >= wp.total && wp.total > 0 ) {
			wp.count = wp.total;
			WP_Finish();
		}
	} else if ( ents ) {
		wp.pointEnt = atoi( CG_Argv( 1 ) );
		wp.runeEnt = atoi( CG_Argv( 2 ) );
		wp.radius = (float)atof( CG_Argv( 3 ) );
	} else {
		const int client = atoi( CG_Argv( 1 ) );
		if ( client >= 0 && client < MAX_CLIENTS ) wp.demonUntil[client] = atoi( CG_Argv( 2 ) );
	}
	return qtrue;
}

qboolean CG_WarpathDemon( int clientNum ) {
	return clientNum >= 0 && clientNum < MAX_CLIENTS && wp.demonUntil[clientNum] > cg.time;
}

// ----------------------------------------------------------------------------
// world
// ----------------------------------------------------------------------------

static void WP_Vert( polyVert_t *v, const vec3_t xyz, float s, float t, const float *color, float alpha ) {
	VectorCopy( xyz, v->xyz );
	v->st[0] = s;
	v->st[1] = t;
	v->modulate[0] = (byte)( 255 * Com_Clamp( 0, 1, color[0] ) );
	v->modulate[1] = (byte)( 255 * Com_Clamp( 0, 1, color[1] ) );
	v->modulate[2] = (byte)( 255 * Com_Clamp( 0, 1, color[2] ) );
	v->modulate[3] = (byte)( 255 * Com_Clamp( 0, 1, alpha ) );
}

// floor position and direction at a distance along the loop
static void WP_At( float d, vec3_t pos, vec3_t dir ) {
	int lo = 0, hi = wp.count - 1;
	float seg, f;
	d = fmodf( d, wp.length );
	if ( d < 0 ) d += wp.length;
	while ( lo < hi ) {
		const int mid = ( lo + hi + 1 ) / 2;
		if ( wp.along[mid] <= d ) lo = mid; else hi = mid - 1;
	}
	seg = wp.along[lo + 1] - wp.along[lo];
	f = seg > 0.001f ? ( d - wp.along[lo] ) / seg : 0;
	VectorSubtract( wp.floor[( lo + 1 ) % wp.count], wp.floor[lo], dir );
	VectorMA( wp.floor[lo], f, dir, pos );
	dir[2] = 0;
	if ( VectorNormalize( dir ) < 0.001f ) VectorSet( dir, 1, 0, 0 );
}

// where a world position lies along the loop (nearest segment)
static float WP_Locate( const vec3_t origin ) {
	float best = 1e30f, at = 0;
	int i;
	for ( i = 0; i < wp.count; ++i ) {
		const float *a = wp.point[i], *b = wp.point[( i + 1 ) % wp.count];
		vec3_t ab, ap, closest;
		float len2, f, d;
		if ( wp.portalAfter[i] ) continue;
		VectorSubtract( b, a, ab );
		VectorSubtract( origin, a, ap );
		len2 = DotProduct( ab, ab );
		f = len2 > 0.001f ? Com_Clamp( 0, 1, DotProduct( ap, ab ) / len2 ) : 0;
		VectorMA( a, f, ab, closest );
		d = DistanceSquared( closest, origin );
		if ( d < best ) {
			best = d;
			at = wp.along[i] + f * ( wp.along[i + 1] - wp.along[i] );
		}
	}
	return at;
}

static const entityState_t *WP_PointState( void ) {
	const centity_t *cent;
	if ( wp.pointEnt < 0 || wp.pointEnt >= MAX_GENTITIES ) return NULL;
	cent = &cg_entities[wp.pointEnt];
	return cent->currentValid ? &cent->currentState : NULL;
}

static void WP_Arrows( float pointAt, const float *color ) {
	const float step = WP_ARROW_STEP, flow = cg.time * 0.00012f * wp.length;	// the pulse runs ahead
	float d;
	int drawn = 0;
	for ( d = fmodf( pointAt, step ); d < wp.length && drawn < 96; d += step ) {
		polyVert_t v[4];
		vec3_t pos, dir, side, corner;
		float ahead, alpha;
		WP_At( d, pos, dir );
		if ( DistanceSquared( pos, cg.refdef.vieworg ) > WP_ARROW_RANGE * WP_ARROW_RANGE ) continue;
		ahead = fmodf( d - pointAt + wp.length, wp.length );		// 0 at the point, growing forward
		alpha = 0.22f + 0.22f * ( 0.5f + 0.5f * cosf( ( d - flow ) * ( 2 * M_PI / 480.0f ) ) );
		if ( ahead < 640.0f ) alpha += 0.4f * ( 1.0f - ahead / 640.0f );
		VectorSet( side, -dir[1], dir[0], 0 );
		VectorMA( pos, -WP_ARROW_SIZE, dir, corner ); VectorMA( corner, -WP_ARROW_SIZE, side, corner );
		WP_Vert( &v[0], corner, 0, 1, color, alpha );
		VectorMA( pos, WP_ARROW_SIZE, dir, corner ); VectorMA( corner, -WP_ARROW_SIZE, side, corner );
		WP_Vert( &v[1], corner, 1, 1, color, alpha );
		VectorMA( pos, WP_ARROW_SIZE, dir, corner ); VectorMA( corner, WP_ARROW_SIZE, side, corner );
		WP_Vert( &v[2], corner, 1, 0, color, alpha );
		VectorMA( pos, -WP_ARROW_SIZE, dir, corner ); VectorMA( corner, WP_ARROW_SIZE, side, corner );
		WP_Vert( &v[3], corner, 0, 0, color, alpha );
		trap_R_AddPolyToScene( wp.arrow, 4, v );
		++drawn;
	}
}

// a flat ring band from angle a0 to a1 (radians) on the floor
static void WP_Band( const vec3_t centre, float radius, float width, float a0, float a1, const float *color, float alpha ) {
	const int segs = (int)( WP_RING_SEGS * ( a1 - a0 ) / ( 2 * M_PI ) ) + 1;
	int i;
	for ( i = 0; i < segs; ++i ) {
		const float b0 = a0 + ( a1 - a0 ) * i / segs, b1 = a0 + ( a1 - a0 ) * ( i + 1 ) / segs;
		const float r0 = radius - width * 0.5f, r1 = radius + width * 0.5f;
		polyVert_t v[4];
		vec3_t p;
		VectorSet( p, centre[0] + r0 * cosf( b0 ), centre[1] + r0 * sinf( b0 ), centre[2] ); WP_Vert( &v[0], p, 0, 0, color, alpha );
		VectorSet( p, centre[0] + r1 * cosf( b0 ), centre[1] + r1 * sinf( b0 ), centre[2] ); WP_Vert( &v[1], p, 1, 0, color, alpha );
		VectorSet( p, centre[0] + r1 * cosf( b1 ), centre[1] + r1 * sinf( b1 ), centre[2] ); WP_Vert( &v[2], p, 1, 1, color, alpha );
		VectorSet( p, centre[0] + r0 * cosf( b1 ), centre[1] + r0 * sinf( b1 ), centre[2] ); WP_Vert( &v[3], p, 0, 1, color, alpha );
		trap_R_AddPolyToScene( wp.ring, 4, v );
	}
}

static void WP_Ring( const centity_t *cent ) {
	const entityState_t *s = &cent->currentState;
	const float radius = wp.radius > 16 ? wp.radius : 160;
	const float progress = Com_Clamp( 0, 100, s->generic1 ) / 100.0f;
	const qboolean contested = s->weapon == 2 || ( s->weapon == 1 && s->otherEntityNum2 == 0 );
	trace_t tr;
	vec3_t centre, end;
	VectorCopy( cent->lerpOrigin, centre );
	centre[2] += 16;
	VectorCopy( centre, end );
	end[2] -= 96;
	CG_Trace( &tr, centre, vec3_origin, vec3_origin, end, ENTITYNUM_NONE, MASK_SOLID );
	VectorCopy( tr.endpos, centre );
	centre[2] += 2;
	// soft fill, the radius line, then the capture progress inside it
	WP_Band( centre, radius * 0.5f, radius, 0, 2 * M_PI, WP_TeamColor( s->modelindex2 ), 0.07f );
	WP_Band( centre, radius, 5, 0, 2 * M_PI,
		contested && ( cg.time / 150 ) & 1 ? colorWhite : WP_TeamColor( s->modelindex2 ), 0.85f );
	if ( progress > 0.01f && ( progress < 0.995f || s->modelindex2 != s->eventParm ) ) {
		WP_Band( centre, radius - 10, 9, -0.5f * M_PI, -0.5f * M_PI + 2 * M_PI * progress,
			WP_TeamColor( s->eventParm ), 0.9f );
	}
}

static void WP_Sprite( qhandle_t shader, const vec3_t origin, float radius, float rotation, const float *color, float alpha ) {
	refEntity_t ent;
	int i;
	if ( !shader ) return;
	memset( &ent, 0, sizeof( ent ) );
	ent.reType = RT_SPRITE;
	ent.customShader = shader;
	ent.radius = radius;
	ent.rotation = rotation;
	ent.renderfx = RF_NOSHADOW;
	VectorCopy( origin, ent.origin );
	VectorCopy( origin, ent.oldorigin );
	for ( i = 0; i < 3; ++i ) ent.shaderRGBA[i] = (byte)( 255 * Com_Clamp( 0, 1, color[i] ) );
	ent.shaderRGBA[3] = (byte)( 255 * Com_Clamp( 0, 1, alpha ) );
	trap_R_AddRefEntityToScene( &ent );
}

// cg_ents.c CG_Missile: the Demon Rune
qboolean CG_DrawWarpathRune( centity_t *cent ) {
	const qboolean dropped = cent->currentState.time2 == 1;
	const float blink = dropped ? 0.55f + 0.45f * ( ( cg.time / 200 ) & 1 ) : 1.0f;
	vec3_t origin;
	if ( cent->currentState.generic1 != AFTERLIVE_RUNE_MARKER || !wp.rune ) return qfalse;
	VectorCopy( cent->lerpOrigin, origin );
	origin[2] += 8 + 4 * sinf( cg.time * 0.004f );
	WP_Sprite( wp.glow, origin, 46, 0, wpDemon, 0.55f * blink );
	WP_Sprite( wp.rune, origin, 20, cg.time * 0.06f, colorWhite, blink );
	trap_R_AddLightToScene( origin, 180 + 30 * sinf( cg.time * 0.01f ), 1.0f, 0.15f, 0.05f );
	return qtrue;
}

// cg_playerpresentation.c: a red shell around every part of a demon
void CG_WarpathDemonShell( const refEntity_t *part, int clientNum ) {
	refEntity_t shell;
	if ( !wp.shell || !CG_WarpathDemon( clientNum ) || !part->hModel ) return;
	shell = *part;
	shell.customSkin = 0;
	shell.customShader = wp.shell;
	trap_R_AddRefEntityToScene( &shell );
}

// cg_view.c, once per frame
void CG_AddWarpath( void ) {
	const entityState_t *state;
	const centity_t *point;
	if ( !wp.ready || !wp.arrow ) return;
	state = WP_PointState();
	point = state ? &cg_entities[wp.pointEnt] : NULL;
	WP_Arrows( point ? WP_Locate( point->lerpOrigin ) : 0, WP_TeamColor( state ? state->modelindex2 : TEAM_FREE ) );
	if ( point ) WP_Ring( point );
}

// ----------------------------------------------------------------------------
// screen
// ----------------------------------------------------------------------------

static void WP_Marker( const vec3_t origin, float lift, qhandle_t icon, const float *color ) {
	vec3_t above;
	float x, y, size;
	if ( !icon ) return;
	VectorCopy( origin, above );
	above[2] += lift;
	if ( !CG_ProjectWorldMarker( above, 36.0f, 16.0f, &x, &y, &size ) ) return;
	trap_R_SetColor( color );
	trap_R_DrawStretchPic( x, y, size, size, 0, 0, 1, 1, icon );
	trap_R_SetColor( NULL );
}

static void WP_Text( float cx, float y, const char *text, const float *color, int w, int h ) {
	CG_DrawStringExt( (int)( cx - 0.5f * w * CG_DrawStrlen( text ) ), (int)y, text, color, qtrue, qtrue, w, h, 0 );
}

// cg_draw.c, after the other AfterLive overlays
void CG_DrawWarpathOverlay( void ) {
	const entityState_t *state;
	int i, placement;
	if ( !wp.ready || !cg.snap ) return;
	state = WP_PointState();
	if ( state ) WP_Marker( cg_entities[wp.pointEnt].lerpOrigin, 80, wp.iconPoint, WP_TeamColor( state->modelindex2 ) );
	if ( wp.runeEnt >= 0 && wp.runeEnt < MAX_GENTITIES && cg_entities[wp.runeEnt].currentValid ) {
		WP_Marker( cg_entities[wp.runeEnt].lerpOrigin, 48, wp.iconRune, wpDemon );
	}
	for ( i = 0; i < MAX_CLIENTS; ++i ) {		// everyone sees where the demon is
		if ( i != cg.snap->ps.clientNum && CG_WarpathDemon( i ) && cg_entities[i].currentValid ) {
			WP_Marker( cg_entities[i].lerpOrigin, 64, wp.iconRune, wpDemon );
		}
	}

	placement = CG_SetScreenPlacement( CG_PLACE_CENTER );
	if ( state ) {
		const float progress = Com_Clamp( 0, 100, state->generic1 ) / 100.0f;
		const qboolean contested = state->weapon == 2;
		const char *text = contested ? "CONTESTED" : state->modelindex2 == TEAM_RED ? "RED HOLDS THE POINT"
			: state->modelindex2 == TEAM_BLUE ? "BLUE HOLDS THE POINT" : "POINT NEUTRAL";
		const float *color = contested ? colorWhite : WP_TeamColor( state->modelindex2 );
		vec4_t back = { 0, 0, 0, 0.55f };
		WP_Text( 320, 58, "WARPATH", colorLtGrey, 6, 8 );
		WP_Text( 320, 68, text, color, 7, 10 );
		if ( progress > 0.01f && ( progress < 0.995f || state->modelindex2 != state->eventParm ) ) {
			CG_FillRect( 260, 81, 120, 5, back );
			CG_FillRect( 260, 81, 120 * progress, 5, WP_TeamColor( state->eventParm ) );
		}
	}
	if ( CG_WarpathDemon( cg.snap->ps.clientNum ) ) {
		const int left = ( wp.demonUntil[cg.snap->ps.clientNum] - cg.time + 999 ) / 1000;
		WP_Text( 320, 330, va( "DEMON %i", left ), wpDemon, 10, 14 );
	}
	CG_SetScreenPlacement( placement );
}
