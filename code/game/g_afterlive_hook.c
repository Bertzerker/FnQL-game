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
Athena: Grappling Hook and Ramp Jump.

Quake Champions values (QC wiki Athena page):
  3 hooks, each recharging in 15 s one after another (45 s for all three),
  0.1 s throw delay, 25 damage to a player hit, 0.5 s weapon disable,
  68 u dead zone, 4000 u reach. A second press lets go and keeps the
  momentum. The pull uses pmove's grapple move (PMF_GRAPPLE_PULL at
  pmove_velocity_gh), so clients predict it.
Not done: the swing mode, which needs a held key the one-shot ability
command cannot report.
*/

#include "g_local.h"

#define HOOK_CAPACITY AFTERLIVE_HOOK_CAPACITY
#define HOOK_RECHARGE 15000
#define HOOK_THROW_DELAY 100
#define HOOK_SPEED 2000.0f
#define HOOK_RANGE_TIME 2000		// 4000 u at 2000 u/s
#define HOOK_DAMAGE 25
#define HOOK_WEAPON_DELAY 500
#define HOOK_DEADZONE 68.0f
#define HOOK_MAX_PULL 3000

static qboolean HookAvailable( const gentity_t *ent ) {
	const gclient_t *client = ent->client;
	return ent->health > 0 && client->sess.sessionTeam != TEAM_SPECTATOR
		&& client->ps.pm_type == PM_NORMAL && !client->noclip && !client->deferredSpawnTime
		&& client->pers.connected == CON_CONNECTED && !client->ps.powerups[PW_FROZEN]
		&& !level.intermissionQueued && !level.intermissiontime
		&& !level.restarted && !level.timeoutStartTime;
}

static void HookEvent( const vec3_t origin, const vec3_t normal ) {
	gentity_t *event = G_TempEntity( (float *)origin, EV_MISSILE_MISS );
	event->s.weapon = WP_PLASMAGUN;
	event->s.generic1 = AFTERLIVE_HOOK_MARKER;
	event->s.eventParm = DirToByte( (float *)normal );
}

void G_RefreshAfterliveHooks( gentity_t *ent ) {
	gclient_t *client = ent->client;
	int recovered;

	if ( !client->afterliveHooksSpent || level.time < client->afterliveAbilityReadyTime ) {
		return;
	}
	recovered = 1 + ( level.time - client->afterliveAbilityReadyTime ) / HOOK_RECHARGE;
	if ( recovered >= client->afterliveHooksSpent ) {
		client->afterliveHooksSpent = 0;
		client->afterliveAbilityReadyTime = 0;
	} else {
		client->afterliveHooksSpent -= recovered;
		client->afterliveAbilityReadyTime += recovered * HOOK_RECHARGE;
	}
}

// Lets go of the hook; the pull stops but the velocity it built stays.
void G_FreeAfterliveHook( gentity_t *hook ) {
	if (hook->s.loopSound) G_QCAbilitySound(hook, "athena/stop");
	gentity_t *owner = hook->parent;

	if ( owner && owner->inuse && owner->client && owner->client->afterliveHook == hook ) {
		owner->client->afterliveHook = NULL;
		owner->client->ps.pm_flags &= ~PMF_GRAPPLE_PULL;
		VectorClear( owner->client->ps.grapplePoint );
	}
	G_FreeEntity( hook );
}

