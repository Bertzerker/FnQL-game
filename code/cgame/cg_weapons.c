// Copyright (C) 1999-2000 Id Software, Inc.
//
// cg_weapons.c -- events and effects dealing with weapons
#include "cg_local.h"

/*
==========================
CG_MachineGunEjectBrass
==========================
*/
static void CG_MachineGunEjectBrass( centity_t *cent ) {
	localEntity_t	*le;
	refEntity_t		*re;
	vec3_t			velocity, xvelocity;
	vec3_t			offset, xoffset;
	float			waterScale = 1.0f;
	vec3_t			v[3];

	if ( cg_brassTime.integer <= 0 ) {
		return;
	}

	le = CG_AllocLocalEntity();
	re = &le->refEntity;

	velocity[0] = 0;
	velocity[1] = -50 + 40 * crandom();
	velocity[2] = 100 + 50 * crandom();

	le->leType = LE_FRAGMENT;
	le->startTime = cg.time;
	le->endTime = le->startTime + cg_brassTime.integer + ( cg_brassTime.integer / 4 ) * random();

	le->pos.trType = TR_GRAVITY;
	le->pos.trTime = cg.time - (rand()&15);

	AnglesToAxis( cent->lerpAngles, v );

	offset[0] = 8;
	offset[1] = -4;
	offset[2] = 24;

	xoffset[0] = offset[0] * v[0][0] + offset[1] * v[1][0] + offset[2] * v[2][0];
	xoffset[1] = offset[0] * v[0][1] + offset[1] * v[1][1] + offset[2] * v[2][1];
	xoffset[2] = offset[0] * v[0][2] + offset[1] * v[1][2] + offset[2] * v[2][2];
	VectorAdd( cent->lerpOrigin, xoffset, re->origin );

	VectorCopy( re->origin, le->pos.trBase );

	if ( CG_PointContents( re->origin, -1 ) & CONTENTS_WATER ) {
		waterScale = 0.10f;
	}

	xvelocity[0] = velocity[0] * v[0][0] + velocity[1] * v[1][0] + velocity[2] * v[2][0];
	xvelocity[1] = velocity[0] * v[0][1] + velocity[1] * v[1][1] + velocity[2] * v[2][1];
	xvelocity[2] = velocity[0] * v[0][2] + velocity[1] * v[1][2] + velocity[2] * v[2][2];
	VectorScale( xvelocity, waterScale, le->pos.trDelta );

	AxisCopy( axisDefault, re->axis );
	re->hModel = cgs.media.machinegunBrassModel;

	le->bounceFactor = 0.4 * waterScale;

	le->angles.trType = TR_LINEAR;
	le->angles.trTime = cg.time;
	le->angles.trBase[0] = rand()&31;
	le->angles.trBase[1] = rand()&31;
	le->angles.trBase[2] = rand()&31;
	le->angles.trDelta[0] = 2;
	le->angles.trDelta[1] = 1;
	le->angles.trDelta[2] = 0;

	le->leFlags = LEF_TUMBLE;
	le->leBounceSoundType = LEBS_BRASS;
	le->leMarkType = LEMT_NONE;
}

/*
==========================
CG_ShotgunEjectBrass
==========================
*/
static void CG_ShotgunEjectBrass( centity_t *cent ) {
	localEntity_t	*le;
	refEntity_t		*re;
	vec3_t			velocity, xvelocity;
	vec3_t			offset, xoffset;
	vec3_t			v[3];
	int				i;

	if ( cg_brassTime.integer <= 0 ) {
		return;
	}

	for ( i = 0; i < 2; i++ ) {
		float	waterScale = 1.0f;

		le = CG_AllocLocalEntity();
		re = &le->refEntity;

		velocity[0] = 60 + 60 * crandom();
		if ( i == 0 ) {
			velocity[1] = 40 + 10 * crandom();
		} else {
			velocity[1] = -40 + 10 * crandom();
		}
		velocity[2] = 100 + 50 * crandom();

		le->leType = LE_FRAGMENT;
		le->startTime = cg.time;
		le->endTime = le->startTime + cg_brassTime.integer*3 + cg_brassTime.integer * random();

		le->pos.trType = TR_GRAVITY;
		le->pos.trTime = cg.time;

		AnglesToAxis( cent->lerpAngles, v );

		offset[0] = 8;
		offset[1] = 0;
		offset[2] = 24;

		xoffset[0] = offset[0] * v[0][0] + offset[1] * v[1][0] + offset[2] * v[2][0];
		xoffset[1] = offset[0] * v[0][1] + offset[1] * v[1][1] + offset[2] * v[2][1];
		xoffset[2] = offset[0] * v[0][2] + offset[1] * v[1][2] + offset[2] * v[2][2];
		VectorAdd( cent->lerpOrigin, xoffset, re->origin );
		int slot = cent->currentState.clientNum;
		if (cgs.qcMode && slot >= 0 && slot < MAX_CLIENTS) {
			int hand = cg.afterliveDualUntil[slot] > cg.time && cg.afterliveLeftShot[slot];
			int age = cg.time - cg.shotgunEjection[slot][hand].time;
			if (cg.shotgunEjection[slot][hand].weapon == cent->currentState.weapon && age >= 0 && age < 100)
				VectorCopy(cg.shotgunEjection[slot][hand].ports[i], re->origin);
		}
		VectorCopy( re->origin, le->pos.trBase );
		if ( CG_PointContents( re->origin, -1 ) & CONTENTS_WATER ) {
			waterScale = 0.10f;
		}

		xvelocity[0] = velocity[0] * v[0][0] + velocity[1] * v[1][0] + velocity[2] * v[2][0];
		xvelocity[1] = velocity[0] * v[0][1] + velocity[1] * v[1][1] + velocity[2] * v[2][1];
		xvelocity[2] = velocity[0] * v[0][2] + velocity[1] * v[1][2] + velocity[2] * v[2][2];
		VectorScale( xvelocity, waterScale, le->pos.trDelta );

		AxisCopy( axisDefault, re->axis );
		re->hModel = cgs.media.shotgunBrassModel;
		le->bounceFactor = 0.3f;

		le->angles.trType = TR_LINEAR;
		le->angles.trTime = cg.time;
		le->angles.trBase[0] = rand()&31;
		le->angles.trBase[1] = rand()&31;
		le->angles.trBase[2] = rand()&31;
		le->angles.trDelta[0] = 1;
		le->angles.trDelta[1] = 0.5;
		le->angles.trDelta[2] = 0;

		le->leFlags = LEF_TUMBLE;
		le->leBounceSoundType = LEBS_BRASS;
		le->leMarkType = LEMT_NONE;
		// QC modes: the shell becomes a physics prop that tumbles and comes to rest
		if ( cgs.qcMode && CG_AfterLiveShellProp( re->hModel, re->origin, le->pos.trDelta, le->endTime - cg.time ) ) {
			le->endTime = cg.time;
		}
	}
}


#ifdef MISSIONPACK
/*
==========================
CG_NailgunEjectBrass
==========================
*/
static void CG_NailgunEjectBrass( centity_t *cent ) {
	localEntity_t	*smoke;
	vec3_t			origin;
	vec3_t			v[3];
	vec3_t			offset;
	vec3_t			xoffset;
	vec3_t			up;

	AnglesToAxis( cent->lerpAngles, v );

	offset[0] = 0;
	offset[1] = -12;
	offset[2] = 24;

	xoffset[0] = offset[0] * v[0][0] + offset[1] * v[1][0] + offset[2] * v[2][0];
	xoffset[1] = offset[0] * v[0][1] + offset[1] * v[1][1] + offset[2] * v[2][1];
	xoffset[2] = offset[0] * v[0][2] + offset[1] * v[1][2] + offset[2] * v[2][2];
	VectorAdd( cent->lerpOrigin, xoffset, origin );

	VectorSet( up, 0, 0, 64 );

	smoke = CG_SmokePuff( origin, up, 32, 1, 1, 1, 0.33f, 700, cg.time, 0, 0, cgs.media.smokePuffShader );
	// use the optimized local entity add
	smoke->leType = LE_SCALE_FADE;
}
#endif


/*
==========================
CG_RailTrail
==========================
*/
/* Retail CG_RailTrail 0x1004f7b0. Observed:
 * - The start moves from the event's muzzle point: another shooter's beam
 *   5 along the view's left axis and 4 down its up axis; the viewer's own
 *   beam in first person by (cg_gunX + 4) forward, 0.75 cg_gunY left and
 *   (cg_gunZ - 4 + fov adjustment) up, the adjustment being
 *   (cg_fov - 90) * -0.2 above 90; in third person 5.5 to the right and up
 *   by the model's muzzle height (1 for bitterman, major, orbb, razor, sarge,
 *   slash, visor and xaero; -4 ranger; -8 uriel; else -3.5).
 * - A core beam (RT_RAIL_CORE, radius 256) fades for cg_railTrailTime in
 *   color1 * 0.75, or the forced team/enemy colour.
 * - cg_railStyle 1 adds rings (RT_RAIL_RINGS, railDisc) in color2 * 0.75 or
 *   the forced colour; style 2 instead spirals railDisc sprites from 4 below
 *   the start, every 5 units after the first 20, as Quake III's rail did. */
void CG_RailTrail( const clientInfo_t *ci, const vec3_t start, const vec3_t end ) {
	static const char *const highMuzzle[] = { "bitterman", "major", "orbb", "razor", "sarge", "slash", "visor", "xaero" };
	vec3_t axis[36], move, move2, vec, temp, origin;
	float  len, forced[3];
	byte   forcedBytes[3];
	int    i, j, skip, shooter;
	qboolean isForced;
	localEntity_t *le;
	refEntity_t   *re;

	#define RADIUS   4
	#define ROTATION 1
	#define SPACING  5

	shooter = (int)( ci - cgs.clientinfo );
	VectorCopy( start, origin );
	if ( shooter != cg.predictedPlayerState.clientNum ) {
		VectorMA( origin, 5, cg.refdef.viewaxis[1], origin );
		VectorMA( origin, -4, cg.refdef.viewaxis[2], origin );
	} else if ( !cg.renderingThirdPerson ) {
		const float fovAdjust = cg_fov.integer > 90 ? ( cg_fov.integer - 90 ) * -0.2f : 0.0f;
		VectorMA( origin, cg_gun_x.value + 4, cg.refdef.viewaxis[0], origin );
		VectorMA( origin, 0.75f * cg_gun_y.value, cg.refdef.viewaxis[1], origin );
		VectorMA( origin, fovAdjust + cg_gun_z.value - 4, cg.refdef.viewaxis[2], origin );
	} else {
		float up = -3.5f;
		for ( i = 0; i < (int)ARRAY_LEN( highMuzzle ); i++ ) {
			if ( !Q_stricmp( ci->modelName, highMuzzle[i] ) ) up = 1;
		}
		if ( !Q_stricmp( ci->modelName, "ranger" ) ) up = -4;
		else if ( !Q_stricmp( ci->modelName, "uriel" ) ) up = -8;
		VectorMA( origin, -5.5f, cg.refdef.viewaxis[1], origin );
		VectorMA( origin, up, cg.refdef.viewaxis[2], origin );
	}

	isForced = CG_ForcedRailColor( ci, forced, forcedBytes );

	le = CG_AllocLocalEntity();
	re = &le->refEntity;
	le->leType = LE_FADE_RGB;
	le->startTime = cg.time;
	le->endTime = (int)( cg.time + cg_railTrailTime.value );
	le->lifeRate = 1.0 / (le->endTime - le->startTime);
	if ( intShaderTime )
		re->u.intShaderTime = cg.time;
	else
		re->u.shaderTime = cg.time / 1000.0f;
	re->reType = RT_RAIL_CORE;
	re->customShader = cgs.media.railCoreShader;
	re->radius = 256;
	VectorCopy( origin, re->origin );
	VectorCopy( end, re->oldorigin );
	for ( i = 0; i < 3; i++ ) le->color[i] = isForced ? forced[i] : ci->color1[i] * 0.75f;
	le->color[3] = 1.0f;
	AxisClear( re->axis );

	if ( cg_railStyle.integer != 2 ) {
		le = CG_AllocLocalEntity();
		re = &le->refEntity;
		le->leType = LE_FADE_RGB;
		le->startTime = cg.time;
		le->endTime = (int)( cg.time + cg_railTrailTime.value );
		le->lifeRate = 1.0 / (le->endTime - le->startTime);
		if ( intShaderTime )
			re->u.intShaderTime = cg.time;
		else
			re->u.shaderTime = cg.time / 1000.0f;
		re->reType = RT_RAIL_RINGS;
		re->customShader = cgs.media.railRingsShader;
		VectorCopy( origin, re->origin );
		VectorCopy( end, re->oldorigin );
		for ( i = 0; i < 3; i++ ) le->color[i] = isForced ? forced[i] : ci->color2[i] * 0.75f;
		le->color[3] = 1.0f;
		AxisClear( re->axis );
		return;
	}

	VectorCopy( origin, move );
	move[2] -= 4;
	VectorSubtract( end, move, vec );
	len = VectorNormalize( vec );
	PerpendicularVector( temp, vec );
	for ( i = 0 ; i < 36; i++ ) {
		RotatePointAroundVector( axis[i], vec, temp, i * 10 );
	}
	VectorMA( move, 20, vec, move );
	VectorScale( vec, SPACING, vec );

	skip = -1;
	j = 18;
	for ( i = 0; i < len; i += SPACING ) {
		if ( i != skip ) {
			skip = i + SPACING;
			le = CG_AllocLocalEntity();
			re = &le->refEntity;
			le->leFlags = LEF_PUFF_DONT_SCALE;
			le->leType = LE_MOVE_SCALE_FADE;
			le->startTime = cg.time;
			le->endTime = cg.time + (i>>1) + 600;
			le->lifeRate = 1.0 / (le->endTime - le->startTime);
			if ( intShaderTime )
				re->u.intShaderTime = cg.time;
			else
				re->u.shaderTime = cg.time / 1000.0f;
			re->reType = RT_SPRITE;
			re->radius = 1.1f;
			re->customShader = cgs.media.railRingsShader;
			if ( isForced ) {
				re->shaderRGBA[0] = forcedBytes[0];
				re->shaderRGBA[1] = forcedBytes[1];
				re->shaderRGBA[2] = forcedBytes[2];
			} else {
				re->shaderRGBA[0] = ci->color2[0] * 255;
				re->shaderRGBA[1] = ci->color2[1] * 255;
				re->shaderRGBA[2] = ci->color2[2] * 255;
			}
			re->shaderRGBA[3] = 255;
			le->color[0] = isForced ? forced[0] : ci->color2[0] * 0.75f;
			le->color[1] = isForced ? forced[1] : ci->color2[1] * 0.75f;
			le->color[2] = isForced ? forced[2] : ci->color2[2] * 0.75f;
			le->color[3] = 1.0f;
			le->pos.trType = TR_LINEAR;
			le->pos.trTime = cg.time;
			VectorCopy( move, move2 );
			VectorMA( move2, RADIUS , axis[j], move2 );
			VectorCopy( move2, le->pos.trBase );
			le->pos.trDelta[0] = axis[j][0]*6;
			le->pos.trDelta[1] = axis[j][1]*6;
			le->pos.trDelta[2] = axis[j][2]*6;
		}
		VectorAdd( move, vec, move );
		j = j + ROTATION < 36 ? j + ROTATION : (j + ROTATION) % 36;
	}
}


/*
==========================
CG_RocketTrail
==========================
*/
static void CG_GrenadeTrail( centity_t *ent, const weaponInfo_t *wi );

static void CG_RocketTrail( centity_t *ent, const weaponInfo_t *wi ) {
	int		step;
	vec3_t	origin, lastPos;
	int		t;
	int		startTime, contents;
	int		lastContents;
	entityState_t	*es;
	vec3_t	up;
	localEntity_t	*smoke;
	float	radius;

	if ( cg_noProjectileTrail.integer ) {
		return;
	}

	up[0] = 0;
	up[1] = 0;
	up[2] = 0;

	step = 50;

	es = &ent->currentState;
	startTime = ent->trailTime;
	t = step * ( (startTime + step) / step );

	BG_EvaluateTrajectory( &es->pos, cg.time, origin );
	contents = CG_PointContents( origin, -1 );

	// if object (e.g. grenade) is stationary, don't toss up smoke
	if ( es->pos.trType == TR_STATIONARY ) {
		ent->trailTime = cg.time;
		return;
	}

	BG_EvaluateTrajectory( &es->pos, ent->trailTime, lastPos );
	lastContents = CG_PointContents( lastPos, -1 );

	ent->trailTime = cg.time;

	if ( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
		if ( contents & lastContents & CONTENTS_WATER ) {
			CG_BubbleTrail( lastPos, origin, 8 );
		}
		return;
	}

	// retail 0x1005023e: the rocket's and the grenade's smoke take their
	// radius from cg_smokeRadius_RL and cg_smokeRadius_GL, and zero is none
	radius = wi->trailRadius;
	if ( wi->missileTrailFunc == CG_RocketTrail ) {
		radius = cg_smokeRadius_RL.value;
	} else if ( wi->missileTrailFunc == CG_GrenadeTrail ) {
		radius = cg_smokeRadius_GL.value;
	}
	if ( radius == 0.0f ) {
		return;
	}

	for ( ; t <= ent->trailTime ; t += step ) {
		BG_EvaluateTrajectory( &es->pos, t, lastPos );

		smoke = CG_SmokePuff( lastPos, up,
					  radius,
					  1.0f, 1.0f, 1.0f, 0.33f,
					  wi->wiTrailTime, 
					  t,
					  0,
					  0, 
					  cgs.media.smokePuffShader );
		// use the optimized local entity add
		smoke->leType = LE_SCALE_FADE;
	}

}

#ifdef MISSIONPACK
/*
==========================
CG_NailTrail
==========================
*/
static void CG_NailTrail( centity_t *ent, const weaponInfo_t *wi ) {
	int		step;
	vec3_t	origin, lastPos;
	int		t;
	int		startTime, contents;
	int		lastContents;
	entityState_t	*es;
	vec3_t	up;
	localEntity_t	*smoke;

	// retail 0x10050367: cg_smokeRadius_NG is the nail smoke's radius, and
	// zero is no trail at all
	if ( cg_noProjectileTrail.integer || cg_smokeRadius_NG.value == 0.0f ) {
		return;
	}

	up[0] = 0;
	up[1] = 0;
	up[2] = 0;

	step = 50;

	es = &ent->currentState;
	startTime = ent->trailTime;
	t = step * ( (startTime + step) / step );

	BG_EvaluateTrajectory( &es->pos, cg.time, origin );
	contents = CG_PointContents( origin, -1 );

	// if object (e.g. grenade) is stationary, don't toss up smoke
	if ( es->pos.trType == TR_STATIONARY ) {
		ent->trailTime = cg.time;
		return;
	}

	BG_EvaluateTrajectory( &es->pos, ent->trailTime, lastPos );
	lastContents = CG_PointContents( lastPos, -1 );

	ent->trailTime = cg.time;

	if ( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
		if ( contents & lastContents & CONTENTS_WATER ) {
			CG_BubbleTrail( lastPos, origin, 8 );
		}
		return;
	}

	for ( ; t <= ent->trailTime ; t += step ) {
		BG_EvaluateTrajectory( &es->pos, t, lastPos );

		smoke = CG_SmokePuff( lastPos, up,
					  cg_smokeRadius_NG.value,
					  1, 1, 1, 0.33f,
					  wi->wiTrailTime, 
					  t,
					  0,
					  0, 
					  cgs.media.nailPuffShader );
		// use the optimized local entity add
		smoke->leType = LE_SCALE_FADE;
	}

}
#endif

