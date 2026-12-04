// Copyright (C) 1999-2000 Id Software, Inc.
//
// g_misc.c

#include "g_local.h"
#include "bg_fnql_ext.h"


/*QUAKED func_group (0 0 0) ?
Used to group brushes together just for editor convenience.  They are turned into normal brushes by the utilities.
*/


/*QUAKED info_camp (0 0.5 0) (-4 -4 -4) (4 4 4)
Used as a positional target for calculations in the utilities (spotlights, etc), but removed during gameplay.
*/
void SP_info_camp( gentity_t *self ) {
	G_SetOrigin( self, self->s.origin );
}


/*QUAKED info_null (0 0.5 0) (-4 -4 -4) (4 4 4)
Used as a positional target for calculations in the utilities (spotlights, etc), but removed during gameplay.
*/
void SP_info_null( gentity_t *self ) {
	G_FreeEntity( self );
}


/*QUAKED info_notnull (0 0.5 0) (-4 -4 -4) (4 4 4)
Used as a positional target for in-game calculation, like jumppad targets.
target_position does the same thing
*/
void SP_info_notnull( gentity_t *self ){
	G_SetOrigin( self, self->s.origin );
}


/*QUAKED light (0 1 0) (-8 -8 -8) (8 8 8) linear
Non-displayed light.
"light" overrides the default 300 intensity.
Linear checbox gives linear falloff instead of inverse square
Lights pointed at a target will be spotlights.
"radius" overrides the default 64 unit radius of a spotlight at the target point.
*/
void SP_light( gentity_t *self ) {
	G_FreeEntity( self );
}



/*
=================================================================================

TELEPORTERS

=================================================================================
*/

void G_TeleportWithEffect( gentity_t *player, vec3_t origin, vec3_t angles, int marker ) {
	gclient_t	*client = player->client;
	const qboolean spectating = client->ps.pm_type == PM_SPECTATOR;
	const qboolean phased = G_AfterliveGhostActive( player );
	int			i;

	// use temp events at source and destination to prevent the effect
	// from getting dropped by a second player event
	if ( !spectating && !phased ) {
		gentity_t *arrival;
		gentity_t *departure = G_TempEntity( client->ps.origin, EV_PLAYER_TELEPORT_OUT );
		departure->s.generic1 = marker;
		arrival = G_TempEntity( origin, EV_PLAYER_TELEPORT_IN );
		if ( marker ) {
			arrival->s.generic1 = marker;
			arrival->s.clientNum = player->s.number;
		}
	}

	// unlink to make sure it can't possibly interfere with G_KillBox
	trap_UnlinkEntity( player );

	VectorCopy( origin, client->ps.origin );
	client->ps.origin[2] += 1.0f;

	// spit the player out at 400 units a second (retail qagamex86 0x1005a420);
	// a spectator slipping through a door (no angles) keeps going as it was
	if ( angles ) {
		PM_AngleVectors( angles, client->ps.velocity, NULL, NULL );
		for ( i = 0; i < 3; i++ ) {
			client->ps.velocity[i] = (float)( (double)client->ps.velocity[i] * 400.0 );
		}
	}

	client->ps.pm_time = 160; // hold time
	client->ps.pm_flags |= PMF_TIME_KNOCKBACK;

	// toggle the teleport bit so the client knows to not lerp
	client->ps.eFlags ^= EF_TELEPORT_BIT;

	// a grapple does not follow through a teleporter
	if ( client->hook ) {
		Weapon_HookFree( client->hook );
	}

	// set angles
	if ( angles ) {
		SetClientViewAngle( player, angles );
	}

	// unlagged
	G_ResetHistory( player );

	// kill anything at the destination, unless players do not clip
	if ( !spectating && !phased && !pmove_noPlayerClip.integer ) {
		G_KillBox( player );
	}

	// save results of pmove
	BG_PlayerStateToEntityState( &client->ps, &player->s, qtrue );

	// use the precise origin for linking
	VectorCopy( client->ps.origin, player->r.currentOrigin );

	if ( !spectating ) {
		trap_LinkEntity( player );
	}
}

