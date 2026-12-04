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
Quake AfterLive: Domination presentation (world bases, zone boundary ring,
floating A/B/C world markers, top-center point strip and capture bar).
*/

#include "cg_local.h"

#define DOM_MAX_POINTS	5
#define DOM_RING_SEGS	32

static struct {
	qhandle_t	baseModel;
	qhandle_t	flagModels[3];	// TEAM_FREE, TEAM_RED, TEAM_BLUE
	qhandle_t	skins[3];
	qhandle_t	shadowShader;
	qhandle_t	ringShader;
	qhandle_t	capShaders[DOM_MAX_POINTS];
	qhandle_t	capDistShaders[DOM_MAX_POINTS];
	qhandle_t	defShaders[DOM_MAX_POINTS];
	qhandle_t	defDistShaders[DOM_MAX_POINTS];
} domMedia;

static const vec4_t domNeutralColor = { 1.0f, 0.85f, 0.45f, 1.0f };
static const vec4_t domRedColor = { 1.0f, 0.22f, 0.18f, 1.0f };
static const vec4_t domBlueColor = { 0.22f, 0.50f, 1.0f, 1.0f };

static const float *DomTeamColor( int team ) {
	return team == TEAM_RED ? domRedColor : team == TEAM_BLUE ? domBlueColor : domNeutralColor;
}

static qboolean DomIsStandard( void ) {
	return cgs.gametype == GT_DOMINATION && !cgs.warpath;
}

static qboolean DomIsPointState( const entityState_t *s ) {
	return s && domMedia.flagModels[TEAM_FREE] && s->eType == ET_GENERAL
		&& s->modelindex > 0 && s->modelindex < MAX_MODELS
		&& cgs.gameModels[s->modelindex] == domMedia.flagModels[TEAM_FREE];
}

void CG_RegisterDomination( void ) {
	static const char letters[DOM_MAX_POINTS] = { 'a', 'b', 'c', 'd', 'e' };
	int i;

	memset( &domMedia, 0, sizeof( domMedia ) );
	if ( cgs.gametype != GT_DOMINATION && !cg_buildScript.integer ) {
		return;
	}
	domMedia.baseModel = trap_R_RegisterModel( "models/powerups/domination/dompoint.md3" );
	domMedia.flagModels[TEAM_FREE] = trap_R_RegisterModel( "models/flag3/d_flag3.md3" );
	domMedia.flagModels[TEAM_RED] = trap_R_RegisterModel( "models/flag3/r_flag3.md3" );
	domMedia.flagModels[TEAM_BLUE] = trap_R_RegisterModel( "models/flag3/b_flag3.md3" );
	domMedia.skins[TEAM_FREE] = trap_R_RegisterSkin( "models/powerups/domination/domntrl.skin" );
	domMedia.skins[TEAM_RED] = trap_R_RegisterSkin( "models/powerups/domination/domred.skin" );
	domMedia.skins[TEAM_BLUE] = trap_R_RegisterSkin( "models/powerups/domination/domblue.skin" );
	domMedia.shadowShader = trap_R_RegisterShader( "domShadow" );
	domMedia.ringShader = trap_R_RegisterShader( "afterlive/dom_ring" );
	for ( i = 0; i < DOM_MAX_POINTS; ++i ) {
		domMedia.capShaders[i] = trap_R_RegisterShaderNoMip( va( "gfx/2d/dom_point/dom_cap_%c", letters[i] ) );
		domMedia.capDistShaders[i] = trap_R_RegisterShaderNoMip( va( "gfx/2d/dom_point/dom_cap_%c_dist", letters[i] ) );
		domMedia.defShaders[i] = trap_R_RegisterShaderNoMip( va( "gfx/2d/dom_point/dom_def_%c", letters[i] ) );
		domMedia.defDistShaders[i] = trap_R_RegisterShaderNoMip( va( "gfx/2d/dom_point/dom_def_%c_dist", letters[i] ) );
	}
}

