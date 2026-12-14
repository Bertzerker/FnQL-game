/*
===========================================================================
FnQL-game -- clean-room Quake Live compatible game modules.

This file is part of FnQL-game and is free software; you can redistribute
it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

#include "cg_local.h"
#include "../game/bg_fnql_ext.h"

static const vec4_t orbColor = { 0.22f, 0.56f, 1.0f, 0.9f };
static const vec4_t trailColor = { 0.24f, 0.9f, 1.0f, 0.8f };
static const vec4_t acidColor = { 0.64f, 0.94f, 0.12f, 0.85f };

static void AfterliveSprite( qhandle_t shader, const vec3_t position, float radius, const vec4_t color ) {
	refEntity_t sprite = { 0 };
	int i;

	sprite.reType = RT_SPRITE;
	sprite.customShader = shader;
	sprite.radius = radius;
	VectorCopy( position, sprite.origin );
	for ( i = 0; i < 4; ++i ) {
		sprite.shaderRGBA[i] = 255.0f * color[i];
	}
	trap_R_AddRefEntityToScene( &sprite );
}

static void AfterliveBeam( const vec3_t start, const vec3_t end, float width, const vec4_t color ) {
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
	for ( i = 0; i < ARRAY_LEN( verts ); ++i ) {
		for ( j = 0; j < 4; ++j ) {
			verts[i].modulate[j] = 255.0f * color[j];
		}
	}
	trap_R_AddPolyToScene( cgs.media.afterliveLineShader, ARRAY_LEN( verts ), verts );
}

static void AfterliveOrbFlight( const centity_t *cent ) {
	static const vec4_t core = { 0.78f, 0.93f, 1.0f, 1.0f };
	const float time = (cg.time % 60000) * 0.001f;
	const float pulse = sinf( time * 14 );
	const float *origin = cent->lerpOrigin;
	int i;

	AfterliveSprite( cgs.media.afterliveGlowShader, origin, 24 + 4 * pulse, orbColor );
	AfterliveSprite( cgs.media.afterliveGlowShader, origin, AFTERLIVE_ORB_CORE_RADIUS + 2 * pulse, core );
	trap_R_AddLightToScene( origin, 90 + 12 * pulse, 0.22f, 0.48f, 1.0f );
	for ( i = 0; i < 6; ++i ) {
		const float angle = i * 2.4f + time * (i % 2 ? 2 : -2);
		const float z = 0.75f * sinf( angle * 2 + i );
		const float radial = sqrtf( 1 - z * z );
		const float reach = 22 + 7 * sinf( time * 9 + i );
		int seed = cent->currentState.number + i * 251 + (cg.time + 17 * i) / 72;
		vec3_t dir, previous, point, branch;
		int j;

		VectorSet( dir, radial * cosf(angle), radial * sinf(angle), z );
		VectorCopy( origin, previous );
		for ( j = 1; j <= 3; ++j ) {
			VectorMA( origin, reach * j / 3, dir, point );
			point[0] += 3 * Q_crandom( &seed );
			point[2] += 4 * Q_crandom( &seed );
			AfterliveBeam( previous, point, 1.45f - 0.25f * j, j == 1 ? core : orbColor );
			if ( j == 2 && !(i % 2) ) {
				VectorMA( point, 6, dir, branch );
				branch[2] += 6 * Q_crandom( &seed );
				AfterliveBeam( point, branch, 0.55f, core );
			}
			VectorCopy( point, previous );
		}
		AfterliveSprite( cgs.media.afterliveGlowShader, point, 2.7f, core );
	}
}

static void AfterlivePlasmaRibbon( const centity_t *cent ) {
	const entityState_t *state = &cent->currentState;
	const float fade = Com_Clamp( 0, 1, (state->time - cg.time) / 350.0f );
	vec4_t edge = { 0.59f, 0.22f, 1.0f, 0.64f };
	vec4_t filament;
	vec3_t delta, lateral, previous[2], base, point;
	float time = (cg.time % 60000) * 0.001f;
	int i, strand;

	Vector4Copy( trailColor, filament );
	filament[3] *= fade;
	edge[3] *= fade;
	AfterliveSprite( cgs.media.afterliveGlowShader, cent->lerpOrigin, 12, filament );
	if ( !state->time2 || !fade ) {
		return;
	}
	VectorSubtract( cent->lerpOrigin, state->origin2, delta );
	VectorSet( lateral, -delta[1], delta[0], 0 );
	VectorNormalize( lateral );
	VectorCopy( state->origin2, previous[0] );
	VectorCopy( state->origin2, previous[1] );
	for ( i = 1; i <= 5; ++i ) {
		const float t = i / 5.0f;
		const float envelope = sinf( M_PI * t );
		const float angle = time * 10 + t * 6 + state->number;
		VectorMA( state->origin2, t, delta, base );
		for ( strand = 0; strand < 2; ++strand ) {
			float offset = (strand ? -1 : 1) * envelope;
			VectorMA( base, offset * 5 * cosf(angle), lateral, point );
			point[2] += envelope * 3 + offset * 4 * sinf(angle);
			AfterliveBeam( previous[strand], point, strand ? 2.6f : 1.15f, strand ? edge : filament );
			VectorCopy( point, previous[strand] );
		}
	}
	VectorMA( state->origin2, fmodf( time * 2 + state->number * 0.37f, 1 ), delta, point );
	AfterliveSprite( cgs.media.afterliveGlowShader, point, 6, filament );
}

qboolean CG_DrawAfterliveEnergy( const centity_t *cent ) {
	if ( !cgs.media.afterliveGlowShader || !cgs.media.afterliveLineShader ) {
		return qfalse;
	}
	switch ( cent->currentState.generic1 ) {
	case AFTERLIVE_ORB_MARKER:
		AfterliveOrbFlight( cent );
		return qtrue;
	case AFTERLIVE_TRAIL_MARKER:
		AfterlivePlasmaRibbon( cent );
		return qtrue;
	default:
		return qfalse;
	}
}

static void AfterliveSparks( const vec3_t origin, const vec3_t drift, const vec4_t color,
							int seed, int count, float speed, float size, int lifetime, qboolean gravity ) {
	int i, axis;

	for ( i = 0; i < count; ++i ) {
		localEntity_t *particle;
		vec3_t velocity;
		for ( axis = 0; axis < 3; ++axis ) {
			velocity[axis] = drift[axis] + speed * Q_crandom( &seed );
		}
		particle = CG_SmokePuff( origin, velocity, size * (0.45f + Q_random( &seed )),
			color[0], color[1], color[2], color[3], lifetime + (int)(Q_random( &seed ) * 90),
			cg.time, 0, LEF_PUFF_DONT_SCALE, cgs.media.afterliveGlowShader );
		if ( gravity ) {
			particle->pos.trType = TR_GRAVITY;
		}
	}
}

static void AfterliveBurstFilaments( const localEntity_t *wave, float fraction ) {
	const qboolean orb = wave->leType == LE_AFTERLIVE_ORB_WAVE;
	const float pose = Com_Clamp( 0, 29, floorf( fraction * 30 ) ) / 29.0f;
	const float radius = wave->radius * (0.14f + 0.79f * pose);
	const float *origin = wave->refEntity.origin;
	vec4_t color;
	int seed = ((int)origin[0] & 65535) + 31 * ((int)origin[1] & 65535);
	int i;

	Vector4Copy( wave->color, color );
	color[3] *= 1 - pose;
	for ( i = 0; i < (orb ? 12 : 6); ++i ) {
		float angle = (i + Q_random( &seed )) * 2 * M_PI / (orb ? 12 : 6);
		float z = Q_crandom( &seed );
		vec3_t dir, bend, tip, root;
		if ( orb ) {
			// A spherical electrical shell breaks into outward-moving arcs.
			float radial = sqrtf( 1 - z * z );
			VectorSet( dir, radial * cosf(angle), radial * sinf(angle), z );
			VectorMA( origin, radius * (0.75f + 0.2f * pose), dir, root );
			VectorMA( origin, radius, dir, tip );
			VectorMA( root, 4 + 6 * sinf(angle + pose * 12), dir, bend );
			bend[2] += 5 * sinf(angle + pose * 15);
		} else {
			// Narrow, upward jets split away from each detonating trail segment.
			VectorSet( dir, cosf(angle), sinf(angle), 0 );
			VectorMA( origin, radius * 0.30f, dir, root );
			VectorMA( origin, radius * 0.47f, dir, bend );
			bend[2] += (8 + 3 * z) * sinf(M_PI * pose);
			VectorMA( origin, radius * 0.65f, dir, tip );
			tip[2] += (22 + 12 * z) * sinf(M_PI * pose);
		}
		AfterliveBeam( root, bend, 1.5f, color );
		AfterliveBeam( bend, tip, 0.8f, color );
		AfterliveSprite( cgs.media.afterliveGlowShader, tip, 3.5f, color );
	}
}

void CG_AddAfterliveWave( const localEntity_t *wave ) {
	static const float uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
	const float fraction = Com_Clamp( 0, 1, (cg.time - wave->startTime) * wave->lifeRate );
	const float radius = 10.0f + wave->radius * (1.0f - (1.0f - fraction) * (1.0f - fraction));
	polyVert_t verts[4];
	int i, channel;

	for ( i = 0; i < ARRAY_LEN( verts ); ++i ) {
		VectorCopy( wave->refEntity.origin, verts[i].xyz );
		verts[i].xyz[0] += radius * (2.0f * uv[i][0] - 1.0f);
		verts[i].xyz[1] += radius * (2.0f * uv[i][1] - 1.0f);
		verts[i].st[0] = uv[i][0];
		verts[i].st[1] = uv[i][1];
		for ( channel = 0; channel < 3; ++channel ) {
			verts[i].modulate[channel] = 255.0f * wave->color[channel];
		}
		verts[i].modulate[3] = 255.0f * (1.0f - fraction);
	}
	trap_R_AddPolyToScene( cgs.media.afterliveWaveShader, ARRAY_LEN( verts ), verts );
	AfterliveBurstFilaments( wave, fraction );
}

qboolean CG_AfterliveBurst( int marker, const vec3_t origin ) {
	const qboolean orb = marker == AFTERLIVE_ORB_MARKER;
	const float *color = orb ? orbColor : trailColor;
	const vec3_t drift = { 0, 0, 45 };
	localEntity_t *flash, *wave;
	int duration;

	if ( (!orb && marker != AFTERLIVE_TRAIL_MARKER) || !cgs.media.afterliveGlowShader ) {
		return qfalse;
	}
	duration = orb ? 600 : 500;
	if ( cgs.media.afterliveWaveShader ) {
		wave = CG_AllocLocalEntity();
		wave->leType = orb ? LE_AFTERLIVE_ORB_WAVE : LE_AFTERLIVE_WAVE;
		wave->startTime = cg.time;
		wave->endTime = cg.time + duration;
		wave->lifeRate = 1.0f / duration;
		wave->radius = orb ? 92.0f : 63.0f;
		VectorCopy( origin, wave->refEntity.origin );
		Vector4Copy( color, wave->color );
	}
	flash = CG_MakeExplosion( origin, vec3_origin, 0, cgs.media.afterliveGlowShader, 235, qtrue );
	flash->light = orb ? 230.0f : 136.0f;
	VectorSet( flash->lightColor, color[0], color[1], color[2] );
	AfterliveSparks( origin, drift, color, cg.time + (int)origin[0], orb ? 25 : 9,
		orb ? 210.0f : 133.0f, orb ? 4.0f : 3.4f, duration, qtrue );
	trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.sfx_plasmaexp );
	return qtrue;
}

void CG_AfterliveAcidFlight( centity_t *cent ) {
	const entityState_t *state = &cent->currentState;
	vec3_t velocity, drift, position, normal, side;
	int i, seed = state->number + 57 * (cg.time / 29);

	if ( !cgs.media.afterliveGlowShader ) {
		AfterliveSprite( cgs.media.afterliveAcidFlightShader, cent->lerpOrigin, 8.0f, colorWhite );
		return;
	}
	BG_EvaluateTrajectoryDelta( &state->pos, cg.time, velocity );
	if ( !VectorNormalize2( velocity, normal ) ) {
		VectorSet( normal, 1, 0, 0 );
	}
	PerpendicularVector( side, normal );
	for ( i = 0; i < 4; ++i ) {
		VectorMA( cent->lerpOrigin, -5.0f * i, normal, position );
		VectorMA( position, (i + 1) * 2.3f * Q_crandom( &seed ), side, position );
		position[2] += (i + 1) * 2.3f * Q_crandom( &seed );
		AfterliveSprite( cgs.media.afterliveAcidFlightShader, position, 7.0f - 1.05f * i, colorWhite );
	}
	if ( cent->afterliveFxTime <= cg.time || cent->afterliveFxTime > cg.time + 50 ) {
		cent->afterliveFxTime = cg.time + 34;
		VectorScale( velocity, 0.12f, drift );
		AfterliveSparks( cent->lerpOrigin, drift, acidColor, seed, 5, 83.0f, 2.65f, 200, qtrue );
	}
}

// Each site has its own clock and picks a new position after each burst.
static void AfterliveSurfaceBubbles( const entityState_t *state, const vec3_t origin,
		const vec3_t normal, const vec3_t side, const vec3_t tangent, int alpha ) {
	static const int uv[4][2] = { {0,0}, {1,0}, {1,1}, {0,1} };
	const int sites = 9;
	const int age = cg.time > state->time2 ? cg.time - state->time2 : 0;
	int site;

	for ( site = 0; site < sites; ++site ) {
		int seed = (state->time2 & 65535) + 197 * state->number + 3271 * site;
		const int period = 650 + (int)(650 * Q_random( &seed ));
		const int clock = age + (int)(period * Q_random( &seed ));
		const float phase = (clock % period) / (float)period;
		float angle, distance, radius, opacity;
		int frame, i;
		vec3_t center;
		polyVert_t verts[4];

		if ( phase >= 0.8f ) {
			continue;
		}
		seed += 541 * (clock / period);
		angle = 2.0f * M_PI * (site + Q_random( &seed )) / sites;
		distance = (6.0f + 20.0f * Q_random( &seed ));
		radius = (4.8f + 3.8f * Q_random( &seed )) * (0.60f + 0.5f * phase);
		frame = (int)(phase * 20);
		opacity = Com_Clamp( 0, 1, phase * 12 ) * Com_Clamp( 0, 1, (0.8f - phase) * 12 );
		VectorMA( origin, distance * cosf(angle), side, center );
		VectorMA( center, distance * sinf(angle), tangent, center );
		VectorMA( center, 0.12f, normal, center );
		for ( i = 0; i < 4; ++i ) {
			VectorMA( center, radius * (2 * uv[i][0] - 1), side, verts[i].xyz );
			VectorMA( verts[i].xyz, radius * (1 - 2 * uv[i][1]), tangent, verts[i].xyz );
			verts[i].st[0] = ((frame % 4) + uv[i][0]) * 0.25f;
			verts[i].st[1] = ((frame / 4) + uv[i][1]) * 0.25f;
			VectorSet( verts[i].modulate, 246, 255, 246 );
			verts[i].modulate[3] = alpha * opacity;
		}
		trap_R_AddPolyToScene( cgs.media.afterliveAcidBubbleShader, 4, verts );
	}
}

// A half-second impact, sampled in 30 poses. Keep the random trajectories
// stable across poses so the droplets travel continuously from the impact.
static void AfterliveAcidImpact( const entityState_t *state, const vec3_t origin,
		const vec3_t normal, const vec3_t side, const vec3_t tangent ) {
	const int age = cg.time - state->time2;
	int seed = (state->time2 & 65535) + 571 * state->number;
	vec4_t color = { 0.76f, 1.0f, 0.19f, 1.0f };
	vec3_t center;
	float seconds, phase;
	int i, frame;

	if ( age < 0 || age >= 500 || !cgs.media.afterliveGlowShader ) {
		return;
	}
	frame = age * 30 / 500;
	phase = frame / 29.0f;
	seconds = 0.5f * phase;
	VectorMA( origin, 1.8f, normal, center );
	if ( frame < 9 ) {
		color[3] = 0.8f * (1.0f - frame / 9.0f);
		AfterliveSprite( cgs.media.afterliveGlowShader, center, 4.0f + frame, color );
	}
	for ( i = 0; i < 14; ++i ) {
		float angle = (i + Q_random( &seed )) * (2.0f * M_PI / 14);
		float speed = 14.0f + 35.0f * Q_random( &seed );
		float lift = 52.0f + 57.0f * Q_random( &seed );
		float size = 1.3f + 1.6f * Q_random( &seed );
		float height = seconds * (lift - 200.0f * seconds);
		vec3_t radial, tip, root;

		if ( height < 0.0f ) {
			continue;
		}
		VectorScale( side, cosf(angle), radial );
		VectorMA( radial, sinf(angle), tangent, radial );
		VectorMA( center, seconds * speed, radial, root );
		VectorMA( root, height, normal, tip );
		color[3] = 0.85f * (1.0f - phase);
		if ( frame < 11 ) {
			// The liquid crown stretches into filaments before breaking up.
			VectorMA( center, seconds * speed * 0.65f, radial, root );
			VectorMA( root, height * 0.45f, normal, root );
			AfterliveBeam( root, tip, size * (1.0f - frame / 12.0f), color );
		}
		AfterliveSprite( cgs.media.afterliveAcidFlightShader, tip, size * 2.4f, color );
		AfterliveSprite( cgs.media.afterliveGlowShader, tip, size * 0.85f, color );
	}
}

void CG_AfterliveAcidBubbles( centity_t *cent, const vec3_t origin, const vec3_t normal,
		const vec3_t side, const vec3_t tangent, int alpha ) {
	const entityState_t *state = &cent->currentState;
	vec3_t position, drift;
	int i, seed = state->number + 79 * (cg.time / 95);
	AfterliveAcidImpact( state, origin, normal, side, tangent );

	if ( cgs.media.afterliveAcidBubbleShader ) {
		AfterliveSurfaceBubbles( state, origin, normal, side, tangent, alpha );
	}
	if ( !cgs.media.afterliveGlowShader || (state->time && state->time - cg.time < 220)
		|| ( cent->afterliveFxTime > cg.time && cent->afterliveFxTime <= cg.time + 180 ) ) {
		return;
	}
	cent->afterliveFxTime = cg.time + 90 + (int)(Q_random( &seed ) * 60);
	for ( i = 0; i < 3; ++i ) {
		VectorMA( origin, 23.0f * Q_crandom( &seed ), side, position );
		VectorMA( position, 23.0f * Q_crandom( &seed ), tangent, position );
		VectorMA( position, 2.5f, normal, position );
		VectorScale( normal, 60.0f + 50.0f * Q_random( &seed ), drift );
		AfterliveSparks( position, drift, acidColor, seed + 12 * i, 1,
			24.0f, 2.7f, 230, qtrue );
	}
}

qboolean CG_AfterliveServerCommand( const char *cmd ) {
	const qboolean sight = !strcmp( cmd, "afterlive_sight" );
	int i, count, until;
	long timestamp;
	char *end;

	const qboolean barrier = !strcmp( cmd, "afterlive_barrier" );
	const qboolean drill = !strcmp( cmd, "afterlive_drill" );
	if (!strcmp(cmd,"afterlive_dodge_pose")) {
		if ((CG_FnQLExtensions() & FNQL_EXT_AFTERLIVE) && trap_Argc()==4) {
			long slot = strtol(CG_Argv(1),&end,10);
			if (*end || slot<0 || slot>=MAX_CLIENTS) return qtrue;
			timestamp = strtol(CG_Argv(2),&end,10);
			if (*end || timestamp<0 || timestamp>INT_MAX-230) return qtrue;
			long direction = strtol(CG_Argv(3),&end,10);
			if (*end || direction<0 || direction>3) return qtrue;
			cg.clutchDodge[slot].until = (int)timestamp+230;
			cg.clutchDodge[slot].direction = (int)direction;
		}
		return qtrue;
	}
	const qboolean orbThrow = !strcmp(cmd,"afterlive_orb_throw");
    const qboolean orbStrike = !strcmp(cmd,"afterlive_orb_strike");
    const qboolean sightPose = !strcmp(cmd,"afterlive_sight_pose");
    const qboolean ghostReturn = !strcmp(cmd,"afterlive_ghost_return");
    const qboolean grenadeRight=!strcmp(cmd,"afterlive_grenade_right");
    const qboolean grenadePose=grenadeRight || !strcmp(cmd,"afterlive_grenade_left");
    const qboolean flamePose = !strcmp(cmd,"afterlive_flame_pose");
    const qboolean sentryPose = !strcmp(cmd,"afterlive_sentry_pose");
    const qboolean totemPose = !strcmp(cmd,"afterlive_totem_pose");
    const qboolean acidPose = !strcmp(cmd,"afterlive_acid_pose");
    const qboolean rushStrike = !strcmp(cmd,"afterlive_rush_strike");
    const qboolean rushPose = rushStrike || !strcmp(cmd,"afterlive_rush_pose");
    const qboolean trail = !strcmp(cmd,"afterlive_trail_pose"), blast = !strcmp(cmd,"afterlive_trail_blast");
	if ( !strcmp( cmd, "afterlive_grenade_model" ) ) {
		if ( (CG_FnQLExtensions() & FNQL_EXT_AFTERLIVE) && trap_Argc() == 4 ) {
			int entity = BG_FnQLExtParseProtocol( CG_Argv( 1 ) );
			long owner = strtol( CG_Argv( 2 ), &end, 10 );
			if ( entity >= MAX_CLIENTS && entity < ENTITYNUM_WORLD && !*end && owner >= 0 && owner < MAX_CLIENTS ) {
				timestamp = strtol( CG_Argv( 3 ), &end, 10 );
				if ( !*end && timestamp > 0 && timestamp <= INT_MAX ) {
					cg.afterliveGrenadeOwner[entity] = (int)owner;
					cg.afterliveGrenadeUntil[entity] = (int)timestamp;
				}
			}
		}
		return qtrue;
	}
    if ( sentryPose || grenadePose || flamePose || totemPose || ghostReturn || acidPose || trail || blast || rushPose || sightPose || barrier || drill || orbThrow || orbStrike || !strcmp( cmd, "afterlive_dual" ) ) {
		if ( (CG_FnQLExtensions() & FNQL_EXT_AFTERLIVE) && trap_Argc() == 3 ) {
			long slot = strtol( CG_Argv(1), &end, 10 );
			if ( !*end && slot >= 0 && slot < MAX_CLIENTS ) {
				timestamp = strtol( CG_Argv(2), &end, 10 );
				if ( !*end && timestamp >= 0 && timestamp <= INT_MAX ) {
					if (trail || blast) {
                        if (timestamp<=INT_MAX-4000) {
                            if (trail) {
                                cg.trailUntil[slot]=(int)timestamp+4000;
                                cg.trailBlastUntil[slot]=0;
                            } else {
                                cg.trailBlastUntil[slot]=(int)timestamp+600;
                            }
                        }
                    } else if (ghostReturn) {
                        if (timestamp<=INT_MAX-400) cg.ghostPoseUntil[slot]=(int)timestamp+400;
                    } else if (grenadePose) {
                        if (timestamp<=INT_MAX-400) {
                            cg.grenadePoseUntil[slot]=(int)timestamp+400;
                            cg.grenadeRight[slot]=grenadeRight;
                        }
                    } else if (flamePose) {
                        if (timestamp<=INT_MAX-400) cg.flamePoseUntil[slot]=(int)timestamp+400;
                    } else if (sentryPose) {
                        if (timestamp<=INT_MAX-750) cg.sentryPoseUntil[slot]=(int)timestamp+750;
                    } else if (totemPose) {
                        if (timestamp<=INT_MAX-750) cg.totemPoseUntil[slot]=(int)timestamp+750;
                    } else if (acidPose) {
                        if (timestamp<=INT_MAX-750) cg.acidPoseUntil[slot]=(int)timestamp+750;
                    } else if (rushPose) {
                        if (rushStrike) {
                            if (timestamp < cg.rushPoseUntil[slot]) cg.rushStrikeAt[slot]=(int)timestamp;
                        } else if (timestamp<=INT_MAX-AFTERLIVE_RUSH_DURATION) {
                            cg.rushPoseUntil[slot]=(int)timestamp+AFTERLIVE_RUSH_DURATION;
                            cg.rushStrikeAt[slot]=-1;
                        }
                    } else if (sightPose) {
                        if (timestamp<=INT_MAX-800) cg.sightPoseUntil[slot]=(int)timestamp+800;
                    } else if (orbThrow || orbStrike) {
                        if (timestamp <= INT_MAX-500) {
                            cg.orbPoseUntil[slot]=(int)timestamp+500;
                            cg.orbPoseFrame[slot]=orbThrow ? 160 : 176;
                        }
                    } else if ( barrier || drill ) {
						cg.barrierUntil[slot] = barrier ? timestamp : 0;
						cg.drillUntil[slot] = drill ? timestamp : 0;
					} else {
						cg.afterliveDualUntil[slot] = (int)timestamp;
						cg.afterliveLeftShot[slot] = qfalse;
					}
				}
			}
		}
		return qtrue;
	}
	if ( !strcmp( cmd, FNQL_EXT_CMD_HUD ) ) {
		int id = BG_FnQLExtParseProtocol( CG_Argv( 1 ) );
		if ( CG_FnQLExtensions() & FNQL_EXT_HUD ) {
			cg.afterliveHudClass = AL_CLASS_STOCK;
			if ( trap_Argc() == 4 && id > AL_CLASS_STOCK && id < AL_CLASS_COUNT ) {
				timestamp = strtol( CG_Argv( 2 ), &end, 10 );
				if ( !*end && timestamp >= 0 && timestamp <= INT_MAX ) {
					cg.afterliveHudClass = (afterliveClassId_t)id;
					cg.afterliveHudReadyTime = (int)timestamp;
					cg.afterliveHudCharges = BG_FnQLExtParseProtocol( CG_Argv( 3 ) );
				}
			}
		}
		return qtrue;
	}
	if ( !sight && strcmp( cmd, "afterlive_ghost" ) ) {
		return qfalse;
	}
	if ( !(CG_FnQLExtensions() & FNQL_EXT_AFTERLIVE) ) {
		return qtrue;
	}
	timestamp = strtol( CG_Argv( 1 ), &end, 10 );
	until = !*end && timestamp > 0 && timestamp <= INT_MAX ? (int)timestamp : 0;
	if ( !sight ) {
		if ( !until && cg.afterliveGhostUntil ) {
			cg.afterliveGhostEnd = cg.time;
		}
		cg.afterliveGhostUntil = until;
		return qtrue;
	}
	count = (trap_Argc() - 2) / 3;
	cg.afterliveSightUntil = until;
	cg.afterliveSightCount = 0;
	for ( i = 0; i < count && i < AFTERLIVE_SIGHT_MAX_CONTACTS; ++i ) {
		int axis;
		for ( axis = 0; axis < 3; ++axis ) {
			cg.afterliveSightContacts[i][axis] = strtol( CG_Argv( 2 + 3 * i + axis ), NULL, 10 );
		}
		++cg.afterliveSightCount;
	}
	return qtrue;
}

/*
The ability widget: a ring of 38 units with the champion's glyph, its
cooldown or state in the middle and the charges of Keel and Athena on an arc
above it.  Everything is laid out from the centre and one scale, so text and
glyphs stay centred at any size; all glyphs are the same size
(afterlive-hud.pk3, normalised to one fill).  Drawn at cg_abilityX/Y with
cg_abilityScale, cg_abilityAlign and cg_abilityAlpha, or by a custom HUD
through ownerdraw CG_AFTERLIVE_ABILITY.
*/
#ifndef Vector4Set
#define Vector4Set( v, a, b, c, d ) ( (v)[0] = (a), (v)[1] = (b), (v)[2] = (c), (v)[3] = (d) )
#endif