void TeleportPlayer( gentity_t *player, vec3_t origin, vec3_t angles ) {
	G_TeleportWithEffect( player, origin, angles, 0 );
}


/*QUAKED misc_teleporter_dest (1 0 0) (-32 -32 -24) (32 32 -16)
Point teleporters at these.
Now that we don't have teleport destination pads, this is just
an info_notnull
*/
void SP_misc_teleporter_dest( gentity_t *ent ) {
}


//===========================================================

/*QUAKED misc_model (1 0 0) (-16 -16 -16) (16 16 16)
"model"		arbitrary .md3 file to display
*/
void SP_misc_model( gentity_t *ent ) {

#if 0
	ent->s.modelindex = G_ModelIndex( ent->model );
	VectorSet (ent->mins, -16, -16, -16);
	VectorSet (ent->maxs, 16, 16, 16);
	trap_LinkEntity (ent);

	G_SetOrigin( ent, ent->s.origin );
	VectorCopy( ent->s.angles, ent->s.apos.trBase );
#else
	G_FreeEntity( ent );
#endif
}

//===========================================================

static void PeekerHover( gentity_t *ent ) {
	ent->s.frame = ((level.time - ent->timestamp) / 50) % 32;
	ent->nextthink = level.time + 50;
}

static void PeekerToggleCloak( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	ent->s.powerups ^= (1 << PW_INVIS);
}

/*QUAKED misc_peeker (0 1 1) (-10 -10 -10) (10 10 10) CLOAKED
Hovering AfterLive Peeker. Targeting this entity toggles its cloak.
*/
void SP_misc_peeker( gentity_t *ent ) {
	ent->s.modelindex = G_ModelIndex("models/powerups/qc/peeker/peeker.iqm");
	G_SetOrigin(ent, ent->s.origin);
	VectorCopy(ent->s.angles, ent->s.apos.trBase);
	if (ent->spawnflags & 1) ent->s.powerups |= (1 << PW_INVIS);
	ent->timestamp = level.time;
	ent->think = PeekerHover;
	ent->use = PeekerToggleCloak;
	PeekerHover(ent);
	trap_LinkEntity(ent);
}

static const vec3_t peekerMins = { -5, -5, -5 }, peekerMaxs = { 5, 5, 5 };
#define PEEKER_REFIRE_MSEC 100
#define PEEKER_BLAST_DAMAGE 100
#define PEEKER_BLAST_RADIUS 128
#define PEEKER_HEALTH 60
#define PEEKER_COOLDOWN_MSEC 30000
#define PEEKER_PILOT_SPEED 320.0f
#define PEEKER_STRIKE_SPEED 900.0f
#define PEEKER_STRIKE_ACCEL 2000.0f


static void ReleasePeekerControl( gentity_t *owner ) {
	gclient_t *client = owner->client;
	client->afterlivePeekerNum = 0;
	owner->s.time2 = 0;
	SetClientViewAngle( owner, client->ps.viewangles );
	if ( !client->ps.powerups[PW_INVIS] ) owner->s.powerups &= ~(1 << PW_INVIS);
}

void G_EndPeeker( gentity_t *owner ) {
	if ( !owner->client || !owner->client->afterlivePeekerNum ) return;
	G_FreeEntity( &g_entities[owner->client->afterlivePeekerNum] );
	ReleasePeekerControl( owner );
}

void G_StartPeekerCooldown( gentity_t *owner ) {
	owner->client->pers.peekerReadyTime = level.time + PEEKER_COOLDOWN_MSEC;
}

static void DestroyPilotedPeeker( gentity_t *drone, gentity_t *inflictor, gentity_t *attacker, int damage, int mod ) {
	gentity_t *owner = drone->parent;
	G_StartPeekerCooldown( owner );
	ReleasePeekerControl( owner );
	drone->takedamage = qfalse;
	drone->s.loopSound = 0;
	G_QCAbilitySound(drone, "strogg/destroy");
	drone->r.contents = 0;
	drone->s.generic1 = 0;
	drone->s.modelindex = 0;
	drone->s.weapon = WP_GRENADE_LAUNCHER;
	drone->think = NULL;
	drone->nextthink = 0;
	G_AddEvent( drone, EV_MISSILE_MISS, DirToByte((vec3_t){0, 0, 1}) );
	drone->freeAfterEvent = qtrue;
	trap_LinkEntity( drone );
	trap_SendServerCommand( owner->s.number, "print \"Peeker destroyed. Control returned to Strogg.\n\"" );
}