static void DomVert( polyVert_t *v, const vec3_t xyz, float s, float t, const float *color, float alpha ) {
	VectorCopy( xyz, v->xyz );
	v->st[0] = s;
	v->st[1] = t;
	v->modulate[0] = (byte)( 255.0f * Com_Clamp( 0.0f, 1.0f, color[0] ) );
	v->modulate[1] = (byte)( 255.0f * Com_Clamp( 0.0f, 1.0f, color[1] ) );
	v->modulate[2] = (byte)( 255.0f * Com_Clamp( 0.0f, 1.0f, color[2] ) );
	v->modulate[3] = (byte)( 255.0f * Com_Clamp( 0.0f, 1.0f, alpha ) );
}

static void DomRingBand( const vec3_t centre, float radius, float width, float a0, float a1,
		qhandle_t shader, const float *color, float alpha ) {
	const int segs = (int)( DOM_RING_SEGS * ( a1 - a0 ) / ( 2.0f * M_PI ) ) + 1;
	int i;

	if ( !shader || radius <= width * 0.5f ) return;
	for ( i = 0; i < segs; ++i ) {
		const float b0 = a0 + ( a1 - a0 ) * i / segs;
		const float b1 = a0 + ( a1 - a0 ) * ( i + 1 ) / segs;
		const float r0 = radius - width * 0.5f;
		const float r1 = radius + width * 0.5f;
		polyVert_t v[4];
		vec3_t p;

		VectorSet( p, centre[0] + r0 * cosf( b0 ), centre[1] + r0 * sinf( b0 ), centre[2] );
		DomVert( &v[0], p, 0, 0, color, alpha );
		VectorSet( p, centre[0] + r1 * cosf( b0 ), centre[1] + r1 * sinf( b0 ), centre[2] );
		DomVert( &v[1], p, 1, 0, color, alpha );
		VectorSet( p, centre[0] + r1 * cosf( b1 ), centre[1] + r1 * sinf( b1 ), centre[2] );
		DomVert( &v[2], p, 1, 1, color, alpha );
		VectorSet( p, centre[0] + r0 * cosf( b1 ), centre[1] + r0 * sinf( b1 ), centre[2] );
		DomVert( &v[3], p, 0, 1, color, alpha );
		trap_R_AddPolyToScene( shader, 4, v );
	}
}

static void DomFloorPad( const vec3_t centre, float halfSize, qhandle_t shader, const float *color, float alpha ) {
	polyVert_t v[4];
	vec3_t p;
	if ( !shader ) return;
	VectorSet( p, centre[0] - halfSize, centre[1] - halfSize, centre[2] ); DomVert( &v[0], p, 0, 0, color, alpha );
	VectorSet( p, centre[0] + halfSize, centre[1] - halfSize, centre[2] ); DomVert( &v[1], p, 1, 0, color, alpha );
	VectorSet( p, centre[0] + halfSize, centre[1] + halfSize, centre[2] ); DomVert( &v[2], p, 1, 1, color, alpha );
	VectorSet( p, centre[0] - halfSize, centre[1] + halfSize, centre[2] ); DomVert( &v[3], p, 0, 1, color, alpha );
	trap_R_AddPolyToScene( shader, 4, v );
}