static void AbilityPic( float cx, float cy, float size, qhandle_t shader ) {
	if ( shader ) {
		CG_DrawPic( cx - 0.5f * size, cy - 0.5f * size, size, size, shader );
	}
}

// one line of text centred on (cx, cy)
static void AbilityText( float cx, float cy, const char *text, const float *rgb, float alpha, float charWidth, float charHeight ) {
	vec4_t color;
	const int w = (int)( charWidth + 0.5f ), h = (int)( charHeight + 0.5f );
	if ( w < 1 || h < 1 ) {
		return;
	}
	Vector4Set( color, rgb[0], rgb[1], rgb[2], alpha );
	CG_DrawStringExt( (int)( cx - 0.5f * w * (int)strlen( text ) + 0.5f ), (int)( cy - 0.5f * h + 0.5f ),
		text, color, qtrue, qtrue, w, h, 0 );
}

static void AbilityPips( float cx, float cy, float s, float alpha, int capacity, int charges, float spread, qhandle_t shader ) {
	vec4_t full, spent;
	int i;
	Vector4Set( full, 1, 1, 1, alpha );
	Vector4Set( spent, 0.27f, 0.30f, 0.34f, 0.9f * alpha );
	for ( i = 0; i < capacity; ++i ) {
		const float angle = ( i - ( capacity - 1 ) * 0.5f ) * spread;
		trap_R_SetColor( i < charges ? full : spent );
		AbilityPic( cx + 25 * s * sinf( angle ), cy - 25 * s * cosf( angle ), 10 * s, shader );
	}
}

