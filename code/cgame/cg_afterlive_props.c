// AfterLive: client-side physics props for the QC modes.
//
// Ejected shells use Verlet boxes. Weapon pickups follow the server trajectory.
#include "cg_local.h"

#define PROP_MAX	64
#define PROP_STEP	10		// ms per physics step
#define PROP_POINTS	8
#define PROP_LINKS	28		// every pair of corners

typedef struct {
	qboolean	inUse, resting;
	int			start, end, time, quiet;
	qhandle_t	model;
	vec3_t		centre;						// bounds centre in model space
	vec3_t		local[PROP_POINTS];			// corners around the centre, model axes
	vec3_t		pos[PROP_POINTS], prev[PROP_POINTS];
	float		length[PROP_LINKS];
	float		radius, bounce, friction;
} prop_t;

static prop_t	props[PROP_MAX];
static int		linkA[PROP_LINKS], linkB[PROP_LINKS];
static int		lastTime;

static void PropLinks( void ) {
	int i, j, n = 0;
	if ( linkB[0] ) return;
	for ( i = 0; i < PROP_POINTS; i++ ) {
		for ( j = i + 1; j < PROP_POINTS; j++ ) {
			linkA[n] = i; linkB[n] = j; n++;
		}
	}
}

static prop_t *PropAlloc( void ) {
	prop_t *oldest = &props[0];
	int i;
	for ( i = 0; i < PROP_MAX; i++ ) {
		if ( !props[i].inUse ) return &props[i];
		if ( props[i].start < oldest->start ) {
			oldest = &props[i];
		}
	}
	return oldest;		// the oldest shell gives way (or the first slot)
}

// origin/axis place the model; velocity in units/s; spin in rad/s about the world axes
static qboolean PropSetup( prop_t *p, qhandle_t model, const vec3_t origin, vec3_t axis[3],
		const vec3_t velocity, const vec3_t spin ) {
	vec3_t mins, maxs, half, com;
	float dt = PROP_STEP * 0.001f, smallest;
	int i, k;

	trap_R_ModelBounds( model, mins, maxs );
	VectorSubtract( maxs, mins, half );
	VectorScale( half, 0.5f, half );
	smallest = half[0];
	for ( k = 0; k < 3; k++ ) {
		if ( half[k] < 0.05f ) half[k] = 0.05f;
		if ( half[k] < smallest ) smallest = half[k];
	}
	if ( maxs[0] <= mins[0] && maxs[1] <= mins[1] ) return qfalse;

	memset( p, 0, sizeof( *p ) );
	PropLinks();
	p->inUse = qtrue;
	p->model = model;
	p->start = p->time = cg.time;
	VectorAdd( mins, maxs, p->centre );
	VectorScale( p->centre, 0.5f, p->centre );
	p->radius = Com_Clamp( 0.05f, 2.0f, smallest * 0.35f );

	for ( k = 0; k < 3; k++ ) com[k] = origin[k] + axis[0][k] * p->centre[0] + axis[1][k] * p->centre[1] + axis[2][k] * p->centre[2];
	for ( i = 0; i < PROP_POINTS; i++ ) {
		vec3_t r, swirl;
		for ( k = 0; k < 3; k++ ) {
			float h = half[k] - p->radius;
			if ( h < 0.02f ) h = 0.02f;
			p->local[i][k] = ( i & ( 1 << k ) ) ? h : -h;
		}
		for ( k = 0; k < 3; k++ ) {
			p->pos[i][k] = com[k] + axis[0][k] * p->local[i][0] + axis[1][k] * p->local[i][1] + axis[2][k] * p->local[i][2];
		}
		VectorSubtract( p->pos[i], com, r );
		CrossProduct( spin, r, swirl );
		VectorAdd( swirl, velocity, swirl );
		VectorMA( p->pos[i], -dt, swirl, p->prev[i] );
	}
	for ( i = 0; i < PROP_LINKS; i++ ) {
		vec3_t d;
		VectorSubtract( p->local[linkA[i]], p->local[linkB[i]], d );
		p->length[i] = VectorLength( d );
	}
	return qtrue;
}