qboolean CG_DrawDomPoint( const centity_t *cent ) {
	const entityState_t *s = &cent->currentState;
	int owner, progTeam;
	float radius, progress, shadowSize;
	const float *ownerColor, *ringColor;
	vec3_t centre, end, floorPos, angles;
	trace_t tr;
	refEntity_t ent;
	qboolean contested;
	qhandle_t ringShader;

	if ( !DomIsStandard() || !DomIsPointState( s ) ) {
		return qfalse;
	}

	owner = ( s->modelindex2 == TEAM_RED || s->modelindex2 == TEAM_BLUE ) ? s->modelindex2 : TEAM_FREE;
	progTeam = ( s->eventParm == TEAM_RED || s->eventParm == TEAM_BLUE ) ? s->eventParm : TEAM_FREE;
	radius = ( s->groundEntityNum > 16 && s->groundEntityNum < 512 ) ? (float)s->groundEntityNum : 128.0f;
	progress = Com_Clamp( 0.0f, 1.0f, s->generic1 / 100.0f );
	contested = s->weapon == 2;
	ownerColor = DomTeamColor( owner );

	VectorCopy( cent->lerpOrigin, centre );
	centre[2] += 16.0f;
	VectorCopy( centre, end );
	end[2] -= 96.0f;
	CG_Trace( &tr, centre, vec3_origin, vec3_origin, end, ENTITYNUM_NONE, MASK_SOLID );
	VectorCopy( tr.fraction < 1.0f ? tr.endpos : cent->lerpOrigin, floorPos );
	VectorCopy( floorPos, centre );
	centre[2] += 2.0f;

	// Pedestal model snapped to floor with team skin
	if ( domMedia.baseModel ) {
		memset( &ent, 0, sizeof( ent ) );
		ent.reType = RT_MODEL;
		ent.hModel = domMedia.baseModel;
		ent.customSkin = domMedia.skins[owner];
		ent.renderfx = RF_MINLIGHT | RF_NOSHADOW;
		VectorCopy( floorPos, ent.origin );
		VectorCopy( floorPos, ent.oldorigin );
		VectorCopy( floorPos, ent.lightingOrigin );
		AnglesToAxis( cent->lerpAngles, ent.axis );
		trap_R_AddRefEntityToScene( &ent );
	}

	// Compact rotating flag hologram above the pedestal core
	if ( domMedia.flagModels[owner] ) {
		const float flagScale = 0.38f;
		int i;
		memset( &ent, 0, sizeof( ent ) );
		ent.reType = RT_MODEL;
		ent.hModel = domMedia.flagModels[owner];
		ent.renderfx = RF_MINLIGHT | RF_NOSHADOW;
		VectorCopy( floorPos, ent.origin );
		ent.origin[2] += 34.0f + 3.0f * sinf( cg.time * 0.004f + s->powerups );
		VectorCopy( ent.origin, ent.oldorigin );
		VectorCopy( ent.origin, ent.lightingOrigin );
		VectorCopy( cent->lerpAngles, angles );
		angles[YAW] += cg.time * ( s->weapon ? 0.16f : 0.09f );
		AnglesToAxis( angles, ent.axis );
		for ( i = 0; i < 3; ++i ) {
			VectorScale( ent.axis[i], flagScale, ent.axis[i] );
		}
		ent.nonNormalizedAxes = qtrue;
		trap_R_AddRefEntityToScene( &ent );
	}

	// Dynamic point glow + floor capture zone marker
	trap_R_AddLightToScene( floorPos, 115.0f, ownerColor[0], ownerColor[1], ownerColor[2] );

	shadowSize = radius * 0.45f;
	if ( shadowSize > 60.0f ) shadowSize = 60.0f;
	DomFloorPad( centre, shadowSize, domMedia.shadowShader, ownerColor, 0.85f );

	ringShader = domMedia.ringShader ? domMedia.ringShader : cgs.media.whiteShader;
	ringColor = ( contested && ( ( cg.time / 160 ) & 1 ) ) ? colorWhite : ownerColor;
	DomRingBand( centre, radius * 0.5f, radius, 0.0f, 2.0f * M_PI, ringShader, ownerColor, 0.09f );
	DomRingBand( centre, radius, 5.0f, 0.0f, 2.0f * M_PI, ringShader, ringColor, 0.85f );
	if ( progress > 0.01f && ( progress < 0.995f || owner != progTeam ) ) {
		DomRingBand( centre, radius - 9.0f, 7.0f, -0.5f * M_PI, -0.5f * M_PI + 2.0f * M_PI * progress,
			ringShader, DomTeamColor( progTeam ), 0.90f );
	}
	return qtrue;
}

static void DomCenteredText( float cx, float y, const char *text, const float *color, int charW, int charH ) {
	CG_DrawStringExt( (int)( cx - 0.5f * charW * CG_DrawStrlen( text ) ), (int)y, text,
		color, qtrue, qtrue, charW, charH, 0 );
}

static qhandle_t DomIconForPoint( int idx, qboolean ownPoint, qboolean distress ) {
	if ( idx < 0 || idx >= DOM_MAX_POINTS ) idx = 0;
	if ( ownPoint ) {
		return ( distress && domMedia.defDistShaders[idx] ) ? domMedia.defDistShaders[idx] : domMedia.defShaders[idx];
	}
	return ( distress && domMedia.capDistShaders[idx] ) ? domMedia.capDistShaders[idx] : domMedia.capShaders[idx];
}