void CG_DrawAfterliveAbility( float cx, float cy, float s, float alpha ) {
	const afterliveClassId_t id = cg.afterliveHudClass;
	// one size for every state word: six letters fit inside the ring
	const float label = 5 * s, labelHeight = 8 * s;
	vec4_t white;
	int remaining;

	if ( !(CG_FnQLExtensions() & FNQL_EXT_HUD) || id <= AL_CLASS_STOCK || id >= AL_CLASS_COUNT ||
		!cg.snap || cg.snap->ps.clientNum != cg.clientNum || s <= 0 || alpha <= 0 ) {
		return;
	}
	Vector4Set( white, 1, 1, 1, alpha );
	trap_R_SetColor( white );
	AbilityPic( cx, cy, 38 * s, cgs.media.afterliveHudRing );
	if ( id == AL_CLASS_KEEL ) {
		AbilityPips( cx, cy, s, alpha, AFTERLIVE_GRENADE_CAPACITY, cg.afterliveHudCharges, 0.55f, cgs.media.afterliveHudGrenade );
	} else if ( id == AL_CLASS_ATHENA ) {
		AbilityPips( cx, cy, s, alpha, AFTERLIVE_HOOK_CAPACITY, cg.afterliveHudCharges, 0.6f, cgs.media.afterliveHudIcons[id] );
	}
	trap_R_SetColor( white );

	remaining = cg.afterliveHudReadyTime > cg.time ? cg.afterliveHudReadyTime - cg.time : 0;
	if ( id == AL_CLASS_STROGG && cg.afterlivePeekerNum && cg_entities[cg.afterlivePeekerNum].currentState.time ) {
		const entityState_t *drone = &cg_entities[cg.afterlivePeekerNum].currentState;
		const int flightMsec = drone->time - cg.time;
		AbilityText( cx, cy - 5 * s, drone->time2 ? "STRIKE" : "FLIGHT", colorWhite, alpha, label, labelHeight );
		AbilityText( cx, cy + 5 * s, va( "%is", flightMsec > 0 ? 1 + ( flightMsec - 1 ) / 1000 : 0 ),
			colorCyan, alpha, 7 * s, 10 * s );
	} else if ( id == AL_CLASS_CLUTCH && ( cg.barrierUntil[cg.clientNum] > cg.time || cg.drillUntil[cg.clientNum] > cg.time ) ) {
		AbilityText( cx, cy, cg.drillUntil[cg.clientNum] > cg.time ? "DRILL" : "SHIELD", colorCyan, alpha,
			label, labelHeight );
	} else if ( id == AL_CLASS_BJ && cg.afterliveDualUntil[cg.clientNum] > cg.time ) {
		AbilityText( cx, cy, "DUAL", colorYellow, alpha, label, labelHeight );
	} else if ( id == AL_CLASS_SCALEBEARER && remaining > AFTERLIVE_RUSH_COOLDOWN - AFTERLIVE_RUSH_DURATION ) {
		AbilityText( cx, cy, "RUSH", colorYellow, alpha, label, labelHeight );
	} else if ( id == AL_CLASS_ATHENA && cg.afterliveHudCharges > 0 ) {
		AbilityPic( cx, cy, 24 * s, cgs.media.afterliveHudIcons[id] );
	} else if ( remaining || ( id == AL_CLASS_KEEL && cg.afterliveHudCharges < AFTERLIVE_GRENADE_CAPACITY ) ) {
		AbilityText( cx, cy, va( "%i", remaining > 0 ? 1 + ( remaining - 1 ) / 1000 : 0 ), colorWhite, alpha, 10 * s, 14 * s );
	} else {
		AbilityPic( cx, cy, 24 * s, cgs.media.afterliveHudIcons[id] );
	}
	trap_R_SetColor( NULL );
}