static void PropStep( prop_t *p ) {
	vec3_t safe[PROP_POINTS], mins, maxs;
	float dt = PROP_STEP * 0.001f, motion = 0;
	int i, j, pass;

	VectorSet( maxs, p->radius, p->radius, p->radius );
	VectorScale( maxs, -1, mins );
	for ( i = 0; i < PROP_POINTS; i++ ) {
		vec3_t delta;
		VectorCopy( p->pos[i], safe[i] );
		VectorSubtract( p->pos[i], p->prev[i], delta );
		VectorCopy( p->pos[i], p->prev[i] );
		VectorMA( p->pos[i], 0.995f, delta, p->pos[i] );
		p->pos[i][2] -= DEFAULT_GRAVITY * dt * dt;
	}
	for ( pass = 0; pass < 4; pass++ ) {
		for ( j = 0; j < PROP_LINKS; j++ ) {
			vec3_t d;
			float len, diff;
			float *a = p->pos[linkA[j]], *b = p->pos[linkB[j]];
			VectorSubtract( b, a, d );
			len = VectorLength( d );
			if ( len < 0.0001f ) continue;
			diff = ( len - p->length[j] ) / len * 0.5f;
			VectorMA( a, diff, d, a );
			VectorMA( b, -diff, d, b );
		}
		for ( i = 0; i < PROP_POINTS; i++ ) {
			trace_t hit;
			CG_Trace( &hit, safe[i], mins, maxs, p->pos[i], ENTITYNUM_NONE, MASK_SOLID );
			if ( hit.allsolid ) {
				VectorCopy( safe[i], p->pos[i] );
			} else if ( hit.fraction < 1 ) {
				VectorMA( hit.endpos, 0.02f, hit.plane.normal, p->pos[i] );
				if ( pass == 3 ) {
					// bounce off along the normal, slide with friction along the surface
					vec3_t v, vn;
					float into;
					VectorSubtract( p->pos[i], p->prev[i], v );
					into = DotProduct( v, hit.plane.normal );
					if ( into < 0 ) {
						VectorScale( hit.plane.normal, into, vn );
						VectorSubtract( v, vn, v );
						VectorScale( v, 1.0f - p->friction, v );
						VectorMA( v, -p->bounce, vn, v );
						VectorSubtract( p->pos[i], v, p->prev[i] );
					}
				}
			}
			VectorCopy( p->pos[i], safe[i] );
		}
	}
	for ( i = 0; i < PROP_POINTS; i++ ) {
		vec3_t d;
		VectorSubtract( p->pos[i], p->prev[i], d );
		motion += VectorLength( d );
	}
	// asleep after half a second of barely moving
	p->quiet = motion < 0.01f * PROP_POINTS ? p->quiet + 1 : 0;
	if ( p->quiet > 500 / PROP_STEP ) p->resting = qtrue;
}

static void PropPose( const prop_t *p, refEntity_t *re ) {
	vec3_t axis[3], com, d;
	int i, k;

	VectorClear( com );
	VectorClear( axis[0] );
	VectorClear( axis[1] );
	for ( i = 0; i < PROP_POINTS; i++ ) {
		VectorAdd( com, p->pos[i], com );
		VectorMA( axis[0], ( i & 1 ) ? 1 : -1, p->pos[i], axis[0] );
		VectorMA( axis[1], ( i & 2 ) ? 1 : -1, p->pos[i], axis[1] );
	}
	VectorScale( com, 1.0f / PROP_POINTS, com );
	VectorNormalize( axis[0] );
	VectorMA( axis[1], -DotProduct( axis[0], axis[1] ), axis[0], axis[1] );
	VectorNormalize( axis[1] );
	CrossProduct( axis[0], axis[1], axis[2] );

	memset( re, 0, sizeof( *re ) );
	re->hModel = p->model;
	AxisCopy( axis, re->axis );
	for ( k = 0; k < 3; k++ ) {
		d[k] = axis[0][k] * p->centre[0] + axis[1][k] * p->centre[1] + axis[2][k] * p->centre[2];
	}
	VectorSubtract( com, d, re->origin );
	VectorCopy( re->origin, re->oldorigin );
	VectorCopy( com, re->lightingOrigin );
	re->renderfx = RF_LIGHTING_ORIGIN | RF_NOSHADOW;
}

