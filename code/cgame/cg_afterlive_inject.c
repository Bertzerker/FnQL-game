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
Anarki's Injection effects, built from the shared AfterLive glow, line and
wave shaders:
  burst    30 poses over 600 ms: needle flash at the chest, a double helix
           of healing motes climbing the body, a ground ring, a green light
  boost    while the speed boost lasts: a fading hoverboard ribbon from the
           last positions, sparks off the board, a soft green body glow
  screen   the injecting player sees a green flash and a tinted edge
*/

#include "cg_local.h"
#include "../game/bg_fnql_ext.h"

#define INJECT_BURST_TIME 600
#define INJECT_BURST_POSES 30
#define INJECT_BURSTS 16
#define INJECT_HISTORY 10
#define INJECT_HISTORY_STEP 30

typedef struct {
	int start, client;
	vec3_t origin;
} injectBurst_t;

typedef struct {
	int until, sampleTime, head, count;
	vec3_t trail[INJECT_HISTORY];
} injectBoost_t;

static const vec4_t injectGreen = { 0.35f, 1.0f, 0.42f, 0.9f };
static const vec4_t injectCore = { 0.85f, 1.0f, 0.8f, 1.0f };
static injectBurst_t bursts[INJECT_BURSTS];
static injectBoost_t boosts[MAX_CLIENTS];
static int selfFlashUntil;

static void InjectSprite( const vec3_t origin, float radius, const vec4_t color ) {
	refEntity_t sprite = { 0 };
	int i;

	if ( color[3] <= 0.004f ) {
		return;
	}
	sprite.reType = RT_SPRITE;
	sprite.customShader = cgs.media.afterliveGlowShader;
	sprite.radius = radius;
	sprite.renderfx = RF_NOSHADOW;
	VectorCopy( origin, sprite.origin );
	for ( i = 0; i < 4; ++i ) {
		sprite.shaderRGBA[i] = 255.0f * Com_Clamp( 0, 1, color[i] );
	}
	trap_R_AddRefEntityToScene( &sprite );
}

static void InjectBeam( const vec3_t start, const vec3_t end, float width, const vec4_t color ) {
	polyVert_t verts[4] = { 0 };
	vec3_t direction, view, side;
	int i, j;

	VectorSubtract( end, start, direction );
	VectorSubtract( cg.refdef.vieworg, start, view );
	CrossProduct( direction, view, side );
	if ( !VectorNormalize( side ) ) {
		return;
	}
	VectorMA( start, -width, side, verts[0].xyz );
	VectorMA( start, width, side, verts[1].xyz );
	VectorMA( end, width, side, verts[2].xyz );
	VectorMA( end, -width, side, verts[3].xyz );
	verts[1].st[0] = verts[2].st[0] = 1;
	verts[2].st[1] = verts[3].st[1] = 1;
	for ( i = 0; i < 4; ++i ) {
		for ( j = 0; j < 4; ++j ) {
			verts[i].modulate[j] = 255.0f * Com_Clamp( 0, 1, color[j] );
		}
	}
	trap_R_AddPolyToScene( cgs.media.afterliveLineShader, 4, verts );
}

static void InjectMote( const vec3_t origin, const vec3_t velocity, float size, int lifetime ) {
	CG_SmokePuff( origin, velocity, size, injectGreen[0], injectGreen[1], injectGreen[2], 0.9f,
		lifetime, cg.time, 0, LEF_PUFF_DONT_SCALE, cgs.media.afterliveGlowShader );
}

static qboolean InjectReady( void ) {
	return cgs.media.afterliveGlowShader && cgs.media.afterliveLineShader;
}