void CG_DrawAfterliveHud( void ) {
	int placement, align;
	if ( !cg_drawStatus.integer || !cg_abilityHud.integer ) {
		return;
	}
	if ( cg.afterliveHudClass == AL_CLASS_CLUTCH && (CG_FnQLExtensions() & FNQL_EXT_HUD) &&
		cg.snap && cg.snap->ps.clientNum == cg.clientNum && cgs.media.afterliveHudDash ) {
		int i;
		const float alpha = Com_Clamp( 0, 1, cg_abilityAlpha.value );
		const vec4_t ready = { 1.0f, 0.87f, 0.14f, alpha };
		const vec4_t spent = { 0.26f, 0.25f, 0.20f, alpha * 0.65f };
		placement = CG_SetScreenPlacement( CG_PLACE_CENTER );
		for ( i = 0; i < AFTERLIVE_DASH_CAPACITY; ++i ) {
			float width = 16 - 1.5f * i;
			trap_R_SetColor( i < cg.afterliveHudCharges ? ready : spent );
			CG_DrawPic( 320 - width * 0.5f, 270 + i * 4.8f, width, width * 0.45f, cgs.media.afterliveHudDash );
		}
		trap_R_SetColor( NULL );
		CG_SetScreenPlacement( placement );
	}
	align = cg_abilityAlign.integer;
	if ( align < CG_PLACE_DEFAULT || align > CG_PLACE_RIGHT ) {
		align = CG_PLACE_CENTER;
	}
	placement = CG_SetScreenPlacement( align );
	CG_DrawAfterliveAbility( cg_abilityX.value, cg_abilityY.value,
		Com_Clamp( 0.25f, 4.0f, cg_abilityScale.value ), Com_Clamp( 0, 1, cg_abilityAlpha.value ) );
	CG_SetScreenPlacement( placement );
}

