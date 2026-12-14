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
Death Knight effects. Reference: QC Flame Strike footage at 1:44 of QCP's
"Deathknight buff test": three comet-shaped jets with a white-yellow head and
a long frayed orange tail, low ground flames with sparks, a yellow fireball
with smoke on impact. Detail level follows Sorlag's acid:
  fireball  one tight jet per fireball: head core, small glow and one tongue,
            a short 16-segment comet tail rebuilt from the trajectory every
            frame, sparse embers and smoke.  QC shows exactly three strands;
            wider glows, orbiting tongues and long wavy tails made each ball
            read as several strands and the volley as a wall of fire
            (Gesamttest 26.11.)
  fire      ignition flare, 9 independently animated tongues per patch, glow
            decal, scorch mark, embers and heat smoke; edges burn out first
  impact    30 poses: fireball frames, 6 outward tongues, shock ring, ember
            arcs and a smoke column; the merge blast is 1.6x larger
  burning   flames on legs, torso and head of a burning player
  cast      a short arc of fire where the jets leave the sword
*/

#include "cg_local.h"
#include "../game/bg_fnql_ext.h"

#define Vector4Set( v, a, b, c, d ) ( (v)[0] = (a), (v)[1] = (b), (v)[2] = (c), (v)[3] = (d) )

#define FLAME_FRAMES 16
#define FLAME_IMPACT_FRAMES 30
#define FLAME_IMPACT_TIME 600
#define FLAME_TAIL_SEGMENTS 16
#define FLAME_TAIL_TIME 160
#define FLAME_FX_POOL 48
#define FLAME_TONGUES 9

typedef enum { FLAMEFX_NONE, FLAMEFX_IMPACT, FLAMEFX_MERGE, FLAMEFX_CAST } flameFxType_t;

typedef struct {
	flameFxType_t type;
	int start, seed;
	vec3_t origin, dir, right;
} flameFx_t;

static struct {
	qhandle_t flame[FLAME_FRAMES], explode[FLAME_IMPACT_FRAMES];
	qhandle_t core, glow, streak, ember, smoke, ring, scorch, groundGlow;
	sfxHandle_t burnSound;
	qboolean ready;
} flameMedia;

static flameFx_t flameFx[FLAME_FX_POOL];
static int burnUntil[MAX_CLIENTS];

static float FlameHash( int a, int b ) {
	unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u;
	h = ( h ^ ( h >> 13 ) ) * 1274126177u;
	return (float)( ( h ^ ( h >> 16 ) ) & 0xffff ) / 65535.0f;
}

// Screen-space angle of a direction, so streaks line up with the flight path.
static float FlameScreenAngle( const vec3_t dir ) {
	return RAD2DEG( atan2f( DotProduct( dir, cg.refdef.viewaxis[2] ), -DotProduct( dir, cg.refdef.viewaxis[1] ) ) );
}

// 0 = white-yellow core, 1 = dark red edge
static void FlameColor( float t, float alpha, vec4_t out ) {
	t = Com_Clamp( 0, 1, t );
	Vector4Set( out, 1.0f, 0.95f - 0.70f * t, 0.70f * ( 1.0f - t ) * ( 1.0f - t ), alpha );
}

static void FlameSprite( qhandle_t shader, const vec3_t origin, float radius, float rotation, const vec4_t color ) {
	refEntity_t sprite = { 0 };
	int i;

	if ( color[3] <= 0.004f || radius <= 0.1f ) {
		return;
	}
	sprite.reType = RT_SPRITE;
	sprite.customShader = shader;
	sprite.radius = radius;
	sprite.rotation = rotation;
	sprite.renderfx = RF_NOSHADOW;
	VectorCopy( origin, sprite.origin );
	VectorCopy( origin, sprite.oldorigin );
	for ( i = 0; i < 4; ++i ) {
		sprite.shaderRGBA[i] = 255.0f * Com_Clamp( 0, 1, color[i] );
	}
	trap_R_AddRefEntityToScene( &sprite );
}

static void FlameEmber( const vec3_t origin, const vec3_t velocity, int lifetime, float size, qboolean gravity ) {
	localEntity_t *ember = CG_SmokePuff( origin, velocity, size, 1.0f, 0.55f + 0.35f * random(), 0.22f, 1.0f,
		lifetime, cg.time, 0, LEF_PUFF_DONT_SCALE, flameMedia.ember );
	if ( gravity ) {
		ember->pos.trType = TR_GRAVITY;
	}
}