// Fit the rotated model's whole bounding box around the server pickup. A corner
// can already be inside a wall on the very first snapshot of a dropped weapon.
static qboolean FitWeaponBox( vec3_t center, const vec3_t extent ) {
	vec3_t mins, maxs, end;
	trace_t hit;
	int axis, sign;

	VectorScale( extent, -1, mins );
	CG_Trace( &hit, center, mins, extent, center, ENTITYNUM_NONE, MASK_SOLID );
	if ( !hit.startsolid && !hit.allsolid ) return qtrue;

	VectorClear( mins );
	VectorClear( maxs );
	for ( int i = 0; i < 3; i++ ) {
		axis = (i + 2) % 3; // clear the floor before expanding horizontally
		for ( sign = -1; sign <= 1; sign += 2 ) {
			VectorCopy( center, end );
			end[axis] += sign * extent[axis];
			CG_Trace( &hit, center, mins, maxs, end, ENTITYNUM_NONE, MASK_SOLID );
			if ( hit.startsolid || hit.allsolid ) return qfalse;
			if ( hit.fraction == 1 ) continue;
			end[axis] = center[axis] + hit.endpos[axis] - end[axis] - sign * 0.125f;
			CG_Trace( &hit, center, mins, maxs, end, ENTITYNUM_NONE, MASK_SOLID );
			if ( hit.startsolid || hit.allsolid || hit.fraction < 1 ) return qfalse;
			VectorCopy( end, center );
		}
		mins[axis] = -extent[axis];
		maxs[axis] = extent[axis];
	}
	CG_Trace( &hit, center, mins, maxs, center, ENTITYNUM_NONE, MASK_SOLID );
	return !hit.startsolid && !hit.allsolid;
}

static qboolean PlaceWeapon( droppedWeaponPose_t *pose, const vec3_t anchor,
		const vec3_t angles, qboolean landed, qboolean worldGround ) {
	vec3_t axis[3], extent, center;
	AnglesToAxis( angles, axis );
	for ( int k = 0; k < 3; k++ ) {
		extent[k] = fabsf(axis[0][k]) * pose->halfSize[0] +
			fabsf(axis[1][k]) * pose->halfSize[1] + fabsf(axis[2][k]) * pose->halfSize[2];
	}
	VectorCopy( anchor, center );
	if ( !FitWeaponBox( center, extent ) ) return qfalse;
	if ( landed ) {
		trace_t ground;
		vec3_t end, mins;
		VectorCopy( center, end );
		end[2] -= 2 * ITEM_RADIUS + 2; // server pickup box rests one unit above its support
		VectorScale( extent, -1, mins );
		CG_Trace( &ground, center, mins, extent, end, ENTITYNUM_NONE, MASK_SOLID );
		if ( ground.startsolid || ground.allsolid || ground.fraction == 1 || ground.plane.normal[2] <= 0 )
			return qfalse;
		VectorCopy( ground.endpos, center );
		pose->settled = worldGround && ground.entityNum == ENTITYNUM_WORLD;
	} else {
		pose->settled = qfalse;
	}
	AxisCopy( axis, pose->axis );
	VectorCopy( center, pose->center );
	VectorCopy( anchor, pose->anchor );
	pose->valid = qtrue;
	return qtrue;
}