/*
==========================
CG_PlasmaTrail
==========================
*/
static void CG_PlasmaTrail( centity_t *cent, const weaponInfo_t *wi ) {
	localEntity_t	*le;
	refEntity_t		*re;
	entityState_t	*es;
	vec3_t			velocity, xvelocity, origin;
	vec3_t			offset, xoffset;
	vec3_t			v[3];

	float	waterScale = 1.0f;

	// retail 0x10050500: the sprite trail is cg_plasmaStyle 2
	if ( cg_noProjectileTrail.integer || cg_plasmaStyle.integer != 2 ) {
		return;
	}

	es = &cent->currentState;

	BG_EvaluateTrajectory( &es->pos, cg.time, origin );

	le = CG_AllocLocalEntity();
	re = &le->refEntity;

	velocity[0] = 60 - 120 * crandom();
	velocity[1] = 40 - 80 * crandom();
	velocity[2] = 100 - 200 * crandom();

	le->leType = LE_MOVE_SCALE_FADE;
	le->leFlags = LEF_TUMBLE;
	le->leBounceSoundType = LEBS_NONE;
	le->leMarkType = LEMT_NONE;

	le->startTime = cg.time;
	le->endTime = le->startTime + 600;

	le->pos.trType = TR_GRAVITY;
	le->pos.trTime = cg.time;

	AnglesToAxis( cent->lerpAngles, v );

	offset[0] = 2;
	offset[1] = 2;
	offset[2] = 2;

	xoffset[0] = offset[0] * v[0][0] + offset[1] * v[1][0] + offset[2] * v[2][0];
	xoffset[1] = offset[0] * v[0][1] + offset[1] * v[1][1] + offset[2] * v[2][1];
	xoffset[2] = offset[0] * v[0][2] + offset[1] * v[1][2] + offset[2] * v[2][2];

	VectorAdd( origin, xoffset, re->origin );
	VectorCopy( re->origin, le->pos.trBase );

	if ( CG_PointContents( re->origin, -1 ) & CONTENTS_WATER ) {
		waterScale = 0.10f;
	}

	xvelocity[0] = velocity[0] * v[0][0] + velocity[1] * v[1][0] + velocity[2] * v[2][0];
	xvelocity[1] = velocity[0] * v[0][1] + velocity[1] * v[1][1] + velocity[2] * v[2][1];
	xvelocity[2] = velocity[0] * v[0][2] + velocity[1] * v[1][2] + velocity[2] * v[2][2];
	VectorScale( xvelocity, waterScale, le->pos.trDelta );

	AxisCopy( axisDefault, re->axis );
	
	if ( intShaderTime )
		re->u.intShaderTime = cg.time;
	else
		re->u.shaderTime = cg.time / 1000.0f;

    re->reType = RT_SPRITE;
    re->radius = 0.25f;
	re->customShader = cgs.media.railRingsShader;
	le->bounceFactor = 0.3f;

    re->shaderRGBA[0] = wi->flashDlightColor[0] * 63;
    re->shaderRGBA[1] = wi->flashDlightColor[1] * 63;
    re->shaderRGBA[2] = wi->flashDlightColor[2] * 63;
    re->shaderRGBA[3] = 63;

    le->color[0] = wi->flashDlightColor[0] * 0.2;
    le->color[1] = wi->flashDlightColor[1] * 0.2;
    le->color[2] = wi->flashDlightColor[2] * 0.2;
    le->color[3] = 0.25f;

	le->angles.trType = TR_LINEAR;
	le->angles.trTime = cg.time;
	le->angles.trBase[0] = rand()&31;
	le->angles.trBase[1] = rand()&31;
	le->angles.trBase[2] = rand()&31;
	le->angles.trDelta[0] = 1;
	le->angles.trDelta[1] = 0.5;
	le->angles.trDelta[2] = 0;
}


/*
==========================
CG_GrappleTrail
==========================
*/
void CG_GrappleTrail( centity_t *ent, const weaponInfo_t *wi ) {
	vec3_t	origin;
	entityState_t	*es;
	vec3_t			forward, up;
	refEntity_t		beam;

	es = &ent->currentState;

	BG_EvaluateTrajectory( &es->pos, cg.time, origin );
	ent->trailTime = cg.time;

	memset( &beam, 0, sizeof( beam ) );

	AngleVectors( cg_entities[ es->otherEntityNum ].lerpAngles, forward, NULL, up );
	VectorCopy ( cg_entities[ es->otherEntityNum ].pe.muzzleOrigin, beam.origin );
	VectorCopy( origin, beam.oldorigin );

	if (Distance( beam.origin, beam.oldorigin ) < 64 )
		return; // Don't draw if close

	beam.reType = RT_LIGHTNING;
	beam.customShader = cgs.media.lightningShader;

	AxisClear( beam.axis );
	beam.shaderRGBA[0] = 0xff;
	beam.shaderRGBA[1] = 0xff;
	beam.shaderRGBA[2] = 0xff;
	beam.shaderRGBA[3] = 0xff;
	trap_R_AddRefEntityToScene( &beam );
}

/*
==========================
CG_GrenadeTrail
==========================
*/
static void CG_GrenadeTrail( centity_t *ent, const weaponInfo_t *wi ) {
	CG_RocketTrail( ent, wi );
}


/*
=================
CG_LightningBoltShader

Retail 0x10051f11: cg_lightningStyle 2..5 selects lightningBolt2..5, any
other value the first style.
=================
*/
qhandle_t CG_LightningBoltShader( void ) {
	int style = cg_lightningStyle.integer;
	qhandle_t shader = style >= 2 && style <= 5 ? cgs.media.lightningBolts[style - 1] : cgs.media.lightningBolts[0];
	return shader ? shader : cgs.media.lightningShader;
}

static void CG_LoadPickupFit( weaponInfo_t *wi, const char *model ) {
	char path[MAX_QPATH], data[128];
	fileHandle_t file = FS_INVALID_HANDLE;
	int length;

	wi->pickupScale = 1.0f;
	VectorClear( wi->pickupOffset );
	COM_StripExtension( model, path, sizeof(path) );
	Q_strcat( path, sizeof(path), "_pickup.cfg" );
	length = trap_FS_FOpenFile( path, &file, FS_READ );
	if ( file == FS_INVALID_HANDLE ) {
		return;
	}
	if ( length > 0 && length < (int)sizeof(data) ) {
		trap_FS_Read( data, length, file );
		data[length] = '\0';
		CG_ParsePickupFit( data, &wi->pickupScale, wi->pickupOffset );
	}
	trap_FS_FCloseFile( file );
}

/*
Weapon variants (Esc > Weapon Variants) load models/weapons/qc/<slug>.  They
are used where QC models belong: the QC modes, and the older AfterLive class
games (g_afterliveClasses).  The stock Quake Live modes keep the stock models.

In the QC modes every QC weapon has its own slot (bg_public.h).  The menu
offers the Shotgun under the Super Shotgun, the Nailgun under the Super
Nailgun and the Tri-bolt under the Rocket Launcher; such a choice goes to
the weapon of its family.
*/
enum {
	VC_GAUNTLET, VC_MACHINEGUN, VC_SHOTGUN, VC_ROCKET, VC_LIGHTNING, VC_RAILGUN,
	VC_NAILGUN, VC_HMG, VC_SG, VC_NG, VC_TRIBOLT, VC_COUNT
};
static const struct { const char *name, *initial; } variantCvarDefs[VC_COUNT] = {
	{ "al_weapon_gauntlet", "gau" }, { "al_weapon_machinegun", "mg" },
	{ "al_weapon_shotgun", "ssg" }, { "al_weapon_rocket", "rl" },
	{ "al_weapon_lightning", "lg" }, { "al_weapon_railgun", "rg" },
	{ "al_weapon_nailgun", "sng" }, { "al_weapon_hmg", "hmg" },
	{ "al_weapon_sg", "sg" }, { "al_weapon_ng", "ng" }, { "al_weapon_tribolt", "tb" }
};
static vmCvar_t variantCvars[VC_COUNT];

typedef struct {
	int cvar;
	const char *initial, *family, *alternate;
	int shared;		// a menu slot whose choice may belong to this weapon, or -1
} weaponVariantSlot_t;

static const weaponVariantSlot_t legacySlots[WP_NUM_WEAPONS] = {
	[WP_GAUNTLET] = { VC_GAUNTLET, "gau", "gau", NULL, -1 },
	[WP_MACHINEGUN] = { VC_MACHINEGUN, "mg", "mg", NULL, -1 },
	[WP_SHOTGUN] = { VC_SHOTGUN, "ssg", "ssg", "sg", -1 },
	[WP_ROCKET_LAUNCHER] = { VC_ROCKET, "rl", "rl", "tb", -1 },
	[WP_LIGHTNING] = { VC_LIGHTNING, "lg", "lg", NULL, -1 },
	[WP_RAILGUN] = { VC_RAILGUN, "rg", "rg", NULL, -1 },
	[WP_NAILGUN] = { VC_NAILGUN, "sng", "sng", "ng", -1 },
	[WP_HEAVY_MACHINEGUN] = { VC_HMG, "hmg", "hmg", NULL, -1 }
};
static const weaponVariantSlot_t qcSlots[WP_NUM_WEAPONS] = {
	[WP_GAUNTLET] = { VC_GAUNTLET, "gau", "gau", NULL, -1 },
	[WP_MACHINEGUN] = { VC_MACHINEGUN, "mg", "mg", NULL, -1 },
	[WP_HEAVY_MACHINEGUN] = { VC_HMG, "hmg", "hmg", NULL, -1 },
	[WP_BFG] = { VC_SG, "sg", "sg", NULL, VC_SHOTGUN },
	[WP_SHOTGUN] = { VC_SHOTGUN, "ssg", "ssg", NULL, -1 },
	[WP_NAILGUN] = { VC_NG, "ng", "ng", NULL, VC_NAILGUN },
	[WP_PLASMAGUN] = { VC_NAILGUN, "sng", "sng", NULL, -1 },
	[WP_GRENADE_LAUNCHER] = { VC_TRIBOLT, "tb", "tb", NULL, VC_ROCKET },
	[WP_ROCKET_LAUNCHER] = { VC_ROCKET, "rl", "rl", NULL, -1 },
	[WP_LIGHTNING] = { VC_LIGHTNING, "lg", "lg", NULL, -1 },
	[WP_RAILGUN] = { VC_RAILGUN, "rg", "rg", NULL, -1 }
};
static qboolean variantsRegistered;

void CG_RegisterWeaponVariants( void ) {
	char game[MAX_QPATH];
	trap_Cvar_VariableStringBuffer( "fs_game", game, sizeof(game) );
	variantsRegistered = !Q_stricmp( game, "afterlive" );
	/* The weapon skins (al_weapon_*) are out of the build until they are
	   reworked: the cvars stay unregistered, so every slot loads its own QC
	   weapon (slot->initial) and an old al_weapon_* setting is ignored. */
}

static const weaponVariantSlot_t *CG_VariantSlot( int weapon ) {
	const weaponVariantSlot_t *table = cgs.qcMode ? qcSlots : legacySlots;
	if ( !variantsRegistered || !cgs.qcActive || weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS ) return NULL;
	return table[weapon].family ? &table[weapon] : NULL;
}

static qboolean CG_VariantFamily( const char *slug, const char *family ) {
	size_t n;
	if ( !family ) return qfalse;
	n = strlen( family );
	return !strncmp( slug, family, n ) && (slug[n] == '_' || !slug[n]);
}

/* The slug for a weapon; *own is set when it is the weapon's own menu choice. */
static const char *CG_VariantChoice( const weaponVariantSlot_t *slot, qboolean *own ) {
	const char *value = variantCvars[slot->cvar].string;
	*own = qfalse;
	if ( CG_VariantFamily( value, slot->family ) || CG_VariantFamily( value, slot->alternate ) ) {
		*own = qtrue;
		return value;
	}
	if ( slot->shared >= 0 && CG_VariantFamily( variantCvars[slot->shared].string, slot->family ) ) {
		return variantCvars[slot->shared].string;
	}
	return slot->initial;
}

