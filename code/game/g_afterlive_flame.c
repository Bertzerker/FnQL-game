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
Death Knight: Flame Strike, Forged Skin, Tempered Steel and Charring.

Quake Champions values, final client 1.31 (September 2026):
  Flame Strike  45 s cooldown, 0.125 s windup, three fireballs in a fan;
                pressing again before impact merges them into one blast.
                25 direct, 10..25 splash in 120 u (QC wiki).
  AfterLive burn: 10 base damage per second for 10 s; contact refreshes it.
  Ground fire   3 s behind the fireballs, checked every 250 ms
                (wiki; Season 28 changelog, November 2025).
  Forged Skin   immune to fire and lava (wiki).
  Tempered Steel half the fire damage dealt becomes armor (Season 28).
  Charring      gauntlet hits set the target on fire (wiki).
Fireball speed, range, fan angle, patch spacing and radius are not
published; they are estimated from QC footage.
*/

#include "g_local.h"
#include "bg_fnql_ext.h"

#define FLAME_COOLDOWN 45000
#define FLAME_WINDUP 125
#define FLAME_SPEED 900.0f
#define FLAME_LIFETIME 1600
#define FLAME_FAN_ANGLE 9.0f
#define FLAME_SIDE_OFFSET 14.0f
#define FLAME_DIRECT_DAMAGE 25
#define FLAME_SPLASH_MIN 10
#define FLAME_SPLASH_MAX 25
#define FLAME_SPLASH_RADIUS 120.0f
#define FLAME_FIRE_SPACING 72.0f
#define FLAME_FIRE_DROP 96.0f
#define FLAME_FIRE_INTERVAL 250
#define FLAME_BURN_DAMAGE 10
#define FLAME_BURN_TICK 1000
#define FLAME_BURN_TIME 10000
#define FLAME_ARMOR_CAP 100
#define FLAME_CAST_ANIM_TIME 400

static qboolean FlameAvailable( const gentity_t *ent ) {
	const gclient_t *client = ent->client;
	return ent->health > 0 && client->sess.sessionTeam != TEAM_SPECTATOR
		&& client->ps.pm_type == PM_NORMAL && !client->noclip && !client->deferredSpawnTime
		&& client->pers.connected == CON_CONNECTED && !client->ps.powerups[PW_FROZEN]
		&& !level.intermissionQueued && !level.intermissiontime
		&& !level.restarted && !level.timeoutStartTime;
}

static qboolean ForgedSkin( const gentity_t *ent ) {
	const afterliveClass_t *cls = G_AfterliveClass( ent );
	return cls && cls->passive == AL_PASSIVE_FORGED_SKIN;
}

// A disconnected owner's slot can be reused while fire still burns.
static gentity_t *FireOwner( const gentity_t *fire ) {
	gentity_t *owner = fire->parent;

	if ( !owner || !owner->inuse || !owner->client || owner->client->pers.connected != CON_CONNECTED
		|| owner->client->pers.enterTime != fire->count ) {
		return NULL;
	}
	return owner;
}

static void SendBurn( gentity_t *ent ) {
	gclient_t *client = ent->client;

	if ( client->afterliveBurnSent == client->afterliveBurnUntil ) {
		return;
	}
	client->afterliveBurnSent = client->afterliveBurnUntil;
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_burn %i %i", ent->s.number, client->afterliveBurnUntil ) );
}

// Tempered Steel: half the fire damage a Death Knight deals becomes armor.
static void TemperSteel( gentity_t *owner, int dealt ) {
	gclient_t *client;
	int armor;

	if ( !owner || dealt <= 0 || !ForgedSkin( owner ) || owner->health <= 0 ) {
		return;
	}
	client = owner->client;
	client->afterliveTemperRemainder += dealt;
	armor = client->ps.stats[STAT_ARMOR];
	if ( armor < FLAME_ARMOR_CAP ) {
		armor += client->afterliveTemperRemainder / 2;
		owner->s.armor = client->ps.stats[STAT_ARMOR] = armor > FLAME_ARMOR_CAP ? FLAME_ARMOR_CAP : armor;
	}
	client->afterliveTemperRemainder %= 2;
}