qboolean G_PeekerBlocksDamage( const gentity_t *target, gentity_t *attacker ) {
	return target->die == DestroyPilotedPeeker && attacker && attacker->client &&
		(attacker == target->parent || OnSameTeam(target->parent, attacker));
}

static void DetonatePeeker( gentity_t *owner, vec3_t origin, const char *cause ) {
	gentity_t *blast = G_TempEntity( origin, EV_MISSILE_MISS );
	blast->s.eventParm = DirToByte( (vec3_t){0, 0, 1} );
	blast->s.weapon = WP_GRENADE_LAUNCHER;
	blast->parent = owner;
	blast->splashMethodOfDeath = MOD_GRENADE_SPLASH;
	blast->splashDamage = PEEKER_BLAST_DAMAGE;
	blast->splashRadius = PEEKER_BLAST_RADIUS;
	G_QCAbilitySound(blast, "strogg/impact");
	G_LogPrintf( "AfterlivePeeker: %i detonate %s at %s\n", owner->s.number, cause, vtos( blast->r.currentOrigin ) );
	G_StartPeekerCooldown( owner );
	G_EndPeeker( owner );
	G_RadiusDamage( blast->r.currentOrigin, blast, owner, NULL, NULL );
}

void G_PeekerCommand( gentity_t *owner, qboolean status ) {
	gclient_t *client = owner->client;
	gentity_t *drone = client->afterlivePeekerNum ? &g_entities[client->afterlivePeekerNum] : NULL;
	trace_t trace;
	vec3_t start, end, forward;
	const int argc = trap_Argc();
	int remaining = client->pers.peekerReadyTime - level.time;
	if ( remaining > 0 && (status || argc == 1) ) {
		trap_SendServerCommand( owner->s.number, va("print \"Peeker: cooldown %i s.\n\"",
			1 + (remaining - 1) / 1000) );
		return;
	}
	if ( status ) {
		const char *message = "print \"Peeker: ready. Use ability to pilot.\n\"";
		if ( drone && drone->s.time2 ) {
			message = "print \"Peeker: attack flight. Aim to steer. Use ability to detonate.\n\"";
		} else if ( drone ) {
			message = "print \"Peeker: piloting. Attack fires plasma. Use ability to start the attack flight.\n\"";
		}
		trap_SendServerCommand( owner->s.number, message );
		return;
	}
	if ( argc > 1 ) {
		char action[32];
		trap_Argv( 1, action, sizeof(action) );
		if ( argc != 2 || Q_stricmp(action, "detonate") ) {
			trap_SendServerCommand( owner->s.number, "print \"Usage: ability [detonate]\n\"" );
			return;
		}
		if ( !drone ) return;
	}
	if ( drone ) {
		if ( level.timeoutStartTime || level.intermissiontime || level.intermissionQueued ||
			(client->ps.pm_flags & PMF_ATTACK_LOCKOUT) ) return;
		if ( drone->s.time2 || argc > 1 ) {
			DetonatePeeker( owner, drone->r.currentOrigin, "manual" );
		} else {
			drone->s.time2 = qtrue; // attack flight, also shown in the pilot's HUD
			drone->speed = PEEKER_PILOT_SPEED;
			G_QCAbilitySound(drone, "strogg/charge");
			drone->s.loopSound = G_QCLoopIndex("strogg/strike");
			G_LogPrintf( "AfterlivePeeker: %i strike\n", owner->s.number );
		}
		return;
	}
	if ( client->ps.pm_type != PM_NORMAL || owner->health <= 0 || client->noclip ||
		client->sess.sessionTeam == TEAM_SPECTATOR || level.timeoutStartTime || level.intermissiontime ||
		!client->pers.fnqlExtConfirmed || !(G_FnQLExtensions(owner->s.number) & FNQL_EXT_AFTERLIVE) ) return;

	VectorCopy( client->ps.origin, start );
	start[2] += client->ps.viewheight;
	AngleVectors( client->ps.viewangles, forward, NULL, NULL );
	VectorMA( start, 32, forward, end );
	trap_Trace( &trace, start, peekerMins, peekerMaxs, end, owner->s.number, MASK_SOLID );
	if ( trace.startsolid || trace.allsolid ) return;
	drone = G_Spawn();
	drone->classname = "afterlive_piloted_peeker";
	drone->s.generic1 = AFTERLIVE_PILOTED_PEEKER;
	drone->s.time = level.time + PEEKER_FLIGHT_MSEC;
	drone->s.otherEntityNum = owner->s.number;
	drone->parent = owner;
	drone->r.ownerNum = owner->s.number;  // Owner traces, including drone plasma, skip this entity.
	drone->health = PEEKER_HEALTH;
	drone->takedamage = qtrue;
	drone->die = DestroyPilotedPeeker;
	drone->r.contents = CONTENTS_CORPSE;  // Weapon traces hit it without blocking player movement.
	VectorSet( drone->r.mins, -7, -7, -10 );
	VectorSet( drone->r.maxs, 7, 7, 10 );
	VectorCopy( trace.endpos, drone->s.origin );
	VectorCopy( client->ps.viewangles, drone->s.angles );
	SP_misc_peeker( drone );
	G_QCAbilitySound(owner, "strogg/cast");
	drone->s.loopSound = G_QCLoopIndex("strogg/loop");
	drone->s.pos.trType = TR_INTERPOLATE;
	drone->use = NULL;
	client->afterlivePeekerNum = drone->s.number;
	owner->s.time2 = level.time;
	client->afterlivePeekerNextShot = level.time;
	owner->s.powerups |= 1 << PW_INVIS;
}