void CG_AfterLiveItemProp( centity_t *cent, qhandle_t model ) {
	const entityState_t *es = &cent->currentState;
	droppedWeaponPose_t *pose = &cent->droppedWeapon;
	const qboolean landed = es->pos.trType == TR_STATIONARY;
	refEntity_t re;
	if ( pose->model != model ) {
		vec3_t mins, maxs;
		memset( pose, 0, sizeof(*pose) );
		trap_R_ModelBounds( model, mins, maxs );
		VectorAdd( mins, maxs, pose->modelCenter );
		VectorScale( pose->modelCenter, 0.5f, pose->modelCenter );
		VectorSubtract( maxs, pose->modelCenter, pose->halfSize );
		pose->model = model;
	}
	if ( !landed || !pose->settled || !VectorCompare( cent->lerpOrigin, pose->anchor ) ) {
		// The resting orientation must be identical after leaving and re-entering the PVS.
		const float yaw = (es->number * 47 + es->time % 360) % 360;
		const float age = (cg.time - cent->trailTime) * 0.001f;
		vec3_t angles = {0, yaw, 90};
		vec3_t anchor;
		trace_t hit;
		VectorCopy( cent->lerpOrigin, anchor );
		if ( !landed ) {
			// A predicted trajectory can pass a wall before the next bounce snapshot arrives.
			vec3_t last;
			BG_EvaluateTrajectory( &es->pos, cg.snap->serverTime, last );
			CG_Trace( &hit, last, NULL, NULL, anchor, es->number, MASK_SOLID );
			if ( !hit.startsolid && hit.fraction < 1 ) VectorCopy( hit.endpos, anchor );
			angles[YAW] += age * 100;
			angles[ROLL] = 20 + age * 220;
		}
		qboolean placed = PlaceWeapon( pose, anchor, angles, landed, es->groundEntityNum == ENTITYNUM_WORLD );
		// In a narrow recess try lying flat lengthwise before retaining the last clear pose.
		for ( int turn = 0; !placed && turn < 4; turn++ ) {
			angles[YAW] = yaw + turn * 45;
			angles[ROLL] = 90;
			placed = PlaceWeapon( pose, anchor, angles, landed, es->groundEntityNum == ENTITYNUM_WORLD );
		}
		if ( !placed && (!pose->valid || Distance( anchor, pose->anchor ) > 2 * ITEM_RADIUS) ) return;
		if ( placed && pose->settled && cg_debugEvents.integer )
			CG_Printf( "Dropped weapon %d settled at %.2f %.2f %.2f\n", es->number,
				pose->center[0], pose->center[1], pose->center[2] );
	}
	memset( &re, 0, sizeof(re) );
	re.hModel = model;
	re.renderfx = RF_LIGHTING_ORIGIN | RF_NOSHADOW;
	AxisCopy( pose->axis, re.axis );
	VectorCopy( pose->center, re.origin );
	for ( int k = 0; k < 3; k++ ) VectorMA( re.origin, -pose->modelCenter[k], re.axis[k], re.origin );
	VectorCopy( re.origin, re.oldorigin );
	VectorCopy( pose->center, re.lightingOrigin );
	trap_R_AddRefEntityToScene( &re );
}

/* An ejected shell; returns qfalse if the model has no usable bounds. */
qboolean CG_AfterLiveShellProp( qhandle_t model, const vec3_t origin, const vec3_t velocity, int lifeMs ) {
	vec3_t angles, axis[3], spin;
	prop_t *p;

	if ( !model ) return qfalse;
	VectorSet( angles, crandom() * 30, random() * 360, crandom() * 30 );
	AnglesToAxis( angles, axis );
	VectorSet( spin, crandom() * 12, crandom() * 12, crandom() * 12 );
	p = PropAlloc();
	if ( !PropSetup( p, model, origin, axis, velocity, spin ) ) return qfalse;
	p->end = cg.time + lifeMs;
	p->bounce = 0.45f;
	p->friction = 0.2f;
	return qtrue;
}

/* Steps and draws all props; called once per frame after the local entities. */
void CG_AfterLiveProps( void ) {
	refEntity_t re;
	int i, steps;

	if ( cg.time < lastTime ) {
		memset( props, 0, sizeof( props ) );	// time went backwards (demo seek, map restart)
	}
	lastTime = cg.time;
	for ( i = 0; i < PROP_MAX; i++ ) {
		prop_t *p = &props[i];
		if ( !p->inUse ) continue;
		if ( cg.time >= p->end ) {
			p->inUse = qfalse;
			continue;
		}
		for ( steps = 0; p->time + PROP_STEP <= cg.time; steps++ ) {
			if ( steps >= 12 ) {			// a long hitch: drop the backlog
				p->time = cg.time;
				break;
			}
			if ( !p->resting ) PropStep( p );
			p->time += PROP_STEP;
		}
		PropPose( p, &re );
		trap_R_AddRefEntityToScene( &re );
	}
}
