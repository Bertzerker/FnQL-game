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
Athena's Grappling Hook, built from the shared AfterLive glow and line
shaders:
  flight   a bright hook head with a short tracer and a cable from Athena's
           hand that whips in a travelling wave behind the head
  latched  a taut cable with a light shimmer running towards the hook, a
           pulsing anchor glow
  latch    a burst of sparks and a flash where the hook bites
*/

#include "cg_local.h"

#define HOOK_CABLE_SEGMENTS 14

static const vec4_t hookCable = { 0.72f, 0.88f, 1.0f, 0.85f };
static const vec4_t hookHead = { 1.0f, 0.95f, 0.8f, 1.0f };
static const vec4_t hookSpark = { 1.0f, 0.78f, 0.35f, 0.95f };

static void HookSprite( const vec3_t origin, float radius, const vec4_t color ) {
	refEntity_t sprite = { 0 };
	int i;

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

static void HookBeam( const vec3_t start, const vec3_t end, float width, const vec4_t color ) {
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

static struct { int time; vec3_t origin; } hookHands[MAX_CLIENTS];
static centity_t *viewHook;
static int viewWristFrame = -1;
static vec3_t viewWrist;

void CG_RecordHookHand( int owner, const refEntity_t *torso ) {
	orientation_t palm;
	if ( !trap_R_LerpTag( &palm, torso->hModel, torso->oldframe, torso->frame,
			1 - torso->backlerp, "DEF-hand.L" ) ) return;
	// The Rigify hand joint starts at the wrist. The centre of Athena's
	// lowpoly glove is 3.4 units along its local finger axis.
	VectorMA( palm.origin, 3.4f, palm.axis[1], palm.origin );
	VectorCopy( torso->origin, hookHands[owner].origin );
	for ( int i = 0; i < 3; ++i )
		VectorMA( hookHands[owner].origin, palm.origin[i], torso->axis[i], hookHands[owner].origin );
	hookHands[owner].time = cg.time;
	if (torso->renderfx & RF_FIRST_PERSON) {
		VectorCopy(hookHands[owner].origin,viewWrist);
		viewWristFrame = cg.clientFrame;
	}
}

static void HookHand( int owner, vec3_t hand ) {
	if ( owner == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		if (cg_drawGun.integer && viewWristFrame == cg.clientFrame) {
			VectorCopy(viewWrist, hand);
			return;
		}
		VectorMA( cg.refdef.vieworg, 17, cg.refdef.viewaxis[0], hand );
		VectorMA( hand, 6, cg.refdef.viewaxis[1], hand );
		hand[2] += 9;
		return;
	}
	if ( hookHands[owner].time > 0 && cg.time >= hookHands[owner].time && cg.time-hookHands[owner].time < 100 ) {
		VectorCopy( hookHands[owner].origin, hand );
		return;
	}
	VectorCopy( cg_entities[owner].lerpOrigin, hand );
	hand[2] += 14;
}

static qboolean DrawHook( centity_t *cent ) {
	const entityState_t *state = &cent->currentState;
	const qboolean latched = state->pos.trType == TR_STATIONARY && state->time2;
	const int owner = state->otherEntityNum;
	vec3_t hand, delta, side, up, previous, point;
	vec4_t color;
	float length;
	int i;

	if ( state->generic1 != AFTERLIVE_HOOK_MARKER || !cgs.media.afterliveGlowShader || !cgs.media.afterliveLineShader
		|| owner < 0 || owner >= MAX_CLIENTS ) {
		return qfalse;
	}
	if (state->frame) return qtrue;
	HookHand( owner, hand );
	if (cg_debugAnim.integer == 4 && owner == cg.clientNum) {
		const qboolean ego = !cg.renderingThirdPerson;
		const qboolean attached = ego ? viewWristFrame == cg.clientFrame :
			hookHands[owner].time > 0 && cg.time - hookHands[owner].time < 100;
		CG_Printf("HookCable %d %d %d\n", ego, latched, attached);
	}
	VectorSubtract( cent->lerpOrigin, hand, delta );
	length = VectorNormalize( delta );
	PerpendicularVector( side, delta );
	CrossProduct( delta, side, up );

	// cable: a travelling wave while the hook flies, taut with a shimmer once latched
	VectorCopy( hand, previous );
	for ( i = 1; i <= HOOK_CABLE_SEGMENTS; ++i ) {
		const float t = i / (float)HOOK_CABLE_SEGMENTS;
		VectorMA( hand, length * t, delta, point );
		if ( !latched ) {
			const float envelope = sinf( M_PI * t );
			const float wave = sinf( t * 14 - cg.time * 0.04f );
			VectorMA( point, envelope * 6 * wave, side, point );
			VectorMA( point, -envelope * 10 * ( 1.0f - t ), up, point );
		}
		Vector4Copy( hookCable, color );
		if ( latched ) {
			const float run = fmodf( cg.time * 0.004f, 1.0f );
			color[3] *= 0.6f + 0.4f * Com_Clamp( 0, 1, 1.0f - fabsf( t - run ) * 6 );
		}
		HookBeam( previous, point, 0.9f, color );
		VectorCopy( point, previous );
	}

	// The exported copy shares the original thigh hook's texture and scale.
    if (cgs.media.athenaHook && !Q_stricmp(cgs.clientinfo[owner].modelName,"iqm_atw_rig")) {
        refEntity_t hook={0};
        hook.hModel=cgs.media.athenaHook;
        VectorCopy(cent->lerpOrigin,hook.origin);
        VectorCopy(hook.origin,hook.oldorigin);
        VectorCopy(delta,hook.axis[0]);
        PerpendicularVector(hook.axis[1],hook.axis[0]);
        CrossProduct(hook.axis[0],hook.axis[1],hook.axis[2]);
        trap_R_AddRefEntityToScene(&hook);
    } else if ( latched ) {
		vec4_t anchor;
		Vector4Copy( hookHead, anchor );
		anchor[3] = 0.6f + 0.25f * sinf( cg.time * 0.02f );
		HookSprite( cent->lerpOrigin, 7, anchor );
	} else {
		VectorMA( cent->lerpOrigin, -26, delta, point );
		Vector4Copy( hookCable, color );
		HookBeam( point, cent->lerpOrigin, 2.2f, color );	// tracer
		HookSprite( cent->lerpOrigin, 9, hookHead );
	}
	trap_R_AddLightToScene( cent->lerpOrigin, latched ? 60 : 90, 0.75f, 0.88f, 1.0f );
	return qtrue;
}

qboolean CG_DrawAfterliveHook( centity_t *cent ) {
	if (cent->currentState.generic1 == AFTERLIVE_HOOK_MARKER && !cg.renderingThirdPerson &&
			cent->currentState.otherEntityNum == cg.snap->ps.clientNum) {
		viewHook = cent;
		return qtrue;
	}
	return DrawHook(cent);
}

void CG_FinishViewHook(void) {
	if (viewHook) DrawHook(viewHook);
	viewHook = NULL;
}

qboolean CG_AfterliveHookBurst( int marker, const vec3_t origin, int dirByte ) {
	vec3_t normal, velocity;
	int i;

	if ( marker != AFTERLIVE_HOOK_MARKER ) {
		return qfalse;
	}
	if ( !cgs.media.afterliveGlowShader ) {
		return qtrue;
	}
	ByteToDir( dirByte, normal );
	for ( i = 0; i < 16; ++i ) {
		localEntity_t *spark;
		VectorSet( velocity, crandom(), crandom(), crandom() );
		VectorNormalize( velocity );
		VectorMA( velocity, 1.2f, normal, velocity );
		VectorScale( velocity, 140 + 200 * random(), velocity );
		spark = CG_SmokePuff( origin, velocity, 1.6f + random(), hookSpark[0], hookSpark[1], hookSpark[2], hookSpark[3],
			350 + rand() % 250, cg.time, 0, LEF_PUFF_DONT_SCALE, cgs.media.afterliveGlowShader );
		spark->pos.trType = TR_GRAVITY;
	}
	{
		localEntity_t *flash = CG_MakeExplosion( (float *)origin, vec3_origin, 0, cgs.media.afterliveGlowShader, 160, qtrue );
		flash->light = 120;
		VectorSet( flash->lightColor, 1.0f, 0.85f, 0.6f );
	}
	trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.sfx_ric1 );
	return qtrue;
}