void CG_DrawDominationOverlay( void ) {
	const entityState_t *pts[DOM_MAX_POINTS];
	int count = 0, i, j, localTeam, placement;
	const entityState_t *standingOn = NULL;
	float standingDist2 = 1e30f;

	if ( !DomIsStandard() || !cg.snap ) {
		return;
	}
	for ( i = 0; i < cg.snap->numEntities && count < DOM_MAX_POINTS; ++i ) {
		const entityState_t *s = &cg.snap->entities[i];
		if ( DomIsPointState( s ) ) {
			pts[count++] = s;
		}
	}
	if ( !count ) {
		return;
	}

	// Sort points consistently A, B, C...
	for ( i = 0; i < count; ++i ) {
		for ( j = i + 1; j < count; ++j ) {
			if ( pts[j]->powerups < pts[i]->powerups ) {
				const entityState_t *tmp = pts[i];
				pts[i] = pts[j];
				pts[j] = tmp;
			}
		}
	}

	localTeam = cg.snap->ps.persistant[PERS_TEAM];
	if ( ( localTeam != TEAM_RED && localTeam != TEAM_BLUE )
		&& cg.snap->ps.clientNum >= 0 && cg.snap->ps.clientNum < MAX_CLIENTS ) {
		localTeam = cgs.clientinfo[cg.snap->ps.clientNum].team;
	}

	// 1) World-space markers above each control point
	for ( i = 0; i < count; ++i ) {
		const entityState_t *s = pts[i];
		const centity_t *cent = &cg_entities[s->number];
		const float *origin = cent->currentValid ? cent->lerpOrigin : s->pos.trBase;
		int idx = ( s->powerups >= 1 && s->powerups <= DOM_MAX_POINTS ) ? ( s->powerups - 1 ) : i;
		int owner = ( s->modelindex2 == TEAM_RED || s->modelindex2 == TEAM_BLUE ) ? s->modelindex2 : TEAM_FREE;
		qboolean ownPoint = ( localTeam == TEAM_RED || localTeam == TEAM_BLUE ) && owner == localTeam;
		qhandle_t shader = DomIconForPoint( idx, ownPoint, s->weapon != 0 );
		const float *tint = ( s->weapon == 2 && ( ( cg.time / 160 ) & 1 ) ) ? colorWhite : DomTeamColor( owner );
		vec3_t above, delta;
		float x, y, size, radius, d2;

		radius = ( s->groundEntityNum > 16 && s->groundEntityNum < 512 ) ? (float)s->groundEntityNum : 128.0f;
		d2 = DistanceSquared( cg.predictedPlayerState.origin, origin );
		if ( d2 <= radius * radius && d2 < standingDist2 ) {
			standingDist2 = d2;
			standingOn = s;
		}

		if ( !shader ) continue;
		VectorCopy( origin, above );
		above[2] += 76.0f;
		VectorSubtract( above, cg.refdef.vieworg, delta );
		if ( !( DotProduct( delta, cg.refdef.viewaxis[0] ) > 0.0f ) ) continue;
		if ( !CG_ProjectWorldMarker( above, 36.0f, 18.0f, &x, &y, &size ) ) continue;
		trap_R_SetColor( tint );
		trap_R_DrawStretchPic( x, y, size, size, 0, 0, 1, 1, shader );
		trap_R_SetColor( NULL );
	}

	// 2) Top-center compact zone ownership strip (A / B / C)
	placement = CG_SetScreenPlacement( CG_PLACE_CENTER );
	{
		const float pitch = 30.0f, iconSize = 22.0f;
		const float totalW = ( count - 1 ) * pitch + iconSize;
		const float startX = 320.0f - totalW * 0.5f;
		vec4_t backdrop = { 0.0f, 0.0f, 0.0f, 0.45f };

		CG_FillRect( startX - 6.0f, 8.0f, totalW + 12.0f, 29.0f, backdrop );
		for ( i = 0; i < count; ++i ) {
			const entityState_t *s = pts[i];
			int idx = ( s->powerups >= 1 && s->powerups <= DOM_MAX_POINTS ) ? ( s->powerups - 1 ) : i;
			int owner = ( s->modelindex2 == TEAM_RED || s->modelindex2 == TEAM_BLUE ) ? s->modelindex2 : TEAM_FREE;
			int progTeam = ( s->eventParm == TEAM_RED || s->eventParm == TEAM_BLUE ) ? s->eventParm : TEAM_FREE;
			float progress = Com_Clamp( 0.0f, 1.0f, s->generic1 / 100.0f );
			qboolean ownPoint = ( localTeam == TEAM_RED || localTeam == TEAM_BLUE ) && owner == localTeam;
			qhandle_t shader = DomIconForPoint( idx, ownPoint, s->weapon != 0 );
			const float *tint = ( s->weapon == 2 && ( ( cg.time / 160 ) & 1 ) ) ? colorWhite : DomTeamColor( owner );
			float bx = startX + i * pitch;

			if ( shader ) {
				trap_R_SetColor( tint );
				CG_DrawPic( bx, 10.0f, iconSize, iconSize, shader );
				trap_R_SetColor( NULL );
			}
			if ( progress > 0.01f && ( progress < 0.995f || owner != progTeam ) ) {
				CG_FillRect( bx, 33.0f, iconSize, 3.0f, backdrop );
				CG_FillRect( bx, 33.0f, iconSize * progress, 3.0f, DomTeamColor( progTeam ) );
			}
		}
	}

	// 3) Center-lower capture progress bar while standing inside a point
	if ( standingOn && cg.snap->ps.pm_type == PM_NORMAL && cg.snap->ps.stats[STAT_HEALTH] > 0 ) {
		static const char letters[DOM_MAX_POINTS] = { 'A', 'B', 'C', 'D', 'E' };
		int idx = ( standingOn->powerups >= 1 && standingOn->powerups <= DOM_MAX_POINTS ) ? ( standingOn->powerups - 1 ) : 0;
		char letter = letters[idx];
		int owner = ( standingOn->modelindex2 == TEAM_RED || standingOn->modelindex2 == TEAM_BLUE ) ? standingOn->modelindex2 : TEAM_FREE;
		int progTeam = ( standingOn->eventParm == TEAM_RED || standingOn->eventParm == TEAM_BLUE ) ? standingOn->eventParm : TEAM_FREE;
		float rawProg = Com_Clamp( 0.0f, 1.0f, standingOn->generic1 / 100.0f );
		float barFill = rawProg;
		const char *label;
		const float *labelColor;
		const float *barColor = DomTeamColor( progTeam != TEAM_FREE ? progTeam : localTeam );
		vec4_t barBack = { 0.0f, 0.0f, 0.0f, 0.65f };

		if ( standingOn->weapon == 2 ) {
			label = va( "CONTESTED  ZONE %c", letter );
			labelColor = colorWhite;
		} else if ( owner != TEAM_FREE && owner != localTeam && ( localTeam == TEAM_RED || localTeam == TEAM_BLUE ) ) {
			barFill = 1.0f - rawProg;
			label = va( "CAPTURING %c  %i%%", letter, (int)( barFill * 100.0f + 0.5f ) );
			labelColor = DomTeamColor( localTeam );
			barColor = DomTeamColor( localTeam );
		} else if ( owner == TEAM_FREE ) {
			label = va( "CAPTURING %c  %i%%", letter, (int)( rawProg * 100.0f + 0.5f ) );
			labelColor = DomTeamColor( progTeam != TEAM_FREE ? progTeam : localTeam );
		} else if ( standingOn->weapon == 1 ) {
			label = va( "DEFENDING %c  %i%%", letter, (int)( rawProg * 100.0f + 0.5f ) );
			labelColor = colorYellow;
		} else {
			label = va( "ZONE %c SECURED", letter );
			labelColor = DomTeamColor( owner );
		}

		DomCenteredText( 320.0f, 322.0f, label, labelColor, 7, 10 );
		CG_FillRect( 240.0f, 336.0f, 160.0f, 7.0f, barBack );
		if ( barFill > 0.01f ) {
			CG_FillRect( 240.0f, 336.0f, 160.0f * Com_Clamp( 0.0f, 1.0f, barFill ), 7.0f, barColor );
		}
	}
	CG_SetScreenPlacement( placement );
}
