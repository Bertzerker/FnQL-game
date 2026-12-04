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
Anarki: Injection and Hoverboard Pro.

Quake Champions values (QC wiki Anarki page; patch notes as dated):
  Injection     45 s cooldown, heals 50 HP into overheal (decays 1 HP/s),
                +3 maximum health per use, kept through death (January 2019),
                up to 150 maximum health, speed x1.2 for 5 s (April 2018),
                no shooting for 1.0 s after the injection (June 2019),
                flushes damage over time.
  Hoverboard    air control (PQL profile in AfterLive).
Overheal stops at 175 HP (June 2019 health stacks).
*/

#include "g_local.h"
#include "bg_fnql_ext.h"

#define INJECT_COOLDOWN 45000
#define INJECT_HEAL 50
#define INJECT_MAX_BONUS_STEP 3
#define INJECT_MAX_HEALTH 150
#define INJECT_OVERHEAL_LIMIT 175
#define INJECT_BOOST_TIME 5000
#define INJECT_WEAPON_DELAY 1000

static qboolean InjectAvailable( const gentity_t *ent ) {
	const gclient_t *client = ent->client;
	return ent->health > 0 && client->sess.sessionTeam != TEAM_SPECTATOR
		&& client->ps.pm_type == PM_NORMAL && !client->noclip && !client->deferredSpawnTime
		&& client->pers.connected == CON_CONNECTED && !client->ps.powerups[PW_FROZEN]
		&& !level.intermissionQueued && !level.intermissiontime
		&& !level.restarted && !level.timeoutStartTime;
}

static void SendBoost( gentity_t *ent ) {
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_inject %i %i", ent->s.number,
		ent->client->afterliveInjectUntil > level.time ? ent->client->afterliveInjectUntil : 0 ) );
}

// The permanent bonus Injection has added to this player's maximum health.
int G_AfterliveHealthBonus( const gentity_t *ent ) {
	const afterliveClass_t *cls = G_AfterliveClass( ent );
	return cls && cls->active == AL_ACTIVE_INJECTION ? ent->client->pers.afterliveInjectBonus : 0;
}

// Injection's speed boost, applied after ps.speed is set for the frame.
void G_AfterliveInjectSpeed( gentity_t *ent ) {
	gclient_t *client = ent->client;

	if ( client->afterliveInjectUntil > level.time ) {
		client->ps.speed = client->ps.speed * 6 / 5;
	} else if ( client->afterliveInjectUntil ) {
		client->afterliveInjectUntil = 0;
		SendBoost( ent );
	}
}

void G_ResetAfterliveInject( gentity_t *ent ) {
	if ( ent->client && ent->client->afterliveInjectUntil ) {
		ent->client->afterliveInjectUntil = 0;
		SendBoost( ent );
	}
}

void G_AfterliveInjectCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const int cooldown = client->afterliveAbilityReadyTime - level.time;
	gentity_t *burst;
	int limit;

	if ( !InjectAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Injection unavailable.\n\"" );
		return;
	}
	if ( statusOnly || cooldown > 0 ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Injection: %s (%i ms), max health %i.\n\"",
			cooldown > 0 ? "cooldown" : "ready", cooldown > 0 ? cooldown : 0, client->ps.stats[STAT_MAX_HEALTH] ) );
		if ( statusOnly ) {
			const vec_t *v = client->ps.velocity;
			int remaining = client->afterliveInjectUntil - level.time;
			trap_SendServerCommand( ent->s.number, va( "print \"Injection speed: %i / %i ups (horizontal / run speed), boost %i ms.\n\"",
				(int)(sqrtf(v[0]*v[0] + v[1]*v[1]) + 0.5f), client->ps.speed, remaining > 0 ? remaining : 0 ) );
		}
		if ( !statusOnly && cooldown > 0 ) {
			G_LogPrintf( "AfterliveInject: %i blocked\n", ent->s.number );
		}
		return;
	}
	client->afterliveAbilityReadyTime = level.time + INJECT_COOLDOWN;

	// A permanent step up in maximum health, kept until the level or team changes.
	if ( client->pers.maxHealth < INJECT_MAX_HEALTH ) {
		const int step = INJECT_MAX_HEALTH - client->pers.maxHealth < INJECT_MAX_BONUS_STEP
			? INJECT_MAX_HEALTH - client->pers.maxHealth : INJECT_MAX_BONUS_STEP;
		client->pers.afterliveInjectBonus += step;
		client->pers.maxHealth += step;
		client->ps.stats[STAT_MAX_HEALTH] = client->pers.maxHealth;
	}
	// Heal into overheal; the normal decay brings it back down to the maximum.
	limit = client->ps.stats[STAT_MAX_HEALTH] + INJECT_OVERHEAL_LIMIT - 100;
	if ( ent->health < limit ) {
		ent->health += INJECT_HEAL;
		if ( ent->health > limit ) {
			ent->health = limit;
		}
		ent->s.health = client->ps.stats[STAT_HEALTH] = ent->health;
	}
	G_AfterliveExtinguish( ent );

	client->afterliveInjectUntil = level.time + INJECT_BOOST_TIME;
	G_QCAbilitySound(ent, "anarki/cast");
	if ( client->ps.weaponTime < INJECT_WEAPON_DELAY ) {
		client->ps.weaponTime = INJECT_WEAPON_DELAY;
	}
	// The needle: the weapon drops while Anarki injects himself.
	client->ps.torsoAnim = ( ( client->ps.torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | TORSO_DROP;
	client->ps.torsoTimer = INJECT_WEAPON_DELAY;

	burst = G_TempEntity( client->ps.origin, EV_MISSILE_MISS );
	burst->s.weapon = WP_PLASMAGUN;
	burst->s.generic1 = AFTERLIVE_INJECT_MARKER;
	burst->s.eventParm = 5;	// up
	burst->s.otherEntityNum = ent->s.number;
	SendBoost( ent );
	G_LogPrintf( "AfterliveInject: %i inject %i %i\n", ent->s.number, ent->health, client->ps.stats[STAT_MAX_HEALTH] );
}