void G_PilotPeeker( gentity_t *owner, usercmd_t *cmd, int msec ) {
	gclient_t *client = owner->client;
	gentity_t *drone = &g_entities[client->afterlivePeekerNum];
	const qboolean strike = drone->s.time2 != 0;
	const float seconds = msec * 0.001f;
	vec3_t forward, right, motion, end;
	trace_t trace;
	int i;
	for ( i = 0; i < 2; ++i ) drone->s.apos.trBase[i] =
		AngleNormalize180(SHORT2ANGLE(cmd->angles[i] + client->ps.delta_angles[i]));
	drone->s.apos.trBase[PITCH] = Com_Clamp(-89, 89, drone->s.apos.trBase[PITCH]);
	AngleVectors( drone->s.apos.trBase, forward, right, NULL );
	if ( strike ) {
		drone->speed = Com_Clamp( PEEKER_PILOT_SPEED, PEEKER_STRIKE_SPEED, drone->speed + PEEKER_STRIKE_ACCEL * seconds );
		VectorScale( forward, drone->speed, motion );
	} else {
		VectorScale( forward, cmd->forwardmove, motion );
		VectorMA( motion, cmd->rightmove, right, motion );
		motion[2] += cmd->upmove;
		if ( VectorLength(motion) > 127 ) {
			VectorNormalize(motion);
			VectorScale(motion, 127, motion);
		}
		VectorScale( motion, PEEKER_PILOT_SPEED / 127, motion );
	}
	VectorMA( drone->r.currentOrigin, seconds, motion, end );
	trap_Trace( &trace, drone->r.currentOrigin, peekerMins, peekerMaxs, end, owner->s.number,
		strike ? MASK_SOLID | CONTENTS_BODY : MASK_SOLID );
	if ( strike && (trace.startsolid || trace.fraction < 1.0f) ) {
		DetonatePeeker( owner, trace.endpos, "contact" );
	} else if ( !trace.startsolid && (svf_self_portal2 || trap_InPVS(client->ps.origin, trace.endpos)) ) {
		G_SetOrigin( drone, trace.endpos );
		drone->s.pos.trType = TR_INTERPOLATE;
		trap_LinkEntity( drone );
	}
	if ( !strike && !(client->ps.pm_flags & PMF_ATTACK_LOCKOUT) &&
		(cmd->buttons & (BUTTON_ATTACK | BUTTON_TALK)) == BUTTON_ATTACK &&
		level.time >= client->afterlivePeekerNextShot ) {
		fire_plasma( owner, drone->r.currentOrigin, forward );
		G_QCAbilitySound(drone, "strogg/shot");
		client->afterlivePeekerNextShot = level.time + PEEKER_REFIRE_MSEC;
		client->accuracy_shots++;
		client->stats.weaponShots[WP_PLASMAGUN]++;
		G_StatsSteamShots( owner, WP_PLASMAGUN, 1 );
		G_Sound( drone, CHAN_WEAPON, G_SoundIndex("sound/weapons/plasma/hyprbf1a.wav") );
	}
	// Simulate the unattended body normally, including gravity, pushes and damage.
	cmd->buttons = 0;
	cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
	cmd->weapon = client->ps.weapon;
	for ( i = 0; i < 3; ++i ) cmd->angles[i] =
		ANGLE2SHORT(client->ps.viewangles[i]) - client->ps.delta_angles[i];
}