qboolean CG_AfterliveInjectBurst( const entityState_t *es, const vec3_t origin ) {
	injectBurst_t *burst = &bursts[0];
	int i;

	if ( es->generic1 != AFTERLIVE_INJECT_MARKER ) {
		return qfalse;
	}
	if ( es->otherEntityNum >= 0 && es->otherEntityNum < MAX_CLIENTS ) {
		cg.injectionPoseUntil[es->otherEntityNum] = cg.time + 1000;
	}
	if ( !InjectReady() ) {
		return qtrue;
	}
	for ( i = 0; i < INJECT_BURSTS; ++i ) {
		if ( bursts[i].start + INJECT_BURST_TIME <= cg.time ) {
			burst = &bursts[i];
			break;
		}
		if ( bursts[i].start < burst->start ) {
			burst = &bursts[i];
		}
	}
	burst->start = cg.time;
	burst->client = es->otherEntityNum;
	VectorCopy( origin, burst->origin );
	if ( es->otherEntityNum == cg.snap->ps.clientNum ) {
		selfFlashUntil = cg.time + 350;
	}
	trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.n_healthSound );
	// a ring of motes bursting off the needle
	for ( i = 0; i < 14; ++i ) {
		const float a = i * ( 2 * M_PI / 14 );
		vec3_t velocity, start;
		VectorCopy( origin, start );
		start[2] += 18;
		VectorSet( velocity, 110 * cosf( a ), 110 * sinf( a ), 40 + 30 * random() );
		InjectMote( start, velocity, 2.6f, 420 );
	}
	if ( cgs.media.afterliveWaveShader ) {
		localEntity_t *wave = CG_AllocLocalEntity();
		wave->leType = LE_AFTERLIVE_WAVE;
		wave->startTime = cg.time;
		wave->endTime = cg.time + 500;
		wave->lifeRate = 1.0f / 500;
		wave->radius = 70.0f;
		VectorCopy( origin, wave->refEntity.origin );
		wave->refEntity.origin[2] -= 22;
		Vector4Copy( injectGreen, wave->color );
	}
	return qtrue;
}

static void InjectDrawBurst( injectBurst_t *burst ) {
	const int age = cg.time - burst->start;
	const int pose = age * INJECT_BURST_POSES / INJECT_BURST_TIME;
	const float f = pose / (float)( INJECT_BURST_POSES - 1 );
	const centity_t *cent = burst->client >= 0 && burst->client < MAX_CLIENTS ? &cg_entities[burst->client] : NULL;
	vec3_t base, point, previous[2];
	vec4_t color;
	int i, strand;

	if ( pose >= INJECT_BURST_POSES ) {
		return;
	}
	// follow the player, so the helix climbs with a moving Anarki
	VectorCopy( cent && cent->currentValid ? cent->lerpOrigin : burst->origin, base );

	// the needle: a sharp flash at the chest in the first third
	if ( f < 0.33f ) {
		VectorCopy( base, point );
		point[2] += 14;
		Vector4Copy( injectCore, color );
		color[3] = 1.0f - f * 3;
		InjectSprite( point, 6 + 30 * f, color );
	}
	// a double helix of motes climbing from the board to above the head
	for ( strand = 0; strand < 2; ++strand ) {
		VectorCopy( base, previous[strand] );
		previous[strand][2] -= 20;
	}
	for ( i = 1; i <= 10; ++i ) {
		const float t = i / 10.0f;
		const float climb = Com_Clamp( 0, 1, f * 1.6f - t * 0.6f );
		if ( climb <= 0 ) {
			break;
		}
		for ( strand = 0; strand < 2; ++strand ) {
			const float a = t * 4 * M_PI + strand * M_PI + f * 6;
			const float r = 15 * ( 1.0f - 0.4f * t );
			VectorCopy( base, point );
			point[0] += r * cosf( a );
			point[1] += r * sinf( a );
			point[2] += -20 + 70 * t * climb;
			Vector4Copy( injectGreen, color );
			color[3] = 0.8f * ( 1.0f - f );
			InjectBeam( previous[strand], point, 1.2f, color );
			InjectSprite( point, 3.0f, color );
			VectorCopy( point, previous[strand] );
		}
	}
	trap_R_AddLightToScene( base, 180 * ( 1.0f - f ), 0.35f, 1.0f, 0.42f );
}

qboolean CG_AfterliveInjectCommand( const char *cmd ) {
	int client;

	if ( strcmp( cmd, "afterlive_inject" ) ) {
		return qfalse;
	}
	if ( !( CG_FnQLExtensions() & FNQL_EXT_AFTERLIVE ) || trap_Argc() != 3 ) {
		return qtrue;
	}
	client = atoi( CG_Argv( 1 ) );
	if ( client >= 0 && client < MAX_CLIENTS ) {
		boosts[client].until = atoi( CG_Argv( 2 ) );
		boosts[client].count = 0;
	}
	return qtrue;
}

void CG_ResetAfterliveInject( void ) {
	memset( bursts, 0, sizeof( bursts ) );
	memset( boosts, 0, sizeof( boosts ) );
	selfFlashUntil = 0;
}