static void FlameSmoke( const vec3_t origin, const vec3_t velocity, float size, int lifetime, float alpha, int delay ) {
	CG_SmokePuff( origin, velocity, size, 0.18f, 0.15f, 0.13f, alpha, lifetime, cg.time + delay, 0, 0, flameMedia.smoke );
}

static flameFx_t *FlameAllocFx( flameFxType_t type ) {
	int i, slot = 0;

	for ( i = 0; i < FLAME_FX_POOL; ++i ) {
		if ( flameFx[i].type == FLAMEFX_NONE ) {
			slot = i;
			break;
		}
		if ( flameFx[i].start < flameFx[slot].start ) {
			slot = i;
		}
	}
	memset( &flameFx[slot], 0, sizeof( flameFx[slot] ) );
	flameFx[slot].type = type;
	flameFx[slot].start = cg.time;
	flameFx[slot].seed = rand();
	return &flameFx[slot];
}

void CG_RegisterAfterliveFlame( void ) {
	int i;

	for ( i = 0; i < FLAME_FRAMES; ++i ) {
		flameMedia.flame[i] = trap_R_RegisterShader( va( "afterlive/dk/flame_%02i", i ) );
	}
	for ( i = 0; i < FLAME_IMPACT_FRAMES; ++i ) {
		flameMedia.explode[i] = trap_R_RegisterShader( va( "afterlive/dk/explode_%02i", i ) );
	}
	flameMedia.core = trap_R_RegisterShader( "afterlive/dk/core" );
	flameMedia.glow = trap_R_RegisterShader( "afterlive/dk/glow" );
	flameMedia.streak = trap_R_RegisterShader( "afterlive/dk/streak" );
	flameMedia.ember = trap_R_RegisterShader( "afterlive/dk/ember" );
	flameMedia.smoke = trap_R_RegisterShader( "afterlive/dk/smoke" );
	flameMedia.ring = trap_R_RegisterShader( "afterlive/dk/ring" );
	flameMedia.scorch = trap_R_RegisterShader( "afterlive/dk/scorch" );
	flameMedia.groundGlow = trap_R_RegisterShader( "afterlive/dk/groundglow" );
	flameMedia.burnSound = trap_S_RegisterSound( "sound/world/fire1.wav", qfalse );
	flameMedia.ready = flameMedia.flame[0] && flameMedia.core;
	CG_ResetAfterliveFlames();
}

void CG_ResetAfterliveFlames( void ) {
	memset( flameFx, 0, sizeof( flameFx ) );
	memset( burnUntil, 0, sizeof( burnUntil ) );
}

// ----------------------------------------------------------------------------
// fireball: comet head and tail
// ----------------------------------------------------------------------------