/*
Visor's Recon outlines.  During Recon the server puts every enemy in range into
this client's snapshot (G_AfterliveReconReveals), so they are ordinary
interpolated players here, also behind walls.  Each body part (and the weapon)
gets two extra passes with the stock renderer, no FnQL change:
  sight_mask      depth only, pulled in front of the world with RF_DEPTHHACK
  sight_outlineN  the same part inflated along its normals (deformVertexes),
                  back faces only, also RF_DEPTHHACK: the mask hides it inside
                  the silhouette, so only the rim around the body remains
Both sort late (15.x), after the world, the players and the effects.  Four
hull widths keep the line about the same on screen at any distance.
*/
#define SIGHT_RANGE 900.0f	// RECON_RANGE in g_afterlive_recon.c

qboolean CG_AfterliveSightTarget( int clientNum ) {
	const centity_t *cent;
	const clientInfo_t *ci;
	vec3_t delta;

	if ( cg.afterliveSightUntil <= cg.time || !cg.snap || clientNum < 0 || clientNum >= MAX_CLIENTS
		|| clientNum == cg.snap->ps.clientNum ) {
		return qfalse;
	}
	cent = &cg_entities[clientNum];
	ci = &cgs.clientinfo[clientNum];
	if ( !cent->currentValid || ( cent->currentState.eFlags & EF_DEAD ) || !ci->infoValid
		|| ci->team == TEAM_SPECTATOR ) {
		return qfalse;
	}
	if ( cgs.gametype >= GT_TEAM && ci->team == cg.snap->ps.persistant[PERS_TEAM] ) {
		return qfalse;
	}
	VectorSubtract( cent->lerpOrigin, cg.predictedPlayerState.origin, delta );
	return VectorLengthSquared( delta ) < SIGHT_RANGE * SIGHT_RANGE;
}