void locateCamera( gentity_t *ent ) {
	vec3_t		dir;
	gentity_t	*target;
	gentity_t	*owner;

	owner = G_PickTarget( ent->target );
	if ( !owner ) {
		G_Printf( "Couldn't find target for misc_partal_surface\n" );
		G_FreeEntity( ent );
		return;
	}
	ent->r.ownerNum = owner->s.number;

	// frame holds the rotate speed
	if ( owner->spawnflags & 1 ) {
		ent->s.frame = 25;
	} else if ( owner->spawnflags & 2 ) {
		ent->s.frame = 75;
	}

	// swing camera ?
	if ( owner->spawnflags & 4 ) {
		// set to 0 for no rotation at all
		ent->s.powerups = 0;
	}
	else {
		ent->s.powerups = 1;
	}

	// QL carries portal rotation in angles2, not Q3's byte-sized clientNum
	// offset (retail qagamex86 0x1005a77f-0x1005a797).
	VectorCopy( owner->s.angles2, ent->s.angles2 );

	VectorCopy( owner->s.origin, ent->s.origin2 );

	// see if the portal_camera has a target
	target = G_PickTarget( owner->target );
	if ( target ) {
		VectorSubtract( target->s.origin, owner->s.origin, dir );
		VectorNormalize( dir );
	} else {
		G_SetMovedir( owner->s.angles, dir );
	}

	ent->s.eventParm = DirToByte( dir );
}

/*QUAKED misc_portal_surface (0 0 1) (-8 -8 -8) (8 8 8)
The portal surface nearest this entity will show a view from the targeted misc_portal_camera, or a mirror view if untargeted.
This must be within 64 world units of the surface!
*/
void SP_misc_portal_surface(gentity_t *ent) {
	VectorClear( ent->r.mins );
	VectorClear( ent->r.maxs );
	trap_LinkEntity (ent);

	ent->r.svFlags = SVF_PORTAL;
	ent->s.eType = ET_PORTAL;

	if ( !ent->target ) {
		VectorCopy( ent->s.origin, ent->s.origin2 );
	} else {
		ent->think = locateCamera;
		ent->nextthink = level.time + 100;
	}
}

/*QUAKED misc_portal_camera (0 0 1) (-8 -8 -8) (8 8 8) slowrotate fastrotate noswing
The target for a misc_portal_director.  You can set either angles or target another entity to determine the direction of view.
"roll" an angle modifier to orient the camera around the target vector;
*/
void SP_misc_portal_camera(gentity_t *ent) {
	float	roll;

	VectorClear( ent->r.mins );
	VectorClear( ent->r.maxs );
	trap_LinkEntity (ent);

	G_SpawnFloat( "roll", "0", &roll );

	// Retail 0x1005a919-0x1005a941: roll stays in degrees, unquantized.
	VectorClear( ent->s.angles2 );
	ent->s.angles2[ROLL] = roll;
}