static qboolean FireDamage( gentity_t *inflictor, gentity_t *owner, gentity_t *target,
		const vec3_t point, int damage, int flags ) {
	int health, armor, dealt;

	if ( !target->inuse || !target->client || !target->takedamage || target->health <= 0
		|| target->client->sess.sessionTeam == TEAM_SPECTATOR || ForgedSkin( target )
		|| ( owner && target != owner && OnSameTeam( owner, target ) ) ) {
		return qfalse;
	}
	health = target->health;
	armor = target->client->ps.stats[STAT_ARMOR];
	G_Damage( target, inflictor, owner ? owner : &g_entities[ENTITYNUM_WORLD], NULL, (float *)point,
		damage, flags | DAMAGE_ABILITY_PLUM, MOD_UNKNOWN );
	dealt = health - ( target->health > 0 ? target->health : 0 ) + armor - target->client->ps.stats[STAT_ARMOR];
	if ( dealt > 0 && owner && owner != target ) {
		TemperSteel( owner, dealt );
	}
	return dealt > 0;
}

// Sets or refreshes the burn. Fire never stacks; a new source restarts the clock.
static void Ignite( gentity_t *target, gentity_t *owner ) {
	gclient_t *client = target->client;

	if ( !client || target->health <= 0 || client->sess.sessionTeam == TEAM_SPECTATOR || ForgedSkin( target )
		|| ( owner && target != owner && OnSameTeam( owner, target ) ) ) {
		return;
	}
	if ( client->afterliveBurnUntil <= level.time ) {
		client->afterliveBurnNextTick = level.time + FLAME_BURN_TICK;
		G_LogPrintf( "AfterliveFlame: %i ignite %i\n", owner ? owner->s.number : -1, target->s.number );
	}
	client->afterliveBurnUntil = level.time + FLAME_BURN_TIME;
	client->afterliveBurnOwner = owner ? owner->s.number : ENTITYNUM_WORLD;
	client->afterliveBurnOwnerTime = owner ? owner->client->pers.enterTime : 0;
	// Patches refresh every 250 ms; tell clients only about a real change.
	if ( client->afterliveBurnSent <= level.time || client->afterliveBurnUntil - client->afterliveBurnSent >= 1000 ) {
		SendBurn( target );
	}
}

void G_AfterliveCharring( gentity_t *target, gentity_t *attacker, int mod ) {
	if ( mod == MOD_GAUNTLET && attacker && attacker != target && attacker->client && ForgedSkin( attacker ) ) {
		Ignite( target, attacker );
	}
}

void G_AfterliveCleanse( gentity_t *ent ) {
	if ( !ent->client ) return;
	ent->client->afterlivePoisonUntil = 0;
	if ( ent->client->afterliveBurnUntil ) {
		ent->client->afterliveBurnUntil = 0;
		SendBurn( ent );
	}
}

qboolean G_AfterliveFireBlocksDamage( const gentity_t *targ, int mod ) {
	return mod == MOD_LAVA && ForgedSkin( targ );
}

static void Splash( gentity_t *inflictor, gentity_t *owner, const vec3_t origin, gentity_t *skip ) {
	int i;

	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *target = &g_entities[i];
		vec3_t delta;
		trace_t line;
		float distance;

		if ( target == skip || !target->inuse || !target->client || target->health <= 0 ) {
			continue;
		}
		VectorSubtract( target->client->ps.origin, origin, delta );
		distance = VectorLength( delta );
		if ( distance >= FLAME_SPLASH_RADIUS ) {
			continue;
		}
		trap_Trace( &line, origin, NULL, NULL, target->client->ps.origin, inflictor->s.number, MASK_SOLID );
		if ( line.fraction != 1.0f || line.startsolid ) {
			continue;
		}
		if ( FireDamage( inflictor, owner, target, origin,
				FLAME_SPLASH_MIN + (int)( ( FLAME_SPLASH_MAX - FLAME_SPLASH_MIN ) * ( 1.0f - distance / FLAME_SPLASH_RADIUS ) ),
				DAMAGE_RADIUS ) ) {
			G_LogPrintf( "AfterliveFlame: %i splash %i\n", owner ? owner->s.number : -1, i );
		}
	}
}

// ----------------------------------------------------------------------------
// ground fire
// ----------------------------------------------------------------------------