void CG_AfterliveSightOutline( const refEntity_t *part, int clientNum ) {
	refEntity_t pass;
	float distance;
	int width;

	if ( !part->hModel || !cgs.media.afterliveSightMask || !CG_AfterliveSightTarget( clientNum ) ) {
		return;
	}
	pass = *part;
	pass.renderfx = ( pass.renderfx & ~( RF_FIRST_PERSON | RF_THIRD_PERSON ) ) | RF_DEPTHHACK | RF_NOSHADOW;
	pass.customSkin = 0;
	pass.customShader = cgs.media.afterliveSightMask;
	trap_R_AddRefEntityToScene( &pass );

	distance = Distance( cg.refdef.vieworg, part->origin );
	width = distance < 300 ? 0 : distance < 550 ? 1 : distance < 800 ? 2 : 3;
	if ( !cgs.media.afterliveSightHull[width] ) {
		return;
	}
	pass.customShader = cgs.media.afterliveSightHull[width];
	pass.shaderRGBA[0] = 255;
	pass.shaderRGBA[1] = 148;
	pass.shaderRGBA[2] = 43;
	pass.shaderRGBA[3] = 242;
	trap_R_AddRefEntityToScene( &pass );
}

// A contact without its player in the snapshot (a server without the snapshot
// hook) still gets the old marker.
static qboolean SightContactOutlined( const vec3_t contact ) {
	int i;
	for ( i = 0; i < MAX_CLIENTS; ++i ) {
		vec3_t delta;
		if ( !CG_AfterliveSightTarget( i ) ) {
			continue;
		}
		VectorSubtract( cg_entities[i].lerpOrigin, contact, delta );
		if ( VectorLengthSquared( delta ) < 96.0f * 96.0f ) {
			return qtrue;
		}
	}
	return qfalse;
}