static unsigned CG_ReadLE32( const byte *p ) {
	return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

static void CG_LoadWeaponIQMAnims( weaponInfo_t *wi, const char *path ) {
	byte buf[4096];
	fileHandle_t file = FS_INVALID_HANDLE;
	int length, readLen;
	unsigned numText, ofsText, numAnims, ofsAnims, i;

	wi->hasWeaponAnims = qfalse;
	memset( &wi->animKick, 0, sizeof( wi->animKick ) );
	memset( &wi->animIdle, 0, sizeof( wi->animIdle ) );
	memset( &wi->animReady, 0, sizeof( wi->animReady ) );
	memset( &wi->animFire, 0, sizeof( wi->animFire ) );
	memset( &wi->animSpin, 0, sizeof( wi->animSpin ) );

	length = trap_FS_FOpenFile( path, &file, FS_READ );
	if ( file == FS_INVALID_HANDLE ) {
		return;
	}
	if ( length < 124 ) {
		trap_FS_FCloseFile( file );
		return;
	}
	readLen = length < (int)sizeof( buf ) ? length : (int)sizeof( buf );
	trap_FS_Read( buf, readLen, file );
	trap_FS_FCloseFile( file );

	if ( memcmp( buf, "INTERQUAKEMODEL", 15 ) != 0 || CG_ReadLE32( buf + 16 ) != 2 ) {
		return;
	}
	numText = CG_ReadLE32( buf + 28 );
	ofsText = CG_ReadLE32( buf + 32 );
	numAnims = CG_ReadLE32( buf + 84 );
	if ( numAnims == 0 ) {
		return;
	}
	ofsAnims = CG_ReadLE32( buf + 88 );
	if ( ofsText < 124 || ofsText > (unsigned)readLen || numText > (unsigned)readLen - ofsText ) {
		return;
	}
	if ( ofsAnims < 124 || ofsAnims > (unsigned)readLen || numAnims > ( (unsigned)readLen - ofsAnims ) / 20 ) {
		return;
	}

	for ( i = 0; i < numAnims; ++i ) {
		const byte *a = buf + ofsAnims + i * 20;
		unsigned nameOff = CG_ReadLE32( a + 0 );
		unsigned first = CG_ReadLE32( a + 4 );
		unsigned count = CG_ReadLE32( a + 8 );
		unsigned flags = CG_ReadLE32( a + 16 );
		float fps;
		const char *name;
		if ( nameOff >= numText ) {
			continue;
		}
		name = (const char *)( buf + ofsText + nameOff );
		if ( !memchr( name, '\0', numText - nameOff ) ) {
			continue;
		}
		memcpy( &fps, a + 12, sizeof( fps ) );
		unsigned totalFrames = CG_ReadLE32( buf + 92 );
		if ( !count || first >= totalFrames || count > totalFrames - first ||
		     totalFrames > 0x7fffffffU || !(fps > 0.0f && fps <= 1000.0f) ) continue;
		if ( !Q_stricmp( name, "idle" ) ) {
			wi->animIdle.firstFrame = (int)first;
			wi->animIdle.numFrames = (int)count;
			wi->animIdle.fps = fps;
			wi->animIdle.flags = (int)flags;
		} else if ( !Q_stricmp( name, "ready" ) ) {
			wi->animReady.firstFrame = first;
			wi->animReady.numFrames = count;
			wi->animReady.fps = fps;
		} else if ( !Q_stricmp( name, "fire" ) ) {
			wi->animFire.firstFrame = (int)first;
			wi->animFire.numFrames = (int)count;
			wi->animFire.fps = fps;
			wi->animFire.flags = (int)flags;
			wi->hasWeaponAnims = qtrue;
		} else if ( !Q_stricmp( name, "kick" ) ) {
            wi->animKick.firstFrame = (int)first;
            wi->animKick.numFrames = (int)count;
            wi->animKick.fps = fps;
            wi->animKick.flags = (int)flags;
        } else if ( !Q_stricmp( name, "spin" ) ) {
			wi->animSpin.firstFrame = (int)first;
			wi->animSpin.numFrames = (int)count;
			wi->animSpin.fps = fps;
			wi->animSpin.flags = (int)flags;
		}
	}
    // The original MG, HMG, SG and LG contain just the authored kick.
    if ( !wi->hasWeaponAnims && wi->animKick.numFrames > 1 ) {
        wi->animFire = wi->animKick;
        wi->animIdle = wi->animKick;
        wi->animIdle.numFrames = 1;
        wi->hasWeaponAnims = qtrue;
    }
}

// Frame 218 of each equipped weapon bank starts its baked hand IK. Both
// presentations use the same muzzle event and the IQM's authored sample rate.
void CG_ApplyGripKick( refEntity_t *torso, centity_t *cent ) {
    int weapon = cent->currentState.weapon;
    int pose = torso->frame % 256;
    if (weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS || (cent->currentState.eFlags & EF_DEAD)) return;
    CG_RegisterWeapon( weapon );
    const weaponInfo_t *wi = &cg_weapons[weapon];
    int elapsed = cg.time - cent->muzzleFlashTime;
    int bank = CG_QCGripBank(weapon);
    const clientInfo_t *ci = &cgs.clientinfo[cent->currentState.clientNum];
    int ticks = wi->qcDefaultWeapon && bank >= 0 && bank < ARRAY_LEN(ci->qcGripTicks) ? ci->qcGripTicks[bank] : 0;
    int samples = ticks ? (ticks < 38 ? ticks : 38) : wi->animKick.numFrames;
    float fps = ticks ? 30.0f*(samples-1)/(ticks-1) : wi->animKick.fps;
    qboolean continuous = ticks && (weapon == WP_GAUNTLET || weapon == WP_LIGHTNING);
    playerEntity_t *pe = &cent->pe;
    if (!continuous || (pose != 155 && pose != 156 && (pose < 134 || pose > 145)))
        pe->gripHeldWeapon = 0;
    if (!wi->qcGripModel || samples < 2 || samples > 38 ||
        (pose != 155 && (pose < 134 || pose > 139) && !(continuous && (pose == 156 || (pose >= 140 && pose <= 145))))) return;
    int first = (torso->frame / 256)*256 + 218;
    float phase;
    if (continuous) {
        int since = cg.time - pe->gripHeldSeen;
        if (cent->currentState.eFlags & EF_FIRING) {
            if (pe->gripHeldWeapon != weapon || since < 0 || since > 120) pe->gripHeldStart = cg.time;
            pe->gripHeldWeapon = weapon;
            pe->gripHeldSeen = cg.time;
        } else if (pe->gripHeldWeapon != weapon || since < 0 || since >= 100) {
            pe->gripHeldWeapon = 0;
            return;
        }
        elapsed = pe->gripHeldSeen - pe->gripHeldStart;
        phase = fmodf(elapsed*.001f*fps, (float)(samples-1));
        if (!(cent->currentState.eFlags & EF_FIRING)) {
            torso->oldframe = first + (int)(phase+.5f);
            torso->backlerp = 1.0f - since*.01f;
            return;
        }
        if (elapsed < 80) {
            torso->oldframe = torso->frame;
            torso->frame = first + (int)(phase+.5f);
            torso->backlerp = 1.0f - elapsed/80.0f;
            return;
        }
    } else {
        if (cent->muzzleFlashTime <= 0 || elapsed < 0) return;
        phase = elapsed*.001f*fps;
        if (phase >= samples-1) return;
    }
    int step = (int)phase;
    torso->oldframe = first + step;
    torso->frame = torso->oldframe + 1;
    torso->backlerp = 1.0f - (phase - step);
    if (cg_debugAnim.integer >= 3)
        CG_Printf("GripKick slot=%d ms=%d key=%d lerp=%.3f\n",weapon,elapsed,step,torso->backlerp);
}

static qboolean CG_LoadVariantModels( weaponInfo_t *wi, const char *slug, const weaponVariantSlot_t *slot, char *model ) {
	qhandle_t body = 0, hand, flash;
	const char *p;
	wi->hasWeaponAnims = qfalse;
	memset( &wi->animKick, 0, sizeof( wi->animKick ) );
	memset( &wi->animIdle, 0, sizeof( wi->animIdle ) );
	memset( &wi->animFire, 0, sizeof( wi->animFire ) );
	memset( &wi->animSpin, 0, sizeof( wi->animSpin ) );
	if ( !CG_VariantFamily(slug, slot->family) && !CG_VariantFamily(slug, slot->alternate) ) return qfalse;
	if ( strlen(slug) + sizeof("models/weapons/qc//w_pickup.cfg") > MAX_QPATH ) return qfalse;
	for ( p = slug; *p; ++p ) {
		if ( (*p < 'a' || *p > 'z') && (*p < '0' || *p > '9') && *p != '_' ) return qfalse;
	}
	Com_sprintf( model, MAX_QPATH, "models/weapons/qc/%s/w.iqm", slug );
	if ( trap_FS_FOpenFile( model, NULL, FS_READ ) > 0 ) {
		body = trap_R_RegisterModel( model );
	}
	if ( body ) {
		CG_LoadWeaponIQMAnims( wi, model );
		if ( strcmp(slug, slot->initial) ) wi->animKick.numFrames = 0;
		if ( wi->hasWeaponAnims && !strcmp(slug, "gau") ) {
			const char *right = "models/weapons/qc/gau/anarki.iqm", *left = "models/weapons/qc/gau/bj_left.iqm";
			if (trap_FS_FOpenFile(right, NULL, FS_READ) > 0) wi->wornCuffIQM = trap_R_RegisterModel(right);
			if (trap_FS_FOpenFile(left, NULL, FS_READ) > 0) wi->leftCuffIQM = trap_R_RegisterModel(left);
		}
	} else {
		Com_sprintf( model, MAX_QPATH, "models/weapons/qc/%s/w.md3", slug );
		body = trap_R_RegisterModel( model );
	}
	if ( !body ) return qfalse;
	hand = trap_R_RegisterModel( va("models/weapons/qc/%s/w_hand.md3", slug) );
	flash = trap_R_RegisterModel( va("models/weapons/qc/%s/w_flash.md3", slug) );
	if ( !hand || !flash ) return qfalse;
	wi->weaponModel = body;
	wi->qcDefaultWeapon = !strcmp(slug, slot->initial);
	wi->handsModel = hand;
	wi->flashModel = flash;
	wi->barrelModel = 0; // QC models include the barrel in the body.
	return qtrue;
}

static void CG_RefreshWeaponModels( weaponInfo_t *wi, int weaponNum ) {
	const gitem_t *item = wi->item;
	const char *model = item->world_model[0];
	char variant[MAX_QPATH], stem[MAX_QPATH];
	vec3_t mins, maxs;
	int i;
	const weaponVariantSlot_t *slot = CG_VariantSlot( weaponNum );
	qboolean loaded = qfalse, own;
	wi->qcDefaultWeapon = qfalse;
	if ( slot ) {
		const char *choice = CG_VariantChoice( slot, &own );
		loaded = CG_LoadVariantModels( wi, choice, slot, variant );
		if ( !loaded && strcmp(choice, slot->initial) ) {
			CG_Printf( "Unavailable weapon variant %s. Using %s.\n", choice, slot->initial );
			if ( own ) trap_Cvar_Set( variantCvarDefs[slot->cvar].name, slot->initial );
			loaded = CG_LoadVariantModels( wi, slot->initial, slot, variant );
		}
	}
	if ( loaded ) {
		model = variant;
	} else {
		COM_StripExtension( model, stem, sizeof(stem) );
		wi->weaponModel = trap_R_RegisterModel( model );
		wi->flashModel = trap_R_RegisterModel( va("%s_flash.md3", stem) );
		wi->barrelModel = trap_R_RegisterModel( va("%s_barrel.md3", stem) );
		wi->handsModel = trap_R_RegisterModel( va("%s_hand.md3", stem) );
		if ( !wi->handsModel ) wi->handsModel = trap_R_RegisterModel( "models/weapons2/shotgun/shotgun_hand.md3" );
	}
	wi->qcGripModel = loaded;
	// Map and dropped QC items have a centred world mesh. A player's variant
	// still controls the models attached to their hands in both camera views.
	if ( cgs.qcMode && qcSlots[weaponNum].family ) {
		itemInfo_t *visual = &cg_items[item - bg_itemlist];
		const char *family = qcSlots[weaponNum].family;
		const char *rip = va( "models/pickups/qcrip/%s.iqm", family );
		qhandle_t pickup = 0;
		if ( trap_FS_FOpenFile( rip, NULL, FS_READ ) > 0 ) {
			pickup = trap_R_RegisterModel( rip );
			if ( pickup ) visual->qcPedestal = trap_R_RegisterModel( "models/pickups/qcrip/base.iqm" );
		}
		if ( !pickup && loaded ) pickup = trap_R_RegisterModel( va( "models/pickups/qc/weapons/%s.md3", family ) );
		if ( pickup ) {
			cg_items[item - bg_itemlist].models[0] = pickup;
			VectorClear( wi->weaponMidpoint );
			VectorClear( wi->pickupOffset );
			wi->pickupScale = 1.0f;
			return;
		}
	}
	cg_items[item - bg_itemlist].models[0] = wi->weaponModel;
	trap_R_ModelBounds( wi->weaponModel, mins, maxs );
	for ( i = 0; i < 3; i++ ) wi->weaponMidpoint[i] = mins[i] + 0.5f * (maxs[i] - mins[i]);
	CG_LoadPickupFit( wi, model );
}

/* The grip bank of the Rigify IQM champions for the weapon in hand. */
int CG_QCGripBank( int weapon ) {
    if (cgs.qcMode) {
        switch (weapon) {
        case WP_RAILGUN: return 1;
        case WP_GAUNTLET: return 2;
        case WP_HEAVY_MACHINEGUN: return 3;
        case WP_BFG: return 4;
        case WP_SHOTGUN: return 5;
        case WP_NAILGUN: return 6;
        case WP_PLASMAGUN: return 7;
        case WP_GRENADE_LAUNCHER: return 8;
        case WP_ROCKET_LAUNCHER: return 9;
        case WP_LIGHTNING: return 10;
        default: return 0;
        }
    }
    switch (weapon) {
    case WP_RAILGUN: return 1;
    case WP_GAUNTLET: return 2;
    case WP_HEAVY_MACHINEGUN: return 3;
    case WP_SHOTGUN: return CG_VariantFamily(variantCvars[VC_SHOTGUN].string,"sg") ? 4 : 5;
    case WP_NAILGUN: return CG_VariantFamily(variantCvars[VC_NAILGUN].string,"ng") ? 6 : 7;
    case WP_ROCKET_LAUNCHER: return CG_VariantFamily(variantCvars[VC_ROCKET].string,"tb") ? 8 : 9;
    case WP_LIGHTNING: return 10;
    default: return 0;
    }
}

void CG_UpdateWeaponVariants( void ) {
	// weapon skins are out of the build (CG_RegisterWeaponVariants): the
	// models never change after registration
}

/*
The QC arsenal on the reused slots: the WP_BFG slot is the Shotgun, the
plasma gun fires the Super Nailgun's nails.
*/
static void CG_QCShellModel( void ) {
	qhandle_t shell = trap_R_RegisterModel( "models/weapons/qc/ssg/shell_rip.iqm" );
	if ( !shell ) shell = trap_R_RegisterModel( "models/weapons/qc/ssg/shell.iqm" );
	if ( shell ) {
		cgs.media.shotgunBrassModel = shell;
	}
}

static const char *CG_QCWeaponIconName( int weaponNum ) {
	switch ( weaponNum ) {
	case WP_GAUNTLET:         return "icons/iconw_qc_gauntlet";
	case WP_MACHINEGUN:       return "icons/iconw_qc_machinegun";
	case WP_HEAVY_MACHINEGUN: return "icons/iconw_qc_hmg";
	case WP_SHOTGUN:          return "icons/iconw_qc_ssg";
	case WP_BFG:              return "icons/iconw_qc_shotgun";
	case WP_PLASMAGUN:        return "icons/iconw_qc_sng";
	case WP_NAILGUN:          return "icons/iconw_qc_ng";
	case WP_GRENADE_LAUNCHER: return "icons/iconw_qc_tribolt";
	case WP_ROCKET_LAUNCHER:  return "icons/iconw_qc_rocket";
	case WP_LIGHTNING:        return "icons/iconw_qc_lightning";
	case WP_RAILGUN:          return "icons/iconw_qc_railgun";
	default:                  return NULL;
	}
}

static void CG_QCWeaponEffects( int weaponNum, weaponInfo_t *wi ) {
	const char *qcIcon;
	if ( !cgs.qcMode ) return;
	if ( weaponNum == WP_NAILGUN || weaponNum == WP_PLASMAGUN ) {
		wi->qcNailModel = trap_R_RegisterModel( "models/weapons/qc/sng/nail.iqm" );
	}
	qcIcon = CG_QCWeaponIconName( weaponNum );
	if ( qcIcon ) {
		qhandle_t icon = trap_R_RegisterShader( qcIcon );
		if ( icon ) {
			wi->weaponIcon = icon;
			wi->ammoIcon = icon;
		}
	}
	switch ( weaponNum ) {
	case WP_SHOTGUN:
		CG_QCShellModel();
		break;
	case WP_ROCKET_LAUNCHER: {
		// the rocket from the weapon model, nose along +X like any missile
		qhandle_t rocket = trap_R_RegisterModel( "models/weapons/qc/rl/rocket.iqm" );
		if ( rocket ) {
			wi->missileModel = rocket;
		}
		break;
	}
	case WP_BFG:
		CG_QCShellModel();
		wi->readySound = 0;
		wi->missileModel = 0;
		wi->missileSound = 0;
		wi->missileDlight = 0;
		MAKERGB( wi->flashDlightColor, 1, 1, 0 );
		wi->flashSound[0] = trap_S_RegisterSound( "sound/weapons/shotgun/sshotf1b.wav", qfalse );
		wi->ejectBrassFunc = CG_ShotgunEjectBrass;
		break;
	case WP_PLASMAGUN:
		wi->missileModel = trap_R_RegisterModel( "models/weaphits/nail.md3" );
		wi->missileTrailFunc = CG_NailTrail;
		wi->missileSound = 0;
		wi->missileDlight = 0;
		wi->trailRadius = 16;
		wi->wiTrailTime = 250;
		MAKERGB( wi->flashDlightColor, 1, 0.75f, 0 );
		wi->flashSound[0] = trap_S_RegisterSound( "sound/weapons/nailgun/wnalfire.wav", qfalse );
		break;
	case WP_NAILGUN:
		break;
	case WP_GRENADE_LAUNCHER: {
		// Tri-bolt: the bolt from the weapon model, nose along +X like any missile
		qhandle_t bolt = trap_R_RegisterModel( "models/weapons/qc/tb/bolt.iqm" );
		if ( bolt ) {
			wi->missileModel = bolt;
		}
		break;
	}
	default:
		break;
	}
}

// Sprites reconstructed at the recording's 30 Hz. Radius is in game units.
typedef struct {
	const char *name;
	int frames;
	float radius;
	int impactFrames;
	float impactRadius;
} qcWeaponFx_t;

static const qcWeaponFx_t qcWeaponFx[WP_NUM_WEAPONS] = {
	[WP_HEAVY_MACHINEGUN] = {"hmg", 3, 6.0f},
	[WP_MACHINEGUN]       = {"hmg", 3, 4.5f},
	[WP_SHOTGUN]          = {"ssg", 3, 9.0f},
	[WP_BFG]              = {"ssg", 3, 6.75f},
	[WP_PLASMAGUN]        = {"sng", 2, 5.0f},
	// CG_QCImpactWeapon routes unmarked Super Nailgun hits to the nail impact.
	[WP_NAILGUN]          = {"sng", 2, 3.75f, 4, 12.0f},
	[WP_GRENADE_LAUNCHER] = {"tb", 2, 7.0f, 6, 43.0f},
	[WP_ROCKET_LAUNCHER]  = {"rl", 2, 12.0f, 15, 84.0f},
	[WP_RAILGUN]          = {"rg", 4, 6.5f},
	[WP_LIGHTNING]        = {"lg", 8, 3.2f},
};

static void CG_RegisterQCWeaponFx(weaponInfo_t *wi, int weaponNum) {
	const qcWeaponFx_t *fx = &qcWeaponFx[weaponNum];
	if (!cgs.qcMode || !fx->name || trap_FS_FOpenFile("scripts/qcshot.shader", NULL, FS_READ) <= 0) return;
	for (int i = 0; i < fx->frames; ++i)
		wi->qcFlashFrames[i] = trap_R_RegisterShader(va("gfx/qcshot/%s%02d", fx->name, i));
	for (int i = 0; i < fx->impactFrames; ++i)
		wi->qcImpactFrames[i] = trap_R_RegisterShader(va("gfx/qcshot/%shit%02d", fx->name, i));
}

/* The server says this weapon is used on this level. */
void CG_RegisterWeapon( int weaponNum ) {
	weaponInfo_t	*weaponInfo;
	gitem_t			*item, *ammo;
	char			path[MAX_QPATH];
	int				i;

	weaponInfo = &cg_weapons[weaponNum];

	if ( weaponNum == 0 ) {
		return;
	}

	if ( weaponInfo->registered ) {
		return;
	}

	memset( weaponInfo, 0, sizeof( *weaponInfo ) );
	weaponInfo->registered = qtrue;

	for ( item = bg_itemlist + 1 ; item->classname ; item++ ) {
		if ( item->giType == IT_WEAPON && item->giTag == weaponNum ) {
			weaponInfo->item = item;
			break;
		}
	}
	if ( !item->classname ) {
		CG_Error( "Couldn't find weapon %i", weaponNum );
	}
	CG_RegisterItemVisuals( item - bg_itemlist );

	CG_RefreshWeaponModels( weaponInfo, weaponNum );
	CG_RegisterQCWeaponFx( weaponInfo, weaponNum );

	weaponInfo->weaponIcon = trap_R_RegisterShader( item->icon );
	weaponInfo->ammoIcon = trap_R_RegisterShader( item->icon );

	for ( ammo = bg_itemlist + 1 ; ammo->classname ; ammo++ ) {
		if ( ammo->giType == IT_AMMO && ammo->giTag == weaponNum ) {
			break;
		}
	}
	if ( ammo->classname && ammo->world_model[0] ) {
		if ( cgs.qcMode ) {
			CG_RegisterItemVisuals( ammo - bg_itemlist );
			weaponInfo->ammoModel = cg_items[ammo - bg_itemlist].models[0];
		} else {
			weaponInfo->ammoModel = trap_R_RegisterModel( ammo->world_model[0] );
		}
	}

	// retail 0x10050da6: only the grapple registers its hook ("_ammo.md3"),
	// drawn on tag_ammo of the held weapon, the world item and the leader model
	if ( weaponNum == WP_GRAPPLING_HOOK ) {
		COM_StripExtension( item->world_model[0], path, sizeof(path) );
		Q_strcat( path, sizeof(path), "_ammo.md3" );
		weaponInfo->attachedAmmoModel = trap_R_RegisterModel( path );
	}

	weaponInfo->loopFireSound = qfalse;

	switch ( weaponNum ) {
	case WP_GAUNTLET:
		MAKERGB( weaponInfo->flashDlightColor, 0.6f, 0.6f, 1.0f );
		weaponInfo->firingSound = trap_S_RegisterSound( "sound/weapons/melee/fstrun.wav", qfalse );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/melee/fstatck.wav", qfalse );
		break;

	case WP_LIGHTNING:
		MAKERGB( weaponInfo->flashDlightColor, 0.6f, 0.6f, 1.0f );
		weaponInfo->readySound = trap_S_RegisterSound( "sound/weapons/melee/fsthum.wav", qfalse );
		weaponInfo->firingSound = trap_S_RegisterSound( "sound/weapons/lightning/lg_hum.wav", qfalse );

		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/lightning/lg_fire.wav", qfalse );
		// retail 0x10050f28..0x10050f89: five beam styles (cg_lightningStyle)
		for ( i = 0; i < 5; ++i ) {
			cgs.media.lightningBolts[i] = trap_R_RegisterShader( va( "lightningBolt%d", i + 1 ) );
		}
		cgs.media.lightningShader = cgs.media.lightningBolts[0];
		cgs.media.lightningExplosionModel = trap_R_RegisterModel( "models/weaphits/crackle.md3" );
		cgs.media.sfx_lghit1 = trap_S_RegisterSound( "sound/weapons/lightning/lg_hit.wav", qfalse );
		cgs.media.sfx_lghit2 = trap_S_RegisterSound( "sound/weapons/lightning/lg_hit2.wav", qfalse );
		cgs.media.sfx_lghit3 = trap_S_RegisterSound( "sound/weapons/lightning/lg_hit3.wav", qfalse );

		break;

	case WP_GRAPPLING_HOOK:
		MAKERGB( weaponInfo->flashDlightColor, 0.6f, 0.6f, 1.0f );
		weaponInfo->missileModel = trap_R_RegisterModel( "models/ammo/rocket/rocket.md3" );
		weaponInfo->missileTrailFunc = CG_GrappleTrail;
		weaponInfo->missileDlight = HOOK_GLOW_RADIUS;
		weaponInfo->wiTrailTime = 2000;
		weaponInfo->trailRadius = 64;
		MAKERGB( weaponInfo->missileDlightColor, 1, 0.75f, 0 );
		weaponInfo->readySound = trap_S_RegisterSound( "sound/weapons/melee/fsthum.wav", qfalse );
		weaponInfo->firingSound = trap_S_RegisterSound( "sound/weapons/melee/fstrun.wav", qfalse );
		// Quake III's lightningBoltNew is not in the retail paks; the grapple
		// keeps the first retail beam shader (its retail beam is unverified)
		if ( !cgs.media.lightningShader ) {
			cgs.media.lightningShader = trap_R_RegisterShader( "lightningBolt1" );
		}

		break;

#ifdef MISSIONPACK
	case WP_CHAINGUN:
		weaponInfo->firingSound = trap_S_RegisterSound( "sound/weapons/vulcan/wvulfire.wav", qfalse );
		weaponInfo->loopFireSound = qtrue;
		MAKERGB( weaponInfo->flashDlightColor, 1, 1, 0 );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/vulcan/vulcanf1b.wav", qfalse );
		weaponInfo->flashSound[1] = trap_S_RegisterSound( "sound/weapons/vulcan/vulcanf2b.wav", qfalse );
		weaponInfo->flashSound[2] = trap_S_RegisterSound( "sound/weapons/vulcan/vulcanf3b.wav", qfalse );
		weaponInfo->flashSound[3] = trap_S_RegisterSound( "sound/weapons/vulcan/vulcanf4b.wav", qfalse );
		weaponInfo->ejectBrassFunc = CG_MachineGunEjectBrass;
		cgs.media.bulletExplosionShader = trap_R_RegisterShader( "bulletExplosion" );
		break;
#endif

	case WP_MACHINEGUN:
		MAKERGB( weaponInfo->flashDlightColor, 1, 1, 0 );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/machinegun/machgf1b.wav", qfalse );
		weaponInfo->flashSound[1] = trap_S_RegisterSound( "sound/weapons/machinegun/machgf2b.wav", qfalse );
		weaponInfo->flashSound[2] = trap_S_RegisterSound( "sound/weapons/machinegun/machgf3b.wav", qfalse );
		weaponInfo->flashSound[3] = trap_S_RegisterSound( "sound/weapons/machinegun/machgf4b.wav", qfalse );
		weaponInfo->ejectBrassFunc = CG_MachineGunEjectBrass;
		cgs.media.bulletExplosionShader = trap_R_RegisterShader( "bulletExplosion" );
		break;

	case WP_SHOTGUN:
		MAKERGB( weaponInfo->flashDlightColor, 1, 1, 0 );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/shotgun/sshotf1b.wav", qfalse );
		weaponInfo->ejectBrassFunc = CG_ShotgunEjectBrass;
		break;

	case WP_ROCKET_LAUNCHER:
		weaponInfo->missileModel = trap_R_RegisterModel( "models/ammo/rocket/rocket.md3" );
		weaponInfo->missileSound = trap_S_RegisterSound( "sound/weapons/rocket/rockfly.wav", qfalse );
		weaponInfo->missileTrailFunc = CG_RocketTrail;
		weaponInfo->missileDlight = MISSILE_GLOW_RADIUS;
		weaponInfo->wiTrailTime = 2000;
		weaponInfo->trailRadius = 64;
		
		MAKERGB( weaponInfo->missileDlightColor, 1, 0.75f, 0 );
		MAKERGB( weaponInfo->flashDlightColor, 1, 0.75f, 0 );

		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/rocket/rocklf1a.wav", qfalse );
		cgs.media.rocketExplosionShader = trap_R_RegisterShader( "rocketExplosion" );
		break;

#ifdef MISSIONPACK
	case WP_PROX_LAUNCHER:
		weaponInfo->missileModel = trap_R_RegisterModel( "models/weaphits/proxmine.md3" );
		weaponInfo->missileTrailFunc = CG_GrenadeTrail;
		weaponInfo->wiTrailTime = 700;
		weaponInfo->trailRadius = 32;
		MAKERGB( weaponInfo->flashDlightColor, 1, 0.70f, 0 );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/proxmine/wstbfire.wav", qfalse );
		cgs.media.grenadeExplosionShader = trap_R_RegisterShader( "grenadeExplosion" );
		break;
#endif

	case WP_GRENADE_LAUNCHER:
		weaponInfo->missileModel = trap_R_RegisterModel( "models/ammo/grenade1.md3" );
		weaponInfo->missileTrailFunc = CG_GrenadeTrail;
		weaponInfo->wiTrailTime = 700;
		weaponInfo->trailRadius = 32;
		MAKERGB( weaponInfo->flashDlightColor, 1, 0.70f, 0 );
		if ( cgs.qcMode ) {
			weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/tribolt/fire.wav", qfalse );
			cgs.media.triboltStickSound = trap_S_RegisterSound( "sound/weapons/tribolt/hitwall.wav", qfalse );
			cgs.media.triboltExplosionSound = trap_S_RegisterSound( "sound/weapons/tribolt/explode.wav", qfalse );
		} else {
			weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/grenade/grenlf1a.wav", qfalse );
		}
		cgs.media.grenadeExplosionShader = trap_R_RegisterShader( "grenadeExplosion" );
		break;

#ifdef MISSIONPACK
	case WP_NAILGUN:
		weaponInfo->ejectBrassFunc = CG_NailgunEjectBrass;
		weaponInfo->missileTrailFunc = CG_NailTrail;
//		weaponInfo->missileSound = trap_S_RegisterSound( "sound/weapons/nailgun/wnalflit.wav", qfalse );
		weaponInfo->trailRadius = 16;
		weaponInfo->wiTrailTime = 250;
		weaponInfo->missileModel = trap_R_RegisterModel( "models/weaphits/nail.md3" );
		MAKERGB( weaponInfo->flashDlightColor, 1, 0.75f, 0 );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/nailgun/wnalfire.wav", qfalse );
		break;
#endif

	case WP_PLASMAGUN:
//		weaponInfo->missileModel = cgs.media.invulnerabilityPowerupModel;
		weaponInfo->missileTrailFunc = CG_PlasmaTrail;
		weaponInfo->missileSound = trap_S_RegisterSound( "sound/weapons/plasma/lasfly.wav", qfalse );

		// plasmagun dlight
		weaponInfo->missileDlight = MISSILE_GLOW_RADIUS;
		MAKERGB( weaponInfo->missileDlightColor, 0.2f, 0.2f, 1.0f );

		MAKERGB( weaponInfo->flashDlightColor, 0.6f, 0.6f, 1.0f );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/plasma/hyprbf1a.wav", qfalse );
		cgs.media.plasmaExplosionShader = trap_R_RegisterShader( "plasmaExplosion" );
		cgs.media.railRingsShader = trap_R_RegisterShader( "railDisc" );
		break;

	case WP_RAILGUN:
		weaponInfo->readySound = trap_S_RegisterSound( "sound/weapons/railgun/rg_hum.wav", qfalse );
		MAKERGB( weaponInfo->flashDlightColor, 1, 0.5f, 0 );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/railgun/railgf1a.wav", qfalse );
		cgs.media.railExplosionShader = trap_R_RegisterShader( "railExplosion" );
		cgs.media.railRingsShader = trap_R_RegisterShader( "railDisc" );
		cgs.media.railCoreShader = trap_R_RegisterShader( "railCore" );
		break;

	case WP_BFG:
		weaponInfo->readySound = trap_S_RegisterSound( "sound/weapons/bfg/bfg_hum.wav", qfalse );

		// bfg dlight
		weaponInfo->missileDlight = MISSILE_GLOW_RADIUS;
		MAKERGB( weaponInfo->missileDlightColor, 0.2f, 1.0f, 0.2f );

		MAKERGB( weaponInfo->flashDlightColor, 1.0f, 0.7f, 1.0f );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/bfg/bfg_fire.wav", qfalse );
		cgs.media.bfgExplosionShader = trap_R_RegisterShader( "bfgExplosion" );
		weaponInfo->missileModel = trap_R_RegisterModel( "models/weaphits/bfg.md3" );
		weaponInfo->missileSound = trap_S_RegisterSound( "sound/weapons/rocket/rockfly.wav", qfalse );
		break;

	 default:
		MAKERGB( weaponInfo->flashDlightColor, 1, 1, 1 );
		weaponInfo->flashSound[0] = trap_S_RegisterSound( "sound/weapons/rocket/rocklf1a.wav", qfalse );
		break;
	}
	CG_QCWeaponEffects( weaponNum, weaponInfo );
}

/*
=================
CG_RegisterItemVisuals

The server says this item is used on this level
=================
*/
static const char *CG_QCAmmoBox( const gitem_t *item ) {
	if ( !cgs.qcMode || item->giType != IT_AMMO ) return NULL;
	switch ( BG_QCAmmoFamily( item->giTag ) ) {
	case 1: return "bullets";
	case 2: return "shells";
	case 3: return "nails";
	case 4: return "bolts";
	}
	switch ( item->giTag ) {
	case WP_ROCKET_LAUNCHER: return "rockets";
	case WP_LIGHTNING: return "lightning";
	case WP_RAILGUN: return "slugs";
	case WP_NUM_WEAPONS: return "pack";
	default: return NULL;
	}
}

/* QC world pickups. The ordinary health orbs share a view-facing bubble shader. */
typedef struct {
	itemType_t	type;
	int			tag;
	const char	*model;
	const char	*glow;
	float		glowRadius;
	const char	*pedestal;
} qcItemModel_t;

static const qcItemModel_t cg_qcItemModels[] = {
	{ IT_COOLDOWN, 0, "models/pickups/qcrip/hourglass.iqm" },
	{ IT_HEALTH, HEALTH_TIER_MEGA, "models/pickups/qcrip/mega.iqm", NULL, 0, "models/pickups/qcrip/base.iqm" },
	{ IT_HEALTH, HEALTH_TIER_MEDIUM, "models/pickups/qcrip/health25.iqm", "models/pickups/qc/health/bubble", 13.2f },
	{ IT_HEALTH, HEALTH_TIER_LARGE, "models/pickups/qcrip/health50.iqm", "models/pickups/qc/health/bubble", 15.4f },
	{ IT_HEALTH, HEALTH_TIER_SPECIAL, "models/pickups/qcrip/special.iqm" },
	{ IT_ARMOR, ARMOR_TIER_RED, "models/pickups/qcrip/heavy.iqm", NULL, 0, "models/pickups/qcrip/base.iqm" },
	{ IT_ARMOR, ARMOR_TIER_GREEN, "models/pickups/qcrip/light.iqm" },
	{ IT_ARMOR, ARMOR_TIER_YELLOW, "models/pickups/qcrip/light.iqm" },
	{ IT_ARMOR, ARMOR_TIER_SHARD, "models/pickups/qc/armor/shard.iqm" },
	{ IT_POWERUP, PW_QUAD, "models/pickups/qcrip/quad.iqm" },
	{ IT_POWERUP, PW_BATTLESUIT, "models/pickups/qcrip/protection.iqm" },
};

static const qcItemModel_t *CG_QCItemModel( const gitem_t *item ) {
	int i;

	if ( !cgs.qcMode ) return NULL;
	for ( i = 0; i < (int)ARRAY_LEN( cg_qcItemModels ); i++ ) {
		if ( cg_qcItemModels[i].type == item->giType && cg_qcItemModels[i].tag == item->giTag ) {
			return &cg_qcItemModels[i];
		}
	}
	return NULL;
}

void CG_RegisterItemVisuals( int itemNum ) {
	itemInfo_t		*itemInfo;
	gitem_t			*item;
	const char		*box, *icon;
	const qcItemModel_t	*qcModel;
	char			qcIcon[MAX_QPATH];

	if ( itemNum < 0 || itemNum >= bg_numItems ) {
		CG_Error( "CG_RegisterItemVisuals: itemNum %d out of range [0-%d]", itemNum, bg_numItems-1 );
	}

	itemInfo = &cg_items[ itemNum ];
	if ( itemInfo->registered ) {
		return;
	}

	item = &bg_itemlist[ itemNum ];

	memset( itemInfo, 0, sizeof( *itemInfo ) );
	itemInfo->registered = qtrue;

	box = CG_QCAmmoBox( item );
	icon = item->icon;
	if ( box ) {
		itemInfo->models[0] = trap_R_RegisterModel( va( "models/pickups/qcrip/%s.iqm", box ) );
		if ( !itemInfo->models[0] ) itemInfo->models[0] = trap_R_RegisterModel( va( "models/pickups/qc/ammo/%s.md3", box ) );
		if ( itemInfo->models[0] ) {
			Com_sprintf( qcIcon, sizeof(qcIcon), "icons/qc_ammo/%s", box );
			icon = qcIcon;
		}
	}
	qcModel = CG_QCItemModel( item );
	if ( !itemInfo->models[0] && qcModel ) {
		itemInfo->models[0] = trap_R_RegisterModel( qcModel->model );
		itemInfo->qcModel = itemInfo->models[0] != 0;
		if ( itemInfo->qcModel && qcModel->pedestal ) {
			itemInfo->qcPedestal = trap_R_RegisterModel( qcModel->pedestal );
		}
		if ( itemInfo->qcModel && qcModel->glow ) {
			itemInfo->qcGlow = trap_R_RegisterShader( qcModel->glow );
			itemInfo->qcGlowRadius = qcModel->glowRadius;
		}
	}
	if ( !itemInfo->models[0] ) itemInfo->models[0] = trap_R_RegisterModel( item->world_model[0] );
	itemInfo->icon = trap_R_RegisterShader( icon );

	// try to register depth-fragment shaders
	if ( cg.clientFrame == 0 && cg.skipDFshaders ) {
		itemInfo->icon_df = 0;
	} else {
		itemInfo->icon_df = trap_R_RegisterShader( va( "%s_df", icon ) );
	}

	if ( !itemInfo->icon_df ) {
		itemInfo->icon_df = itemInfo->icon;
		if ( cg.clientFrame == 0 ) {
			cg.skipDFshaders = qtrue; // skip all further tries to avoid shader debug mesages in 1.32c during map loading
		} else {
			cg.skipDFshaders = qfalse;
		}
	} else {
		cg.skipDFshaders = qfalse;
	}

	if ( item->giType == IT_WEAPON ) {
		CG_RegisterWeapon( item->giTag );
	}

	//
	// powerups have an accompanying ring or sphere
	//
	if ( item->giType == IT_POWERUP || item->giType == IT_HEALTH || 
		item->giType == IT_ARMOR || item->giType == IT_HOLDABLE ) {
		if ( item->world_model[1] && !itemInfo->qcModel ) {
			itemInfo->models[1] = trap_R_RegisterModel( item->world_model[1] );
		}
	}
}


/*
========================================================================================

VIEW WEAPON

========================================================================================
*/

/*
=================
CG_MapTorsoToWeaponFrame

=================
*/
static int CG_MapTorsoToWeaponFrame( const clientInfo_t *ci, int frame ) {

	// change weapon
	if ( frame >= ci->animations[TORSO_DROP].firstFrame 
		&& frame < ci->animations[TORSO_DROP].firstFrame + 9 ) {
		return frame - ci->animations[TORSO_DROP].firstFrame + 6;
	}

	// stand attack
	if ( frame >= ci->animations[TORSO_ATTACK].firstFrame 
		&& frame < ci->animations[TORSO_ATTACK].firstFrame + 6 ) {
		return 1 + frame - ci->animations[TORSO_ATTACK].firstFrame;
	}

	// stand attack 2
	if ( frame >= ci->animations[TORSO_ATTACK2].firstFrame 
		&& frame < ci->animations[TORSO_ATTACK2].firstFrame + 6 ) {
		return 1 + frame - ci->animations[TORSO_ATTACK2].firstFrame;
	}
	
	return 0;
}


/*
==============
CG_CalculateWeaponPosition
==============
*/
static void CG_CalculateWeaponPosition( vec3_t origin, vec3_t angles ) {
	float	scale;
	int		delta;
	float	fracsin;

	VectorCopy( cg.refdef.vieworg, origin );
	VectorCopy( cg.refdefViewAngles, angles );

	// on odd legs, invert some angles
	if ( cg.bobcycle & 1 ) {
		scale = -cg.xyspeed;
	} else {
		scale = cg.xyspeed;
	}

	// gun angles from bobbing
	angles[ROLL] += scale * cg.bobfracsin * 0.005;
	angles[YAW] += scale * cg.bobfracsin * 0.01;
	angles[PITCH] += cg.xyspeed * cg.bobfracsin * 0.005;

	// drop the weapon when landing
	delta = cg.time - cg.landTime;
	if ( delta < LAND_DEFLECT_TIME ) {
		origin[2] += cg.landChange*0.25 * delta / LAND_DEFLECT_TIME;
	} else if ( delta < LAND_DEFLECT_TIME + LAND_RETURN_TIME ) {
		origin[2] += cg.landChange*0.25 * 
			(LAND_DEFLECT_TIME + LAND_RETURN_TIME - delta) / LAND_RETURN_TIME;
	}

#if 0
	// drop the weapon when stair climbing
	delta = cg.time - cg.stepTime;
	if ( delta < STEP_TIME/2 ) {
		origin[2] -= cg.stepChange*0.25 * delta / (STEP_TIME/2);
	} else if ( delta < STEP_TIME ) {
		origin[2] -= cg.stepChange*0.25 * (STEP_TIME - delta) / (STEP_TIME/2);
	}
#endif

	// idle drift
	scale = cg.xyspeed + 40;
	fracsin = sin( ( cg.time % TMOD_1000 ) * 0.001 );
	angles[ROLL] += scale * fracsin * 0.01;
	angles[YAW] += scale * fracsin * 0.01;
	angles[PITCH] += scale * fracsin * 0.01;
}


/*
===============
CG_LightningBolt

Origin will be the exact tag point, which is slightly
different than the muzzle point used for determining hits.
The cent should be the non-predicted cent if it is from the player,
so the endpoint will reflect the simulated strike (lagging the predicted
angle)
===============
*/
static void CG_LightningBolt( centity_t *cent, vec3_t origin ) {
	trace_t  trace;
	refEntity_t  beam;
	vec3_t   forward;
	vec3_t   muzzlePoint, endPoint;
	int      anim;
	qboolean directView;

	if (cent->currentState.weapon != WP_LIGHTNING) {
		return;
	}

	memset( &beam, 0, sizeof( beam ) );

	if ( !cg.renderingThirdPerson && cent->currentState.number == cg.predictedPlayerState.clientNum ) {
		directView = qtrue;
		VectorCopy( cg.refdef.vieworg, muzzlePoint );
	} else {
		directView = qfalse;
		VectorCopy( cent->lerpOrigin, muzzlePoint );
		anim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
		if ( anim == LEGS_WALKCR || anim == LEGS_IDLECR ) {
			muzzlePoint[2] += CROUCH_VIEWHEIGHT;
		} else {
			muzzlePoint[2] += DEFAULT_VIEWHEIGHT;
		}
	}

	// CPMA  "true" lightning
	if ( directView && cg_trueLightning.value ) {
		//vec3_t	viewangles;
		vec3_t angle;
		int i;

		for (i = 0; i < 3; i++) {
			float a = cent->lerpAngles[i] - cg.refdefViewAngles[i];
			if (a > 180) {
				a -= 360;
			}
			if (a < -180) {
				a += 360;
			}

			angle[i] = cg.refdefViewAngles[i] + a * (1.0 - cg_trueLightning.value);
			if (angle[i] < 0) {
				angle[i] += 360;
			}
			if (angle[i] > 360) {
				angle[i] -= 360;
			}
		}

		AngleVectors(angle, forward, NULL, NULL );

	} else {
		// !CPMA
		AngleVectors( cent->lerpAngles, forward, NULL, NULL );
	}

	VectorMA( muzzlePoint, 14, forward, muzzlePoint );

	// project forward by the lightning range
	VectorMA( muzzlePoint, LIGHTNING_RANGE, forward, endPoint );

	// see if it hit a wall
	CG_Trace( &trace, muzzlePoint, vec3_origin, vec3_origin, endPoint, 
		cent->currentState.number, MASK_SHOT );

	// this is the endpoint
	VectorCopy( trace.endpos, beam.oldorigin );

	// use the provided origin, even though it may be slightly
	// different than the muzzle origin
	VectorCopy( origin, beam.origin );

	beam.reType = RT_LIGHTNING;
	beam.customShader = CG_LightningBoltShader();
	trap_R_AddRefEntityToScene( &beam );

	// add the impact flare if it hit something (retail 0x10051f82: only
	// with cg_lightningImpact, and never on a surface that takes no impact)
	if ( cg_lightningImpact.integer && trace.fraction != 1.0 && !( trace.surfaceFlags & SURF_NOIMPACT ) ) {
		vec3_t	angles;
		vec3_t	dir;
		int		cap;

		VectorSubtract( beam.oldorigin, beam.origin, dir );
		VectorNormalize( dir );

		memset( &beam, 0, sizeof( beam ) );
		beam.hModel = cgs.media.lightningExplosionModel;

		// pulled back along the beam by 16 units of its depth into the view
		VectorMA( trace.endpos, -16 * DotProduct( dir, cg.refdef.viewaxis[0] ), dir, beam.origin );

		// make a random orientation
		angles[0] = rand() % 360;
		angles[1] = rand() % 360;
		angles[2] = rand() % 360;
		AnglesToAxis( angles, beam.axis );

		// retail 0x10052099: within cg_lightningImpactCap of the muzzle the
		// flare shrinks with the distance, to an eighth at the least
		cap = cg_lightningImpactCap.integer;
		if ( cap ) {
			const int	dist = (int)Distance( trace.endpos, muzzlePoint );

			if ( dist < cap ) {
				float	scale = (float)dist / cap;

				if ( scale < 0.125f ) {
					scale = 0.125f;
				}
				VectorScale( beam.axis[0], scale, beam.axis[0] );
				VectorScale( beam.axis[1], scale, beam.axis[1] );
				VectorScale( beam.axis[2], scale, beam.axis[2] );
				beam.nonNormalizedAxes = qtrue;
			}
		}
		trap_R_AddRefEntityToScene( &beam );
	}
}
/*

static void CG_LightningBolt( centity_t *cent, vec3_t origin ) {
	trace_t		trace;
	refEntity_t		beam;
	vec3_t			forward;
	vec3_t			muzzlePoint, endPoint;

	if ( cent->currentState.weapon != WP_LIGHTNING ) {
		return;
	}

	memset( &beam, 0, sizeof( beam ) );

	// find muzzle point for this frame
	VectorCopy( cent->lerpOrigin, muzzlePoint );
	AngleVectors( cent->lerpAngles, forward, NULL, NULL );

	// FIXME: crouch
	muzzlePoint[2] += DEFAULT_VIEWHEIGHT;

	VectorMA( muzzlePoint, 14, forward, muzzlePoint );

	// project forward by the lightning range
	VectorMA( muzzlePoint, LIGHTNING_RANGE, forward, endPoint );

	// see if it hit a wall
	CG_Trace( &trace, muzzlePoint, vec3_origin, vec3_origin, endPoint, 
		cent->currentState.number, MASK_SHOT );

	// this is the endpoint
	VectorCopy( trace.endpos, beam.oldorigin );

	// use the provided origin, even though it may be slightly
	// different than the muzzle origin
	VectorCopy( origin, beam.origin );

	beam.reType = RT_LIGHTNING;
	beam.customShader = CG_LightningBoltShader();
	trap_R_AddRefEntityToScene( &beam );

	// add the impact flare if it hit something
	if ( trace.fraction < 1.0 ) {
		vec3_t	angles;
		vec3_t	dir;

		VectorSubtract( beam.oldorigin, beam.origin, dir );
		VectorNormalize( dir );

		memset( &beam, 0, sizeof( beam ) );
		beam.hModel = cgs.media.lightningExplosionModel;

		VectorMA( trace.endpos, -16, dir, beam.origin );

		// make a random orientation
		angles[0] = rand() % 360;
		angles[1] = rand() % 360;
		angles[2] = rand() % 360;
		AnglesToAxis( angles, beam.axis );
		trap_R_AddRefEntityToScene( &beam );
	}
}
*/

/*
===============
CG_SpawnRailTrail

Origin will be the exact tag point, which is slightly
different than the muzzle point used for determining hits.
===============
*/
static void CG_SpawnRailTrail( centity_t *cent, vec3_t origin ) {
	clientInfo_t	*ci;

	if ( cent->currentState.weapon != WP_RAILGUN ) {
		return;
	}
	if ( !cent->pe.railgunFlash ) {
		return;
	}
	cent->pe.railgunFlash = qtrue;
	ci = &cgs.clientinfo[ cent->currentState.clientNum ];
	CG_RailTrail( ci, origin, cent->pe.railgunImpact );
}


/*
======================
CG_MachinegunSpinAngle
======================
*/
#define		SPIN_SPEED	0.9
#define		COAST_TIME	1000
static float	CG_MachinegunSpinAngle( centity_t *cent ) {
	int		delta;
	float	angle;
	float	speed;

	delta = cg.time - cent->pe.barrelTime;
	if ( cent->pe.barrelSpinning ) {
		angle = cent->pe.barrelAngle + delta * SPIN_SPEED;
	} else {
		if ( delta > COAST_TIME ) {
			delta = COAST_TIME;
		}

		speed = 0.5 * ( SPIN_SPEED + (float)( COAST_TIME - delta ) / COAST_TIME );
		angle = cent->pe.barrelAngle + delta * speed;
	}

	if ( cent->pe.barrelSpinning == !(cent->currentState.eFlags & EF_FIRING) ) {
		cent->pe.barrelTime = cg.time;
		cent->pe.barrelAngle = AngleMod( angle );
		cent->pe.barrelSpinning = !!(cent->currentState.eFlags & EF_FIRING);
#ifdef MISSIONPACK
		if ( cent->currentState.weapon == WP_CHAINGUN && !cent->pe.barrelSpinning ) {
			trap_S_StartSound( NULL, cent->currentState.number, CHAN_WEAPON, trap_S_RegisterSound( "sound/weapons/vulcan/wvulwind.wav", qfalse ) );
		}
#endif
	}

	return angle;
}





/*
Looping weapon clips each show one full cycle of the moving parts, so a
phase in fire-clip frames maps onto any clip as a fraction of that cycle.
*/
static float CG_WeaponIdleSpeed( const weaponInfo_t *wi ) {
	if ( wi->animIdle.numFrames <= 1 || wi->animIdle.fps <= 0.0f || wi->animFire.numFrames <= 0 ) {
		return 0.0f;
	}
	return wi->animIdle.fps * (float)wi->animFire.numFrames / (float)wi->animIdle.numFrames;
}

static void CG_WeaponClipFrame( refEntity_t *gun, const weaponAnimClip_t *clip, float fraction ) {
	float pos = fraction * (float)clip->numFrames;
	int step = (int)pos;
	if ( step < 0 ) {
		step = 0;
	} else if ( step >= clip->numFrames ) {
		step = clip->numFrames - 1;
	}
	gun->oldframe = clip->firstFrame + step;
	gun->frame = clip->firstFrame + ( step + 1 ) % clip->numFrames;
	gun->backlerp = 1.0f - ( pos - (float)step );
}

static void CG_SetWeaponAnimFrame( refEntity_t *gun, weapon_t weaponNum, playerState_t *ps, centity_t *cent, const weaponInfo_t *wi ) {
	qboolean firing;
	float dt, idleSpeed, targetSpeed, accel, loopLen, phase;
	int step;

	if ( !wi->hasWeaponAnims || wi->animFire.numFrames <= 1 ) {
		return;
	}
	if ( cent->pe.weaponLastWeapon != (int)weaponNum ) {
		cent->pe.weaponLastWeapon = (int)weaponNum;
		cent->pe.weaponAnimTime = cg.time;
		cent->pe.weaponAnimPhase = 0.0f;
		cent->pe.weaponSpinSpeed = CG_WeaponIdleSpeed( wi );
	}

	dt = ( cg.time - cent->pe.weaponAnimTime ) * 0.001f;
	if ( dt < 0.0f ) {
		dt = 0.0f;
	} else if ( dt > 0.2f ) {
		dt = 0.2f;
	}
	cent->pe.weaponAnimTime = cg.time;

	if ( wi->animFire.flags & 1 ) {
		const weaponAnimClip_t *clip;
		firing = ( ( cent->currentState.eFlags & EF_FIRING ) != 0 )
			|| ( ps && ps->weaponstate == WEAPON_FIRING )
			|| ( cent->muzzleFlashTime > 0 && cg.time - cent->muzzleFlashTime < 150 );
		idleSpeed = CG_WeaponIdleSpeed( wi );
		targetSpeed = firing ? wi->animFire.fps : idleSpeed;
		accel = firing ? wi->animFire.fps * 6.0f : wi->animFire.fps * 2.0f;
		if ( cent->pe.weaponSpinSpeed < targetSpeed ) {
			cent->pe.weaponSpinSpeed += accel * dt;
			if ( cent->pe.weaponSpinSpeed > targetSpeed ) {
				cent->pe.weaponSpinSpeed = targetSpeed;
			}
		} else if ( cent->pe.weaponSpinSpeed > targetSpeed ) {
			cent->pe.weaponSpinSpeed -= accel * dt;
			if ( cent->pe.weaponSpinSpeed < targetSpeed ) {
				cent->pe.weaponSpinSpeed = targetSpeed;
			}
		}
		loopLen = (float)wi->animFire.numFrames;
		cent->pe.weaponAnimPhase += cent->pe.weaponSpinSpeed * dt;
		while ( cent->pe.weaponAnimPhase >= loopLen ) {
			cent->pe.weaponAnimPhase -= loopLen;
		}
		while ( cent->pe.weaponAnimPhase < 0.0f ) {
			cent->pe.weaponAnimPhase += loopLen;
		}
		// Firing shows the fire clip at once (the Gauntlet's blur disc).  After
		// release the parts run out on the spin clip if the model has one, else
		// on the fire clip; at idle speed the idle clip takes over.  A one-frame
		// idle keeps the parts where the run-out stopped.
		if ( firing ) {
			clip = &wi->animFire;
		} else if ( cent->pe.weaponSpinSpeed > idleSpeed + 0.01f ) {
			clip = wi->animSpin.numFrames > 1 ? &wi->animSpin : &wi->animFire;
		} else if ( wi->animIdle.numFrames > 1 ) {
			clip = &wi->animIdle;
		} else {
			clip = &wi->animFire;
		}
		CG_WeaponClipFrame( gun, clip, cent->pe.weaponAnimPhase / loopLen );
	} else if ( cent->muzzleFlashTime > 0 && cg.time >= cent->muzzleFlashTime ) {
		phase = ( ( cg.time - cent->muzzleFlashTime ) * 0.001f ) * wi->animFire.fps;
		if ( phase >= 0.0f && phase < (float)( wi->animFire.numFrames - 1 ) ) {
			step = (int)phase;
			gun->oldframe = wi->animFire.firstFrame + step;
			gun->frame = gun->oldframe + 1;
			gun->backlerp = 1.0f - ( phase - (float)step );
		} else {
			gun->frame = gun->oldframe = wi->animIdle.firstFrame;
			gun->backlerp = 0.0f;
		}
	} else {
		gun->frame = gun->oldframe = wi->animIdle.firstFrame;
		gun->backlerp = 0.0f;
	}
}

/*
=============
CG_AddPlayerWeapon

Used for both the view weapon (ps is valid) and the world modelother character models (ps is NULL)
The main player will have this called for BOTH cases, so effects like light and
sound should only be done on the world model case.
=============
*/
// The character's QC clip already moves both hands and the complete weapon.
// Cancel only the held mesh's additional root motion; descendants retain
// their pump, bolt, barrel and muzzle transforms.
static void CG_LockGunRootToGrip(refEntity_t *gun) {
	orientation_t rest, animated;
	vec3_t reference[3], inverse[3], fixed[3], origin;
	if ((!gun->oldframe && !gun->frame) || !trap_R_LerpTag(&rest,gun->hModel,0,0,0,"root") ||
	    !trap_R_LerpTag(&animated,gun->hModel,gun->oldframe,gun->frame,1-gun->backlerp,"root")) return;
	MatrixMultiply(rest.axis,gun->axis,reference);
	for (int i=0;i<3;i++) for (int j=0;j<3;j++) inverse[i][j]=animated.axis[j][i];
	MatrixMultiply(inverse,reference,fixed);
	VectorCopy(gun->origin,origin);
	for (int i=0;i<3;i++) {
		VectorMA(origin,rest.origin[i],gun->axis[i],origin);
		VectorMA(origin,-animated.origin[i],fixed[i],origin);
	}
	AxisCopy(fixed,gun->axis);
	VectorCopy(origin,gun->origin);
}

static void CG_IndexMechanism(refEntity_t *gun, const weaponInfo_t *wi, centity_t *cent, int bank, qboolean ego) {
	const playerEntity_t *pe = &cent->pe;
	const weaponAnimClip_t *clip = NULL;
	int start = 0, skip = 0, count = 0;
	if (bank == 5 && wi->animFire.numFrames == 50 && cent->muzzleFlashTime >= pe->qcEquipStarted) {
		// The combined IQM fire track contains the two 25-key QC barrel actions.
		clip = &wi->animFire;
		count = clip->numFrames / 2;
		skip = (cent->qcDoubleBarrelShot & 1) ? 0 : count;
		start = cent->muzzleFlashTime;
	} else if (bank == 2 && !pe->qcTriggerHeld && pe->qcTriggerReleased >= pe->qcEquipStarted) {
		clip = &wi->animSpin;
		start = pe->qcTriggerReleased;
	} else if (ego && wi->animReady.numFrames && cent->muzzleFlashTime < pe->qcEquipStarted &&
	           pe->qcTriggerStarted < pe->qcEquipStarted) {
		clip = &wi->animReady;
		start = pe->qcEquipStarted;
	}
	if (!clip || !clip->numFrames || start <= 0) return;
	if (!count) count = clip->numFrames;
	float tick = (cg.time - start) * .001f * clip->fps;
	if (tick >= 0 && tick < count) {
		int key = (int)tick;
		gun->oldframe = clip->firstFrame + skip + key;
		gun->frame = gun->oldframe + (key+1 < count);
		gun->backlerp = 1 - (tick-key);
	} else if (bank == 5) {
		gun->frame = gun->oldframe = wi->animIdle.firstFrame;
		gun->backlerp = 0;
	}
}

static qboolean CG_FlameSwordPlacement( refEntity_t *parent, const clientInfo_t *ci,
	const centity_t *cent, qboolean view, refEntity_t *sword ) {
	const int first = ci->qcFlameFirst[view];
	const qhandle_t model = cgs.media.deathKnightFlameSword[view];
	orientation_t *mount = &cgs.media.deathKnightFlameSwordMount;
	orientation_t tag;
	vec3_t gripAxis[3];

	if ( !first || !model || parent->hModel != ci->qcPoseModel[view] ||
	     parent->frame < first || (cent->currentState.eFlags & EF_DEAD) ||
	     !trap_R_LerpTag(&tag, parent->hModel, parent->oldframe, parent->frame,
	                    1 - parent->backlerp, "tag_flame_sword") ) {
		return qfalse;
	}
	sword->hModel = model;
	sword->customSkin = cgs.media.deathKnightFlameSwordSkin;
	sword->renderfx = parent->renderfx;
	sword->shadowPlane = parent->shadowPlane;
	sword->nonNormalizedAxes = parent->nonNormalizedAxes;
	VectorCopy(parent->lightingOrigin, sword->lightingOrigin);
	VectorCopy(parent->origin, sword->origin);
	for (int i = 0; i < 3; ++i)
		VectorMA(sword->origin, tag.origin[i], parent->axis[i], sword->origin);
	MatrixMultiply(tag.axis, parent->axis, gripAxis);
	MatrixMultiply(mount->axis, gripAxis, sword->axis);
	for (int i = 0; i < 3; ++i)
		VectorMA(sword->origin, -mount->origin[i], sword->axis[i], sword->origin);
	return qtrue;
}

void CG_AddPlayerWeapon( refEntity_t *parent, playerState_t *ps, centity_t *cent, int team ) {
	refEntity_t	gun;
	refEntity_t	offhand;
	refEntity_t	barrel;
	refEntity_t	flash;
	vec3_t		angles;
	weapon_t	weaponNum;
	weaponInfo_t	*weapon;
	centity_t	*nonPredictedCent;
//	int	col;
	const	clientInfo_t	*ci;

	const int slot = cent->currentState.clientNum;
	const qboolean dual = slot >= 0 && slot < MAX_CLIENTS && cg.afterliveDualUntil[slot] > cg.time &&
		cent->currentState.weapon != WP_GRAPPLING_HOOK;
	vec3_t cuffOffset = { 0, 0, 0 };
	qhandle_t wornCuff = 0;
	float heldScale = 1.0f;
	ci = &cgs.clientinfo[ cent->currentState.clientNum ];
	if (CG_BerserkVisible(slot) && !Q_stricmp(ci->modelName,"iqm_dsw_rig")) return;
	weaponNum = cent->currentState.weapon;

	CG_RegisterWeapon( weaponNum );
	weapon = &cg_weapons[weaponNum];
	const qboolean traceFlame = ci->flamePoseModel && cg_debugAnim.integer == 4 && slot == cg.clientNum;
	refEntity_t sword = {0};
	if ( ci->flamePoseModel && CG_FlameSwordPlacement(parent, ci, cent, ps != NULL, &sword) ) {
		// A whole-model powerup shader would also cover the masked variants.
		if ( !sword.customSkin ) CG_AddWeaponWithPowerups(&sword, &cent->currentState);
		else if ( ps || !CG_PlayerHasCloakShader(&cent->currentState) ) trap_R_AddRefEntityToScene(&sword);
		if ( traceFlame ) CG_Printf("FlameLoadout %d %d sword %d\n", cg.time, ps != NULL, sword.hModel);
		return;
	}

	// add the weapon
	memset( &gun, 0, sizeof( gun ) );
	VectorCopy( parent->lightingOrigin, gun.lightingOrigin );
	gun.shadowPlane = parent->shadowPlane;
	gun.renderfx = parent->renderfx;
	gun.nonNormalizedAxes = parent->nonNormalizedAxes;

	// set custom shading for railgun refire rate
	if ( ps ) {
		if ( cg.predictedPlayerState.weapon == WP_RAILGUN 
			&& cg.predictedPlayerState.weaponstate == WEAPON_FIRING ) {
			float	f;
			f = (1.0f - ((float)cg.predictedPlayerState.weaponTime / 1500.0f) );
			gun.shaderRGBA[0] = 255 * ci->color1[0] * f;
			gun.shaderRGBA[1] = 255 * ci->color1[1] * f;
			gun.shaderRGBA[2] = 255 * ci->color1[2] * f;
			//gun.shaderRGBA[3] = 255;
		} else {
			gun.shaderRGBA[0] = 255 * ci->color1[0];
			gun.shaderRGBA[1] = 255 * ci->color1[1];
			gun.shaderRGBA[2] = 255 * ci->color1[2];
			//gun.shaderRGBA[3] = 255;
			if ( gun.shaderRGBA[1] < 64 ) gun.shaderRGBA[1] = 64;
		}
		gun.shaderRGBA[3] = 255;
	}

	gun.hModel = weapon->weaponModel;
	if (!gun.hModel) {
		return;
	}

	if ( !ps ) {
		// add weapon ready sound
		cent->pe.lightningFiring = qfalse;
		if ( ( cent->currentState.eFlags & EF_FIRING ) && weapon->firingSound ) {
			// lightning gun and gauntlet make a different sound when fire is held down
			trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin, weapon->firingSound );
			cent->pe.lightningFiring = qtrue;
		} else if ( weapon->readySound ) {
			trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin, weapon->readySound );
		}
	}

	CG_PositionEntityOnTag( &gun, parent, parent->hModel, "tag_weapon");
	CG_SetWeaponAnimFrame( &gun, weaponNum, ps, cent, weapon );
    // Fit the QC cuff around this rider's mechanical palm in the world model.
    if ( !(ci->qcGripTicks[0] && weapon->qcDefaultWeapon) &&
         (!ps || parent->hModel == cg.viewArmModel) && cent->currentState.weapon == WP_GAUNTLET &&
         cent->currentState.clientNum >= 0 && cent->currentState.clientNum < MAX_CLIENTS &&
         (!Q_stricmp(cgs.clientinfo[cent->currentState.clientNum].modelName,"iqm_anw_rig") || (!Q_stricmp(ci->modelName,"iqm_viw_rig") || !Q_stricmp(ci->modelName,"iqm_stw_rig") || !Q_stricmp(ci->modelName,"iqm_sow_rig") || !Q_stricmp(ci->modelName,"iqm_slw_rig") || !Q_stricmp(ci->modelName,"iqm_sbw_rig") || !Q_stricmp(ci->modelName,"iqm_rnw_rig") || !Q_stricmp(ci->modelName,"iqm_nyw_rig") || !Q_stricmp(ci->modelName,"iqm_kew_rig") || !Q_stricmp(ci->modelName,"iqm_gaw_rig") || !Q_stricmp(ci->modelName,"iqm_eiw_rig") || !Q_stricmp(ci->modelName,"iqm_dsw_rig") || !Q_stricmp(ci->modelName,"iqm_dkw_rig") || !Q_stricmp(ci->modelName,"iqm_clw_rig") || !Q_stricmp(ci->modelName,"iqm_atw_rig") || !Q_stricmp(cgs.clientinfo[cent->currentState.clientNum].modelName,"iqm_bjw_rig"))) &&
         !Q_stricmp(variantCvars[VC_GAUNTLET].string,"gau") ) {
        const qboolean athena = (!Q_stricmp(ci->modelName,"iqm_viw_rig") || !Q_stricmp(ci->modelName,"iqm_stw_rig") || !Q_stricmp(ci->modelName,"iqm_sow_rig") || !Q_stricmp(ci->modelName,"iqm_slw_rig") || !Q_stricmp(ci->modelName,"iqm_sbw_rig") || !Q_stricmp(ci->modelName,"iqm_rnw_rig") || !Q_stricmp(ci->modelName,"iqm_nyw_rig") || !Q_stricmp(ci->modelName,"iqm_kew_rig") || !Q_stricmp(ci->modelName,"iqm_gaw_rig") || !Q_stricmp(ci->modelName,"iqm_eiw_rig") || !Q_stricmp(ci->modelName,"iqm_dsw_rig") || !Q_stricmp(ci->modelName,"iqm_dkw_rig") || !Q_stricmp(ci->modelName,"iqm_clw_rig") || !Q_stricmp(ci->modelName,"iqm_atw_rig") || !Q_stricmp(cgs.clientinfo[cent->currentState.clientNum].modelName,"iqm_bjw_rig"));
        wornCuff = weapon->wornCuffIQM ? weapon->wornCuffIQM : trap_R_RegisterModel("models/weapons/qc/gau/anarki.md3");
        if (wornCuff) gun.hModel = wornCuff;
        VectorSet(cuffOffset,athena ? -6.2333f : -6.4714f,athena ? -.1556f : -.2735f,athena ? -.1389f : -.25f);
        for (int i=0;i<3;i++) VectorMA(gun.origin,cuffOffset[i],gun.axis[i],gun.origin);

    }
	if ( gun.hModel != weapon->weaponModel && gun.hModel != weapon->wornCuffIQM ) {
		gun.frame = gun.oldframe = 0;
		gun.backlerp = 0.0f;
	}
	qboolean indexPose = parent->hModel && (parent->hModel == ci->qcPoseModel[ps != NULL] ||
		(ps && parent->hModel == ci->qcGhostArms));
	const int dualFirst = ci->qcDualFirst[ps != NULL];
	const qboolean indexDual = indexPose && dualFirst > 0;
	const float dualWeight = indexDual ?
		(parent->oldframe >= dualFirst ? parent->backlerp : 0) +
		(parent->frame >= dualFirst ? 1-parent->backlerp : 0) : dual;
	const qboolean drawOffhand = indexDual ? dualWeight >= .55f : dual;
	if (indexPose) CG_IndexMechanism(&gun, weapon, cent, CG_QCGripBank(weaponNum), ps != NULL);
	if (ci->qcGripTicks[0] && weapon->qcDefaultWeapon &&
	    (indexPose || parent->hModel == ci->torsoModel || parent->hModel == cg.viewArmModel)) {
		heldScale = ci->qcGripScale[CG_QCGripBank(weaponNum)];
		for (int i=0;i<3;i++) VectorScale(gun.axis[i],heldScale,gun.axis[i]);
		gun.nonNormalizedAxes = qtrue;
		if (!indexPose) CG_LockGunRootToGrip(&gun);
	}
	if ( drawOffhand ) {
		const qboolean rigDual = !Q_stricmp(ci->modelName,"iqm_bjw_rig") &&
			(indexDual || !ps || parent->hModel == cg.viewArmModel);
		offhand = gun;
		if ( rigDual ) {
			CG_PositionEntityOnTag(&offhand, parent, parent->hModel, "tag_weapon2");
			offhand.backlerp = gun.backlerp;
			for (int i=0;i<3;i++) VectorMA(offhand.origin,cuffOffset[i],offhand.axis[i],offhand.origin);
			if (indexDual) {
				if (weaponNum == WP_GAUNTLET && weapon->leftCuffIQM) {
					offhand.hModel = weapon->leftCuffIQM;
				} else {
					for (int axis=0; axis<3; ++axis) VectorScale(offhand.axis[axis],heldScale,offhand.axis[axis]);
					offhand.nonNormalizedAxes = qtrue;
				}
			} else if ( ps && wornCuff ) {
				qhandle_t leftCuff = weapon->leftCuffIQM ? weapon->leftCuffIQM : trap_R_RegisterModel("models/weapons/qc/gau/bj_left.md3");
				if ( leftCuff ) offhand.hModel = leftCuff;
			}
		} else {
			const float *left = ps ? cg.refdef.viewaxis[1] : parent->axis[1];
			vec3_t offset;
			VectorSubtract(gun.origin, ps ? cg.refdef.vieworg : parent->origin, offset);
			VectorMA(gun.origin, -DotProduct(offset,left) - (ps ? 7 : 9), left, gun.origin);
			VectorMA(gun.origin, ps ? 14 : 18, left, offhand.origin);
		}
		if (indexDual && ci->qcDualAnimated && dual && weaponNum != WP_GAUNTLET &&
		    weapon->animIdle.numFrames && cent->muzzleFlashTime >= cent->pe.qcEquipStarted) {
			// The copied model also inherited the firing hand's mechanism animation.
			refEntity_t *resting = cg.afterliveLeftShot[slot] ? &gun : &offhand;
			resting->frame = resting->oldframe = weapon->animIdle.firstFrame;
			resting->backlerp = 0;
		}
		if ( offhand.hModel != weapon->weaponModel && offhand.hModel != weapon->wornCuffIQM && offhand.hModel != weapon->leftCuffIQM ) {
			offhand.frame = offhand.oldframe = 0;
			offhand.backlerp = 0.0f;
		}
		CG_AddWeaponWithPowerups( &offhand, &cent->currentState );
	}
	if (indexDual && cg_debugAnim.integer == 4 && slot == cg.clientNum) {
		CG_Printf("DualWeapon %d %d %d %.4f %d %d %d\n", weaponNum, ps != NULL, dual, dualWeight,
		          drawOffhand, dual && drawOffhand && cg.afterliveLeftShot[slot],
		          drawOffhand && offhand.hModel == weapon->leftCuffIQM);
	}
	if (cg_debugAnim.integer >= 3 && weapon->hasWeaponAnims) {
		CG_Printf("WeaponIQM slot=%d view=%d cuff=%d frame=%d next=%d lerp=%.3f scale=%.5f\n",
		          weaponNum, ps != NULL, gun.hModel == weapon->wornCuffIQM, gun.oldframe, gun.frame, gun.backlerp, heldScale);
	}
	CG_AddWeaponWithPowerups( &gun, &cent->currentState );
	if ( traceFlame ) CG_Printf("FlameLoadout %d %d gun\n", cg.time, ps != NULL);

	// add the spinning barrel
	if ( weapon->barrelModel ) {
		memset( &barrel, 0, sizeof( barrel ) );
		VectorCopy( parent->lightingOrigin, barrel.lightingOrigin );
		barrel.shadowPlane = parent->shadowPlane;
		barrel.renderfx = parent->renderfx;
		barrel.nonNormalizedAxes = gun.nonNormalizedAxes;

		barrel.hModel = weapon->barrelModel;
		angles[YAW] = 0;
		angles[PITCH] = 0;
		angles[ROLL] = CG_MachinegunSpinAngle( cent );
		AnglesToAxis( angles, barrel.axis );

		CG_PositionRotatedEntityOnTag( &barrel, &gun, weapon->weaponModel, "tag_barrel" );

		CG_AddWeaponWithPowerups( &barrel, &cent->currentState );
		if ( drawOffhand ) {
			AnglesToAxis( angles, barrel.axis );
			CG_PositionRotatedEntityOnTag( &barrel, &offhand, offhand.hModel, "tag_barrel" );
			CG_AddWeaponWithPowerups( &barrel, &cent->currentState );
		}
	}

	// retail 0x1005282d: the grapple's hook sits on tag_ammo unless the
	// player fires while the predicted weapon is the grapple (0x10052552)
	if ( weapon->attachedAmmoModel && weaponNum == WP_GRAPPLING_HOOK
		&& !( ( cent->currentState.eFlags & EF_FIRING ) && cg.predictedPlayerState.weapon == WP_GRAPPLING_HOOK ) ) {
		refEntity_t	hook;
		vec3_t		still = { 0, 0, 0 };
		memset( &hook, 0, sizeof( hook ) );
		VectorCopy( parent->lightingOrigin, hook.lightingOrigin );
		hook.shadowPlane = parent->shadowPlane;
		hook.renderfx = parent->renderfx;
		hook.nonNormalizedAxes = gun.nonNormalizedAxes;
		hook.hModel = weapon->attachedAmmoModel;
		AnglesToAxis( still, hook.axis );
		CG_PositionRotatedEntityOnTag( &hook, &gun, weapon->weaponModel, "tag_ammo" );
		CG_AddWeaponWithPowerups( &hook, &cent->currentState );
	}

	// make sure we aren't looking at cg.predictedPlayerEntity for LG
	nonPredictedCent = &cg_entities[cent->currentState.clientNum];

	// if the index of the nonPredictedCent is not the same as the clientNum
	// then this is a fake player (like on teh single player podiums), so
	// go ahead and use the cent
	if( ( nonPredictedCent - cg_entities ) != cent->currentState.clientNum ) {
		nonPredictedCent = cent;
	}

	// The fire event precedes weapon rendering. Keep the latest visible receiver
	// for each hand so the predicted shot and remote shots eject at the gun.
	if (cgs.qcMode && slot >= 0 && slot < MAX_CLIENTS && (weaponNum == WP_SHOTGUN || weaponNum == WP_BFG)
	    && (ps || cg.renderingThirdPerson || slot != cg.predictedPlayerState.clientNum)) {
		for (int hand = 0; hand <= (dual ? 1 : 0); ++hand) {
			const refEntity_t *held = hand ? &offhand : &gun;
			for (int side = 0; side < 2; ++side) {
				orientation_t port;
				vec3_t *origin = &cg.shotgunEjection[slot][hand].ports[side];
				if (weaponNum != WP_SHOTGUN || !trap_R_LerpTag(&port, held->hModel, held->oldframe, held->frame,
				    1 - held->backlerp, side ? "ValveBiped.weapon_shellloader_r" : "ValveBiped.weapon_shellloader_l")) {
					VectorSet(port.origin, 3.0f, side ? -0.8f : 0.8f, 0.8f);
				}
				VectorCopy(held->origin, *origin);
				for (int axis = 0; axis < 3; ++axis) VectorMA(*origin, port.origin[axis], held->axis[axis], *origin);
			}
			cg.shotgunEjection[slot][hand].weapon = weaponNum;
			cg.shotgunEjection[slot][hand].time = cg.time;
		}
	}
	if ( dual && drawOffhand && cg.afterliveLeftShot[slot] ) gun = offhand;

	const qcWeaponFx_t *fx = &qcWeaponFx[weaponNum];
	qboolean flipbook = cgs.qcMode && weapon->qcFlashFrames[0];
	int flashAge = cg.time - cent->muzzleFlashTime;
	if (cgs.qcMode && weaponNum == WP_GRENADE_LAUNCHER && cent->muzzleFlashTime > 0) {
		int lane = flashAge >= BG_TriboltDelay(2) ? 2 : flashAge >= BG_TriboltDelay(1) ? 1 : 0;
		flashAge -= BG_TriboltDelay(lane);
	}
	qboolean beamOn = weaponNum == WP_LIGHTNING && (nonPredictedCent->currentState.eFlags & EF_FIRING);
	int flashFrame = flashAge >= 0 && flashAge < 1000 ? flashAge * 30 / 1000 : -1;
	if (flipbook && beamOn) flashFrame = ((unsigned)cg.time * 3u / 100u) % fx->frames;
	// add the flash
	if ( ( weaponNum == WP_LIGHTNING || weaponNum == WP_GAUNTLET || weaponNum == WP_GRAPPLING_HOOK )
		&& ( nonPredictedCent->currentState.eFlags & EF_FIRING ) ) 
	{
		// continuous flash
	} else {
		// impulse flash
		qboolean expired = flipbook ? (cent->muzzleFlashTime <= 0 || flashFrame < 0 || flashFrame >= fx->frames)
		                            : flashAge > MUZZLE_FLASH_TIME;
		if ( expired && !cent->pe.railgunFlash
		&& weaponNum != WP_GRAPPLING_HOOK ) {
			return;
		}
	}

	memset( &flash, 0, sizeof( flash ) );
	VectorCopy( parent->lightingOrigin, flash.lightingOrigin );
	flash.shadowPlane = parent->shadowPlane;
	flash.renderfx = parent->renderfx;
	flash.nonNormalizedAxes = gun.nonNormalizedAxes;

	flash.hModel = weapon->flashModel;
	if (!flash.hModel && !flipbook) {
		return;
	}
	angles[YAW] = 0;
	angles[PITCH] = 0;
	angles[ROLL] = crandom() * 10;
	AnglesToAxis( angles, flash.axis );

	// colorize the railgun blast
	if ( weaponNum == WP_RAILGUN ) {
		flash.shaderRGBA[0] = 255 * ci->color1[0];
		flash.shaderRGBA[1] = 255 * ci->color1[1];
		flash.shaderRGBA[2] = 255 * ci->color1[2];
		flash.shaderRGBA[3] = 255;
	}

	CG_PositionRotatedEntityOnTag( &flash, &gun, gun.hModel, "tag_flash" );
	// Retail 0x10052b61: the view weapon's flash needs cg_muzzleFlash and a
	// drawn gun; other players' flashes always show.
	if ( !ps || ( cg_muzzleFlash.integer && cg_drawGun.integer ) ) {
		if (flipbook) {
			if ((cent->muzzleFlashTime > 0 || beamOn) && flashFrame >= 0 && flashFrame < fx->frames) {
				flash.reType = RT_SPRITE;
				flash.customShader = weapon->qcFlashFrames[flashFrame];
				flash.radius = fx->radius;
				flash.rotation = 0;
				trap_R_AddRefEntityToScene(&flash);
			}
		} else {
			trap_R_AddRefEntityToScene(&flash);
		}
		if ( cg_debugAnim.integer >= 3 && cgs.qcMode && weaponNum == WP_GRENADE_LAUNCHER )
			CG_Printf( "TriBolt flash view=%d age=%d frame=%d\n", ps != NULL, cg.time - cent->muzzleFlashTime, gun.frame );
	}

	// attach muzzle origin to tag_flash for grappling hook
	if ( cg_drawGun.integer || cg.renderingThirdPerson || cent->currentState.number != cg.predictedPlayerState.clientNum ) {
		VectorCopy( flash.origin, nonPredictedCent->pe.muzzleOrigin );
	}

	if ( ps || cg.renderingThirdPerson || cent->currentState.number != cg.predictedPlayerState.clientNum ) {
		int radius;

		// add lightning bolt
		CG_LightningBolt( nonPredictedCent, flash.origin );

		// add rail trail
		CG_SpawnRailTrail( cent, flash.origin );

		// use our own muzzle point as dlight origin 
		// and put it a bit closer to vieworigin to avoid bad normals near walls
		if ( ps && cent->currentState.number == cg.predictedPlayerState.clientNum ) {
			vec3_t	start, end, muzzle, forward, up;
			trace_t	tr;
			AngleVectors( cg.refdefViewAngles, forward, NULL, up );
			VectorMA( cg.refdef.vieworg, 14, forward, muzzle );
			if ( weaponNum == WP_LIGHTNING )
				VectorMA( muzzle, -8, up, muzzle );
			else
				VectorMA( muzzle, -6, up, muzzle );
			VectorMA( cg.refdef.vieworg, 14, forward, start );
			VectorMA( cg.refdef.vieworg, 28, forward, end );
			CG_Trace( &tr, start, NULL, NULL, end, cent->currentState.number, MASK_SHOT | CONTENTS_TRANSLUCENT );
			if ( tr.fraction != 1.0 ) {
				VectorMA( muzzle, -13.0 * ( 1.0 - tr.fraction ), forward, flash.origin );
			} else {
				VectorCopy( muzzle, flash.origin );
			}
		}

		if ( weaponNum == WP_MACHINEGUN ) // make it a bit less annoying
			radius = MG_FLASH_RADIUS + (rand() & WEAPON_FLASH_RADIUS_MOD);
		else
			radius = WEAPON_FLASH_RADIUS + (rand() & WEAPON_FLASH_RADIUS_MOD);

		// retail 0x10052c70: cg_muzzleFlash 0 also drops the view weapon's light
		if ( ( weapon->flashDlightColor[0] || weapon->flashDlightColor[1] || weapon->flashDlightColor[2] )
			&& ( !ps || cg_muzzleFlash.integer ) ) {
			trap_R_AddLightToScene( flash.origin, radius,
				weapon->flashDlightColor[0], weapon->flashDlightColor[1], weapon->flashDlightColor[2] );
		}
	}
}