void G_RunAfterliveFire( gentity_t *fire ) {
	gentity_t *owner = FireOwner( fire );
	int i;

	if ( level.time >= fire->timestamp || level.intermissionQueued || level.intermissiontime ) {
		G_FreeEntity( fire );
		return;
	}
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *other = &g_entities[i];
		vec3_t delta;

		if ( !other->inuse || !other->client || other->health <= 0 ) {
			continue;
		}
		VectorSubtract( other->client->ps.origin, fire->r.currentOrigin, delta );
		if ( delta[0] * delta[0] + delta[1] * delta[1] > AFTERLIVE_FIRE_RADIUS * AFTERLIVE_FIRE_RADIUS
			|| delta[2] < -8.0f || delta[2] > 64.0f ) {
			continue;
		}
		Ignite( other, owner );
	}
	fire->nextthink = level.time + FLAME_FIRE_INTERVAL;
}

static void DropFire( gentity_t *owner, const vec3_t point, int count ) {
	gentity_t *fire;
	vec3_t down;
	trace_t floor;

	VectorCopy( point, down );
	down[2] -= FLAME_FIRE_DROP;
	trap_Trace( &floor, point, NULL, NULL, down, ENTITYNUM_NONE, MASK_SOLID );
	if ( floor.fraction == 1.0f || floor.startsolid || floor.plane.normal[2] < 0.6f
		|| ( floor.surfaceFlags & SURF_NOIMPACT ) ) {
		return;
	}
	fire = G_Spawn();
	fire->classname = "afterlive_fire";
	fire->s.eType = ET_MISSILE;
	fire->s.weapon = WP_PLASMAGUN;
	fire->s.generic1 = AFTERLIVE_FIRE_MARKER;
	fire->s.otherEntityNum = owner ? owner->s.number : ENTITYNUM_WORLD;
	fire->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	fire->r.ownerNum = owner ? owner->s.number : ENTITYNUM_WORLD;
	fire->parent = owner;
	fire->count = count;
	floor.endpos[2] += 1.0f;
	G_SetOrigin( fire, floor.endpos );
	VectorCopy( floor.plane.normal, fire->s.origin2 );
	fire->timestamp = level.time + AFTERLIVE_FIRE_TIME;
	fire->s.time = fire->timestamp;
	fire->s.time2 = level.time;
	fire->think = G_RunAfterliveFire;
	fire->nextthink = level.time + FLAME_FIRE_INTERVAL;
	trap_LinkEntity( fire );
}

// ----------------------------------------------------------------------------
// fireballs
// ----------------------------------------------------------------------------

static void ForgetFlame( gentity_t *ball ) {
	gentity_t *owner = FireOwner( ball );
	int i;

	if ( !owner ) {
		return;
	}
	for ( i = 0; i < AFTERLIVE_FLAME_COUNT; ++i ) {
		if ( owner->client->afterliveFlames[i] == ball ) {
			owner->client->afterliveFlames[i] = NULL;
		}
	}
}

static void FlameEvent( const vec3_t origin, const vec3_t normal, int marker ) {
	gentity_t *event = G_TempEntity( (float *)origin, EV_MISSILE_MISS );
	event->s.weapon = WP_PLASMAGUN;
	event->s.generic1 = marker;
	event->s.eventParm = DirToByte( (float *)normal );
}

// Out of range: the fireball fizzles without a blast.
void G_ExpireAfterliveFlame( gentity_t *ball ) {
	ForgetFlame( ball );
	G_FreeEntity( ball );
}

static void FlameImpact( gentity_t *ball, const trace_t *hit ) {
	gentity_t *owner = FireOwner( ball );
	gentity_t *other = &g_entities[hit->entityNum];
	vec3_t up;

	FlameEvent( hit->endpos, hit->plane.normal, AFTERLIVE_FLAME_MARKER );
	if ( other->client && FireDamage( ball, owner, other, hit->endpos, FLAME_DIRECT_DAMAGE, 0 ) ) {
		G_LogPrintf( "AfterliveFlame: %i hit %i\n", owner ? owner->s.number : -1, other->s.number );
	}
	Splash( ball, owner, hit->endpos, other->client ? other : NULL );
	VectorMA( hit->endpos, 8.0f, hit->plane.normal, up );
	DropFire( owner, up, ball->count );
	ForgetFlame( ball );
	G_FreeEntity( ball );
}