// A wall hit within reach of a walkable lip can carry the player over it.
// pos1 is outside the face, pos2 above the landing. Pmove sweeps the player
// on both legs of the approach with its usual collision box.
static void FindHookLanding( gentity_t *hook, const trace_t *hit ) {
	gentity_t *owner = hook->parent;
	vec3_t start, end;
	trace_t floor, clearance;
	if ( fabsf(hit->plane.normal[2]) > 0.1f ||
		(hit->entityNum != ENTITYNUM_WORLD && (g_entities[hit->entityNum].s.eType != ET_MOVER ||
		g_entities[hit->entityNum].s.pos.trType != TR_STATIONARY ||
		g_entities[hit->entityNum].s.apos.trType != TR_STATIONARY)) ) return;
	VectorMA(hit->endpos, -26, hit->plane.normal, start);
	start[2] += 46;
	VectorCopy(start, end);
	end[2] = hit->endpos[2] - 2;
	trap_Trace(&floor, start, NULL, NULL, end, owner->s.number, MASK_PLAYERSOLID);
	if (floor.startsolid || floor.fraction == 1 || floor.plane.normal[2] < 0.7f ||
		floor.entityNum != hit->entityNum || floor.endpos[2] <= owner->client->ps.origin[2]) return;
	VectorCopy(floor.endpos, hook->pos2);
	hook->pos2[2] += 5 - owner->r.mins[2];
	VectorMA(hit->endpos, 30, hit->plane.normal, hook->pos1);
	hook->pos1[2] = hook->pos2[2];
	trap_Trace(&clearance, hook->pos1, owner->r.mins, owner->r.maxs, hook->pos2, owner->s.number, MASK_PLAYERSOLID);
	if (!clearance.startsolid && clearance.fraction == 1) {
		hook->hookLandingPhase = 1;
		if (hit->entityNum != ENTITYNUM_WORLD) hook->activator = &g_entities[hit->entityNum];
	}
}

static void Latch( gentity_t *hook, const trace_t *hit ) {
	gentity_t *owner = hook->parent;
	gentity_t *other = &g_entities[hit->entityNum];
	vec3_t point;

	if ( other->client ) {
		if ( other->takedamage && other->health > 0 && !OnSameTeam( owner, other ) ) {
			vec3_t dir;
			VectorCopy( hook->s.pos.trDelta, dir );
			G_Damage( other, hook, owner, dir, (float *)hit->endpos, HOOK_DAMAGE, 0, MOD_GRAPPLE );
			G_LogPrintf( "AfterliveHook: %i hit %i\n", owner->s.number, other->s.number );
		}
		if ( other->health <= 0 ) {
			HookEvent( hit->endpos, hit->plane.normal );
			G_FreeAfterliveHook( hook );
			return;
		}
		hook->enemy = other;
	}
	VectorMA( hit->endpos, 1.0f, hit->plane.normal, point );
	FindHookLanding(hook, hit);
	G_SetOrigin( hook, point );
	VectorCopy( hit->plane.normal, hook->s.origin2 );
	hook->s.time2 = level.time;		// cgame: latched
	hook->s.loopSound = G_QCLoopIndex("athena/loop");
	G_QCAbilitySound(hook, "athena/pull");
	hook->timestamp = level.time + HOOK_MAX_PULL;
	trap_LinkEntity( hook );
	owner->client->ps.pm_flags |= PMF_GRAPPLE_PULL;
	VectorCopy( hook->r.currentOrigin, owner->client->ps.grapplePoint );
	HookEvent( hit->endpos, hit->plane.normal );
	G_LogPrintf( "AfterliveHook: %i latch at %.1f %.1f %.1f ledge %i\n", owner->s.number,
		point[0], point[1], point[2], hook->hookLandingPhase );
}

void G_RunAfterliveHook( gentity_t *hook ) {
	gentity_t *owner = hook->parent;
	vec3_t origin;
	trace_t hit;

	if ( !owner || !owner->inuse || !owner->client || owner->client->afterliveHook != hook
		|| owner->client->pers.enterTime != hook->count || !HookAvailable( owner ) ) {
		G_FreeAfterliveHook( hook );
		return;
	}
	if ( hook->s.pos.trType == TR_STATIONARY ) {
		return;	// latched; the owner's frame keeps it up to date
	}
	if ( level.time >= hook->nextthink ) {
		G_FreeAfterliveHook( hook );	// out of reach
		return;
	}
	BG_EvaluateTrajectory( &hook->s.pos, level.time, origin );
	G_ShotTrace( &hit, hook->r.currentOrigin, hook->r.mins, hook->r.maxs, origin,
		owner->s.number, hook->clipmask, NULL, qfalse );
	if ( hit.startsolid || hit.allsolid ) {
		G_FreeAfterliveHook( hook );
		return;
	}
	VectorCopy( hit.endpos, hook->r.currentOrigin );
	trap_LinkEntity( hook );
	if ( hit.fraction < 1.0f ) {
		if ( hit.surfaceFlags & ( SURF_NOIMPACT | SURF_SKY ) ) {
			G_FreeAfterliveHook( hook );
		} else {
			Latch( hook, &hit );
		}
	}
}