/*
==============
CG_AddViewWeapon

Add the weapon, and flash for the player's view
==============
*/
// Athena's regular Gauntlet bank has a one-handed attack in TORSO_ATTACK.
// TORSO_ATTACK2 contains her left-handed hook throw in that same bank.
static int CG_AthenaGauntletFrame( const clientInfo_t *ci, int bankOffset, int frame ) {
	const animation_t *swing = &ci->animations[TORSO_ATTACK];
	const animation_t *throwAnim = &ci->animations[TORSO_ATTACK2];
	int phase = frame - bankOffset - throwAnim->firstFrame;
	if ( phase < 0 || phase >= throwAnim->numFrames || phase >= swing->numFrames ) {
		return frame;
	}
	return bankOffset + swing->firstFrame + phase;
}

// Scale the projected rig about the bottom centre. Uniform scaling about
// the eye would cancel out in perspective. Keep depth and near clipping intact.
static void CG_ScaleViewRig(refEntity_t *hand) {
	const float scale = Com_Clamp(50,130,cg_gunScale.integer) * .01f;
	if (scale == 1) return;
	const vec3_t *view = cg.refdef.viewaxis;
	const float bottom = tanf(cg.refdef.fov_y * (M_PI / 360.0));
	vec3_t relative;
	VectorSubtract(hand->origin,cg.refdef.vieworg,relative);
	for (int i=0;i<4;i++) {
		float *v = i<3 ? hand->axis[i] : relative;
		float y = DotProduct(v,view[1]);
		float z = DotProduct(v,view[2]) + bottom * DotProduct(v,view[0]);
		VectorMA(v,(scale-1)*y,view[1],v);
		VectorMA(v,(scale-1)*z,view[2],v);
	}
	VectorAdd(cg.refdef.vieworg,relative,hand->origin);
	hand->nonNormalizedAxes = qtrue;
}