static void FlameBall( centity_t *cent ) {
	const entityState_t *state = &cent->currentState;
	const int n = state->number, side = state->time2 - 1;
	const float flicker = 0.85f + 0.15f * sinf( cg.time * 0.045f + n );
	vec3_t dir, across, up, position;
	vec4_t color;
	float angle, speed;
	int i;

	VectorCopy( state->pos.trDelta, dir );
	speed = VectorNormalize( dir );
	if ( speed < 1.0f ) {
		VectorSet( dir, 1, 0, 0 );
	}
	angle = FlameScreenAngle( dir );
	PerpendicularVector( across, dir );
	CrossProduct( dir, across, up );

	// First sight of the centre ball: the sword arc at the launch point.
	if ( cent->miscTime != state->time ) {
		cent->miscTime = state->time;
		cent->afterliveFxTime = cg.time;
		if ( side == 0 ) {
			flameFx_t *fx = FlameAllocFx( FLAMEFX_CAST );
			VectorCopy( state->pos.trBase, fx->origin );
			VectorCopy( dir, fx->dir );
			VectorCopy( across, fx->right );
		}
	}

	// head: small glow, core and one tongue right behind it, on the flight line
	Vector4Set( color, 1.0f, 0.55f, 0.15f, 0.45f );
	FlameSprite( flameMedia.glow, cent->lerpOrigin, 16 * flicker, 0, color );
	Vector4Set( color, 1.0f, 0.97f, 0.85f, 1.0f );
	FlameSprite( flameMedia.core, cent->lerpOrigin, 8 * flicker, cg.time * 0.4f * ( side < 0 ? -1.0f : 1.0f ), color );
	VectorMA( cent->lerpOrigin, -7, dir, position );
	Vector4Set( color, 1.0f, 0.75f, 0.3f, 0.9f );
	FlameSprite( flameMedia.flame[( cg.time / 40 + n ) % FLAME_FRAMES], position, 11, angle - 90, color );
	trap_R_AddLightToScene( cent->lerpOrigin, 110 * flicker, 1.0f, 0.55f, 0.15f );

	// comet tail, rebuilt from the trajectory; it grows out of the sword
	for ( i = 1; i <= FLAME_TAIL_SEGMENTS; ++i ) {
		const float f = (float)i / FLAME_TAIL_SEGMENTS;
		const int t = cg.time - (int)( f * FLAME_TAIL_TIME );
		if ( t < state->pos.trTime ) {
			break;
		}
		BG_EvaluateTrajectory( &state->pos, t, position );
		// a slight flicker only: a wide sway splits the tail into strands
		VectorMA( position, 1.5f * f * sinf( cg.time * 0.02f + i * 1.7f + n ), across, position );
		VectorMA( position, 1.0f * f * cosf( cg.time * 0.017f + i * 2.3f ), up, position );
		position[2] += 3.0f * f * f;	// hot gas rises off the tail
		FlameColor( 0.15f + 0.85f * f, 0.9f * ( 1.0f - f ) + 0.1f, color );
		FlameSprite( flameMedia.streak, position, 11 - 5 * f, angle, color );
		if ( i & 1 ) {
			color[3] = 0.6f * ( 1.0f - f * f );
			FlameSprite( flameMedia.flame[( cg.time / 35 + i * 3 + n ) % FLAME_FRAMES], position, 9 + 5 * f, angle - 90, color );
		}
	}

	// embers and smoke shed at a fixed rate along the path
	{
		int t = cent->afterliveFxTime < state->pos.trTime ? state->pos.trTime : cent->afterliveFxTime;
		for ( t = ( t / 60 + 1 ) * 60; t <= cg.time; t += 60 ) {
			vec3_t velocity;
			BG_EvaluateTrajectory( &state->pos, t, position );
			VectorScale( dir, speed * 0.08f, velocity );
			velocity[0] += crandom() * 25;
			velocity[1] += crandom() * 25;
			velocity[2] += 40 + random() * 60;
			FlameEmber( position, velocity, 400 + rand() % 400, 1.0f + random() * 1.2f, qtrue );
			if ( ( t / 60 ) % 3 == 0 ) {
				VectorSet( velocity, crandom() * 8, crandom() * 8, 30 + random() * 20 );
				FlameSmoke( position, velocity, 26 + random() * 14, 900 + rand() % 400, 0.35f, 0 );
			}
		}
		cent->afterliveFxTime = cg.time;
	}
}

// ----------------------------------------------------------------------------
// ground fire
// ----------------------------------------------------------------------------