static void ThrowHook( gentity_t *ent ) {
	gclient_t *client = ent->client;
	gentity_t *hook = G_Spawn();
	vec3_t forward, right, muzzle, eye, end;
	trace_t aim, arm;

	PM_AngleVectors( client->ps.viewangles, forward, right, NULL );
	VectorCopy(client->ps.origin, eye);
	eye[2] += client->ps.viewheight;
	VectorMA(eye, 4000, forward, end);
	G_ShotTrace( &aim, eye, NULL, NULL, end, ent->s.number, MASK_SHOT, NULL, qfalse );
	VectorMA(eye, 17, forward, muzzle);
	VectorMA(muzzle, -6, right, muzzle);
	muzzle[2] += 9;
	VectorSet(hook->r.mins, -2,-2,-2);
	VectorSet(hook->r.maxs, 2,2,2);
	trap_Trace(&arm, eye, hook->r.mins, hook->r.maxs, muzzle, ent->s.number, MASK_SOLID);
	VectorCopy(arm.endpos, muzzle);
	if (arm.fraction == 1 && Distance(muzzle, aim.endpos) > 20) {
		VectorSubtract(aim.endpos, muzzle, forward);
		VectorNormalize(forward);
	}
	hook->classname = "afterlive_hook";
	hook->s.eType = ET_MISSILE;
	hook->s.weapon = WP_PLASMAGUN;
	hook->s.generic1 = AFTERLIVE_HOOK_MARKER;
	hook->s.otherEntityNum = ent->s.number;
	hook->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	hook->r.ownerNum = ent->s.number;
	hook->parent = ent;
	hook->count = client->pers.enterTime;
	hook->clipmask = pmove_noPlayerClip.integer ? MASK_SOLID : MASK_SHOT;
	G_SetOrigin( hook, muzzle );
	hook->s.pos.trType = TR_LINEAR;
	hook->s.pos.trTime = level.time;
	VectorScale( forward, HOOK_SPEED, hook->s.pos.trDelta );
	SnapVector( hook->s.pos.trDelta );
	hook->think = G_FreeAfterliveHook;
	hook->nextthink = level.time + HOOK_RANGE_TIME;
	trap_LinkEntity( hook );
	client->afterliveHook = hook;
	G_QCAbilitySound(ent, "athena/cast");
	G_LogPrintf( "AfterliveHook: %i throw %i\n", ent->s.number, HOOK_CAPACITY - client->afterliveHooksSpent );
}