static void InjectDrawBoost( int client ) {
	injectBoost_t *boost = &boosts[client];
	const centity_t *cent = &cg_entities[client];
	const float fade = Com_Clamp( 0, 1, ( boost->until - cg.time ) / 600.0f );
	vec3_t board, previous;
	vec4_t color;
	int i;

	if ( !cent->currentValid || ( cent->currentState.eFlags & EF_DEAD ) ) {
		return;
	}
	VectorCopy( cent->lerpOrigin, board );
	board[2] -= 20;
	// sample the board position for the ribbon
	if ( cg.time - boost->sampleTime >= INJECT_HISTORY_STEP || !boost->count ) {
		boost->sampleTime = cg.time;
		boost->head = ( boost->head + 1 ) % INJECT_HISTORY;
		VectorCopy( board, boost->trail[boost->head] );
		if ( boost->count < INJECT_HISTORY ) {
			++boost->count;
		}
		if ( ( cg.time / INJECT_HISTORY_STEP ) % 2 ) {
			vec3_t velocity = { crandom() * 30, crandom() * 30, 20 + 30 * random() };
			InjectMote( board, velocity, 1.8f, 300 );
		}
	}
	// the ribbon: thick and bright at the board, thinning to nothing
	VectorCopy( board, previous );
	for ( i = 0; i < boost->count; ++i ) {
		const float t = ( i + 1 ) / (float)INJECT_HISTORY;
		const float *point = boost->trail[( boost->head - i + INJECT_HISTORY ) % INJECT_HISTORY];
		Vector4Copy( injectGreen, color );
		color[3] = 0.75f * ( 1.0f - t ) * fade;
		InjectBeam( previous, point, 6.0f * ( 1.0f - t ) + 0.5f, color );
		VectorCopy( point, previous );
	}
	// a soft glow on the body
	Vector4Copy( injectGreen, color );
	color[3] = 0.25f * fade * ( 0.8f + 0.2f * sinf( cg.time * 0.02f ) );
	InjectSprite( cent->lerpOrigin, 30, color );
}

// Once per frame, after the local entities.
void CG_AddAfterliveInjects( void ) {
	int i;

	if ( !InjectReady() ) {
		return;
	}
	for ( i = 0; i < INJECT_BURSTS; ++i ) {
		if ( bursts[i].start && bursts[i].start + INJECT_BURST_TIME > cg.time ) {
			InjectDrawBurst( &bursts[i] );
		}
	}
	for ( i = 0; i < MAX_CLIENTS; ++i ) {
		if ( boosts[i].until > cg.time
			&& ( i != cg.snap->ps.clientNum || cg.renderingThirdPerson ) ) {
			InjectDrawBoost( i );
		}
	}
}

// 2D: a green flash on injecting and a tinted edge while boosted.
void CG_DrawAfterliveInjectOverlay( void ) {
	const int self = cg.snap->ps.clientNum;
	vec4_t tint = { 0.2f, 0.95f, 0.35f, 0.0f };

	if ( self != cg.clientNum || cg.snap->ps.pm_type != PM_NORMAL ) {
		return;
	}
	if ( selfFlashUntil > cg.time ) {
		tint[3] = 0.32f * ( selfFlashUntil - cg.time ) / 350.0f;
		trap_R_SetColor( tint );
		trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y, cg.refdef.width, cg.refdef.height,
			0, 0, 1, 1, cgs.media.whiteShader );
	}
	if ( boosts[self].until > cg.time ) {
		const float w = cg.refdef.width * 0.04f, h = cg.refdef.height * 0.04f;
		tint[3] = 0.16f * Com_Clamp( 0, 1, ( boosts[self].until - cg.time ) / 600.0f );
		trap_R_SetColor( tint );
		trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y, cg.refdef.width, h, 0, 0, 1, 1, cgs.media.whiteShader );
		trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y + cg.refdef.height - h, cg.refdef.width, h,
			0, 0, 1, 1, cgs.media.whiteShader );
		trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y + h, w, cg.refdef.height - 2 * h, 0, 0, 1, 1, cgs.media.whiteShader );
		trap_R_DrawStretchPic( cg.refdef.x + cg.refdef.width - w, cg.refdef.y + h, w, cg.refdef.height - 2 * h,
			0, 0, 1, 1, cgs.media.whiteShader );
	}
	trap_R_SetColor( NULL );
}
