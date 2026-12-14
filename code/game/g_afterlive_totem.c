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
Galena: Unholy Totem and Channeling.

Quake Champions values (QC wiki Galena page; changelogs as dated):
  Totem         45 s cooldown, thrown to the aimed spot, about 1 s to arm,
                120 u trigger radius. An enemy in range sets it off for 40
                damage; an ally in range is healed 50 and the totem goes
                inactive for that ally until Galena places another one.
                With three totems out they are empowered: 75 heal, 50
                damage (Season 28, November 2025). Half the damage a totem
                deals heals Galena (Season 28). 75 health, regenerating 5 per
                second after 5 s without damage; 80 % of the cooldown back
                when the totem is lost to a kill zone (Season 30, June 2026).
  Channeling    a health pickup takes 5 % off the cooldown, Mega Health 20 %.
Kill zones are approximated: lava or slime under the totem, or a totem that
never lands within its flight time.
*/

#include "g_local.h"
#include "bg_fnql_ext.h"

#define TOTEM_COOLDOWN 45000
#define TOTEM_ARM_TIME 1000
#define TOTEM_RADIUS 120.0f
#define TOTEM_HEAL 50
#define TOTEM_HEAL_EMPOWERED 75
#define TOTEM_DAMAGE 40
#define TOTEM_DAMAGE_EMPOWERED 50
#define TOTEM_HEALTH 75
#define TOTEM_REGEN_DELAY 5000
#define TOTEM_REGEN_STEP 5
#define TOTEM_THINK 100
#define TOTEM_FLIGHT_TIME 3000
#define TOTEM_THROW_SPEED 650.0f
#define TOTEM_THROW_LIFT 200.0f
#define TOTEM_REFUND_PERCENT 80
#define TOTEM_MAX 3
#define CHANNELING_PERCENT 5
#define CHANNELING_MEGA_PERCENT 20

static qboolean TotemAvailable( const gentity_t *ent ) {
	const gclient_t *client = ent->client;
	return ent->health > 0 && client->sess.sessionTeam != TEAM_SPECTATOR
		&& client->ps.pm_type == PM_NORMAL && !client->noclip && !client->deferredSpawnTime
		&& client->pers.connected == CON_CONNECTED && !client->ps.powerups[PW_FROZEN]
		&& !level.intermissionQueued && !level.intermissiontime
		&& !level.restarted && !level.timeoutStartTime;
}

static qboolean IsGalena( const gentity_t *ent ) {
	const afterliveClass_t *cls = G_AfterliveClass( ent );
	return cls && cls->active == AL_ACTIVE_TOTEM;
}

static gentity_t *TotemOwner( const gentity_t *totem ) {
	gentity_t *owner = totem->parent;
	if ( !owner || !owner->inuse || !owner->client || owner->client->pers.connected != CON_CONNECTED
		|| owner->client->pers.enterTime != totem->count ) {
		return NULL;
	}
	return owner;
}

static qboolean IsTotem( const gentity_t *ent ) {
	return ent->inuse && ent->s.eType == ET_MISSILE && ent->s.generic1 == AFTERLIVE_TOTEM_MARKER;
}

qboolean G_IsSettledTotem( const gentity_t *ent ) {
	return IsTotem( ent ) && ent->takedamage && ent->s.pos.trType == TR_STATIONARY;
}

static void TotemEvent( const gentity_t *totem, int marker ) {
	gentity_t *event = G_TempEntity( (float *)totem->r.currentOrigin, EV_MISSILE_MISS );
	event->s.weapon = WP_PLASMAGUN;
	event->s.generic1 = marker;
	if (marker == AFTERLIVE_TOTEM_BREAK_MARKER) G_QCAbilitySound(totem, "galena/destroy");
	if (marker == AFTERLIVE_TOTEM_BLAST_MARKER) G_QCAbilitySound(totem, "galena/impact");
	event->s.eventParm = 5;	// up
	event->s.otherEntityNum = totem->s.otherEntityNum;
	event->s.time2 = totem->s.time2;
}

