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
Galena's Unholy Totem uses the captured model in flight and when planted.
The shared AfterLive shaders supply the range ring, sparks and burst effects,
and provide the original pillar and spinning core if the model is unavailable.
*/

#include "cg_local.h"

static const vec4_t totemBlood = { 0.85f, 0.08f, 0.12f, 0.9f };
static const vec4_t totemCore = { 1.0f, 0.55f, 0.5f, 1.0f };
static const vec4_t totemEmpowered = { 0.78f, 0.45f, 1.0f, 0.95f };

static void TotemSprite( const vec3_t origin, float radius, const vec4_t color ) {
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

static void TotemBeam( const vec3_t start, const vec3_t end, float width, const vec4_t color ) {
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

static void TotemRing( const vec3_t origin, float radius, const vec4_t color ) {
	static const float uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
	polyVert_t verts[4];
	int i, j;

	if ( !cgs.media.afterliveWaveShader ) {
		return;
	}
	for ( i = 0; i < 4; ++i ) {
		VectorCopy( origin, verts[i].xyz );
		verts[i].xyz[0] += radius * ( 2 * uv[i][0] - 1 );
		verts[i].xyz[1] += radius * ( 2 * uv[i][1] - 1 );
		verts[i].st[0] = uv[i][0];
		verts[i].st[1] = uv[i][1];
		for ( j = 0; j < 4; ++j ) {
			verts[i].modulate[j] = 255.0f * Com_Clamp( 0, 1, color[j] );
		}
	}
	trap_R_AddPolyToScene( cgs.media.afterliveWaveShader, 4, verts );
}

static void TotemSparks( const vec3_t origin, const vec4_t color, int count, float speed, float lift, float size, int life ) {
	int i;
	for ( i = 0; i < count; ++i ) {
		vec3_t velocity = { crandom() * speed, crandom() * speed, lift * ( 0.4f + random() ) };
		localEntity_t *spark = CG_SmokePuff( origin, velocity, size * ( 0.6f + random() * 0.8f ),
			color[0], color[1], color[2], color[3], life + rand() % 200, cg.time, 0, LEF_PUFF_DONT_SCALE,
			cgs.media.afterliveGlowShader );
		spark->pos.trType = TR_GRAVITY;
	}
}

static void TotemModel( const vec3_t origin, float yaw, float spin, float grow, qboolean flying ) {
	refEntity_t entity = { 0 };
	vec3_t angles = { spin, yaw + spin * 0.4f, 0 };
	float scale = flying ? 0.55f : 1.0f;

	entity.reType = RT_MODEL;
	entity.hModel = cgs.media.afterliveTotemModel;
	entity.renderfx = RF_NOSHADOW;
	memset( entity.shaderRGBA, 255, sizeof( entity.shaderRGBA ) );
	AnglesToAxis( angles, entity.axis );
	VectorScale( entity.axis[0], scale, entity.axis[0] );
	VectorScale( entity.axis[1], scale, entity.axis[1] );
	VectorScale( entity.axis[2], scale * grow, entity.axis[2] );
	VectorCopy( origin, entity.origin );
	if ( flying ) {
		// The mesh has its origin at the base. Spin around its midpoint in flight.
		VectorMA( origin, -19.0f, entity.axis[2], entity.origin );
	}
	entity.nonNormalizedAxes = flying || grow < 1.0f;
	VectorCopy( entity.origin, entity.oldorigin );
	trap_R_AddRefEntityToScene( &entity );
}

qboolean CG_DrawAfterliveTotem( centity_t *cent ) {
	const entityState_t *state = &cent->currentState;
	const float time = ( cg.time % 60000 ) * 0.001f;
	const qboolean empowered = state->time2 != 0;
	const float *tint = empowered ? totemEmpowered : totemBlood;
	vec3_t base, top, point, previous;
	vec4_t color;
	float grow, pulse, height;
	int i;

	if ( state->generic1 != AFTERLIVE_TOTEM_MARKER || !cgs.media.afterliveGlowShader || !cgs.media.afterliveLineShader ) {
		return qfalse;
	}
	// The trail follows either representation.
	if ( state->pos.trType != TR_STATIONARY ) {
		if ( cgs.media.afterliveTotemModel ) {
			TotemModel( cent->lerpOrigin, state->angles[YAW], time * 540.0f, 1, qtrue );
		} else {
			for ( i = 0; i < 3; ++i ) {
				const float a = time * 18 + i * 2.094f;
				VectorCopy( cent->lerpOrigin, point );
				point[0] += 6 * cosf( a );
				point[1] += 6 * sinf( a );
				Vector4Copy( totemBlood, color );
				TotemSprite( point, 3.5f, color );
			}
			TotemSprite( cent->lerpOrigin, 9, totemCore );
		}

		if ( cent->afterliveFxTime <= cg.time ) {
			cent->afterliveFxTime = cg.time + 40;
			TotemSparks( cent->lerpOrigin, totemBlood, 1, 20, 20, 2.2f, 300 );
		}
		trap_R_AddLightToScene( cent->lerpOrigin, 80, 0.9f, 0.15f, 0.15f );
		return qtrue;
	}

	// rising while it arms; s.time is the moment it becomes active
	grow = Com_Clamp( 0, 1, 1.0f - ( state->time - cg.time ) / 1000.0f );
	pulse = 0.85f + 0.15f * sinf( time * ( empowered ? 9 : 6 ) + state->number );
	height = 38 * grow;
	VectorCopy( cent->lerpOrigin, base );
	VectorCopy( base, top );
	top[2] += height;

	if ( cgs.media.afterliveTotemModel ) {
		if ( grow > 0 ) {
			TotemModel( base, state->angles[YAW], 0, grow, qfalse );
		}
	} else {
		// pillar: a wide dark body and a bright inner vein
		Vector4Copy( tint, color );
		color[3] = 0.55f * grow;
		TotemBeam( base, top, 5.0f, color );
		Vector4Copy( totemCore, color );
		color[3] = 0.9f * grow * pulse;
		TotemBeam( base, top, 1.4f, color );

		// crowning orb
		Vector4Copy( tint, color );
		color[3] = grow;
		TotemSprite( top, ( empowered ? 16 : 12 ) * pulse * grow, color );
		TotemSprite( top, 5 * grow, totemCore );

		// three runes circling at mid height, each with a short tail
		for ( i = 0; i < 3; ++i ) {
			const float a = time * ( empowered ? 3.2f : 2.2f ) + i * 2.094f;
			VectorCopy( base, point );
			point[0] += 13 * cosf( a );
			point[1] += 13 * sinf( a );
			point[2] += height * ( 0.45f + 0.1f * sinf( time * 4 + i ) );
			VectorCopy( base, previous );
			previous[0] += 13 * cosf( a - 0.5f );
			previous[1] += 13 * sinf( a - 0.5f );
			previous[2] = point[2];
			Vector4Copy( tint, color );
			color[3] = 0.7f * grow;
			TotemBeam( previous, point, 1.0f, color );
			TotemSprite( point, 3.0f, color );
		}
	}

	// the reach, faint on the ground
	if ( grow >= 1.0f ) {
		Vector4Copy( tint, color );
		color[3] = 0.16f + 0.06f * pulse;
		VectorCopy( base, point );
		point[2] += 1.5f;
		TotemRing( point, AFTERLIVE_TOTEM_RADIUS, color );
	}
	trap_R_AddLightToScene( top, ( empowered ? 140 : 100 ) * grow * pulse, tint[0], tint[1], tint[2] );

	// embers drifting off the orb
	if ( grow >= 1.0f && cent->afterliveFxTime <= cg.time ) {
		cent->afterliveFxTime = cg.time + 160 + rand() % 120;
		TotemSparks( top, tint, 1, 10, 40, 2.0f, 600 );
	}
	return qtrue;
}

qboolean CG_AfterliveTotemBurst( const entityState_t *es, const vec3_t origin ) {
	const qboolean empowered = es->time2 != 0;
	const float *tint = empowered ? totemEmpowered : totemBlood;
	vec3_t point;
	int i;

	if ( es->generic1 != AFTERLIVE_TOTEM_BLAST_MARKER && es->generic1 != AFTERLIVE_TOTEM_HEAL_MARKER
		&& es->generic1 != AFTERLIVE_TOTEM_BREAK_MARKER ) {
		return qfalse;
	}
	if ( !cgs.media.afterliveGlowShader ) {
		return qtrue;
	}
	VectorCopy( origin, point );
	point[2] += 24;
	switch ( es->generic1 ) {
	case AFTERLIVE_TOTEM_BLAST_MARKER: {
		localEntity_t *flash = CG_MakeExplosion( point, vec3_origin, 0, cgs.media.afterliveGlowShader, 300, qtrue );
		flash->light = empowered ? 260 : 200;
		VectorSet( flash->lightColor, tint[0], tint[1], tint[2] );
		if ( cgs.media.afterliveWaveShader ) {
			localEntity_t *wave = CG_AllocLocalEntity();
			wave->leType = LE_AFTERLIVE_ORB_WAVE;
			wave->startTime = cg.time;
			wave->endTime = cg.time + 550;
			wave->lifeRate = 1.0f / 550;
			wave->radius = AFTERLIVE_TOTEM_RADIUS;
			VectorCopy( point, wave->refEntity.origin );
			Vector4Copy( tint, wave->color );
		}
		TotemSparks( point, tint, empowered ? 30 : 22, 220, 160, 3.2f, 500 );
		trap_S_StartSound( point, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.sfx_rockexp );
		break;
	}
	case AFTERLIVE_TOTEM_HEAL_MARKER:
		// a spiral of motes climbing out of the totem
		for ( i = 0; i < 16; ++i ) {
			const float a = i * 0.785f;
			vec3_t start, velocity;
			localEntity_t *mote;
			VectorCopy( origin, start );
			start[0] += 12 * cosf( a );
			start[1] += 12 * sinf( a );
			start[2] += 4 + i * 3;
			VectorSet( velocity, -30 * sinf( a ), 30 * cosf( a ), 70 + 5 * i );
			mote = CG_SmokePuff( start, velocity, 2.6f, totemCore[0], totemCore[1], totemCore[2], 0.9f,
				500 + i * 20, cg.time, 0, LEF_PUFF_DONT_SCALE, cgs.media.afterliveGlowShader );
			(void)mote;
		}
		TotemSprite( point, 22, tint );
		trap_S_StartSound( point, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.n_healthSound );
		break;
	default:	// break
		TotemSparks( point, totemBlood, 14, 140, 120, 2.4f, 450 );
		trap_S_StartSound( point, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.sfx_ric2 );
		break;
	}
	return qtrue;
}