void CG_DrawAfterliveOverlay( void ) {
    if (cg.afterlivePeekerNum && !cg.peekerBodyView && cgs.media.peekerOptic) {
        const float span=2.f*cg.refdef.height;
        const float du=.5f*cg.refdef.width/span;
        trap_R_SetColor(NULL);
        trap_R_DrawStretchPic(cg.refdef.x,cg.refdef.y,cg.refdef.width,cg.refdef.height,
            .5f-du,.25f,.5f+du,.75f,cgs.media.peekerOptic);
    }
	static const vec4_t sightTint = { 0.07f, 0.33f, 0.92f, 0.23f };
	static const vec4_t contactColor = { 1.0f, 0.58f, 0.17f, 0.95f };
	const int ghostTime = cg.afterliveGhostUntil - cg.time;
	vec4_t ghostTint = { 0.37f, 0.14f, 0.65f, 0.18f };
	int i;

	if ( cg.snap->ps.clientNum != cg.clientNum || cg.snap->ps.pm_type != PM_NORMAL ) {
		return;
	}
	if ( cg.afterliveOrbFlashUntil > cg.time ) {
		const vec4_t flash = { 0.17f, 0.51f, 1.0f, 0.42f * (cg.afterliveOrbFlashUntil - cg.time) / 300.0f };
		trap_R_SetColor( flash );
		trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y, cg.refdef.width, cg.refdef.height,
			0, 0, 1, 1, cgs.media.whiteShader );
		trap_R_SetColor( NULL );
	}
	if ( cg.afterliveSightUntil > cg.time ) {
		trap_R_SetColor( sightTint );
		trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y, cg.refdef.width, cg.refdef.height,
			0, 0, 1, 1, cgs.media.whiteShader );
		trap_R_SetColor( contactColor );
		for ( i = 0; i < cg.afterliveSightCount; ++i ) {
			vec3_t head;
			float x, y, size;
			if ( SightContactOutlined( cg.afterliveSightContacts[i] ) ) {
				continue;
			}
			VectorCopy( cg.afterliveSightContacts[i], head );
			head[2] += 31.0f;
			if ( cgs.media.afterliveSightShader && CG_ProjectWorldMarker( head, 64.0f, 19.0f, &x, &y, &size ) ) {
				trap_R_DrawStretchPic( x, y + size, size, size, 0, 0, 1, 1, cgs.media.afterliveSightShader );
			}
		}
		trap_R_SetColor( NULL );
	}
	if ( ghostTime > 0 || (cg.afterliveGhostEnd && cg.time - cg.afterliveGhostEnd < 280) ) {
		int placement;
		if ( ghostTime <= 0 ) {
			ghostTint[3] *= (280.0f - (cg.time - cg.afterliveGhostEnd)) / 280.0f;
		}
		trap_R_SetColor( ghostTint );
		trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y, cg.refdef.width, cg.refdef.height,
			0, 0, 1, 1, cgs.media.whiteShader );
		trap_R_SetColor( NULL );
		if ( ghostTime > 0 ) {
			placement = CG_SetScreenPlacement( CG_PLACE_CENTER );
			CG_DrawStringExt( 280, 350, "GHOST WALK", colorWhite, qtrue, qtrue, 8, 12, 0 );
			CG_FillRect( 276, 367, 88, 4, colorBlack );
			CG_FillRect( 276, 367, 88 * Com_Clamp( 0, 1, ghostTime / 2500.0f ), 4, colorMagenta );
			CG_SetScreenPlacement( placement );
		}
	}
}