void G_RunAfterliveFlame( gentity_t *ball ) {
	vec3_t origin;
	trace_t hit;

	if ( level.time >= ball->nextthink || level.intermissionQueued || level.intermissiontime ) {
		G_ExpireAfterliveFlame( ball );
		return;
	}
	BG_EvaluateTrajectory( &ball->s.pos, level.time, origin );
	G_ShotTrace( &hit, ball->r.currentOrigin, ball->r.mins, ball->r.maxs, origin,
		ball->r.ownerNum, ball->clipmask, ball->parent, qfalse );
	if ( hit.startsolid || hit.allsolid ) {
		G_ExpireAfterliveFlame( ball );
		return;
	}
	VectorCopy( hit.endpos, ball->r.currentOrigin );
	trap_LinkEntity( ball );
	if ( hit.fraction < 1.0f ) {
		if ( hit.surfaceFlags & SURF_NOIMPACT ) {
			G_ExpireAfterliveFlame( ball );
		} else {
			G_QCAbilitySound(ball, "death_knight/impact");
			FlameImpact( ball, &hit );
		}
		return;
	}
	if ( Distance( ball->r.currentOrigin, ball->pos1 ) >= FLAME_FIRE_SPACING ) {
		DropFire( FireOwner( ball ), ball->r.currentOrigin, ball->count );
		VectorCopy( ball->r.currentOrigin, ball->pos1 );
	}
}

static void LaunchFlames( gentity_t *ent ) {
	gclient_t *client = ent->client;
	vec3_t forward, right, angles, muzzle, start, dir;
	int i;

	PM_AngleVectors( client->ps.viewangles, forward, right, NULL );
	VectorCopy( client->ps.origin, muzzle );
	muzzle[2] += client->ps.viewheight - 6;
	VectorMA( muzzle, 14.0f, forward, muzzle );
	for ( i = 0; i < AFTERLIVE_FLAME_COUNT; ++i ) {
		const int side = i - 1;
		gentity_t *ball;
		trace_t clear;

		VectorCopy( client->ps.viewangles, angles );
		angles[YAW] += side * FLAME_FAN_ANGLE;
		PM_AngleVectors( angles, dir, NULL, NULL );
		VectorMA( muzzle, side * FLAME_SIDE_OFFSET, right, start );
		trap_Trace( &clear, muzzle, NULL, NULL, start, ent->s.number, MASK_SOLID );

		ball = G_Spawn();
		ball->classname = "afterlive_flame";
		ball->s.eType = ET_MISSILE;
		ball->s.weapon = WP_PLASMAGUN;
		ball->s.generic1 = AFTERLIVE_FLAME_MARKER;
		ball->s.otherEntityNum = ent->s.number;
		ball->s.time = level.time;
		ball->s.time2 = i;
		ball->r.svFlags = SVF_USE_CURRENT_ORIGIN;
		ball->r.ownerNum = ent->s.number;
		ball->parent = ent;
		ball->count = client->pers.enterTime;
		ball->clipmask = pmove_noPlayerClip.integer ? MASK_SOLID : MASK_SHOT;
		VectorSet( ball->r.mins, -4, -4, -4 );
		VectorSet( ball->r.maxs, 4, 4, 4 );
		G_SetOrigin( ball, clear.endpos );
		VectorCopy( ball->r.currentOrigin, ball->pos1 );
		ball->s.pos.trType = TR_LINEAR;
		ball->s.pos.trTime = level.time;
		VectorScale( dir, FLAME_SPEED, ball->s.pos.trDelta );
		SnapVector( ball->s.pos.trDelta );
		ball->think = G_ExpireAfterliveFlame;
		ball->nextthink = level.time + FLAME_LIFETIME;
		trap_LinkEntity( ball );
		client->afterliveFlames[i] = ball;
	}
	G_LogPrintf( "AfterliveFlame: %i launch\n", ent->s.number );
}

static qboolean MergeFlames( gentity_t *ent ) {
	gclient_t *client = ent->client;
	gentity_t *centre = NULL;
	vec3_t point, up = { 0.0f, 0.0f, 1.0f };
	trace_t pull;
	int i, live = 0;

	VectorClear( point );
	for ( i = 0; i < AFTERLIVE_FLAME_COUNT; ++i ) {
		gentity_t *ball = client->afterliveFlames[i];
		if ( !ball || !ball->inuse || ball->think != G_ExpireAfterliveFlame || ball->parent != ent ) {
			client->afterliveFlames[i] = NULL;
			continue;
		}
		VectorAdd( point, ball->r.currentOrigin, point );
		if ( !centre || i == 1 ) {
			centre = ball;
		}
		++live;
	}
	if ( !live ) {
		return qfalse;
	}
	VectorScale( point, 1.0f / live, point );
	// A centroid inside a wall is pulled back toward the centre fireball.
	trap_Trace( &pull, centre->r.currentOrigin, NULL, NULL, point, centre->s.number, MASK_SOLID );
	VectorCopy( pull.endpos, point );
	FlameEvent( point, up, AFTERLIVE_FLAME_BLAST_MARKER );
	Splash( centre, ent, point, NULL );
	DropFire( ent, point, client->pers.enterTime );
	for ( i = 0; i < AFTERLIVE_FLAME_COUNT; ++i ) {
		if ( client->afterliveFlames[i] ) {
			G_FreeEntity( client->afterliveFlames[i] );
			client->afterliveFlames[i] = NULL;
		}
	}
	G_QCAbilitySound(ent, "death_knight/merge");
	G_LogPrintf( "AfterliveFlame: %i merge %i\n", ent->s.number, live );
	return qtrue;
}