// Healed allies, one bit per client, across two ints.
static qboolean Healed( const gentity_t *totem, int client ) {
	return ( ( client < 32 ? totem->spawnflags : totem->bounceCount ) >> ( client & 31 ) ) & 1;
}
static void MarkHealed( gentity_t *totem, int client ) {
	if ( client < 32 ) totem->spawnflags |= 1 << client;
	else totem->bounceCount |= 1 << ( client & 31 );
}

// Owner's totems, oldest first; refreshes the empowered flag.
static int CollectTotems( gentity_t *owner, gentity_t **list ) {
	int i, count = 0, armed = 0;

	for ( i = MAX_CLIENTS; i < level.num_entities && count < MAX_GENTITIES; ++i ) {
		gentity_t *totem = &g_entities[i];
		if ( IsTotem( totem ) && totem->parent == owner && totem->count == owner->client->pers.enterTime ) {
			list[count++] = totem;
			armed += totem->afterliveTotemArmed;
		}
	}
	// oldest first: insertion sort on the spawn time
	for ( i = 1; i < count; ++i ) {
		gentity_t *t = list[i];
		int j = i - 1;
		while ( j >= 0 && list[j]->timestamp > t->timestamp ) {
			list[j + 1] = list[j];
			--j;
		}
		list[j + 1] = t;
	}
	for ( i = 0; i < count; ++i ) {
		if ( armed >= TOTEM_MAX && !list[i]->s.time2 ) {
			list[i]->spawnflags = list[i]->bounceCount = 0;
		}
		list[i]->s.time2 = armed >= TOTEM_MAX;	// cgame: empowered
	}
	return count;
}

static void FreeTotem( gentity_t *totem, int marker ) {
	gentity_t *owner = TotemOwner( totem );
	qboolean armed = totem->afterliveTotemArmed;
	if ( marker ) {
		TotemEvent( totem, marker );
	}
	G_FreeEntity( totem );
	if ( armed && owner ) {
		gentity_t *list[MAX_GENTITIES];
		CollectTotems( owner, list );
	}
}

static void RefundTotem( gentity_t *totem, gentity_t *owner ) {
	if ( owner && owner->client->afterliveAbilityReadyTime > level.time ) {
		owner->client->afterliveAbilityReadyTime -= ( owner->client->afterliveAbilityReadyTime - level.time )
			* TOTEM_REFUND_PERCENT / 100;
		G_LogPrintf( "AfterliveTotem: %i refund\n", owner->s.number );
	}
	FreeTotem( totem, 0 );
}

static void TotemPain( gentity_t *totem, gentity_t *attacker, int damage ) {
	totem->wait = level.time;	// last hit, for the regeneration delay
}

static void TotemDie( gentity_t *totem, gentity_t *inflictor, gentity_t *attacker, int damage, int mod ) {
	gentity_t *owner = TotemOwner( totem );
	G_LogPrintf( "AfterliveTotem: %i destroyed by %i mod %i entity %i\n", totem->s.otherEntityNum, attacker->s.number, mod, totem->s.number );
	// G_Damage is still on the stack: free it next frame, out of the missile loop.
	totem->takedamage = qfalse;
	totem->r.contents = 0;
	TotemEvent( totem, AFTERLIVE_TOTEM_BREAK_MARKER );
	totem->s.eType = ET_GENERAL;
	totem->s.loopSound = 0;
	totem->s.generic1 = 0;
	if ( owner ) {
		gentity_t *list[MAX_GENTITIES];
		CollectTotems( owner, list );
	}
	totem->think = G_FreeEntity;
	totem->nextthink = level.time + 1;
	trap_LinkEntity( totem );
}

// Own and teammates' shots never break a Galena's totem.
qboolean G_AfterliveTotemBlocksDamage( const gentity_t *targ, const gentity_t *attacker ) {
	gentity_t *owner;

	if ( !IsTotem( targ ) || !attacker || !attacker->client ) {
		return qfalse;
	}
	owner = TotemOwner( targ );
	return !owner || attacker == owner || OnSameTeam( (gentity_t *)attacker, owner );
}