// Once per server frame for the owner: delayed throws and the latched pull.
void G_UpdateAfterliveHook( gentity_t *ent ) {
	gclient_t *client = ent->client;
	gentity_t *hook = client->afterliveHook;
	vec3_t eye, delta;
	trace_t sight;

	if ( client->afterliveHookThrowAt && level.time >= client->afterliveHookThrowAt ) {
		client->afterliveHookThrowAt = 0;
		if ( HookAvailable( ent ) ) {
			ThrowHook( ent );
		}
		return;
	}
	if ( !hook ) {
		return;
	}
	if ( !hook->inuse || hook->parent != ent || !HookAvailable( ent ) ) {
		client->afterliveHook = NULL;
		client->ps.pm_flags &= ~PMF_GRAPPLE_PULL;
		if ( hook->inuse && hook->parent == ent ) {
			G_FreeAfterliveHook( hook );
		}
		return;
	}
	if ( hook->s.pos.trType != TR_STATIONARY ) {
		return;
	}
	if (hook->hookLandingPhase && level.time < hook->timestamp) {
		vec3_t forward;
		// Once her raised hand reaches the lip, the final movement is the vault.
		if (client->ps.origin[2] + client->ps.viewheight >= hook->r.currentOrigin[2] - 4)
			hook->s.frame = 1;
		if (hook->activator && (!hook->activator->inuse || hook->activator->s.pos.trType != TR_STATIONARY ||
				hook->activator->s.apos.trType != TR_STATIONARY)) {
			G_FreeAfterliveHook(hook);
			return;
		}
		if (client->ps.origin[2] >= hook->pos1[2] - 3) hook->hookLandingPhase = 2;
		if (hook->hookLandingPhase == 2 && Distance(client->ps.origin, hook->pos2) < 5) {
			G_LogPrintf("AfterliveHook: %i cleared ledge at %.1f %.1f %.1f\n", ent->s.number,
				client->ps.origin[0], client->ps.origin[1], client->ps.origin[2]);
			G_FreeAfterliveHook(hook);
			return;
		}
		// PM_GrappleMove normally stops 16 units short of its target.
		PM_AngleVectors(client->ps.viewangles, forward, NULL, NULL);
		VectorMA((hook->hookLandingPhase == 1 ? hook->pos1 : hook->pos2), 16, forward, client->ps.grapplePoint);
		return;
	}
	// a hook in a player follows the player
	if ( hook->enemy ) {
		if ( !hook->enemy->inuse || !hook->enemy->client || hook->enemy->health <= 0 ) {
			G_FreeAfterliveHook( hook );
			return;
		}
		G_SetOrigin( hook, hook->enemy->r.currentOrigin );
		trap_LinkEntity( hook );
	}
	VectorCopy( client->ps.origin, eye );
	eye[2] += client->ps.viewheight;
	VectorSubtract( hook->r.currentOrigin, client->ps.origin, delta );
	trap_Trace( &sight, eye, NULL, NULL, hook->r.currentOrigin, ent->s.number, MASK_SOLID );
	if ( VectorLength( delta ) < HOOK_DEADZONE || level.time >= hook->timestamp
		|| ( sight.fraction < 1.0f && sight.entityNum != ( hook->enemy ? hook->enemy->s.number : ENTITYNUM_NONE )
			&& Distance( sight.endpos, hook->r.currentOrigin ) > 8.0f ) ) {
		G_FreeAfterliveHook( hook );
		return;
	}
	client->ps.pm_flags |= PMF_GRAPPLE_PULL;
	VectorCopy( hook->r.currentOrigin, client->ps.grapplePoint );
}

void G_ResetAfterliveHook( gentity_t *ent ) {
	if ( !ent->client ) {
		return;
	}
	ent->client->afterliveHookThrowAt = 0;
	if ( ent->client->afterliveHook ) {
		gentity_t *hook = ent->client->afterliveHook;
		if ( hook->inuse && hook->parent == ent ) {
			G_FreeAfterliveHook( hook );
		}
		ent->client->afterliveHook = NULL;
	}
	ent->client->ps.pm_flags &= ~PMF_GRAPPLE_PULL;
}

void G_AfterliveHookCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;

	if ( !HookAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Grappling Hook unavailable.\n\"" );
		return;
	}
	G_RefreshAfterliveHooks( ent );
	// A second press lets go and keeps the momentum.
	if ( !statusOnly && client->afterliveHook ) {
		G_FreeAfterliveHook( client->afterliveHook );
		G_LogPrintf( "AfterliveHook: %i release\n", ent->s.number );
		return;
	}
	if ( statusOnly || client->afterliveHooksSpent >= HOOK_CAPACITY || client->afterliveHookThrowAt ) {
		const int wait = client->afterliveAbilityReadyTime > level.time ? client->afterliveAbilityReadyTime - level.time : 0;
		trap_SendServerCommand( ent->s.number, va( "print \"Grappling Hook: %i of %i ready, next in %i ms.\n\"",
			HOOK_CAPACITY - client->afterliveHooksSpent, HOOK_CAPACITY, client->afterliveHooksSpent ? wait : 0 ) );
		if ( !statusOnly && client->afterliveHooksSpent >= HOOK_CAPACITY ) {
			G_LogPrintf( "AfterliveHook: %i blocked\n", ent->s.number );
		}
		return;
	}
	if ( !client->afterliveHooksSpent ) {
		client->afterliveAbilityReadyTime = level.time + HOOK_RECHARGE;
	}
	++client->afterliveHooksSpent;
	client->afterliveHookThrowAt = level.time + HOOK_THROW_DELAY;
	if ( client->ps.weaponTime < HOOK_WEAPON_DELAY ) {
		client->ps.weaponTime = HOOK_WEAPON_DELAY;
	}
	client->ps.torsoAnim = ( ( client->ps.torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | TORSO_ATTACK2;
	client->ps.torsoTimer = 300;
}