// ----------------------------------------------------------------------------
// per frame and command
// ----------------------------------------------------------------------------

void G_UpdateAfterliveFlame( gentity_t *ent ) {
	gclient_t *client = ent->client;

	if ( client->afterliveBurnUntil ) {
		if ( ent->health <= 0 || ( level.time >= client->afterliveBurnUntil && client->afterliveBurnNextTick > client->afterliveBurnUntil )
			|| client->sess.sessionTeam == TEAM_SPECTATOR ) {
			client->afterliveBurnUntil = 0;
			SendBurn( ent );
		} else if ( level.time >= client->afterliveBurnNextTick && client->afterliveBurnNextTick <= client->afterliveBurnUntil ) {
			gentity_t *owner = &g_entities[client->afterliveBurnOwner];
			if ( client->afterliveBurnOwner >= MAX_CLIENTS || !owner->inuse || !owner->client
				|| owner->client->pers.enterTime != client->afterliveBurnOwnerTime ) {
				owner = NULL;
			}
			client->afterliveBurnNextTick += FLAME_BURN_TICK;
			FireDamage( owner ? owner : ent, owner, ent, ent->r.currentOrigin, FLAME_BURN_DAMAGE, DAMAGE_NO_KNOCKBACK );
		}
	}
	if ( client->afterliveFlameMergeAt && level.time >= client->afterliveFlameMergeAt ) {
		client->afterliveFlameMergeAt = 0;
		if ( FlameAvailable( ent ) ) MergeFlames( ent );
	}
	if ( client->afterliveFlameLaunchAt && level.time >= client->afterliveFlameLaunchAt ) {
		client->afterliveFlameLaunchAt = 0;
		if ( FlameAvailable( ent ) && ForgedSkin( ent ) ) {
			G_QCAbilitySound(ent, "death_knight/cast");
			LaunchFlames( ent );
		}
	}
}

void G_ResetAfterliveFlame( gentity_t *ent ) {
	if ( !ent->client ) {
		return;
	}
	ent->client->afterliveFlameMergeAt = 0;
	ent->client->afterliveFlameLaunchAt = 0;
	G_AfterliveCleanse( ent );
}

void G_AfterliveFlameCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const int cooldown = client->afterliveAbilityReadyTime - level.time;

	if ( !FlameAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Flame Strike unavailable.\n\"" );
		return;
	}
	if ( !statusOnly ) {
		for ( int i = 0; i < AFTERLIVE_FLAME_COUNT; i++ ) {
			if ( client->afterliveFlames[i] ) {
				if ( !client->afterliveFlameMergeAt ) client->afterliveFlameMergeAt = level.time + FLAME_WINDUP;
				return;
			}
		}
	}
	if ( statusOnly || cooldown > 0 || client->afterliveFlameLaunchAt ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Flame Strike: %s (%i ms).\n\"",
			cooldown > 0 ? "cooldown" : "ready", cooldown > 0 ? cooldown : 0 ) );
		if ( !statusOnly && cooldown > 0 ) {
			G_LogPrintf( "AfterliveFlame: %i blocked\n", ent->s.number );
		}
		return;
	}
	client->afterliveAbilityReadyTime = level.time + FLAME_COOLDOWN;
	client->afterliveFlameLaunchAt = level.time + FLAME_WINDUP;
	G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_flame_pose %i %i", ent->s.number, level.time));
	// The sword swing: TORSO_ATTACK2 holds the Death Knight's overhead strike.
	client->ps.torsoAnim = ( ( client->ps.torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | TORSO_ATTACK2;
	client->ps.torsoTimer = FLAME_CAST_ANIM_TIME;
	G_LogPrintf( "AfterliveFlame: %i cast\n", ent->s.number );
}