static void FlameGround( centity_t *cent ) {
	const entityState_t *state = &cent->currentState;
	const int n = state->number, born = state->time2, dies = state->time;
	vec3_t normal, axisA, axisB, base, position;
	vec4_t color;
	float life, fadeIn, fadeOut, k;
	int i;

	if ( cg.time >= dies || dies <= born ) {
		return;
	}
	if ( !VectorNormalize2( state->origin2, normal ) ) {
		VectorSet( normal, 0, 0, 1 );
	}
	PerpendicularVector( axisA, normal );
	CrossProduct( normal, axisA, axisB );
	VectorCopy( cent->lerpOrigin, base );
	life = (float)( cg.time - born ) / ( dies - born );
	fadeIn = Com_Clamp( 0, 1, ( cg.time - born ) / 150.0f );
	fadeOut = Com_Clamp( 0, 1, ( dies - cg.time ) / 700.0f );
	k = fadeIn * fadeOut;

	// once per patch: a scorch mark that outlives the fire, and an ignition flare
	if ( cent->miscTime != born ) {
		cent->miscTime = born;
		CG_ImpactMark( flameMedia.scorch, base, normal, 360 * FlameHash( n, 1 ), 1, 1, 1, 1, qtrue,
			AFTERLIVE_FIRE_RADIUS * 0.6f, qfalse );
		Vector4Set( color, 1.0f, 0.7f, 0.3f, 0.6f );
		FlameSprite( flameMedia.glow, base, 30, 0, color );
	}
	// glowing ground, this frame only
	CG_ImpactMark( flameMedia.groundGlow, base, normal, 360 * FlameHash( n, 2 ),
		1.0f, 0.45f + 0.1f * sinf( cg.time * 0.01f + n ), 0.12f, 0.6f * k, qfalse,
		AFTERLIVE_FIRE_RADIUS * ( 0.6f + 0.06f * sinf( cg.time * 0.006f + n ) ), qtrue );

	// nine tongues, each with its own place, rate, height and sway; they stay
	// within 0.7 of the burn radius so the three trails stay apart
	for ( i = 0; i < FLAME_TONGUES; ++i ) {
		const float angle = 2 * M_PI * ( i / (float)FLAME_TONGUES + 0.3f * FlameHash( n, 10 + i ) );
		const float radius = ( i ? 0.25f + 0.45f * FlameHash( n, 20 + i ) : 0.0f ) * AFTERLIVE_FIRE_RADIUS;
		const float rate = 18.0f + 10.0f * FlameHash( n, 30 + i );
		const float edge = radius / ( 0.7f * AFTERLIVE_FIRE_RADIUS );
		// edge tongues die first, so a patch shrinks to its centre
		const float alive = Com_Clamp( 0, 1, ( 1.0f - life ) * 3.0f - edge * 0.6f + 0.6f ) * fadeIn;
		const float pulse = 0.8f + 0.2f * sinf( cg.time * ( 0.008f + 0.006f * FlameHash( n, 50 + i ) ) + i );
		const int frame = (int)( ( cg.time - born ) * rate * 0.001f + FlameHash( n, 60 + i ) * FLAME_FRAMES ) % FLAME_FRAMES;
		const float height = ( 14.0f + 10.0f * FlameHash( n, 40 + i ) ) * pulse * alive;

		if ( alive <= 0.02f ) {
			continue;
		}
		VectorMA( base, radius * cosf( angle ), axisA, position );
		VectorMA( position, radius * sinf( angle ), axisB, position );
		position[0] += 2.5f * sinf( cg.time * 0.004f + i * 1.3f );
		position[1] += 2.5f * cosf( cg.time * 0.005f + i * 0.7f );
		VectorMA( position, height * 0.9f, normal, position );
		FlameColor( 0.25f + 0.5f * edge, 0.95f * alive, color );
		FlameSprite( flameMedia.flame[frame], position, height, 0, color );
	}

	// sparks and heat smoke, staggered per patch
	if ( k > 0.3f && ( cg.time + n * 37 ) / 90 != ( cg.oldTime + n * 37 ) / 90 ) {
		const float a = 2 * M_PI * random(), r = AFTERLIVE_FIRE_RADIUS * 0.6f * random();
		vec3_t velocity;
		VectorMA( base, r * cosf( a ), axisA, position );
		VectorMA( position, r * sinf( a ), axisB, position );
		VectorSet( velocity, crandom() * 25, crandom() * 25, 90 + random() * 110 );
		FlameEmber( position, velocity, 700 + rand() % 600, 1.0f + random(), qfalse );
		if ( random() < 0.3f ) {
			VectorSet( velocity, crandom() * 6, crandom() * 6, 35 + random() * 25 );
			position[2] += 20;
			FlameSmoke( position, velocity, 30 + random() * 20, 1200, 0.22f * k, 0 );
		}
	}
	// one light per four patches: a volley lays about 60 patches, and a light
	// on every second one turned the whole corridor into one glare
	if ( !( n & 3 ) ) {
		VectorMA( base, 16, normal, position );
		trap_R_AddLightToScene( position, 90 * k * ( 0.85f + 0.15f * sinf( cg.time * 0.03f + n ) ), 1.0f, 0.45f, 0.1f );
	}
}

qboolean CG_DrawAfterliveFlame( centity_t *cent ) {
	if ( !flameMedia.ready ) {
		return qfalse;
	}
	if ( cent->currentState.generic1 == AFTERLIVE_FLAME_MARKER ) {
		FlameBall( cent );
		if (cg_debugAnim.integer == 4 && cent->currentState.otherEntityNum == cg.clientNum)
			CG_Printf("FlameProjectile %d %d %d\n", cg.time, !cg.renderingThirdPerson, cent->currentState.time2);
		return qtrue;
	}
	if ( cent->currentState.generic1 == AFTERLIVE_FIRE_MARKER ) {
		FlameGround( cent );
		return qtrue;
	}
	return qfalse;
}

// ----------------------------------------------------------------------------
// impact, merge blast and cast
// ----------------------------------------------------------------------------