/*
======================================================================

  SHOOTERS

======================================================================
*/

static void Use_Shooter( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	vec3_t		dir;
	float		deg;
	vec3_t		up, right;

	// see if we have a target
	if ( ent->enemy ) {
		VectorSubtract( ent->enemy->r.currentOrigin, ent->s.origin, dir );
		VectorNormalize( dir );
	} else {
		VectorCopy( ent->movedir, dir );
	}

	// randomize a bit
	PerpendicularVector( up, dir );
	CrossProduct( up, dir, right );

	deg = crandom() * ent->random;
	VectorMA( dir, deg, up, dir );

	deg = crandom() * ent->random;
	VectorMA( dir, deg, right, dir );

	VectorNormalize( dir );

	switch ( ent->s.weapon ) {
	case WP_GRENADE_LAUNCHER:
		fire_grenade( ent, ent->s.origin, dir );
		break;
	case WP_ROCKET_LAUNCHER:
		fire_rocket( ent, ent->s.origin, dir )->damageFactor = 1;
		break;
	case WP_PLASMAGUN:
		fire_plasma( ent, ent->s.origin, dir );
		break;
	}

	G_AddEvent( ent, EV_FIRE_WEAPON, 0 );
}


static void InitShooter_Finish( gentity_t *ent ) {
	ent->enemy = G_PickTarget( ent->target );
	ent->think = 0;
	ent->nextthink = 0;
}

static void InitShooter( gentity_t *ent, int weapon ) {
	ent->use = Use_Shooter;
	ent->s.weapon = weapon;

	RegisterItem( BG_FindItemForWeapon( weapon ) );

	G_SetMovedir( ent->s.angles, ent->movedir );

	if ( !ent->random ) {
		ent->random = 1.0;
	}
	ent->random = sin( M_PI * ent->random / 180 );
	// target might be a moving object, so we can't set movedir for it
	if ( ent->target ) {
		ent->think = InitShooter_Finish;
		ent->nextthink = level.time + 500;
	}
	trap_LinkEntity( ent );
}

/*QUAKED shooter_rocket (1 0 0) (-16 -16 -16) (16 16 16)
Fires at either the target or the current direction.
"random" the number of degrees of deviance from the taget. (1.0 default)
*/
void SP_shooter_rocket( gentity_t *ent ) {
	InitShooter( ent, WP_ROCKET_LAUNCHER );
}

/*QUAKED shooter_plasma (1 0 0) (-16 -16 -16) (16 16 16)
Fires at either the target or the current direction.
"random" is the number of degrees of deviance from the taget. (1.0 default)
*/
void SP_shooter_plasma( gentity_t *ent ) {
	InitShooter( ent, WP_PLASMAGUN );
}

/*QUAKED shooter_grenade (1 0 0) (-16 -16 -16) (16 16 16)
Fires at either the target or the current direction.
"random" is the number of degrees of deviance from the taget. (1.0 default)
*/
void SP_shooter_grenade( gentity_t *ent ) {
	InitShooter( ent, WP_GRENADE_LAUNCHER );
}


#ifdef MISSIONPACK
static void PortalDie (gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage, int mod) {
	G_FreeEntity( self );
	//FIXME do something more interesting
}


void DropPortalDestination( gentity_t *player ) {
	gentity_t	*ent;
	vec3_t		snapped;

	// create the portal destination
	ent = G_Spawn();
	ent->s.modelindex = G_ModelIndex( "models/powerups/teleporter/tele_exit.md3" );

	VectorCopy( player->s.pos.trBase, snapped );
	SnapVector( snapped );
	G_SetOrigin( ent, snapped );
	VectorCopy( player->r.mins, ent->r.mins );
	VectorCopy( player->r.maxs, ent->r.maxs );

	ent->classname = "hi_portal destination";
	ent->s.pos.trType = TR_STATIONARY;

	ent->r.contents = CONTENTS_CORPSE;
	ent->takedamage = qtrue;
	ent->health = 200;
	ent->die = PortalDie;

	VectorCopy( player->s.apos.trBase, ent->s.angles );

	ent->think = G_FreeEntity;
	ent->nextthink = level.time + 2 * 60 * 1000;

	trap_LinkEntity( ent );

	player->client->portalID = ++level.portalSequence;
	ent->count = player->client->portalID;

	// give the item back so they can drop the source now
	player->client->ps.stats[STAT_HOLDABLE_ITEM] = BG_FindItem( "Portal" ) - bg_itemlist;
}


