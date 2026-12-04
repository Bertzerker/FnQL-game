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
DOOM Slayer: Berserk, Blood Punch and Double Jump.

Quake Champions values (QC wiki DOOM Slayer page; changelogs as dated):
  Berserk     45 s cooldown, fists only, 75 damage a punch, 500 ups,
              0.8 s to raise the fists. 3 s long, every landed punch resets
              it to 3 s (Season 30, June 2026; the wiki's 6 s is older).
  Blood Punch a Berserk kill drops health bubbles that can be picked up
              at once (Season 28, November 2025).
  Double Jump a second jump in the air (pmove PMF_DOUBLE_JUMP).
The fists are enforced by owning only the gauntlet while Berserk lasts, so
the client's weapon prediction agrees with the server.
*/

#include "g_local.h"
#include "bg_fnql_ext.h"

#define BERSERK_COOLDOWN 45000
#define BERSERK_TIME 3000
#define BERSERK_RAISE 800
#define BERSERK_DAMAGE 75
#define BERSERK_SPEED 500
#define BLOOD_PUNCH_BUBBLES 2

static qboolean BerserkAvailable( const gentity_t *ent ) {
	const gclient_t *client = ent->client;
	return ent->health > 0 && client->sess.sessionTeam != TEAM_SPECTATOR
		&& client->ps.pm_type == PM_NORMAL && !client->noclip && !client->deferredSpawnTime
		&& client->pers.connected == CON_CONNECTED && !client->ps.powerups[PW_FROZEN]
		&& !level.intermissionQueued && !level.intermissiontime
		&& !level.restarted && !level.timeoutStartTime;
}

static void SendBerserk( gentity_t *ent ) {
	G_FnQLExtBroadcast( FNQL_EXT_AFTERLIVE, va( "afterlive_berserk %i %i", ent->s.number,
		ent->client->afterliveBerserkUntil > level.time ? ent->client->afterliveBerserkUntil : 0 ) );
}

qboolean G_AfterliveBerserkActive( const gentity_t *ent ) {
	return ent && ent->client && ent->client->afterliveBerserkUntil > level.time;
}

static void EndBerserk( gentity_t *ent ) {
	gclient_t *client = ent->client;

	if ( !client->afterliveBerserkUntil ) {
		return;
	}
	client->afterliveBerserkUntil = 0;
	// Hand the arsenal back; the client's selected weapon brings itself up again.
	client->ps.stats[STAT_WEAPONS] |= client->afterliveBerserkWeapons;
	BG_QCMergeWeaponFamilies( &client->ps );
	client->afterliveBerserkWeapons = 0;
	SendBerserk( ent );
	G_LogPrintf( "AfterliveBerserk: %i end\n", ent->s.number );
}

// Death and respawn: the rage ends without handing back the old arsenal,
// which the spawn loadout replaces anyway.
void G_ResetAfterliveBerserk( gentity_t *ent ) {
	if ( ent->client && ent->client->afterliveBerserkUntil ) {
		ent->client->afterliveBerserkUntil = 0;
		ent->client->afterliveBerserkWeapons = 0;
		SendBerserk( ent );
	}
}

// Speed and expiry, after ps.speed is set for the frame.
void G_AfterliveBerserkFrame( gentity_t *ent ) {
	gclient_t *client = ent->client;

	if ( !client->afterliveBerserkUntil ) {
		return;
	}
	if ( client->afterliveBerserkUntil <= level.time || !BerserkAvailable( ent ) ) {
		EndBerserk( ent );
		return;
	}
	client->ps.speed = BERSERK_SPEED;
}

// From G_Damage: a Berserk punch hits for 75 and keeps the rage going.
int G_AfterliveBerserkDamage( gentity_t *targ, gentity_t *attacker, int damage, int mod ) {
	gentity_t *event;

	if ( mod != MOD_GAUNTLET || !attacker || attacker == targ || !G_AfterliveBerserkActive( attacker ) ) {
		return damage;
	}
	attacker->client->afterliveBerserkUntil = level.time + BERSERK_TIME;
	SendBerserk( attacker );
	event = G_TempEntity( targ->r.currentOrigin, EV_MISSILE_MISS );
	event->s.weapon = WP_PLASMAGUN;
	event->s.generic1 = AFTERLIVE_BERSERK_HIT_MARKER;
	event->s.eventParm = 5;	// up
	event->s.otherEntityNum = attacker->s.number;
	G_LogPrintf( "AfterliveBerserk: %i punch %i\n", attacker->s.number, targ->s.number );
	return BERSERK_DAMAGE;
}

// From player_die: a Berserk kill spills health bubbles.
void G_AfterliveBloodPunch( gentity_t *victim, gentity_t *attacker, int mod ) {
	gitem_t *item;
	int i;

	if ( mod != MOD_GAUNTLET || !attacker || attacker == victim || !G_AfterliveBerserkActive( attacker ) ) {
		return;
	}
	item = BG_FindItem( "25 Health" );
	if ( !item ) {
		return;
	}
	RegisterItem( item );
	for ( i = 0; i < BLOOD_PUNCH_BUBBLES; ++i ) {
		const float yaw = DEG2RAD( i * 360.0f / BLOOD_PUNCH_BUBBLES + victim->s.number * 37 );
		vec3_t velocity = { 160.0f * cosf( yaw ), 160.0f * sinf( yaw ), 240.0f };
		if ( level.num_entities >= ENTITYNUM_MAX_NORMAL && !G_EntitiesFree() ) {
			return;
		}
		LaunchItem( item, victim->r.currentOrigin, velocity );
	}
	G_LogPrintf( "AfterliveBerserk: %i blood_punch %i\n", attacker->s.number, victim->s.number );
	G_QCAbilitySound(attacker, "doom_slayer/punch");
}

void G_AfterliveBerserkCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const int cooldown = client->afterliveAbilityReadyTime - level.time;

	if ( !BerserkAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Berserk unavailable.\n\"" );
		return;
	}
	if ( statusOnly || cooldown > 0 || client->afterliveBerserkUntil ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Berserk: %s (%i ms).\n\"",
			client->afterliveBerserkUntil ? "active" : cooldown > 0 ? "cooldown" : "ready",
			client->afterliveBerserkUntil ? client->afterliveBerserkUntil - level.time : cooldown > 0 ? cooldown : 0 ) );
		if ( statusOnly ) {
			const vec_t *v = client->ps.velocity;
			trap_SendServerCommand( ent->s.number, va( "print \"Berserk speed: %i / %i ups (horizontal / run speed).\n\"",
				(int)(sqrtf(v[0]*v[0] + v[1]*v[1]) + 0.5f), client->ps.speed ) );
		}
		if ( !statusOnly && cooldown > 0 ) {
			G_LogPrintf( "AfterliveBerserk: %i blocked\n", ent->s.number );
		}
		return;
	}
	client->afterliveAbilityReadyTime = level.time + BERSERK_COOLDOWN;
	client->afterliveBerserkUntil = level.time + BERSERK_RAISE + BERSERK_TIME;
	// Fists only: the rest of the arsenal waits until Berserk ends.
	client->afterliveBerserkWeapons = client->ps.stats[STAT_WEAPONS] & ~( 1 << WP_GAUNTLET );
	client->ps.stats[STAT_WEAPONS] = ( client->ps.stats[STAT_WEAPONS] & ~client->afterliveBerserkWeapons ) | ( 1 << WP_GAUNTLET );
	client->berserkNextPunch = 0;
	client->berserkRight = qfalse;
	client->ps.weapon = WP_GAUNTLET;
	client->ps.weaponstate = WEAPON_RAISING;
	client->ps.weaponTime = BERSERK_RAISE;
	client->ps.torsoAnim = ( ( client->ps.torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | TORSO_RAISE;
	client->ps.torsoTimer = BERSERK_RAISE;
	SendBerserk( ent );
	G_LogPrintf( "AfterliveBerserk: %i start\n", ent->s.number );
}