qboolean CG_AfterliveFlameBurst( int marker, const vec3_t origin, int dirByte ) {
	const qboolean merge = marker == AFTERLIVE_FLAME_BLAST_MARKER;
	const float scale = merge ? 1.6f : 1.0f;
	vec3_t velocity, position;
	flameFx_t *fx;
	int i;

	if ( ( marker != AFTERLIVE_FLAME_MARKER && !merge ) || !flameMedia.ready ) {
		return qfalse;
	}
	fx = FlameAllocFx( merge ? FLAMEFX_MERGE : FLAMEFX_IMPACT );
	VectorCopy( origin, fx->origin );
	ByteToDir( dirByte, fx->dir );
	if ( VectorLengthSquared( fx->dir ) < 0.5f ) {
		VectorSet( fx->dir, 0, 0, 1 );
	}
	PerpendicularVector( fx->right, fx->dir );

	trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.sfx_rockexp );
	CG_ImpactMark( flameMedia.scorch, origin, fx->dir, 360 * random(), 1, 1, 1, 1, qtrue, 40 * scale, qfalse );
	// ember burst on ballistic arcs, biased along the surface normal
	for ( i = 0; i < ( merge ? 40 : 22 ); ++i ) {
		VectorSet( velocity, crandom(), crandom(), crandom() );
		VectorNormalize( velocity );
		VectorMA( velocity, 1.1f, fx->dir, velocity );
		VectorScale( velocity, ( 180 + random() * 280 ) * scale, velocity );
		FlameEmber( origin, velocity, 600 + rand() % 700, 1.4f + random() * 1.6f, qtrue );
	}
	// smoke column
	for ( i = 0; i < 4; ++i ) {
		VectorMA( origin, 8 + i * 10, fx->dir, position );
		VectorSet( velocity, crandom() * 12, crandom() * 12, 40 + i * 12 );
		FlameSmoke( position, velocity, ( 28 + i * 8 ) * scale, 1400 + i * 250, 0.5f, 120 + i * 60 );
	}
	return qtrue;
}

static void FlameDrawImpact( flameFx_t *fx ) {
	const float scale = fx->type == FLAMEFX_MERGE ? 1.6f : 1.0f;
	const int age = cg.time - fx->start;
	const int pose = age * FLAME_IMPACT_FRAMES / FLAME_IMPACT_TIME;
	const float f = (float)age / FLAME_IMPACT_TIME;
	vec3_t centre, position, up;
	vec4_t color;
	int i;

	if ( pose >= FLAME_IMPACT_FRAMES ) {
		fx->type = FLAMEFX_NONE;
		return;
	}
	VectorMA( fx->origin, 18 * scale, fx->dir, centre );
	CrossProduct( fx->dir, fx->right, up );
	// the fireball: 30 poses, growing fast then slowing
	Vector4Set( color, 1, 1, 1, 1.0f - f * f );
	FlameSprite( flameMedia.explode[pose], centre, ( 26 + 46 * sqrtf( f ) ) * scale, ( fx->seed & 255 ) * 1.4f, color );
	// six tongues thrown outward over the hemisphere
	for ( i = 0; i < 6; ++i ) {
		const float a = 2 * M_PI * ( i / 6.0f + 0.1f * FlameHash( fx->seed, i ) );
		const float out = ( 10 + 70 * f ) * scale * ( 0.8f + 0.4f * FlameHash( fx->seed, 10 + i ) );
		VectorMA( fx->origin, out * cosf( a ), fx->right, position );
		VectorMA( position, out * sinf( a ), up, position );
		VectorMA( position, ( 6 + 30 * f ) * scale, fx->dir, position );
		FlameColor( 0.2f + 0.8f * f, 1.0f - f, color );
		FlameSprite( flameMedia.flame[( pose / 2 + i * 3 ) % FLAME_FRAMES], position, ( 18 + 10 * f ) * scale, 0, color );
	}
	// shock ring in the first third
	if ( f < 0.35f ) {
		const float rf = f / 0.35f;
		Vector4Set( color, 1.0f, 0.75f, 0.4f, 0.8f * ( 1.0f - rf ) );
		FlameSprite( flameMedia.ring, centre, ( 20 + 110 * rf ) * scale, 0, color );
	}
	// flash, then cooling to red
	trap_R_AddLightToScene( centre, ( 320 - 220 * f ) * scale, 1.0f, 0.75f - 0.45f * f, 0.3f - 0.25f * f );
}