static qboolean InReach( const gentity_t *totem, const gentity_t *other ) {
	vec3_t delta, centre;
	trace_t line;

	VectorSubtract( other->client->ps.origin, totem->r.currentOrigin, delta );
	if ( VectorLength( delta ) > TOTEM_RADIUS ) {
		return qfalse;
	}
	VectorCopy( totem->r.currentOrigin, centre );
	centre[2] += 24;
	trap_Trace( &line, centre, NULL, NULL, other->client->ps.origin, totem->s.number, MASK_SOLID );
	return line.fraction == 1.0f && !line.startsolid;
}

static void Blast( gentity_t *totem, gentity_t *owner ) {
	const int damage = totem->s.time2 ? TOTEM_DAMAGE_EMPOWERED : TOTEM_DAMAGE;
	int i, dealt = 0;

	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *other = &g_entities[i];
		int health, armor;

		if ( other == owner || !other->inuse || !other->client || other->health <= 0 || !other->takedamage
			|| other->client->sess.sessionTeam == TEAM_SPECTATOR || OnSameTeam( other, owner ) || !InReach( totem, other ) ) {
			continue;
		}
		health = other->health;
		armor = other->client->ps.stats[STAT_ARMOR];
		G_Damage( other, totem, owner, NULL, totem->r.currentOrigin, damage, DAMAGE_RADIUS, MOD_UNKNOWN );
		dealt += health - ( other->health > 0 ? other->health : 0 ) + armor - other->client->ps.stats[STAT_ARMOR];
		G_LogPrintf( "AfterliveTotem: %i blast %i\n", owner->s.number, i );
	}
	// Life steal: half the damage dealt heals Galena, up to her maximum.
	if ( dealt > 0 && owner->health > 0 && owner->health < owner->client->ps.stats[STAT_MAX_HEALTH] ) {
		owner->health += dealt / 2;
		if ( owner->health > owner->client->ps.stats[STAT_MAX_HEALTH] ) {
			owner->health = owner->client->ps.stats[STAT_MAX_HEALTH];
		}
		owner->s.health = owner->client->ps.stats[STAT_HEALTH] = owner->health;
	}
	totem->takedamage = qfalse;
	FreeTotem( totem, AFTERLIVE_TOTEM_BLAST_MARKER );
}

void G_RunAfterliveTotem( gentity_t *totem ) {
	gentity_t *owner = TotemOwner( totem );
	int i;

	if ( !owner || level.intermissionQueued || level.intermissiontime ) {
		FreeTotem( totem, 0 );
		return;
	}
	totem->nextthink = level.time + TOTEM_THINK;
	if ( level.time < totem->s.time ) {
		return;	// still arming
	}
	if ( !totem->afterliveTotemArmed ) {
		gentity_t *list[MAX_GENTITIES];
		totem->afterliveTotemArmed = qtrue;
		G_QCAbilitySound(totem, "galena/arm");
		totem->s.loopSound = G_QCLoopIndex("galena/loop");
		CollectTotems( owner, list );
	}
	if ( totem->health < TOTEM_HEALTH && level.time - totem->wait >= TOTEM_REGEN_DELAY
		&& ( level.time / 1000 ) != ( ( level.time - TOTEM_THINK ) / 1000 ) ) {
		totem->health = totem->health + TOTEM_REGEN_STEP > TOTEM_HEALTH ? TOTEM_HEALTH : totem->health + TOTEM_REGEN_STEP;
	}
	// An enemy sets it off before anyone is healed.
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *other = &g_entities[i];
		if ( other != owner && other->inuse && other->client && other->health > 0
			&& other->client->sess.sessionTeam != TEAM_SPECTATOR && !OnSameTeam( other, owner ) && InReach( totem, other ) ) {
			Blast( totem, owner );
			return;
		}
	}
	for ( i = 0; i < level.maxclients; ++i ) {
		gentity_t *other = &g_entities[i];
		int heal, limit, previous;

		if ( !other->inuse || !other->client || other->health <= 0 || Healed( totem, i )
			|| ( other != owner && !OnSameTeam( other, owner ) )
			|| !InReach( totem, other ) ) {
			continue;
		}
		limit = other->client->ps.stats[STAT_MAX_HEALTH] + (totem->s.time2 ? 50 : 0);
		if ( other->health >= limit ) continue;
		previous = other->health;
		heal = totem->s.time2 ? TOTEM_HEAL_EMPOWERED : TOTEM_HEAL;
		other->health = other->health + heal > limit
			? limit : other->health + heal;
		other->s.health = other->client->ps.stats[STAT_HEALTH] = other->health;
		G_AfterliveCleanse( other );
		MarkHealed( totem, i );
		TotemEvent( totem, AFTERLIVE_TOTEM_HEAL_MARKER );
		G_LogPrintf( "AfterliveTotem: %i heal %i %i -> %i empowered %i\n", owner->s.number, i, previous, other->health, totem->s.time2 );
	}
}