// The berserk1 bank ends with 231 unarmed frames. The Index BACKup pivot
// in arms_qc coordinates is fixed across IN, both punches, locomotion and
// OUT. Use the same mix as the IQM pose, including when a weapon returns.
static void CG_FrameBerserkHands( refEntity_t *hand, const clientInfo_t *ci ) {
	const int first = ci->qcBerserkFirst[1];
	if ( !first || hand->hModel != ci->qcPoseModel[1] ) return;
	const float oldPose = hand->oldframe >= first && hand->oldframe < first + 231;
	const float newPose = hand->frame >= first && hand->frame < first + 231;
	const float weight = newPose + (oldPose - newPose) * hand->backlerp;
	if ( weight <= 0 ) return;

	// Remove only the equipped gun's translation. Use one fixed pivot for
	// both fists so each punch retains its full lateral travel.
	const vec3_t pivot = { 0.0f, 2.87f, -0.21f };
	const vec3_t gunOffset = { cg_gun_x.value, cg_gun_y.value, cg_gun_z.value };
	for ( int i = 0; i < 3; ++i ) {
		VectorMA( hand->origin, -weight * gunOffset[i], cg.refdef.viewaxis[i], hand->origin );
		VectorMA( hand->origin, -weight * pivot[i], hand->axis[i], hand->origin );
	}
}