static void PortalTouch( gentity_t *self, gentity_t *other, trace_t *trace) {
	gentity_t	*destination;

	// see if we will even let other try to use it
	if( other->health <= 0 ) {
		return;
	}
	if( !other->client ) {
		return;
	}
//	if( other->client->ps.persistant[PERS_TEAM] != self->spawnflags ) {
//		return;
//	}

	if ( other->client->ps.powerups[PW_NEUTRALFLAG] ) {		// only happens in One Flag CTF
		Drop_Item( other, BG_FindItemForPowerup( PW_NEUTRALFLAG ), 0 );
		other->client->ps.powerups[PW_NEUTRALFLAG] = 0;
	}
	else if ( other->client->ps.powerups[PW_REDFLAG] ) {		// only happens in standard CTF
		Drop_Item( other, BG_FindItemForPowerup( PW_REDFLAG ), 0 );
		other->client->ps.powerups[PW_REDFLAG] = 0;
	}
	else if ( other->client->ps.powerups[PW_BLUEFLAG] ) {	// only happens in standard CTF
		Drop_Item( other, BG_FindItemForPowerup( PW_BLUEFLAG ), 0 );
		other->client->ps.powerups[PW_BLUEFLAG] = 0;
	}

	// find the destination
	destination = NULL;
	while( (destination = G_Find(destination, FOFS(classname), "hi_portal destination")) != NULL ) {
		if( destination->count == self->count ) {
			break;
		}
	}

	// if there is not one, die!
	if( !destination ) {
		if( self->pos1[0] || self->pos1[1] || self->pos1[2] ) {
			TeleportPlayer( other, self->pos1, self->s.angles );
		}
		G_Damage( other, other, other, NULL, NULL, 100000, DAMAGE_NO_PROTECTION, MOD_TELEFRAG );
		return;
	}

	TeleportPlayer( other, destination->s.pos.trBase, destination->s.angles );
}


static void PortalEnable( gentity_t *self ) {
	self->touch = PortalTouch;
	self->think = G_FreeEntity;
	self->nextthink = level.time + 2 * 60 * 1000;
}


void DropPortalSource( gentity_t *player ) {
	gentity_t	*ent;
	gentity_t	*destination;
	vec3_t		snapped;

	// create the portal source
	ent = G_Spawn();
	ent->s.modelindex = G_ModelIndex( "models/powerups/teleporter/tele_enter.md3" );

	VectorCopy( player->s.pos.trBase, snapped );
	SnapVector( snapped );
	G_SetOrigin( ent, snapped );
	VectorCopy( player->r.mins, ent->r.mins );
	VectorCopy( player->r.maxs, ent->r.maxs );

	ent->classname = "hi_portal source";
	ent->s.pos.trType = TR_STATIONARY;

	ent->r.contents = CONTENTS_CORPSE | CONTENTS_TRIGGER;
	ent->takedamage = qtrue;
	ent->health = 200;
	ent->die = PortalDie;

	trap_LinkEntity( ent );

	ent->count = player->client->portalID;
	player->client->portalID = 0;

//	ent->spawnflags = player->client->ps.persistant[PERS_TEAM];

	ent->nextthink = level.time + 1000;
	ent->think = PortalEnable;

	// find the destination
	destination = NULL;
	while( (destination = G_Find(destination, FOFS(classname), "hi_portal destination")) != NULL ) {
		if( destination->count == ent->count ) {
			VectorCopy( destination->s.pos.trBase, ent->pos1 );
			break;
		}
	}

}
#endif
