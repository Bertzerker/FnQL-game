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
DOOM Slayer's Berserk, built from the shared AfterLive glow, line and wave
shaders:
  aura     a red haze over the body, two burning fists, embers rising off
           the shoulders and a pulsing red light
  punch    a shock ring at the target, a fan of red sparks and a flash
  screen   the raging player sees red edges and a draining Berserk bar
*/

#include "cg_local.h"
#include "../game/bg_fnql_ext.h"

#define BERSERK_SHOWN 3000
#define BERSERK_RAISE_SHOWN 800	// g_afterlive_berserk.c BERSERK_RAISE

static const vec4_t berserkRed = { 1.0f, 0.12f, 0.06f, 0.9f };
static const vec4_t berserkHot = { 1.0f, 0.62f, 0.35f, 1.0f };
static int berserkUntil[MAX_CLIENTS];

static void BerserkSprite( const vec3_t origin, float radius, const vec4_t color ) {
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

static int fistAt[MAX_CLIENTS], fistBase[MAX_CLIENTS], raiseUntil[MAX_CLIENTS];
qboolean CG_BerserkVisible(int slot) {
    return slot>=0 && slot<MAX_CLIENTS && berserkUntil[slot]>cg.time;
}
void CG_BerserkFrames(int slot,refEntity_t *torso) {
    float phase=(cg.time-fistAt[slot])*.04f;
    if (raiseUntil[slot]>cg.time) {
        // The fists come up from the current upper-body pose while the
        // server still blocks punches.
        float u=1.0f-(raiseUntil[slot]-cg.time)/(float)BERSERK_RAISE_SHOWN;
        u=Com_Clamp(0,1,u);
        torso->oldframe=torso->frame;
        torso->frame=160;
        torso->backlerp=1.0f-u*u*(3.0f-2.0f*u);
        return;
    }
    if (fistBase[slot] && phase>=0 && phase<16) {
        int frame=(int)phase;
        torso->oldframe=fistBase[slot]+frame;
        torso->frame=torso->oldframe+1;
        torso->backlerp=1-(phase-frame);
    } else {
        torso->frame=torso->oldframe=160;
        torso->backlerp=0;
    }
}

// berserk1 layout from bake_doom_berserk.py. Only the hands have IN and OUT.
void CG_IndexBerserkFrames(const centity_t *cent, int view, int first, refEntity_t *part) {
	const int slot = cent->currentState.clientNum;
	const int elapsed = cg.time - raiseUntil[slot];
	const int remaining = berserkUntil[slot] - cg.time;
	const int punch = cg.time - fistAt[slot];
	int base = 34, span = view ? 100 : 18;
	float tick = 0;
	if (elapsed < 0) {
		if (view) {
			base = 203;
			tick = Com_Clamp(0,21,(elapsed + BERSERK_RAISE_SHOWN - 100)*.03f);
		}
	} else if (fistBase[slot] && punch >= 0 && punch < 400) {
		// Compress all 17 samples into the server's 400 ms punch interval.
		base = fistBase[slot] == 161 ? 0 : 17;
		tick = punch * .04f;
	} else if (view && remaining <= 167) {
		base = 225;
		tick = Com_Clamp(0,5,(167-remaining)*.03f);
	} else {
		const int anim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
		if (anim == LEGS_WALK || anim == LEGS_WALKCR || anim == LEGS_BACK ||
		    anim == LEGS_RUN || anim == LEGS_BACKWALK || anim == LEGS_BACKCR) {
			const qboolean run = anim == LEGS_RUN || anim == LEGS_BACK;
			base = (view ? 135 : 53) + (run ? 43 : 0);
			span = view && run ? 24 : 42;
		}
		tick = fmodf(elapsed*.03f,span);
	}
	part->oldframe = first + base + (int)tick;
	part->frame = part->oldframe + (tick > (int)tick);
	part->backlerp = 1 - (tick - (int)tick);
}

qboolean CG_AfterliveBerserkCommand( const char *cmd ) {
	int client;

	const qboolean left=!strcmp(cmd,"afterlive_fist_left"), right=!strcmp(cmd,"afterlive_fist_right");
	if ( !left && !right && strcmp( cmd, "afterlive_berserk" ) ) {
		return qfalse;
	}
	if ( !( CG_FnQLExtensions() & FNQL_EXT_AFTERLIVE ) || trap_Argc() != 3 ) {
		return qtrue;
	}
	client = atoi( CG_Argv( 1 ) );
	if ( client >= 0 && client < MAX_CLIENTS ) {
		if (left || right) {
            fistAt[client]=atoi(CG_Argv(2));
            fistBase[client]=left ? 161 : 178;
        } else {
            const int until=atoi(CG_Argv(2));
            // A fresh activation runs BERSERK_RAISE + BERSERK_TIME; hits only extend it.
            if (until && berserkUntil[client]<=cg.time && until-cg.time>BERSERK_SHOWN+BERSERK_RAISE_SHOWN/2)
                raiseUntil[client]=until-BERSERK_SHOWN;
            berserkUntil[client]=until;
            if (!berserkUntil[client]) fistBase[client]=raiseUntil[client]=0;
        }
	}
	return qtrue;
}

void CG_ResetAfterliveBerserk( void ) {
	memset(fistBase,0,sizeof(fistBase));
	memset(raiseUntil,0,sizeof(raiseUntil));
	memset( berserkUntil, 0, sizeof( berserkUntil ) );
}

static void BerserkAura( int client ) {
	const centity_t *cent = &cg_entities[client];
	const float pulse = 0.8f + 0.2f * sinf( cg.time * 0.025f + client );
	vec3_t forward, right, point;
	vec4_t color;
	int side;

	if ( !cent->currentValid || ( cent->currentState.eFlags & EF_DEAD ) ) {
		return;
	}
	AngleVectors( cent->lerpAngles, forward, right, NULL );
	// the haze over the body
	Vector4Copy( berserkRed, color );
	color[3] = 0.28f * pulse;
	BerserkSprite( cent->lerpOrigin, 34, color );
	// two burning fists, a little ahead of the chest
	for ( side = -1; side <= 1; side += 2 ) {
		VectorMA( cent->lerpOrigin, 14, forward, point );
		VectorMA( point, 9 * side, right, point );
		point[2] += 8 + 2 * sinf( cg.time * 0.03f + side );
		Vector4Copy( berserkHot, color );
		color[3] = 0.9f * pulse;
		BerserkSprite( point, 7 * pulse, color );
		Vector4Copy( berserkRed, color );
		BerserkSprite( point, 13 * pulse, color );
	}
	// embers off the shoulders
	if ( ( cg.time + client * 41 ) / 70 != ( cg.oldTime + client * 41 ) / 70 ) {
		vec3_t velocity = { crandom() * 20, crandom() * 20, 60 + random() * 50 };
		VectorCopy( cent->lerpOrigin, point );
		point[0] += crandom() * 10;
		point[1] += crandom() * 10;
		point[2] += 20;
		CG_SmokePuff( point, velocity, 2.2f, berserkRed[0], berserkRed[1], berserkRed[2], 0.9f,
			450, cg.time, 0, LEF_PUFF_DONT_SCALE, cgs.media.afterliveGlowShader );
	}
	trap_R_AddLightToScene( cent->lerpOrigin, 120 * pulse, 1.0f, 0.15f, 0.08f );
}

void CG_AddAfterliveBerserk( void ) {
	int i;

	if ( !cgs.media.afterliveGlowShader ) {
		return;
	}
	for ( i = 0; i < MAX_CLIENTS; ++i ) {
		if ( berserkUntil[i] > cg.time && ( i != cg.snap->ps.clientNum || cg.renderingThirdPerson ) ) {
			BerserkAura( i );
		}
	}
}

qboolean CG_AfterliveBerserkHit( const entityState_t *es, const vec3_t origin ) {
	int i;

	if ( es->generic1 != AFTERLIVE_BERSERK_HIT_MARKER ) {
		return qfalse;
	}
	if ( !cgs.media.afterliveGlowShader ) {
		return qtrue;
	}
	if ( cgs.media.afterliveWaveShader ) {
		localEntity_t *wave = CG_AllocLocalEntity();
		wave->leType = LE_AFTERLIVE_WAVE;
		wave->startTime = cg.time;
		wave->endTime = cg.time + 350;
		wave->lifeRate = 1.0f / 350;
		wave->radius = 60.0f;
		VectorCopy( origin, wave->refEntity.origin );
		Vector4Copy( berserkRed, wave->color );
	}
	for ( i = 0; i < 18; ++i ) {
		vec3_t velocity = { crandom() * 220, crandom() * 220, 80 + random() * 200 };
		localEntity_t *spark = CG_SmokePuff( origin, velocity, 2.0f + random() * 1.5f,
			berserkRed[0], berserkRed[1] + 0.3f * random(), berserkRed[2], 0.95f,
			400 + rand() % 250, cg.time, 0, LEF_PUFF_DONT_SCALE, cgs.media.afterliveGlowShader );
		spark->pos.trType = TR_GRAVITY;
	}
	{
		localEntity_t *flash = CG_MakeExplosion( (float *)origin, vec3_origin, 0, cgs.media.afterliveGlowShader, 180, qtrue );
		flash->light = 180;
		VectorSet( flash->lightColor, 1.0f, 0.2f, 0.1f );
	}
	return qtrue;
}

// 2D: red edges and a draining bar for the raging player.
void CG_DrawAfterliveBerserkOverlay( void ) {
	const int self = cg.snap->ps.clientNum;
	const int left = berserkUntil[self] - cg.time;
	vec4_t tint = { 0.75f, 0.02f, 0.02f, 0.0f };
	float w, h;
	int placement;

	if ( self != cg.clientNum || cg.snap->ps.pm_type != PM_NORMAL || left <= 0 ) {
		return;
	}
	w = cg.refdef.width * 0.06f;
	h = cg.refdef.height * 0.06f;
	tint[3] = 0.22f + 0.06f * sinf( cg.time * 0.02f );
	trap_R_SetColor( tint );
	trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y, cg.refdef.width, h, 0, 0, 1, 1, cgs.media.whiteShader );
	trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y + cg.refdef.height - h, cg.refdef.width, h, 0, 0, 1, 1, cgs.media.whiteShader );
	trap_R_DrawStretchPic( cg.refdef.x, cg.refdef.y + h, w, cg.refdef.height - 2 * h, 0, 0, 1, 1, cgs.media.whiteShader );
	trap_R_DrawStretchPic( cg.refdef.x + cg.refdef.width - w, cg.refdef.y + h, w, cg.refdef.height - 2 * h,
		0, 0, 1, 1, cgs.media.whiteShader );
	trap_R_SetColor( NULL );
	placement = CG_SetScreenPlacement( CG_PLACE_CENTER );
	CG_DrawStringExt( 288, 350, "BERSERK", colorRed, qtrue, qtrue, 8, 12, 0 );
	CG_FillRect( 276, 367, 88, 4, colorBlack );
	CG_FillRect( 276, 367, 88 * Com_Clamp( 0, 1, left / (float)BERSERK_SHOWN ), 4, colorRed );
	CG_SetScreenPlacement( placement );
}