static void FlameDrawCast( flameFx_t *fx ) {
	const int age = cg.time - fx->start;
	const float f = age / 260.0f;
	vec3_t position, up;
	vec4_t color;
	int i;

	if ( f >= 1.0f ) {
		fx->type = FLAMEFX_NONE;
		return;
	}
	CrossProduct( fx->dir, fx->right, up );
	// an upward-curling arc swept from one side to the other
	for ( i = 0; i < 9; ++i ) {
		const float u = i / 8.0f, sweep = Com_Clamp( 0, 1, f * 2.5f - u ), a = -1.2f + 2.4f * u;
		if ( sweep <= 0 ) {
			continue;
		}
		VectorMA( fx->origin, 26 * sinf( a ), fx->right, position );
		VectorMA( position, 14 * cosf( a ) - 10, up, position );
		FlameColor( 0.1f + 0.7f * f, sweep * ( 1.0f - f ), color );
		FlameSprite( flameMedia.flame[( age / 30 + i * 2 ) % FLAME_FRAMES], position, 12 + 6 * sweep, 0, color );
	}
	trap_R_AddLightToScene( fx->origin, 180 * ( 1.0f - f ), 1.0f, 0.6f, 0.2f );
}

// ----------------------------------------------------------------------------
// burning players
// ----------------------------------------------------------------------------

qboolean CG_AfterliveFlameCommand( const char *cmd ) {
	int clientNum;

	if ( strcmp( cmd, "afterlive_burn" ) ) {
		return qfalse;
	}
	if ( !( CG_FnQLExtensions() & FNQL_EXT_AFTERLIVE ) || trap_Argc() != 3 ) {
		return qtrue;
	}
	clientNum = atoi( CG_Argv( 1 ) );
	if ( clientNum >= 0 && clientNum < MAX_CLIENTS ) {
		burnUntil[clientNum] = atoi( CG_Argv( 2 ) );
	}
	return qtrue;
}

static void FlameDrawBurning( int clientNum ) {
	centity_t *cent = &cg_entities[clientNum];
	vec3_t position;
	vec4_t color;
	int i;

	if ( !cent->currentValid || ( cent->currentState.eFlags & EF_DEAD ) ) {
		return;
	}
	if ( clientNum == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		return;	// no flames in your own face
	}
	// five tongues climbing the body: shins, hips, chest, shoulders
	for ( i = 0; i < 5; ++i ) {
		const float a = cg.time * 0.003f + i * 1.9f + clientNum;
		VectorCopy( cent->lerpOrigin, position );
		position[0] += 9 * cosf( a );
		position[1] += 9 * sinf( a );
		position[2] += -14 + i * 9;
		FlameColor( 0.2f + 0.12f * i, 0.85f, color );
		FlameSprite( flameMedia.flame[( cg.time / 45 + i * 4 + clientNum ) % FLAME_FRAMES], position,
			12 + 2 * sinf( cg.time * 0.02f + i ), 0, color );
	}
	if ( ( cg.time + clientNum * 53 ) / 110 != ( cg.oldTime + clientNum * 53 ) / 110 ) {
		vec3_t velocity;
		VectorCopy( cent->lerpOrigin, position );
		position[2] += crandom() * 18;
		VectorSet( velocity, crandom() * 20, crandom() * 20, 70 + random() * 60 );
		FlameEmber( position, velocity, 600, 1.2f, qfalse );
		VectorSet( velocity, 0, 0, 30 );
		position[2] += 28;
		FlameSmoke( position, velocity, 20, 900, 0.25f, 0 );
	}
	trap_R_AddLightToScene( cent->lerpOrigin, 90, 1.0f, 0.5f, 0.15f );
	if ( flameMedia.burnSound ) {
		trap_S_AddLoopingSound( clientNum, cent->lerpOrigin, vec3_origin, flameMedia.burnSound );
	}
}

// Once per frame, after the local entities.
void CG_AddAfterliveFlames( void ) {
	int i;

	if ( !flameMedia.ready ) {
		return;
	}
	for ( i = 0; i < FLAME_FX_POOL; ++i ) {
		if ( flameFx[i].type == FLAMEFX_IMPACT || flameFx[i].type == FLAMEFX_MERGE ) {
			FlameDrawImpact( &flameFx[i] );
		} else if ( flameFx[i].type == FLAMEFX_CAST ) {
			FlameDrawCast( &flameFx[i] );
		}
	}
	for ( i = 0; i < MAX_CLIENTS; ++i ) {
		if ( burnUntil[i] > cg.time ) {
			FlameDrawBurning( i );
		}
	}
}