static void Settle( gentity_t *totem, const trace_t *floor ) {
	gentity_t *owner = TotemOwner( totem );
	gentity_t *list[MAX_GENTITIES];
	vec3_t spot;
	int count, i;

	if ( trap_PointContents( floor->endpos, -1 ) & ( CONTENTS_LAVA | CONTENTS_SLIME ) ) {
		RefundTotem( totem, owner );	// thrown into a kill zone
		return;
	}
	VectorCopy( floor->endpos, spot );
	spot[2] += 1.0f;
	G_SetOrigin( totem, spot );
	VectorCopy( floor->plane.normal, totem->s.origin2 );
	totem->s.time = level.time + TOTEM_ARM_TIME;	// cgame: armed from
	totem->takedamage = qtrue;
	totem->health = TOTEM_HEALTH;
	totem->wait = 0;
	totem->r.contents = CONTENTS_CORPSE;	// shootable, never in anyone's way
	VectorSet( totem->r.mins, -8, -8, 0 );
	VectorSet( totem->r.maxs, 8, 8, 40 );
	totem->pain = TotemPain;
	totem->die = TotemDie;
	totem->think = G_RunAfterliveTotem;
	totem->nextthink = level.time + TOTEM_THINK;
	trap_LinkEntity( totem );
	G_LogPrintf( "AfterliveTotem: %i placed %i at %s\n", owner ? owner->s.number : -1, totem->s.number, vtos(spot) );

	if ( owner ) {
		// A new totem wakes the owner's spent ones and pushes out the oldest past three.
		count = CollectTotems( owner, list );
		for ( i = 0; i < count; ++i ) {
			list[i]->spawnflags = list[i]->bounceCount = 0;
		}
		for ( i = 0; count - i > TOTEM_MAX; ++i ) {
			FreeTotem( list[i], AFTERLIVE_TOTEM_BREAK_MARKER );
		}
	}
}

// Out of flight time: the totem fell somewhere it never landed.
void G_ExpireAfterliveTotem( gentity_t *totem ) {
	RefundTotem( totem, TotemOwner( totem ) );
}

void G_RunAfterliveTotemFlight( gentity_t *totem ) {
	vec3_t origin;
	trace_t hit;

	if ( !TotemOwner( totem ) || level.time >= totem->nextthink ) {
		G_ExpireAfterliveTotem( totem );
		return;
	}
	BG_EvaluateTrajectory( &totem->s.pos, level.time, origin );
	trap_Trace( &hit, totem->r.currentOrigin, totem->r.mins, totem->r.maxs, origin, totem->r.ownerNum, MASK_SOLID );
	if ( hit.startsolid || hit.allsolid ) {
		G_ExpireAfterliveTotem( totem );
		return;
	}
	VectorCopy( hit.endpos, totem->r.currentOrigin );
	trap_LinkEntity( totem );
	if ( hit.fraction == 1.0f ) {
		return;
	}
	if ( hit.surfaceFlags & ( SURF_NOIMPACT | SURF_SKY ) ) {
		G_ExpireAfterliveTotem( totem );
	} else if ( hit.plane.normal[2] >= 0.7f ) {
		Settle( totem, &hit );
	} else {
		// off a wall or ceiling: drop straight down from here
		VectorCopy( hit.endpos, totem->s.pos.trBase );
		VectorMA( totem->s.pos.trBase, 1.0f, hit.plane.normal, totem->s.pos.trBase );
		VectorClear( totem->s.pos.trDelta );
		totem->s.pos.trTime = level.time;
		VectorCopy( totem->s.pos.trBase, totem->r.currentOrigin );
	}
}