static void CG_FrameQCViewWeapon( refEntity_t *hand, const clientInfo_t *ci, const centity_t *cent ) {
	const float halfX = tanf(cg.refdef.fov_x * (M_PI / 360.0));
	const float halfY = tanf(cg.refdef.fov_y * (M_PI / 360.0));
	const float aspect = (float)cg.refdef.width / cg.refdef.height;
	// The native arms were framed at 90 degrees in a 4:3 view. Keep the
	// corresponding vertical lens; wider viewports can show more at the sides.
	const float horizontal = halfX / (0.75f * aspect);
	const float vertical = halfY / 0.75f;
	const vec3_t *view = cg.refdef.viewaxis;
	vec3_t offset;
	CG_FrameBerserkHands( hand, ci );
	VectorSubtract(hand->origin, cg.refdef.vieworg, offset);
	VectorMA(hand->origin, DotProduct(offset, view[1]) * (horizontal - 1), view[1], hand->origin);
	VectorMA(hand->origin, DotProduct(offset, view[2]) * (vertical - 1), view[2], hand->origin);
	for (int i = 0; i < 3; ++i) {
		VectorMA(hand->axis[i], DotProduct(hand->axis[i], view[1]) * (horizontal - 1), view[1], hand->axis[i]);
		VectorMA(hand->axis[i], DotProduct(hand->axis[i], view[2]) * (vertical - 1), view[2], hand->axis[i]);
	}
	hand->nonNormalizedAxes = qtrue;
	CG_ScaleViewRig(hand);

	refEntity_t sword = {0};
	if ( !ci->flamePoseModel || !CG_FlameSwordPlacement(hand, ci, cent, qtrue, &sword) ) return;

	// Give the hand and prop the same near-plane clearance. Let the sweep
	// travel through the view edges without pushing the arms away from the body.
	char nearText[32];
	trap_Cvar_VariableStringBuffer("r_znear", nearText, sizeof(nearText));
	const float nearDistance = fmaxf(4.0f, atof(nearText)) + 1.0f;
	vec3_t bounds[2], relative;
	trap_R_ModelBounds(sword.hModel, bounds[0], bounds[1]);
	VectorSubtract(sword.origin, cg.refdef.vieworg, relative);
	float nearest = DotProduct(relative, view[0]);
	for (int i = 0; i < 3; ++i) {
		const float axis = DotProduct(sword.axis[i], view[0]);
		nearest += axis * bounds[axis < 0][i];
	}
	const float advance = fmaxf(0.0f, nearDistance - nearest);
	VectorMA(hand->origin, advance, view[0], hand->origin);
	if ( cg_debugAnim.integer == 4 ) {
		CG_Printf("FlameSwordEye %d %.2f %.2f %.3f %.3f %.3f %.3f\n", cg.time,
			cg.refdef.fov_x, cg.refdef.fov_y, nearest + advance, advance, horizontal, vertical);
	}
}