static void ShieldVertex(polyVert_t *v, const vec3_t centre, vec3_t axis[3], float r, float angle) {
    float x=r*cosf(angle), y=r*sinf(angle);
    const float horizontal = 75.0f*x;
    VectorMA(centre,horizontal,axis[1],v->xyz);
    VectorMA(v->xyz,32*y,axis[2],v->xyz);
    VectorMA(v->xyz,7*(1-r*r),axis[0],v->xyz);
    v->st[0]=.5f+horizontal*(.23f/25.0f);
    v->st[1]=.5f+y*.29f;
    v->modulate[0]=v->modulate[1]=v->modulate[2]=255;
    v->modulate[3]=(byte)(215*Com_Clamp(0,1,(1-r)*12));
}

void CG_AddClutchBeams( void ) {
	const vec4_t glow = { 0.12f, 0.62f, 1, 0.8f }, core = { 0.85f, 1, 1, 1 };
	for ( int slot = 0; slot < MAX_CLIENTS; ++slot ) {
		if ( cg.drillBeam[slot].until <= cg.time ) continue;
		vec3_t start;
		VectorCopy( cg.drillBeam[slot].start, start );
		if ( slot == cg.predictedPlayerState.clientNum && !cg.renderingThirdPerson ) {
			VectorMA( cg.refdef.vieworg, 13, cg.refdef.viewaxis[0], start );
			VectorMA( start, -9, cg.refdef.viewaxis[1], start );
			VectorMA( start, -12, cg.refdef.viewaxis[2], start );
		}
		AfterliveBeam( start, cg.drillBeam[slot].end, 1.6f, glow );
		AfterliveBeam( start, cg.drillBeam[slot].end, 0.75f, core );
		AfterliveSprite( cgs.media.afterliveGlowShader, cg.drillBeam[slot].end, 5, glow );
	}
}

void CG_ClutchShield( centity_t *cent ) {
    vec3_t centre, axis[3];
    int slot=cent->currentState.clientNum;
    if (slot<0 || slot>=MAX_CLIENTS || cg.barrierUntil[slot]<=cg.time ||
        (cent->currentState.eFlags & (EF_DEAD|EF_FIRING))) return;
    AnglesToAxis(cent->lerpAngles,axis);
    VectorMA(cent->lerpOrigin,32,axis[0],centre);
    centre[2]+=8;
    for (int slice=0;slice<32;++slice) {
        float a=slice*(2*M_PI/32), b=(slice+1)*(2*M_PI/32);
        const float radii[]={0,.50f,.92f,1};
        for (int ring=0;ring<3;++ring) {
            polyVert_t v[4];
            ShieldVertex(&v[0],centre,axis,radii[ring],a);
            ShieldVertex(&v[1],centre,axis,radii[ring+1],a);
            ShieldVertex(&v[2],centre,axis,radii[ring+1],b);
            ShieldVertex(&v[3],centre,axis,radii[ring],b);
            trap_R_AddPolyToScene(cgs.media.clutchBarrierShader,ring ? 4 : 3,v);
        }
    }
}