void G_AfterliveTotemCommand( gentity_t *ent, qboolean statusOnly ) {
	gclient_t *client = ent->client;
	const int cooldown = client->afterliveAbilityReadyTime - level.time;
	gentity_t *totem;
	vec3_t forward, muzzle;

	if ( !TotemAvailable( ent ) ) {
		trap_SendServerCommand( ent->s.number, "print \"Unholy Totem unavailable.\n\"" );
		return;
	}
	if ( statusOnly || cooldown > 0 ) {
		trap_SendServerCommand( ent->s.number, va( "print \"Unholy Totem: %s (%i ms).\n\"",
			cooldown > 0 ? "cooldown" : "ready", cooldown > 0 ? cooldown : 0 ) );
		if ( !statusOnly && cooldown > 0 ) {
			G_LogPrintf( "AfterliveTotem: %i blocked\n", ent->s.number );
		}
		return;
	}
	client->afterliveAbilityReadyTime = level.time + TOTEM_COOLDOWN;
	PM_AngleVectors( client->ps.viewangles, forward, NULL, NULL );
	VectorCopy( client->ps.origin, muzzle );
	muzzle[2] += client->ps.viewheight - 8;

	totem = G_Spawn();
	totem->classname = "afterlive_totem";
	totem->s.eType = ET_MISSILE;
	totem->s.weapon = WP_PLASMAGUN;
	totem->s.generic1 = AFTERLIVE_TOTEM_MARKER;
	totem->s.otherEntityNum = ent->s.number;
	totem->s.angles[YAW] = client->ps.viewangles[YAW] + 90.0f;
	totem->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	totem->r.ownerNum = ent->s.number;
	totem->parent = ent;
	totem->count = client->pers.enterTime;
	totem->timestamp = level.time;
	VectorSet( totem->r.mins, -4, -4, 0 );
	VectorSet( totem->r.maxs, 4, 4, 8 );
	G_SetOrigin( totem, muzzle );
	totem->s.pos.trType = TR_GRAVITY;
	totem->s.pos.trTime = level.time;
	VectorScale( forward, TOTEM_THROW_SPEED, totem->s.pos.trDelta );
	totem->s.pos.trDelta[2] += TOTEM_THROW_LIFT;
	SnapVector( totem->s.pos.trDelta );
	totem->think = G_ExpireAfterliveTotem;
	G_QCAbilitySound(ent, "galena/cast");
	totem->nextthink = level.time + TOTEM_FLIGHT_TIME;
	trap_LinkEntity( totem );
	G_FnQLExtBroadcast(FNQL_EXT_AFTERLIVE, va("afterlive_totem_pose %i %i", ent->s.number, level.time));
	// the throw
	client->ps.torsoAnim = ( ( client->ps.torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | TORSO_ATTACK2;
	client->ps.torsoTimer = 400;
	G_LogPrintf( "AfterliveTotem: %i throw\n", ent->s.number );
}

// Channeling: health pickups shorten the totem's cooldown.
void G_AfterliveChanneling( gentity_t *ent, qboolean mega ) {
	gclient_t *client = ent->client;

	if ( !client || !IsGalena( ent ) || client->afterliveAbilityReadyTime <= level.time ) {
		return;
	}
	client->afterliveAbilityReadyTime -= TOTEM_COOLDOWN * ( mega ? CHANNELING_MEGA_PERCENT : CHANNELING_PERCENT ) / 100;
	G_LogPrintf( "AfterliveTotem: %i channeling\n", ent->s.number );
}