void CG_AddViewWeapon( playerState_t *ps ) {
	refEntity_t	hand;
	centity_t	*cent;
	const clientInfo_t *ci;
	const weaponInfo_t *weapon;
	vec3_t		fovOffset = {0};
	vec3_t		angles;

	if ( ps->persistant[PERS_TEAM] == TEAM_SPECTATOR ) {
		return;
	}

	if ( ps->pm_type == PM_INTERMISSION ) {
		return;
	}

	// no gun if in third person view or a camera is active
	//if ( cg.renderingThirdPerson || cg.cameraMode) {
	if ( cg.renderingThirdPerson ) {
		return;
	}


	// allow the gun to be completely removed
	if ( CG_WeaponScope() ) return;
	if ( !cg_drawGun.integer ) {
		vec3_t		origin;

		if ( ( cg.predictedPlayerState.eFlags & EF_FIRING )
		|| ps->weapon == WP_GRAPPLING_HOOK ) {
			// special hack for lightning gun and grappling hook...
			VectorCopy( cg.refdef.vieworg, origin );
			VectorMA( origin, -8, cg.refdef.viewaxis[2], origin );
			VectorCopy( origin, cg_entities[ps->clientNum].pe.muzzleOrigin );
			CG_LightningBolt( &cg_entities[ps->clientNum], origin );
		}
		return;
	}

	// don't draw if testing a gun model
	if ( cg.testGun ) {
		return;
	}

	cent = &cg.predictedPlayerEntity;	// &cg_entities[cg.snap->ps.clientNum];
	CG_RegisterWeapon( ps->weapon );
	weapon = &cg_weapons[ ps->weapon ];
	ci = &cgs.clientinfo[ps->clientNum];
	const qboolean ghostArms = ci->qcGhostArms && ps->pm_type == PM_NORMAL &&
		cg.afterliveGhostUntil > cg.time && cent->currentState.weapon == ps->weapon;
	const qboolean nativeArms = ghostArms || (cg.viewTorsoFrame == cg.clientFrame && cg.viewQCArms.hModel &&
		ps->pm_type == PM_NORMAL && cent->currentState.weapon == ps->weapon);
	if ( !nativeArms ) {
		if ( cgs.fov > 90.0f ) fovOffset[2] = -0.2f * (cgs.fov - 90.0f);
		else fovOffset[0] = -0.2f * (cgs.fov - 90.0f);
	}

	memset (&hand, 0, sizeof(hand));

	// set up gun position
	CG_CalculateWeaponPosition( hand.origin, angles );

	VectorMA( hand.origin, (cg_gun_x.value+fovOffset[0]), cg.refdef.viewaxis[0], hand.origin );
	VectorMA( hand.origin, cg_gun_y.value, cg.refdef.viewaxis[1], hand.origin );
	VectorMA( hand.origin, (cg_gun_z.value+fovOffset[2]), cg.refdef.viewaxis[2], hand.origin );

	AnglesToAxis( angles, hand.axis );

	// map torso animations to weapon animations
	if ( cg_gun_frame.integer ) {
		// development tool
		hand.frame = hand.oldframe = cg_gun_frame.integer;
		hand.backlerp = 0;
	} else {
		// get clientinfo for animation map
		ci = &cgs.clientinfo[ cent->currentState.clientNum ];
		hand.frame = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.frame );
		hand.oldframe = CG_MapTorsoToWeaponFrame( ci, cent->pe.torso.oldFrame );
		hand.backlerp = cent->pe.torso.backlerp;
	}

	hand.hModel = weapon->handsModel;
	hand.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON | RF_MINLIGHT;

	// Reuse the local champion's animated grip and ability poses. Anchor the
	// idle grip to camera space, so recoil and weapon switches remain animated.
	ci = &cgs.clientinfo[ps->clientNum];
	if (nativeArms) {
		// Native ego arms are already authored relative to the camera. The
		// independent animated Gun_pose tag places the held gun on this rig.
		hand.hModel = cg.viewQCArms.hModel;
		hand.oldframe = cg.viewQCArms.oldframe;
		hand.frame = cg.viewQCArms.frame;
		hand.backlerp = cg.viewQCArms.backlerp;
		if (ghostArms) {
			// The one-shot Index gesture starts and ends in the equipped grip.
			const float phase = Com_Clamp(0, 30, (2500 - (cg.afterliveGhostUntil - cg.time)) * .03f);
			const int sample = (int)phase;
			hand.hModel = ci->qcGhostArms;
			hand.oldframe = CG_QCGripBank(ps->weapon) * 31 + sample;
			hand.frame = hand.oldframe + (sample < 30);
			hand.backlerp = 1 - (phase - sample);
		}
		hand.customSkin = cg.viewTorso.customSkin;
		CG_FrameQCViewWeapon(&hand, ci, cent);
		VectorCopy(hand.origin, hand.oldorigin);
		if (cg.viewQCHook) CG_RecordHookHand(ps->clientNum, &hand);
		CG_TraceSupportHand(&hand, 1, ps->weapon);
		CG_AddRefEntityWithPowerups(&hand, &cent->currentState, ci->team);
	} else if (weapon->qcGripModel && cg.viewTorsoFrame == cg.clientFrame && cg.viewTorso.hModel &&
			ps->pm_type == PM_NORMAL && !Q_strncmp(ci->modelName,"iqm_",4)) {
		refEntity_t arms = cg.viewTorso;
		const qboolean hook = arms.hModel == cgs.media.athenaHookUpper;
		if (cg.viewArmSource != arms.hModel) {
			char path[MAX_QPATH];
			Com_sprintf(path,sizeof(path),"models/players/%s/%s.iqm",ci->modelName,hook ? "arms_hook" : "arms");
			cg.viewArmSource = arms.hModel;
			cg.viewArmModel = trap_FS_FOpenFile(path,NULL,FS_READ)>0 ? trap_R_RegisterModel(path) : 0;
		}
		int bank = CG_QCGripBank(ps->weapon);
		const int sourceBank = cg.viewGripTransition ? arms.oldframe / 256 : bank;
		const int targetBank = cg.viewGripTransition ? arms.frame / 256 : bank;
		const int stand = ci->animations[TORSO_STAND].firstFrame;
		const int idle = stand + sourceBank * 256;
		// Camera-space grip positions (forward, left, up) for the QC weapon banks.
		static const vec3_t gripPosition[] = {
			{ 9, -8, -6 },       // machinegun
			{ 12, -9, -8 },      // railgun
			{ 18, -4, -6 },      // gauntlet cuff
			{ 11, -8, -7 },      // heavy machinegun
			{ 10, -9, -7 },      // shotgun
			{ 10, -10, -7 },     // super shotgun
			{ 11, -7, -8 },      // nailgun
			{ 11, -7, -7 },      // super nailgun
			{ 10, -8, -6 },      // tri-bolt
			{ 10, -8, -7 },      // rocket launcher
			{ 12, -7, -9 }       // lightning gun
		};
		orientation_t grip;
		const float dualWeight = !Q_stricmp(ci->modelName,"iqm_bjw_rig") ?
			(arms.oldframe >= 11*256 ? arms.backlerp : 0) +
			(arms.frame >= 11*256 ? 1-arms.backlerp : 0) : 0;
		const int otherIdle = stand + targetBank * 256 + (dualWeight > 0 ? 11*256 : 0);
		const float gripFraction = cg.viewGripTransition ? 1 - arms.backlerp : dualWeight;
		if (cg.viewArmModel && trap_R_LerpTag(&grip,ci->torsoModel,idle,otherIdle,gripFraction,"tag_weapon")) {
			vec3_t inverse[3];
			for (int i=0;i<3;i++) for (int j=0;j<3;j++) inverse[i][j]=grip.axis[j][i];
			MatrixMultiply(inverse, hand.axis, arms.axis);
			vec3_t position;
			VectorCopy( gripPosition[sourceBank], position );
			if ( sourceBank != targetBank ) {
				vec3_t delta;
				VectorSubtract( gripPosition[targetBank], position, delta );
				VectorMA( position, gripFraction, delta, position );
			}
			float lateral = position[1];
			orientation_t offhand;
			if (dualWeight > 0 && trap_R_LerpTag(&offhand, ci->torsoModel, otherIdle, otherIdle, 1, "tag_weapon2")) {
				vec3_t spacing;
				VectorSubtract(offhand.origin, grip.origin, spacing);
				lateral += dualWeight*(-0.5f * DotProduct(spacing, grip.axis[1])-lateral);
			}
			if (ps->weapon == WP_GAUNTLET && CG_BerserkVisible(ps->clientNum)) {
				VectorCopy( gripPosition[0], position );
				lateral = position[1];
			}
			VectorMA(hand.origin,position[0],hand.axis[0],arms.origin);
			VectorMA(arms.origin,lateral,hand.axis[1],arms.origin);
			VectorMA(arms.origin,position[2],hand.axis[2],arms.origin);
			for (int i=0;i<3;i++) VectorMA(arms.origin,-grip.origin[i],arms.axis[i],arms.origin);
			CG_ScaleViewRig(&arms);
			VectorCopy(arms.origin,arms.oldorigin);
			arms.renderfx = hand.renderfx;
			arms.hModel = cg.viewArmModel;
			// The hook reserves torsoTimer during wind-up, then supplies its
			// own arm model in flight. A normal Gauntlet hit has no such lock.
			if ( !hook && ps->weapon == WP_GAUNTLET && ps->torsoTimer == 0 &&
					!Q_stricmp(ci->modelName,"iqm_atw_rig") ) {
				arms.oldframe = CG_AthenaGauntletFrame(ci, bank*256, arms.oldframe);
				arms.frame = CG_AthenaGauntletFrame(ci, bank*256, arms.frame);
			}
			if (hook || (ci->hasHookGripPose && (arms.frame%256==215 || arms.oldframe%256==215)))
				CG_RecordHookHand(ps->clientNum, &arms);
			CG_TraceSupportHand(&arms,1,ps->weapon);
			CG_AddRefEntityWithPowerups(&arms,&cent->currentState,ci->team);
			hand = arms;
		}
	}
	if ( cg_debugAnim.integer == 4 && cg.viewTorsoFrame == cg.clientFrame && hand.hModel &&
	     (nativeArms || hand.hModel == cg.viewArmModel) ) {
		CG_Printf("RosterPose %d 1 %s %d %d %d %d %d %d %d %d\n", cg.time, ci->modelName,
			cg.viewRosterLegsFrame, cent->currentState.legsAnim & ~ANIM_TOGGLEBIT, ps->weapon,
			hand.hModel, hand.oldframe, hand.frame, nativeArms, cg.viewRosterAbility);
	}
	// add everything onto the hand
	CG_AddPlayerWeapon( &hand, ps, &cg.predictedPlayerEntity, ps->persistant[PERS_TEAM] );
}

/*
===================================================================================================

WEAPON EVENTS

===================================================================================================
*/

/*
================
CG_FireWeapon

Caused by an EV_FIRE_WEAPON event
================
*/
void CG_FireWeapon( centity_t *cent ) {
	entityState_t *ent;
	int				c;
	weaponInfo_t	*weap;

	ent = &cent->currentState;
	if ( ent->weapon == WP_NONE ) {
		return;
	}
	if ( ent->weapon >= WP_NUM_WEAPONS ) {
		CG_Error( "CG_FireWeapon: ent->weapon >= WP_NUM_WEAPONS" );
		return;
	}
	weap = &cg_weapons[ ent->weapon ];

	if ( ent->number >= 0 && ent->number < MAX_CLIENTS && cent != &cg.predictedPlayerEntity ) {
		// point from external event to client entity
		cent = &cg_entities[ ent->number ];
	}

	// mark the entity as muzzle flashing, so when it is added it will
	// append the flash to the weapon model
	cent->muzzleFlashTime = cg.time;
	if (CG_QCGripBank(ent->weapon) == 5) cent->qcDoubleBarrelShot ^= 1;
	if ( cent->currentState.clientNum >= 0 && cent->currentState.clientNum < MAX_CLIENTS &&
		cg.afterliveDualUntil[cent->currentState.clientNum] > cg.time ) {
		cg.afterliveLeftShot[cent->currentState.clientNum] = !cg.afterliveLeftShot[cent->currentState.clientNum];
	}

	// lightning gun only does this this on initial press
	if ( ent->weapon == WP_LIGHTNING ) {
		if ( cent->pe.lightningFiring ) {
			return;
		}
	}

	// play quad sound if needed
	if ( cent->currentState.powerups & ( 1 << PW_QUAD ) ) {
		trap_S_StartSound (NULL, cent->currentState.number, CHAN_ITEM, cgs.media.quadSound );
	}

	// play a sound
	for ( c = 0 ; c < ARRAY_LEN( weap->flashSound ) ; c++ ) {
		if ( !weap->flashSound[c] ) {
			break;
		}
	}
	if ( c > 0 ) {
		c = rand() % c;
		if ( weap->flashSound[c] )
		{
			trap_S_StartSound( NULL, ent->number, CHAN_WEAPON, weap->flashSound[c] );
		}
	}

	// do brass ejection
	if ( weap->ejectBrassFunc && cg_brassTime.integer > 0 ) {
		weap->ejectBrassFunc( cent );
	}
}


