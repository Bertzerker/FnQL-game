// AfterLive: client-side physics props for the QC modes.
//
// Dropped weapons (the dropped item is drawn as the weapon's own IQM that falls,
// tumbles and comes to rest) and the ejected QC shotgun shells.  Each prop is a
// rigid box of eight Verlet corner points held together by distance
// constraints and collided with the world, the way cg_ragdoll.c moves the
// champions.  The props only change what is drawn; the server item stays
// where the server puts it.
#include "cg_local.h"

#define PROP_MAX	64
#define PROP_STEP	10		// ms per physics step
#define PROP_POINTS	8
#define PROP_LINKS	28		// every pair of corners
#define PROP_SEEN	200		// ms an item prop lives on after its entity left the snapshot

typedef enum { PROP_ITEM, PROP_SHELL } propKind_t;

typedef struct {
	qboolean	inUse, resting;
	propKind_t	kind;
	int			entity, identity;			// item props: entity number and its drop time
	int			start, end, time, lastSeen, quiet;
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
		if ( props[i].kind == PROP_SHELL && ( oldest->kind != PROP_SHELL || props[i].start < oldest->start ) ) {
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
	p->start = p->time = p->lastSeen = cg.time;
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

/*
A dropped weapon item: called every frame while the item entity is in the
snapshot.  The first call sets the weapon IQM up where the item is, with the
item's velocity and some spin; later calls only keep it alive.
*/
void CG_AfterLiveItemProp( centity_t *cent, qhandle_t model ) {
	const entityState_t *es = &cent->currentState;
	vec3_t origin, velocity, spin, angles, axis[3];
	prop_t *p;
	int i;

	for ( i = 0; i < PROP_MAX; i++ ) {
		p = &props[i];
		if ( p->inUse && p->kind == PROP_ITEM && p->entity == es->number && p->identity == es->pos.trTime ) {
			p->lastSeen = cg.time;
			return;
		}
	}
	BG_EvaluateTrajectory( &es->pos, cg.time, origin );
	BG_EvaluateTrajectoryDelta( &es->pos, cg.time, velocity );
	VectorSet( angles, 0, ( es->number * 47 + es->pos.trTime ) % 360, es->pos.trType == TR_STATIONARY ? 90 : 20 );
	AnglesToAxis( angles, axis );
	if ( es->pos.trType == TR_STATIONARY ) {
		VectorClear( spin );
	} else {
		VectorSet( spin, crandom() * 4, crandom() * 4, crandom() * 2 );
	}
	p = PropAlloc();
	if ( !PropSetup( p, model, origin, axis, velocity, spin ) ) return;
	p->kind = PROP_ITEM;
	p->entity = es->number;
	p->identity = es->pos.trTime;
	p->bounce = 0.25f;
	p->friction = 0.35f;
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
	p->kind = PROP_SHELL;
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
		if ( ( p->kind == PROP_ITEM && cg.time - p->lastSeen > PROP_SEEN ) ||
				( p->kind == PROP_SHELL && cg.time >= p->end ) ) {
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