/*
=================
CG_MissileHitWall

Caused by an EV_MISSILE_MISS event, or directly by local bullet tracing
=================
*/
static void CG_MissileImpact( weapon_t weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType, sfxHandle_t grenadeSound ) {
	qhandle_t		mod;
	qhandle_t		mark;
	qhandle_t		shader;
	sfxHandle_t		sfx;
	float			radius;
	float			light;
	vec3_t			lightColor;
	localEntity_t	*le;
	int				r;
	qboolean		alphaFade;
	qboolean		isSprite;
	int				duration;
	vec3_t			sprOrg;
	vec3_t			sprVel;

	mark = 0;
	radius = 32;
	sfx = 0;
	mod = 0;
	shader = 0;
	light = 0;
	lightColor[0] = 1;
	lightColor[1] = 1;
	lightColor[2] = 0;

	// set defaults
	isSprite = qfalse;
	duration = 600;
	if (cgs.qcMode && weapon > WP_NONE && weapon < WP_NUM_WEAPONS && qcWeaponFx[weapon].impactFrames)
		CG_RegisterWeapon(weapon);

	switch ( weapon ) {
	default:
#ifdef MISSIONPACK
	case WP_NAILGUN:
		if( soundType == IMPACTSOUND_FLESH ) {
			sfx = cgs.media.sfx_nghitflesh;
		} else if( soundType == IMPACTSOUND_METAL ) {
			sfx = cgs.media.sfx_nghitmetal;
		} else {
			sfx = cgs.media.sfx_nghit;
		}
		mark = cgs.media.holeMarkShader;
		radius = 12;
		break;
#endif
	case WP_LIGHTNING:
		// no explosion at LG impact, it is added with the beam
		r = rand() & 3;
		if ( r < 2 ) {
			sfx = cgs.media.sfx_lghit2;
		} else if ( r == 2 ) {
			sfx = cgs.media.sfx_lghit1;
		} else {
			sfx = cgs.media.sfx_lghit3;
		}
		mark = cgs.media.holeMarkShader;
		radius = 12;
		break;
#ifdef MISSIONPACK
	case WP_PROX_LAUNCHER:
		mod = cgs.media.dishFlashModel;
		shader = cgs.media.grenadeExplosionShader;
		sfx = cgs.media.sfx_proxexp;
		mark = cgs.media.burnMarkShader;
		radius = 64;
		light = 300;
		isSprite = qtrue;
		break;
#endif
	case WP_GRENADE_LAUNCHER:
		mod = cgs.media.dishFlashModel;
		shader = cgs.media.grenadeExplosionShader;
		sfx = grenadeSound;
		mark = cgs.media.burnMarkShader;
		radius = 64;
		light = GL_EXPLOSION_RADIUS;
		isSprite = qtrue;
		break;
	case WP_ROCKET_LAUNCHER:
		mod = cgs.media.dishFlashModel;
		shader = cgs.media.rocketExplosionShader;
		sfx = cgs.media.sfx_rockexp;
		mark = cgs.media.burnMarkShader;
		radius = 64;
		light = RL_EXPLOSION_RADIUS;
		isSprite = qtrue;
		duration = 1000;
		lightColor[0] = 1.0;
		lightColor[1] = 0.75;
		lightColor[2] = 0.0;
		if ( cg_rocketStyle.integer == 2 && !(cgs.qcMode && cg_weapons[weapon].qcImpactFrames[0]) ) {
			// explosion sprite animation
			VectorMA( origin, 24, dir, sprOrg );
			VectorScale( dir, 64, sprVel );

			CG_ParticleExplosion( "explode1", sprOrg, sprVel, 1400, 20, 30 );
		}
		break;
	case WP_RAILGUN:
		mod = cgs.media.ringFlashModel;
		shader = cgs.media.railExplosionShader;
		sfx = cgs.media.sfx_plasmaexp;
		mark = cgs.media.energyMarkShader;
		radius = 24;
		break;
	case WP_PLASMAGUN:
		mod = cgs.media.ringFlashModel;
		shader = cgs.media.plasmaExplosionShader;
		sfx = cgs.media.sfx_plasmaexp;
		mark = cgs.media.energyMarkShader;
		radius = 16;
		break;
	case WP_BFG:
		mod = cgs.media.dishFlashModel;
		shader = cgs.media.bfgExplosionShader;
		sfx = cgs.media.sfx_rockexp;
		mark = cgs.media.burnMarkShader;
		radius = 32;
		light = BFG_EXPLOSION_RADIUS;
		lightColor[0] = 0.2f;
		lightColor[1] = 1.0f;
		lightColor[2] = 0.2f;
		isSprite = qtrue;
		break;
	case WP_SHOTGUN:
		mod = cgs.media.bulletFlashModel;
		shader = cgs.media.bulletExplosionShader;
		mark = cgs.media.bulletMarkShader;
		sfx = 0;
		radius = 4;
		break;

#ifdef MISSIONPACK
	case WP_CHAINGUN:
		mod = cgs.media.bulletFlashModel;
		if( soundType == IMPACTSOUND_FLESH ) {
			sfx = cgs.media.sfx_chghitflesh;
		} else if( soundType == IMPACTSOUND_METAL ) {
			sfx = cgs.media.sfx_chghitmetal;
		} else {
			sfx = cgs.media.sfx_chghit;
		}
		mark = cgs.media.bulletMarkShader;

		r = rand() & 3;
		if ( r < 2 ) {
			sfx = cgs.media.sfx_ric1;
		} else if ( r == 2 ) {
			sfx = cgs.media.sfx_ric2;
		} else {
			sfx = cgs.media.sfx_ric3;
		}

		radius = 8;
		break;
#endif

	case WP_MACHINEGUN:
		mod = cgs.media.bulletFlashModel;
		shader = cgs.media.bulletExplosionShader;
		mark = cgs.media.bulletMarkShader;

		r = rand() & 3;
		if ( r == 0 ) {
			sfx = cgs.media.sfx_ric1;
		} else if ( r == 1 ) {
			sfx = cgs.media.sfx_ric2;
		} else {
			sfx = cgs.media.sfx_ric3;
		}

		radius = 8;
		break;
	}

	if ( sfx ) {
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, sfx );
	}

	//
	// create the explosion
	//
	if ( cgs.qcMode && weapon > WP_NONE && weapon < WP_NUM_WEAPONS && cg_weapons[weapon].qcImpactFrames[0] ) {
		const qcWeaponFx_t *fx = &qcWeaponFx[weapon];
		le = CG_AllocLocalEntity();
		le->leType = LE_EXPLOSION;
		le->startTime = cg.time;
		le->endTime = cg.time + (fx->impactFrames * 1000 + 29) / 30;
		le->impactFrames = cg_weapons[weapon].qcImpactFrames;
		le->numImpactFrames = fx->impactFrames;
		le->refEntity.reType = RT_SPRITE;
		le->refEntity.radius = fx->impactRadius;
		// Keep the camera-facing quad clear of the surface at oblique hits.
		VectorMA(origin, fx->impactRadius * 0.57f, dir, le->refEntity.origin);
		le->light = light;
		VectorCopy(lightColor, le->lightColor);
	} else if ( mod ) {
		le = CG_MakeExplosion( origin, dir, mod, shader, duration, isSprite );
		le->light = light;
		VectorCopy( lightColor, le->lightColor );
		if ( weapon == WP_RAILGUN ) {
			// colorize with client color
			VectorCopy( cgs.clientinfo[clientNum].color1, le->color );
			le->refEntity.shaderRGBA[0] = le->color[0] * 255;
			le->refEntity.shaderRGBA[1] = le->color[1] * 255;
			le->refEntity.shaderRGBA[2] = le->color[2] * 255;
			le->refEntity.shaderRGBA[3] = 255;
		}
	}

	//
	// impact mark
	//
	alphaFade = (mark == cgs.media.energyMarkShader);	// plasma fades alpha, all others fade color
	if ( weapon == WP_RAILGUN ) {
		float	*color;

		// colorize with client color
		color = cgs.clientinfo[ clientNum ].color1; // was color2

		CG_ImpactMark( mark, origin, dir, random()*360, color[0], color[1], color[2], 1.0, alphaFade, radius, qfalse );
	} else {
		CG_ImpactMark( mark, origin, dir, random()*360, 1.0, 1.0, 1.0, 1.0, alphaFade, radius, qfalse );
	}
}


void CG_MissileHitWall( weapon_t weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType ) {
	CG_MissileImpact( weapon, clientNum, origin, dir, soundType, cgs.media.sfx_rockexp );
}

void CG_TriboltExplosion( vec3_t origin, vec3_t dir ) {
	CG_RegisterWeapon( WP_GRENADE_LAUNCHER );
	CG_MissileImpact( WP_GRENADE_LAUNCHER, 0, origin, dir, IMPACTSOUND_DEFAULT, cgs.media.triboltExplosionSound );
}

/*
=================
CG_MissileHitPlayer
=================
*/
void CG_MissileHitPlayer( int weapon, vec3_t origin, vec3_t dir, int entityNum ) {
	CG_Bleed( origin, entityNum );

	// some weapons will make an explosion with the blood, while
	// others will just make the blood
	switch ( weapon ) {
	case WP_GRENADE_LAUNCHER:
	case WP_ROCKET_LAUNCHER:
	case WP_PLASMAGUN:
	case WP_BFG:
#ifdef MISSIONPACK
	case WP_NAILGUN:
	case WP_CHAINGUN:
	case WP_PROX_LAUNCHER:
#endif
		CG_MissileHitWall( weapon, 0, origin, dir, IMPACTSOUND_FLESH );
		break;
	default:
		break;
	}
}



/*
============================================================================

SHOTGUN TRACING

============================================================================
*/

/*
================
CG_ShotgunPellet
================
*/
static void CG_ShotgunPellet( vec3_t start, vec3_t end, int skipNum ) {
	trace_t		tr;
	int sourceContentType, destContentType;

	CG_Trace( &tr, start, NULL, NULL, end, skipNum, MASK_SHOT );

	sourceContentType = CG_PointContents( start, 0 );
	destContentType = CG_PointContents( tr.endpos, 0 );

	// FIXME: should probably move this cruft into CG_BubbleTrail
	if ( sourceContentType == destContentType ) {
		if ( sourceContentType & CONTENTS_WATER ) {
			CG_BubbleTrail( start, tr.endpos, 32 );
		}
	} else if ( sourceContentType & CONTENTS_WATER ) {
		trace_t trace;

		trap_CM_BoxTrace( &trace, end, start, NULL, NULL, 0, CONTENTS_WATER );
		CG_BubbleTrail( start, trace.endpos, 32 );
	} else if ( destContentType & CONTENTS_WATER ) {
		trace_t trace;

		trap_CM_BoxTrace( &trace, start, end, NULL, NULL, 0, CONTENTS_WATER );
		CG_BubbleTrail( tr.endpos, trace.endpos, 32 );
	}

	if (  tr.surfaceFlags & SURF_NOIMPACT ) {
		return;
	}

	if ( cg_entities[tr.entityNum].currentState.eType == ET_PLAYER ) {
		CG_MissileHitPlayer( WP_SHOTGUN, tr.endpos, tr.plane.normal, tr.entityNum );
	} else {
		if ( tr.surfaceFlags & SURF_NOIMPACT ) {
			// SURF_NOIMPACT will not make a flame puff or a mark
			return;
		}
		if ( tr.surfaceFlags & SURF_METALSTEPS ) {
			CG_MissileHitWall( WP_SHOTGUN, 0, tr.endpos, tr.plane.normal, IMPACTSOUND_METAL );
		} else {
			CG_MissileHitWall( WP_SHOTGUN, 0, tr.endpos, tr.plane.normal, IMPACTSOUND_DEFAULT );
		}
	}
}

/*
================
CG_ShotgunPattern

Perform the same traces the server did to locate the
hit splashes
================
*/
/* Retail 0x10055650: origin2 is the aim point. Twenty pellets on three
 * rings, as the server's pattern: six at radius 4000 (angle (i - 20) pi/3),
 * six at 8000 (i pi/3 + 30), eight at 12000 (i pi/4), 131072 units out,
 * each jittered by crandom * 0.4, 0.3 or 0.2 of the radius from the event
 * seed. cg_trueShotgun drops the jitter (the seed still advances), which
 * reproduces the server's pellets exactly. */
static void CG_ShotgunPattern( vec3_t origin, vec3_t origin2, int seed, int otherEntNum ) {
	int			i, j, radius;
	double		base[3], angle;
	float		fangle, across, along, jitter, crandA, crandB;
	vec3_t		end;
	vec3_t		forward, right, up;

	VectorSubtract( origin2, origin, forward );
	VectorNormalize( forward );
	PerpendicularVector( right, forward );
	CrossProduct( forward, right, up );

	// the Quake Champions rings, traced as the server's QC_ShotgunBlast
	if ( cgs.qcMode ) {
		vec3_t start;
		BG_QCShotgunAxes( forward, right, up );	// the same upright axes as the server
		for ( i = 0; i < QC_SHOTGUN_PELLETS; i++ ) {
			BG_QCShotgunOffset( i, &across, &along );
			for ( j = 0; j < 3; j++ ) {
				start[j] = origin[j] + ( right[j] * across + up[j] * along ) * QC_SHOTGUN_NEAR_SPREAD;
				end[j] = origin[j] + forward[j] * QC_SHOTGUN_RANGE
					+ ( right[j] * across + up[j] * along ) * ( QC_SHOTGUN_SPREAD * QC_SHOTGUN_RANGE / 8192.0f );
			}
			CG_ShotgunPellet( start, end, otherEntNum );
		}
		return;
	}
	for ( j = 0; j < 3; j++ ) {
		base[j] = forward[j] * 131072.0;
	}

	for ( i = 0 ; i < 20 ; i++ ) {
		if ( i < 6 ) {
			angle = ( i - 20 ) * 1.0471975803375244;
			radius = 4000;
			jitter = 0.4f;
		} else if ( i < 12 ) {
			angle = 1.0471975803375244 * i + 30.0;
			radius = 8000;
			jitter = 0.3f;
		} else {
			angle = i * 0.7853981852531433;
			radius = 12000;
			jitter = 0.2f;
		}
		if ( cg_trueShotgun.integer ) {
			jitter = 0;
		}
		fangle = (float)angle;
		crandA = Q_crandom( &seed );
		across = (float)( ( cos( fangle ) + crandA * jitter ) * radius );
		crandB = Q_crandom( &seed );
		along = (float)( ( sin( fangle ) + crandB * jitter ) * radius );
		for ( j = 0; j < 3; j++ ) {
			end[j] = (float)( origin[j] + base[j] );
			end[j] = (float)( (double)right[j] * across + end[j] );
			end[j] = (float)( (double)up[j] * along + end[j] );
		}
		CG_ShotgunPellet( origin, end, otherEntNum );
	}
}

/*
==============
CG_ShotgunFire
==============
*/
void CG_ShotgunFire( entityState_t *es ) {
	vec3_t	v;
	int		contents;

	VectorSubtract( es->origin2, es->pos.trBase, v );
	VectorNormalize( v );
	VectorScale( v, 32, v );
	VectorAdd( es->pos.trBase, v, v );
	// retail 0x1005598c: cg_smoke_SG turns the muzzle smoke off
	if ( cg_smoke_SG.integer && cgs.glconfig.hardwareType != GLHW_RAGEPRO ) {
		// ragepro can't alpha fade, so don't even bother with smoke
		vec3_t			up;

		contents = CG_PointContents( es->pos.trBase, 0 );
		if ( !( contents & CONTENTS_WATER ) ) {
			VectorSet( up, 0, 0, 8 );
			CG_SmokePuff( v, up, 32, 1, 1, 1, 0.33f, 900, cg.time, 0, LEF_PUFF_DONT_SCALE, cgs.media.shotgunSmokePuffShader );
		}
	}
	CG_ShotgunPattern( es->pos.trBase, es->origin2, es->eventParm, es->otherEntityNum );
}

/*
============================================================================

BULLETS

============================================================================
*/


/*
===============
CG_Tracer
===============
*/
void CG_Tracer( vec3_t source, vec3_t dest ) {
	vec3_t		forward, right;
	polyVert_t	verts[4];
	vec3_t		line;
	float		len, begin, end;
	vec3_t		start, finish;
	vec3_t		midpoint;

	// tracer
	VectorSubtract( dest, source, forward );
	len = VectorNormalize( forward );

	// start at least a little ways from the muzzle
	if ( len < 100 ) {
		return;
	}
	begin = 50 + random() * (len - 60);
	end = begin + cg_tracerLength.value;
	if ( end > len ) {
		end = len;
	}
	VectorMA( source, begin, forward, start );
	VectorMA( source, end, forward, finish );

	line[0] = DotProduct( forward, cg.refdef.viewaxis[1] );
	line[1] = DotProduct( forward, cg.refdef.viewaxis[2] );

	VectorScale( cg.refdef.viewaxis[1], line[1], right );
	VectorMA( right, -line[0], cg.refdef.viewaxis[2], right );
	VectorNormalize( right );

	VectorMA( finish, cg_tracerWidth.value, right, verts[0].xyz );
	verts[0].st[0] = 0;
	verts[0].st[1] = 1;
	verts[0].modulate[0] = 255;
	verts[0].modulate[1] = 255;
	verts[0].modulate[2] = 255;
	verts[0].modulate[3] = 255;

	VectorMA( finish, -cg_tracerWidth.value, right, verts[1].xyz );
	verts[1].st[0] = 1;
	verts[1].st[1] = 0;
	verts[1].modulate[0] = 255;
	verts[1].modulate[1] = 255;
	verts[1].modulate[2] = 255;
	verts[1].modulate[3] = 255;

	VectorMA( start, -cg_tracerWidth.value, right, verts[2].xyz );
	verts[2].st[0] = 1;
	verts[2].st[1] = 1;
	verts[2].modulate[0] = 255;
	verts[2].modulate[1] = 255;
	verts[2].modulate[2] = 255;
	verts[2].modulate[3] = 255;

	VectorMA( start, cg_tracerWidth.value, right, verts[3].xyz );
	verts[3].st[0] = 0;
	verts[3].st[1] = 0;
	verts[3].modulate[0] = 255;
	verts[3].modulate[1] = 255;
	verts[3].modulate[2] = 255;
	verts[3].modulate[3] = 255;

	trap_R_AddPolyToScene( cgs.media.tracerShader, 4, verts );

	midpoint[0] = ( start[0] + finish[0] ) * 0.5;
	midpoint[1] = ( start[1] + finish[1] ) * 0.5;
	midpoint[2] = ( start[2] + finish[2] ) * 0.5;

	// add the tracer sound
	trap_S_StartSound( midpoint, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.tracerSound );

}


/*
======================
CG_CalcMuzzlePoint
======================
*/
static qboolean	CG_CalcMuzzlePoint( int entityNum, vec3_t muzzle ) {
	vec3_t		forward;
	centity_t	*cent;
	int			anim;

	if ( entityNum == cg.snap->ps.clientNum ) {
		VectorCopy( cg.snap->ps.origin, muzzle );
		muzzle[2] += cg.snap->ps.viewheight;
		AngleVectors( cg.snap->ps.viewangles, forward, NULL, NULL );
		VectorMA( muzzle, 14, forward, muzzle );
		return qtrue;
	}

	cent = &cg_entities[entityNum];
	if ( !cent->currentValid ) {
		return qfalse;
	}

	VectorCopy( cent->currentState.pos.trBase, muzzle );

	AngleVectors( cent->currentState.apos.trBase, forward, NULL, NULL );
	anim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
	if ( anim == LEGS_WALKCR || anim == LEGS_IDLECR ) {
		muzzle[2] += CROUCH_VIEWHEIGHT;
	} else {
		muzzle[2] += DEFAULT_VIEWHEIGHT;
	}

	VectorMA( muzzle, 14, forward, muzzle );

	return qtrue;

}

/*
======================
CG_Bullet

Renders bullet effects.
======================
*/
void CG_Bullet( vec3_t end, int sourceEntityNum, vec3_t normal, qboolean flesh, int fleshEntityNum ) {
	trace_t trace;
	int sourceContentType, destContentType;
	vec3_t		start;

	// if the shooter is currently valid, calc a source point and possibly
	// do trail effects
	if ( sourceEntityNum >= 0 && cg_tracerChance.value > 0 ) {
		if ( CG_CalcMuzzlePoint( sourceEntityNum, start ) ) {
			sourceContentType = CG_PointContents( start, 0 );
			destContentType = CG_PointContents( end, 0 );

			// do a complete bubble trail if necessary
			if ( ( sourceContentType == destContentType ) && ( sourceContentType & CONTENTS_WATER ) ) {
				CG_BubbleTrail( start, end, 32 );
			}
			// bubble trail from water into air
			else if ( ( sourceContentType & CONTENTS_WATER ) ) {
				trap_CM_BoxTrace( &trace, end, start, NULL, NULL, 0, CONTENTS_WATER );
				CG_BubbleTrail( start, trace.endpos, 32 );
			}
			// bubble trail from air into water
			else if ( ( destContentType & CONTENTS_WATER ) ) {
				trap_CM_BoxTrace( &trace, start, end, NULL, NULL, 0, CONTENTS_WATER );
				CG_BubbleTrail( trace.endpos, end, 32 );
			}

			// draw a tracer
			if ( random() < cg_tracerChance.value ) {
				CG_Tracer( start, end );
			}
		}
	}

	// impact splash and mark
	if ( flesh ) {
		CG_Bleed( end, fleshEntityNum );
	} else {
		CG_MissileHitWall( WP_MACHINEGUN, 0, end, normal, IMPACTSOUND_DEFAULT );
	}

}
