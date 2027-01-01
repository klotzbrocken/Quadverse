/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
// bg_pmove.c -- both games player movement code
// takes a playerstate and a usercmd as input and returns a modifed playerstate

#include "../qcommon/q_shared.h"
#include "bg_public.h"
#include "bg_local.h"

pmove_t		*pm;
pml_t		pml;
const eraPhysics_t	*pm_era;

// movement parameters
float	pm_stopspeed = 100.0f;
float	pm_duckScale = 0.25f;
float	pm_swimScale = 0.50f;

float	pm_accelerate = 10.0f;
float	pm_airaccelerate = 1.0f;
float	pm_wateraccelerate = 4.0f;
float	pm_flyaccelerate = 8.0f;

float	pm_friction = 6.0f;
float	pm_waterfriction = 1.0f;
float	pm_flightfriction = 3.0f;
float	pm_spectatorfriction = 5.0f;

int		c_pmove = 0;


/*
===============
PM_AddEvent

===============
*/
void PM_AddEvent( int newEvent ) {
	BG_AddPredictableEventToPlayerstate( newEvent, 0, pm->ps );
}

/*
===============
PM_AddTouchEnt
===============
*/
void PM_AddTouchEnt( int entityNum ) {
	int		i;

	if ( entityNum == ENTITYNUM_WORLD ) {
		return;
	}
	if ( pm->numtouch == MAXTOUCH ) {
		return;
	}

	// see if it is already added
	for ( i = 0 ; i < pm->numtouch ; i++ ) {
		if ( pm->touchents[ i ] == entityNum ) {
			return;
		}
	}

	// add it
	pm->touchents[pm->numtouch] = entityNum;
	pm->numtouch++;
}

/*
===================
PM_StartTorsoAnim
===================
*/
static void PM_StartTorsoAnim( int anim ) {
	if ( pm->ps->pm_type >= PM_DEAD ) {
		return;
	}
	pm->ps->torsoAnim = ( ( pm->ps->torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT )
		| anim;
}
static void PM_StartLegsAnim( int anim ) {
	if ( pm->ps->pm_type >= PM_DEAD ) {
		return;
	}
	if ( pm->ps->legsTimer > 0 ) {
		return;		// a high priority animation is running
	}
	pm->ps->legsAnim = ( ( pm->ps->legsAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT )
		| anim;
}

static void PM_ContinueLegsAnim( int anim ) {
	if ( ( pm->ps->legsAnim & ~ANIM_TOGGLEBIT ) == anim ) {
		return;
	}
	if ( pm->ps->legsTimer > 0 ) {
		return;		// a high priority animation is running
	}
	PM_StartLegsAnim( anim );
}

static void PM_ContinueTorsoAnim( int anim ) {
	if ( ( pm->ps->torsoAnim & ~ANIM_TOGGLEBIT ) == anim ) {
		return;
	}
	if ( pm->ps->torsoTimer > 0 ) {
		return;		// a high priority animation is running
	}
	PM_StartTorsoAnim( anim );
}

static void PM_ForceLegsAnim( int anim ) {
	pm->ps->legsTimer = 0;
	PM_StartLegsAnim( anim );
}


/*
==================
PM_ClipVelocity

Slide off of the impacting surface
==================
*/
void PM_ClipVelocity( vec3_t in, vec3_t normal, vec3_t out, float overbounce ) {
	float	backoff;
	float	change;
	int		i;
	
	backoff = DotProduct (in, normal);
	
	if ( backoff < 0 ) {
		backoff *= overbounce;
	} else {
		backoff /= overbounce;
	}

	for ( i=0 ; i<3 ; i++ ) {
		change = normal[i]*backoff;
		out[i] = in[i] - change;
	}
}


#define UNREAL_ACCEL	( BG_Era( pm->ps->generic1 ) == ERA_U4 ? 1475 : 1638 )	// AccelRate 2048, in our units

static qboolean PM_Real( int era ) {
	return pm->eraReal && BG_Era( pm->ps->generic1 ) == era;
}

// Quake 1, Hexen II und Half-Life: dieselbe Engine
static qboolean PM_Quake1( void ) {
	return PM_Real( ERA_Q1 ) || PM_Real( ERA_HEXEN ) || PM_Real( ERA_HL );
}

static qboolean PM_Unreal( void ) {
	return pm->eraReal && UNREAL( BG_Era( pm->ps->generic1 ) );
}

// Doom, Duke and Blood slide towards the wanted speed, this is how quickly. 0 = friction and push like Quake
static float PM_Slide( void ) {
	return BG_Era( pm->ps->generic1 ) == ERA_DOOM ? 3.445f : PM_Real( ERA_DUKE ) ? 6.8f : PM_Real( ERA_BLOOD ) ? 5.4f : 0;
}

// Quake 1 brakes twice as hard at the edge of a drop, so you do not slide off
static float PM_EdgeFriction( float speed ) {
	vec3_t	start, stop;
	trace_t	trace;

	if ( !PM_Quake1() ) {
		return 1;
	}
	start[0] = stop[0] = pm->ps->origin[0] + pm->ps->velocity[0] / speed * 16;
	start[1] = stop[1] = pm->ps->origin[1] + pm->ps->velocity[1] / speed * 16;
	start[2] = pm->ps->origin[2] + MINS_Z;
	stop[2] = start[2] - 34;
	pm->trace( &trace, start, vec3_origin, vec3_origin, stop, pm->ps->clientNum, pm->tracemask );
	return trace.fraction == 1 ? 2 : 1;
}

/*
Unreal's dodge: tap a direction twice within a quarter of a second. The state travels in grapplePoint, which
nothing else uses in these eras: [0] keys held (4 bits), pending direction (3 bits), in the air by a dodge; [1] time
of the first tap; [2] no dodge before this time. UT2004 adds a second jump at the top of the first one and
a dodge off a wall, both once until you land.
*/
#define DODGE_AIR	256
#define DOUBLE_JUMP	512
#define WALL_DODGE	1024
#define DODGE_BITS	( DODGE_AIR | DOUBLE_JUMP | WALL_DODGE )

static qboolean PM_WallBehind( const vec3_t dir ) {
	vec3_t	end;
	trace_t	trace;

	VectorMA( pm->ps->origin, -24, dir, end );
	pm->trace( &trace, pm->ps->origin, pm->mins, pm->maxs, end, pm->ps->clientNum, pm->tracemask );
	return trace.fraction < 1 && fabs( trace.plane.normal[2] ) < 0.3f;
}

static void PM_Dodge( void ) {
	int		state = pm->ps->grapplePoint[0], held = state & 15, pending = ( state >> 4 ) & 7, i;
	int		keys = ( pm->cmd.forwardmove > 0 ) | ( pm->cmd.forwardmove < 0 ) << 1 | ( pm->cmd.rightmove > 0 ) << 2 | ( pm->cmd.rightmove < 0 ) << 3;
	int		pressed = keys & ~held;
	vec3_t	flat, side, dir;

	if ( PM_Real( ERA_U4 ) && !pml.walking && !pm->waterlevel && pm->cmd.upmove >= 10 && !( pm->ps->pm_flags & ( PMF_JUMP_HELD | PMF_RESPAWNED ) )
		&& !( state & DOUBLE_JUMP ) && fabs( pm->ps->velocity[2] ) < 72 ) {
		pm->ps->velocity[2] = pm_era->jump + 18;	// MultiJumpBoost 25
		pm->ps->pm_flags |= PMF_JUMP_HELD;
		state |= DOUBLE_JUMP;
		PM_AddEvent( EV_JUMP );
	}

	for ( i = 0 ; i < 4 ; i++ ) {
		if ( !( pressed & ( 1 << i ) ) ) {
			continue;
		}
		if ( pending == i + 1 && pm->ps->commandTime - pm->ps->grapplePoint[1] <= 250 && pm->ps->commandTime >= pm->ps->grapplePoint[2] ) {
			AngleVectors( (vec3_t){ 0, pm->ps->viewangles[YAW], 0 }, flat, side, NULL );
			VectorScale( i < 2 ? flat : side, i & 1 ? -1 : 1, dir );
			pending = 0;
			if ( !pml.walking ) {
				if ( !PM_Real( ERA_U4 ) || ( state & WALL_DODGE ) || !PM_WallBehind( dir ) ) {
					continue;
				}
				state |= WALL_DODGE;
			}
			pm->ps->velocity[2] = 0;	// speed across the dodge is kept, PerformDodge
			VectorMA( pm->ps->velocity, 1.5f * pm_era->speed - DotProduct( pm->ps->velocity, dir ), dir, pm->ps->velocity );
			pm->ps->velocity[2] = PM_Real( ERA_U4 ) ? 151 : 168;	// 210 Unreal units
			pm->ps->groundEntityNum = ENTITYNUM_NONE;
			pml.groundPlane = pml.walking = qfalse;
			PM_AddEvent( EV_JUMP );
			state |= DODGE_AIR;
		} else {
			pending = i + 1;
			pm->ps->grapplePoint[1] = pm->ps->commandTime;
		}
	}
	pm->ps->grapplePoint[0] = ( state & DODGE_BITS ) | pending << 4 | keys;
}

/*
==================
PM_Friction

Handles both ground friction and water friction
==================
*/
static void PM_Friction( void ) {
	vec3_t	vec;
	float	*vel;
	float	speed, newspeed, control;
	float	drop;
	
	vel = pm->ps->velocity;
	
	VectorCopy( vel, vec );
	if ( pml.walking ) {
		vec[2] = 0;	// ignore slope movement
	}

	speed = VectorLength(vec);
	if (speed < 1) {
		vel[0] = 0;
		vel[1] = 0;		// allow sinking underwater
		// FIXME: still have z friction underwater?
		return;
	}

	drop = 0;

	// apply ground friction
	if ( pm->waterlevel <= 1 ) {
		if ( pml.walking && !(pml.groundTrace.surfaceFlags & SURF_SLICK) ) {
			// if getting knocked back, no friction
			if ( ! (pm->ps->pm_flags & PMF_TIME_KNOCKBACK) ) {
				control = PM_Real( ERA_EF ) ? 32 : pm_stopspeed;
				control = speed < control ? control : speed;
				drop += control*pm_era->friction*pml.frametime*PM_EdgeFriction( speed );
			}
		}
	}

	// apply water friction even if just wading
	if ( pm->waterlevel ) {
		drop += speed*( PM_Quake1() ? 4.0f / 3 : pm_waterfriction )*pm->waterlevel*pml.frametime;
	}

	// apply flying friction
	if ( pm->ps->powerups[PW_FLIGHT]) {
		drop += speed*pm_flightfriction*pml.frametime;
	}

	if ( pm->ps->pm_type == PM_SPECTATOR) {
		drop += speed*pm_spectatorfriction*pml.frametime;
	}

	// scale the velocity
	newspeed = speed - drop;
	if (newspeed < 0) {
		newspeed = 0;
	}
	newspeed /= speed;

	vel[0] = vel[0] * newspeed;
	vel[1] = vel[1] * newspeed;
	vel[2] = vel[2] * newspeed;
}


/*
==============
PM_Accelerate

Handles user intended acceleration
==============
*/
static void PM_Accelerate( vec3_t wishdir, float wishspeed, float accel ) {
#if 1
	// q2 style
	int			i;
	float		addspeed, accelspeed, currentspeed;

	currentspeed = DotProduct (pm->ps->velocity, wishdir);
	addspeed = wishspeed - currentspeed;
	if (addspeed <= 0) {
		return;
	}
	accelspeed = accel*pml.frametime*wishspeed;
	if (accelspeed > addspeed) {
		accelspeed = addspeed;
	}
	
	for (i=0 ; i<3 ; i++) {
		pm->ps->velocity[i] += accelspeed*wishdir[i];	
	}
#else
	// proper way (avoids strafe jump maxspeed bug), but feels bad
	vec3_t		wishVelocity;
	vec3_t		pushDir;
	float		pushLen;
	float		canPush;

	VectorScale( wishdir, wishspeed, wishVelocity );
	VectorSubtract( wishVelocity, pm->ps->velocity, pushDir );
	pushLen = VectorNormalize( pushDir );

	canPush = accel*pml.frametime*wishspeed;
	if (canPush > pushLen) {
		canPush = pushLen;
	}

	VectorMA( pm->ps->velocity, canPush, pushDir, pm->ps->velocity );
#endif
}



/*
============
PM_CmdScale

Returns the scale factor to apply to cmd movements
This allows the clients to use axial -127 to 127 values for all directions
without getting a sqrt(2) distortion in speed.
============
*/
static float	pm_sprint = 1;		// Enemy Territory: Sprint und schwere Waffen

// Enemy Territory: Die Lauftaste schaltet hier nicht auf Gehen, sondern sprintet vier Sekunden lang. grapplePoint[1] ist die verbrauchte Zeit.
static void PM_Sprint( void ) {
	float	*used = &pm->ps->grapplePoint[1];

	pm_sprint = 1;
	if ( !PM_Real( ERA_ET ) || pm->ps->pm_type != PM_NORMAL || ( pm->ps->pm_flags & PMF_GRAPPLE_PULL ) ) {	// am Haken steht dort sein Ort
		return;
	}
	*used = Com_Clamp( 0, 4000, *used );	// aus einer anderen Ära steht hier eine Uhrzeit
	if ( ( pm->cmd.buttons & BUTTON_WALKING ) && ( pm->cmd.forwardmove || pm->cmd.rightmove ) ) {
		pm->cmd.buttons &= ~BUTTON_WALKING;
		pm->cmd.forwardmove = ClampChar( pm->cmd.forwardmove * 2 );
		pm->cmd.rightmove = ClampChar( pm->cmd.rightmove * 2 );
		if ( *used + pml.msec <= 4000 ) {
			*used += pml.msec;
			pm_sprint = 1.375f;
		}
	} else {
		*used = MAX( 0, *used - pml.msec * ( *used > 3000 ? 0.1f : 0.2f ) );
	}
	if ( bg_arsenal == ORIGINAL ) {
		switch ( pm->ps->weapon ) {
		case WP_ROCKET_LAUNCHER:
		case WP_BFG:
		case WP_ERA_EXTRA:	pm_sprint *= 0.5f; break;
		case WP_LIGHTNING:	pm_sprint *= 0.7f; break;
		}
	}
}

static float PM_CmdScale( usercmd_t *cmd ) {
	int		max;
	float	total;
	float	scale;

	max = abs( cmd->forwardmove );
	if ( abs( cmd->rightmove ) > max ) {
		max = abs( cmd->rightmove );
	}
	if ( abs( cmd->upmove ) > max ) {
		max = abs( cmd->upmove );
	}
	if ( !max ) {
		return 0;
	}

	total = sqrt( cmd->forwardmove * cmd->forwardmove
		+ cmd->rightmove * cmd->rightmove + cmd->upmove * cmd->upmove );
	scale = pm_sprint * (float)pm->ps->speed * max / ( 127.0 * total );

	return scale;
}


/*
================
PM_SetMovementDir

Determine the rotation of the legs relative
to the facing dir
================
*/
static void PM_SetMovementDir( void ) {
	if ( pm->cmd.forwardmove || pm->cmd.rightmove ) {
		if ( pm->cmd.rightmove == 0 && pm->cmd.forwardmove > 0 ) {
			pm->ps->movementDir = 0;
		} else if ( pm->cmd.rightmove < 0 && pm->cmd.forwardmove > 0 ) {
			pm->ps->movementDir = 1;
		} else if ( pm->cmd.rightmove < 0 && pm->cmd.forwardmove == 0 ) {
			pm->ps->movementDir = 2;
		} else if ( pm->cmd.rightmove < 0 && pm->cmd.forwardmove < 0 ) {
			pm->ps->movementDir = 3;
		} else if ( pm->cmd.rightmove == 0 && pm->cmd.forwardmove < 0 ) {
			pm->ps->movementDir = 4;
		} else if ( pm->cmd.rightmove > 0 && pm->cmd.forwardmove < 0 ) {
			pm->ps->movementDir = 5;
		} else if ( pm->cmd.rightmove > 0 && pm->cmd.forwardmove == 0 ) {
			pm->ps->movementDir = 6;
		} else if ( pm->cmd.rightmove > 0 && pm->cmd.forwardmove > 0 ) {
			pm->ps->movementDir = 7;
		}
	} else {
		// if they aren't actively going directly sideways,
		// change the animation to the diagonal so they
		// don't stop too crooked
		if ( pm->ps->movementDir == 2 ) {
			pm->ps->movementDir = 1;
		} else if ( pm->ps->movementDir == 6 ) {
			pm->ps->movementDir = 7;
		} 
	}
}


/*
=============
PM_CheckJump
=============
*/
static qboolean PM_CheckJump( void ) {
	if ( pm->ps->pm_flags & PMF_RESPAWNED ) {
		return qfalse;		// don't allow jump until all buttons are up
	}

	if ( pm->cmd.upmove < 10 || bg_pureDoom == 2 ) {
		// not holding jump
		return qfalse;
	}

	// must wait for jump to be released
	if ( pm->ps->pm_flags & PMF_JUMP_HELD ) {
		// clear upmove so cmdscale doesn't lower running speed
		pm->cmd.upmove = 0;
		return qfalse;
	}

	if ( PM_Real( ERA_Q2 ) && ( pm->ps->pm_flags & PMF_TIME_LAND ) ) {
		return qfalse;		// Quake 2 has no jump right after a hard landing
	}

	if ( PM_Real( ERA_ET ) ) {		// no bunny hopping: 850 ms from jump to jump
		if ( pm->ps->commandTime < pm->ps->grapplePoint[2] && pm->ps->commandTime > pm->ps->grapplePoint[2] - 850 ) {
			return qfalse;
		}
		pm->ps->grapplePoint[2] = pm->ps->commandTime + 850;
	}

	pml.groundPlane = qfalse;		// jumping away
	pml.walking = qfalse;
	pm->ps->pm_flags |= PMF_JUMP_HELD;

	pm->ps->groundEntityNum = ENTITYNUM_NONE;
	if ( pm->eraReal && pm->ps->velocity[2] > 0 && ( QUAKE1( BG_Era( pm->ps->generic1 ) ) || BG_Era( pm->ps->generic1 ) == ERA_Q2 ) ) {
		pm->ps->velocity[2] += pm_era->jump;	// Quake 1 und 2: Schwung von der Rampe kommt dazu
	} else {
		pm->ps->velocity[2] = pm_era->jump;
	}
	if ( PM_Real( ERA_TUROK ) ) {
		pm->ps->grapplePoint[2] = pm->ps->commandTime + 200;	// siehe PM_AirMove
	}
	if ( pm_era->jumpCap ) {
		float speed = sqrt( pm->ps->velocity[0] * pm->ps->velocity[0] + pm->ps->velocity[1] * pm->ps->velocity[1] );
		if ( speed > pm_era->jumpCap ) {
			pm->ps->velocity[0] *= pm_era->jumpCap / speed;
			pm->ps->velocity[1] *= pm_era->jumpCap / speed;
		}
	}
	PM_AddEvent( EV_JUMP );

	if ( pm->cmd.forwardmove >= 0 ) {
		PM_ForceLegsAnim( LEGS_JUMP );
		pm->ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
	} else {
		PM_ForceLegsAnim( LEGS_JUMPB );
		pm->ps->pm_flags |= PMF_BACKWARDS_JUMP;
	}

	return qtrue;
}

/*
=============
PM_CheckWaterJump
=============
*/
static qboolean	PM_CheckWaterJump( void ) {
	vec3_t	spot;
	int		cont;
	vec3_t	flatforward;

	if (pm->ps->pm_time) {
		return qfalse;
	}

	// check for water jump
	if ( pm->waterlevel != 2 ) {
		return qfalse;
	}

	flatforward[0] = pml.forward[0];
	flatforward[1] = pml.forward[1];
	flatforward[2] = 0;
	VectorNormalize (flatforward);

	VectorMA (pm->ps->origin, 30, flatforward, spot);
	spot[2] += 4;
	cont = pm->pointcontents (spot, pm->ps->clientNum );
	if ( !(cont & CONTENTS_SOLID) ) {
		return qfalse;
	}

	spot[2] += 16;
	cont = pm->pointcontents (spot, pm->ps->clientNum );
	if ( cont & (CONTENTS_SOLID|CONTENTS_PLAYERCLIP|CONTENTS_BODY) ) {
		return qfalse;
	}

	// jump out of water
	VectorScale (pml.forward, 200, pm->ps->velocity);
	pm->ps->velocity[2] = 350;

	pm->ps->pm_flags |= PMF_TIME_WATERJUMP;
	pm->ps->pm_time = 2000;

	return qtrue;
}

//============================================================================


/*
===================
PM_WaterJumpMove

Flying out of the water
===================
*/
static void PM_WaterJumpMove( void ) {
	// waterjump has no control, but falls

	PM_StepSlideMove( qtrue );

	pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
	if (pm->ps->velocity[2] < 0) {
		// cancel as soon as we are falling down again
		pm->ps->pm_flags &= ~PMF_ALL_TIMES;
		pm->ps->pm_time = 0;
	}
}

/*
===================
PM_WaterMove

===================
*/
static void PM_WaterMove( void ) {
	int		i;
	vec3_t	wishvel;
	float	wishspeed;
	vec3_t	wishdir;
	float	scale;
	float	vel;

	if ( PM_CheckWaterJump() ) {
		PM_WaterJumpMove();
		return;
	}
#if 0
	// jump = head for surface
	if ( pm->cmd.upmove >= 10 ) {
		if (pm->ps->velocity[2] > -300) {
			if ( pm->watertype & CONTENTS_WATER ) {
				pm->ps->velocity[2] = 100;
			} else if ( pm->watertype & CONTENTS_SLIME ) {
				pm->ps->velocity[2] = 80;
			} else {
				pm->ps->velocity[2] = 50;
			}
		}
	}
#endif
	PM_Friction ();

	scale = PM_CmdScale( &pm->cmd );
	//
	// user intentions
	//
	if ( !scale ) {
		wishvel[0] = 0;
		wishvel[1] = 0;
		wishvel[2] = -60;		// sink towards bottom
	} else {
		for (i=0 ; i<3 ; i++)
			wishvel[i] = scale * pml.forward[i]*pm->cmd.forwardmove + scale * pml.right[i]*pm->cmd.rightmove;

		wishvel[2] += scale * pm->cmd.upmove;
	}

	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);

	if ( wishspeed > pm->ps->speed * ( PM_Quake1() ? 0.7f : pm_swimScale ) ) {
		wishspeed = pm->ps->speed * ( PM_Quake1() ? 0.7f : pm_swimScale );
	}

	PM_Accelerate (wishdir, wishspeed, PM_Quake1() || PM_Real( ERA_Q2 ) ? 10 : pm_wateraccelerate);

	// make sure we can go up slopes easily under water
	if ( pml.groundPlane && DotProduct( pm->ps->velocity, pml.groundTrace.plane.normal ) < 0 ) {
		vel = VectorLength(pm->ps->velocity);
		// slide along the ground plane
		PM_ClipVelocity (pm->ps->velocity, pml.groundTrace.plane.normal, 
			pm->ps->velocity, OVERCLIP );

		VectorNormalize(pm->ps->velocity);
		VectorScale(pm->ps->velocity, vel, pm->ps->velocity);
	}

	PM_StepSlideMove( qfalse );	// stairs under water, as in Quake 1, 2 and Unreal
}

#ifdef MISSIONPACK
/*
===================
PM_InvulnerabilityMove

Only with the invulnerability powerup
===================
*/
static void PM_InvulnerabilityMove( void ) {
	pm->cmd.forwardmove = 0;
	pm->cmd.rightmove = 0;
	pm->cmd.upmove = 0;
	VectorClear(pm->ps->velocity);
}
#endif

/*
===================
PM_FlyMove

Only with the flight powerup
===================
*/
static void PM_FlyMove( void ) {
	int		i;
	vec3_t	wishvel;
	float	wishspeed;
	vec3_t	wishdir;
	float	scale;

	// normal slowdown
	PM_Friction ();

	scale = PM_CmdScale( &pm->cmd );
	//
	// user intentions
	//
	if ( !scale ) {
		wishvel[0] = 0;
		wishvel[1] = 0;
		wishvel[2] = 0;
	} else {
		for (i=0 ; i<3 ; i++) {
			wishvel[i] = scale * pml.forward[i]*pm->cmd.forwardmove + scale * pml.right[i]*pm->cmd.rightmove;
		}

		wishvel[2] += scale * pm->cmd.upmove;
	}

	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);

	PM_Accelerate (wishdir, wishspeed, pm_flyaccelerate);

	PM_StepSlideMove( qfalse );
}


/*
===================
PM_AirMove

===================
*/
static void PM_AirMove( void ) {
	int			i;
	vec3_t		wishvel;
	float		fmove, smove;
	vec3_t		wishdir;
	float		wishspeed;
	float		scale;
	usercmd_t	cmd;

	PM_Friction();

	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;

	cmd = pm->cmd;
	scale = PM_CmdScale( &cmd );

	// set the movementDir so clients can rotate the legs for strafing
	PM_SetMovementDir();

	// project moves down to flat plane
	pml.forward[2] = 0;
	pml.right[2] = 0;
	VectorNormalize (pml.forward);
	VectorNormalize (pml.right);

	for ( i = 0 ; i < 2 ; i++ ) {
		wishvel[i] = pml.forward[i]*fmove + pml.right[i]*smove;
	}
	wishvel[2] = 0;

	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);
	wishspeed *= scale;

	// not on ground, so little effect on velocity
	if ( QUAKE1( BG_Era( pm->ps->generic1 ) ) || BG_Era( pm->ps->generic1 ) == ERA_HL ) {
		// Quake 1: Zieltempo in der Luft h�chstens 30, Schub aber wie am Boden. Daher das Bunnyhopping.
		float add = ( wishspeed > 30 ? 30 : wishspeed ) - DotProduct( pm->ps->velocity, wishdir );
		float acc = pm_era->accelerate * wishspeed * pml.frametime;
		if ( add > 0 ) {
			VectorMA( pm->ps->velocity, acc > add ? add : acc, wishdir, pm->ps->velocity );
		}
	} else if ( PM_Real( ERA_DUKE ) ) {	// Duke steers in the air as well as on the ground
		float	up = pm->ps->velocity[2];

		VectorScale( wishdir, wishspeed, wishvel );
		BG_DoomMove( pm->ps->velocity, wishvel, PM_Slide(), pml.frametime );
		pm->ps->velocity[2] = up;
	} else if ( PM_Real( ERA_TUROK ) ) {
		// Wer die Taste hält, steigt 0,2 s lang mit vollem Tempo: ein Tipp springt 18 hoch, gehalten sind es 58
		if ( ( pm->ps->pm_flags & PMF_JUMP_HELD ) && pm->ps->velocity[2] > 0 && !( pm->ps->pm_flags & PMF_GRAPPLE_PULL ) && pm->ps->commandTime <= pm->ps->grapplePoint[2] ) {
			pm->ps->velocity[2] = pm_era->jump;
		}
		BG_TurokMove( pm->ps->velocity, pml.forward, pml.right, fmove, smove, 1, qtrue, pml.frametime );
	} else if ( PM_Unreal() ) {
		// Unreal: 35 % of the ground's push, but never faster than running unless a dodge made it so
		float	before = sqrt( pm->ps->velocity[0] * pm->ps->velocity[0] + pm->ps->velocity[1] * pm->ps->velocity[1] ), after;

		VectorMA( pm->ps->velocity, wishspeed / pm_era->speed * UNREAL_ACCEL * 0.35f * pml.frametime, wishdir, pm->ps->velocity );
		after = sqrt( pm->ps->velocity[0] * pm->ps->velocity[0] + pm->ps->velocity[1] * pm->ps->velocity[1] );
		before = before > pm_era->speed ? before : pm_era->speed;
		if ( after > before ) {
			pm->ps->velocity[0] *= before / after;
			pm->ps->velocity[1] *= before / after;
		}
	} else if ( PM_Real( ERA_EF ) ) {		// doppelt so viel Schub wie Quake 3, aber kein Strafe-Jumping: höchstens sv_airmaxspeed 350
		float	before = sqrt( pm->ps->velocity[0] * pm->ps->velocity[0] + pm->ps->velocity[1] * pm->ps->velocity[1] ), after;

		PM_Accelerate( wishdir, wishspeed * 350 / 300, 2 );
		after = sqrt( pm->ps->velocity[0] * pm->ps->velocity[0] + pm->ps->velocity[1] * pm->ps->velocity[1] );
		before = MAX( before, pm_era->speed * 350 / 300 );
		if ( after > before ) {
			pm->ps->velocity[0] *= before / after;
			pm->ps->velocity[1] *= before / after;
		}
	} else if ( !PM_Real( ERA_DOOM ) && !PM_Real( ERA_BLOOD ) ) {
		// Doom and Blood do not steer in the air at all. Balanced lends them Quake 3's control, or every gap would be a trap.
		PM_Accelerate (wishdir, wishspeed, pm_airaccelerate);
	}

	// we may have a ground plane that is very steep, even
	// though we don't have a groundentity
	// slide along the steep plane
	if ( pml.groundPlane ) {
		PM_ClipVelocity (pm->ps->velocity, pml.groundTrace.plane.normal, 
			pm->ps->velocity, OVERCLIP );
	}

#if 0
	//ZOID:  If we are on the grapple, try stair-stepping
	//this allows a player to use the grapple to pull himself
	//over a ledge
	if (pm->ps->pm_flags & PMF_GRAPPLE_PULL)
		PM_StepSlideMove ( qtrue );
	else
		PM_SlideMove ( qtrue );
#endif

	PM_StepSlideMove ( qtrue );
}

/*
===================
PM_GrappleMove

===================
*/
static void PM_GrappleMove( void ) {
	vec3_t vel, v;
	float vlen;
	const float	pull = pm->ps->powerups[PW_REDFLAG] || pm->ps->powerups[PW_BLUEFLAG] ? 400 : 800;	// mit der Flagge nur halb so schnell

	VectorScale(pml.forward, -16, v);
	VectorAdd(pm->ps->grapplePoint, v, v);
	VectorSubtract(v, pm->ps->origin, vel);
	vlen = VectorLength(vel);
	VectorNormalize( vel );

	if (vlen <= 100)
		VectorScale(vel, MIN( pull, 10 * vlen ), vel);
	else
		VectorScale(vel, pull, vel);

	VectorCopy(vel, pm->ps->velocity);

	pml.groundPlane = qfalse;
}

/*
===================
PM_LadderMove

Quadverse: ladders work the same in every era. Forward climbs, looking down turns it around, jump climbs too.
Returns qfalse if there is no ladder right in front of the player.
===================
*/
static qboolean PM_LadderMove( void ) {
	vec3_t	flat, spot;
	trace_t	trace;
	float	up;

	if ( pm->ps->pm_type != PM_NORMAL ) {
		return qfalse;
	}
	flat[0] = pml.forward[0];
	flat[1] = pml.forward[1];
	flat[2] = 0;
	VectorNormalize( flat );
	VectorMA( pm->ps->origin, 1, flat, spot );
	pm->trace( &trace, pm->ps->origin, pm->mins, pm->maxs, spot, pm->ps->clientNum, pm->tracemask );
	if ( trace.fraction == 1 || !( trace.surfaceFlags & SURF_LADDER ) ) {
		return qfalse;
	}

	up = Com_Clamp( -1, 1, ( pml.forward[2] + 0.5f ) * 2.5f ) * pm->cmd.forwardmove + pm->cmd.upmove;
	up = Com_Clamp( -1, 1, up / 127 );
	if ( pml.walking && up <= 0 ) {
		return qfalse;		// at the foot of the ladder one walks away as usual
	}

	// slow against the ladder and sideways, that also carries the player over the upper edge
	VectorScale( flat, MAX( 0, pm->cmd.forwardmove ) / 127.0f * 100, pm->ps->velocity );
	VectorMA( pm->ps->velocity, pm->cmd.rightmove / 127.0f * 100, pml.right, pm->ps->velocity );
	pm->ps->velocity[2] = up * 200;
	pml.groundPlane = pml.walking = qfalse;
	pm->ps->groundEntityNum = ENTITYNUM_NONE;
	VectorCopy( pm->ps->velocity, spot );
	PM_StepSlideMove( qfalse );
	pm->ps->velocity[0] = spot[0];		// the ladder stops the push, the edge above needs it
	pm->ps->velocity[1] = spot[1];
	return qtrue;
}

/*
===================
PM_WalkMove

===================
*/
static void PM_WalkMove( void ) {
	int			i;
	vec3_t		wishvel;
	float		fmove, smove;
	vec3_t		wishdir;
	float		wishspeed;
	float		scale;
	usercmd_t	cmd;
	float		accelerate;
	float		vel;

	if ( pm->waterlevel > 2 && DotProduct( pml.forward, pml.groundTrace.plane.normal ) > 0 ) {
		// begin swimming
		PM_WaterMove();
		return;
	}


	if ( PM_CheckJump () ) {
		// jumped away
		if ( pm->waterlevel > 1 ) {
			PM_WaterMove();
		} else {
			PM_AirMove();
		}
		return;
	}

	if ( !PM_Slide() && !PM_Unreal() && !PM_Real( ERA_TUROK ) ) {
		PM_Friction ();
	}

	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;

	cmd = pm->cmd;
	scale = PM_CmdScale( &cmd );

	// set the movementDir so clients can rotate the legs for strafing
	PM_SetMovementDir();

	// project moves down to flat plane
	pml.forward[2] = 0;
	pml.right[2] = 0;

	// project the forward and right directions onto the ground plane
	PM_ClipVelocity (pml.forward, pml.groundTrace.plane.normal, pml.forward, OVERCLIP );
	PM_ClipVelocity (pml.right, pml.groundTrace.plane.normal, pml.right, OVERCLIP );
	//
	VectorNormalize (pml.forward);
	VectorNormalize (pml.right);

	for ( i = 0 ; i < 3 ; i++ ) {
		wishvel[i] = pml.forward[i]*fmove + pml.right[i]*smove;
	}
	// when going up or down slopes the wish velocity should Not be zero
//	wishvel[2] = 0;

	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);
	wishspeed *= scale;

	// clamp the speed lower if ducking
	if ( ( pm->ps->pm_flags & PMF_DUCKED ) && !pm->ps->powerups[PW_SHRUNK] ) {
		if ( wishspeed > pm->ps->speed * pm_duckScale ) {
			wishspeed = pm->ps->speed * pm_duckScale;
		}
	}

	// clamp the speed lower if wading or walking on the bottom
	if ( pm->waterlevel ) {
		float	waterScale;

		waterScale = pm->waterlevel / 3.0;
		waterScale = 1.0 - ( 1.0 - pm_swimScale ) * waterScale;
		if ( wishspeed > pm->ps->speed * waterScale ) {
			wishspeed = pm->ps->speed * waterScale;
		}
	}

	// when a player gets hit, they temporarily lose
	// full control, which allows them to be moved a bit
	if ( ( pml.groundTrace.surfaceFlags & SURF_SLICK ) || pm->ps->pm_flags & PMF_TIME_KNOCKBACK ) {
		accelerate = pm_airaccelerate;
	} else {
		accelerate = pm_era->accelerate;
	}

	if ( PM_Real( ERA_TUROK ) ) {
		if ( accelerate != pm_airaccelerate ) {
			// geduckt und im Wasser ist wishspeed schon gekürzt
			BG_TurokMove( pm->ps->velocity, pml.forward, pml.right, fmove, smove, wishspeed > 1 ? MIN( 1, wishspeed / ( scale * sqrt( fmove * fmove + smove * smove ) ) ) : 1, qfalse, pml.frametime );
		}
	} else if ( PM_Unreal() ) {
		if ( accelerate != pm_airaccelerate ) {
			BG_UnrealMove( pm->ps->velocity, wishdir, wishspeed, UNREAL_ACCEL, pm_era->friction, pml.frametime );
		}
	} else if ( !PM_Slide() ) {
		PM_Accelerate (wishdir, wishspeed, accelerate);
	} else if ( !( pml.groundTrace.surfaceFlags & SURF_SLICK ) && !( pm->ps->pm_flags & PMF_TIME_KNOCKBACK ) ) {
		vec3_t	target;
		float	len;

		for ( i = 0 ; i < 3 ; i++ ) {
			target[i] = ( pml.forward[i] * fmove * pm_era->speed + pml.right[i] * smove * pm_era->side ) / 127;
		}
		len = VectorLength( target );
		if ( !pm->eraReal && len > pm_era->speed ) {
			VectorScale( target, pm_era->speed / len, target );
		}
		if ( pm->waterlevel ) {
			VectorScale( target, 1.0 - ( 1.0 - pm_swimScale ) * pm->waterlevel / 3.0, target );
		}
		BG_DoomMove( pm->ps->velocity, target, PM_Slide(), pml.frametime );
		if ( len < 1 && VectorLength( pm->ps->velocity ) < 1 ) {
			VectorClear( pm->ps->velocity );
		}
	}

	//Com_Printf("velocity = %1.1f %1.1f %1.1f\n", pm->ps->velocity[0], pm->ps->velocity[1], pm->ps->velocity[2]);
	//Com_Printf("velocity1 = %1.1f\n", VectorLength(pm->ps->velocity));

	if ( ( pml.groundTrace.surfaceFlags & SURF_SLICK ) || pm->ps->pm_flags & PMF_TIME_KNOCKBACK ) {
		pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
	} else {
		// don't reset the z velocity for slopes
//		pm->ps->velocity[2] = 0;
	}

	// Falling straight down, the rescaling below turns the impact around ("overbounce"): players spawned hopping.
	// Only real Quake 3 physics keep it, for real falls.
	if ( !pm->ps->velocity[0] && !pm->ps->velocity[1] && !( pm->eraReal && BG_Era( pm->ps->generic1 ) == ERA_Q3 && pm->ps->velocity[2] < -300 ) ) {
		pm->ps->velocity[2] = 0;
		return;
	}

	vel = VectorLength(pm->ps->velocity);

	// slide along the ground plane
	PM_ClipVelocity (pm->ps->velocity, pml.groundTrace.plane.normal, 
		pm->ps->velocity, OVERCLIP );

	// don't decrease velocity when going up or down a slope
	VectorNormalize(pm->ps->velocity);
	VectorScale(pm->ps->velocity, vel, pm->ps->velocity);

	// don't do anything if standing still
	if (!pm->ps->velocity[0] && !pm->ps->velocity[1]) {
		return;
	}

	PM_StepSlideMove( qfalse );

	// Low gravity: without this every ramp would be a launch pad. Unreal's walking sticks to the floor as well.
	if ( pm->ps->gravity < 400 && !( pm->ps->pm_flags & PMF_TIME_KNOCKBACK ) ) {
		trace_t	trace;
		vec3_t	down;

		VectorCopy( pm->ps->origin, down );
		down[2] -= STEPSIZE;
		pm->trace( &trace, pm->ps->origin, pm->mins, pm->maxs, down, pm->ps->clientNum, pm->tracemask );
		if ( !trace.allsolid && trace.fraction < 1 && trace.plane.normal[2] >= MIN_WALK_NORMAL ) {
			vel = VectorLength( pm->ps->velocity );
			VectorCopy( trace.endpos, pm->ps->origin );
			PM_ClipVelocity( pm->ps->velocity, trace.plane.normal, pm->ps->velocity, OVERCLIP );
			VectorNormalize( pm->ps->velocity );
			VectorScale( pm->ps->velocity, vel, pm->ps->velocity );
		}
	}

	//Com_Printf("velocity2 = %1.1f\n", VectorLength(pm->ps->velocity));

}


/*
==============
PM_DeadMove
==============
*/
static qboolean PM_FloorAt( float x, float y ) {
	vec3_t	start, end;
	trace_t	trace;

	VectorSet( start, pm->ps->origin[0] + x, pm->ps->origin[1] + y, pm->ps->origin[2] + MINS_Z + 4 );
	VectorCopy( start, end );
	end[2] -= 10;
	pm->trace( &trace, start, vec3_origin, vec3_origin, end, pm->ps->clientNum, pm->tracemask );
	return trace.fraction < 1;
}

// A body whose middle hangs over an edge seems to float, a flat Doom sprite most of all. It slides off.
static void PM_SlideOffEdge( void ) {
	vec3_t	push = { 0, 0, 0 };
	int		x, y;

	if ( PM_FloorAt( 0, 0 ) ) {
		return;
	}
	for ( x = -1 ; x <= 1 ; x++ ) {
		for ( y = -1 ; y <= 1 ; y++ ) {
			if ( ( x || y ) && PM_FloorAt( x * ( PLAYER_WIDTH - 1 ), y * ( PLAYER_WIDTH - 1 ) ) ) {
				push[0] -= x;
				push[1] -= y;
			}
		}
	}
	if ( VectorNormalize( push ) ) {
		pm->ps->velocity[0] = push[0] * 80;
		pm->ps->velocity[1] = push[1] * 80;
	}
}

static void PM_DeadMove( void ) {
	float	forward;

	if ( !pml.walking ) {
		return;
	}

	// extra friction

	forward = VectorLength (pm->ps->velocity);
	forward -= 20;
	if ( forward <= 0 ) {
		VectorClear (pm->ps->velocity);
	} else {
		VectorNormalize (pm->ps->velocity);
		VectorScale (pm->ps->velocity, forward, pm->ps->velocity);
	}
	PM_SlideOffEdge();
}


/*
===============
PM_NoclipMove
===============
*/
static void PM_NoclipMove( void ) {
	float	speed, drop, friction, control, newspeed;
	int			i;
	vec3_t		wishvel;
	float		fmove, smove;
	vec3_t		wishdir;
	float		wishspeed;
	float		scale;

	pm->ps->viewheight = DEFAULT_VIEWHEIGHT;

	// friction

	speed = VectorLength (pm->ps->velocity);
	if (speed < 1)
	{
		VectorCopy (vec3_origin, pm->ps->velocity);
	}
	else
	{
		drop = 0;

		friction = pm_friction*1.5;	// extra friction
		control = speed < pm_stopspeed ? pm_stopspeed : speed;
		drop += control*friction*pml.frametime;

		// scale the velocity
		newspeed = speed - drop;
		if (newspeed < 0)
			newspeed = 0;
		newspeed /= speed;

		VectorScale (pm->ps->velocity, newspeed, pm->ps->velocity);
	}

	// accelerate
	scale = PM_CmdScale( &pm->cmd );

	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;
	
	for (i=0 ; i<3 ; i++)
		wishvel[i] = pml.forward[i]*fmove + pml.right[i]*smove;
	wishvel[2] += pm->cmd.upmove;

	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);
	wishspeed *= scale;

	PM_Accelerate( wishdir, wishspeed, pm_accelerate );

	// move
	VectorMA (pm->ps->origin, pml.frametime, pm->ps->velocity, pm->ps->origin);
}

//============================================================================

/*
================
PM_FootstepForSurface

Returns an event number appropriate for the groundsurface
================
*/
static int PM_FootstepForSurface( void ) {
	if ( pml.groundTrace.surfaceFlags & SURF_NOSTEPS ) {
		return 0;
	}
	if ( pml.groundTrace.surfaceFlags & SURF_METALSTEPS ) {
		return EV_FOOTSTEP_METAL;
	}
	return EV_FOOTSTEP;
}


/*
=================
PM_CrashLand

Check for hard landings that generate sound events
=================
*/
// Landing the way each era did it. The event carries the damage, 0 = the usual.
static float PM_EraFall( int era, float speed, qboolean *loud ) {
	float		hurt = 0;

	switch ( era ) {
	case ERA_DOOM:			// oof, but never any damage
		*loud = speed > 280;
		break;
	case ERA_HEXEN:			// like Quake 1, but never any damage
		*loud = speed > 300;
		break;
	case ERA_Q1:
		*loud = speed > 300;
		hurt = speed > 650 ? 5 : 0;
		break;
	case ERA_Q2:
	case ERA_SIN:			// guessed: the same engine
	case ERA_DX:			// guessed
		*loud = speed > 387;
		hurt = ( speed * speed * 0.0001f - 30 ) / 2;
		break;
	case ERA_DUKE:			// one point per tic of falling, after nine tics too fast
		*loud = speed > 208;
		hurt = ( speed - 244 ) / 34.6f;
		hurt = hurt > 9 ? hurt : 0;
		break;
	case ERA_U4:			// TakeFallingDamage: from 1200 of its units on, ours times 1.39
		*loud = speed > 342;
		hurt = 100 * ( speed * 1.39f / 1200 - 1 );
		break;
	case ERA_ET:			// PM_CrashLand: in steps
		*loud = speed > 265;
		hurt = speed * speed * 0.0001f;
		hurt = hurt > 77 ? 250 : hurt > 67 ? 50 : hurt > 58 ? 25 : hurt > 48 ? 15 : hurt > 38.75f ? 10 : 0;
		break;
	case ERA_EF:			// PM_CrashLand, its units are ours by 0.65
		*loud = speed > 243;
		hurt = speed > 755 ? 250 : speed > 633 ? 20 : speed > 503 ? 5 : 0;
		break;
	case ERA_BLOOD:			// guessed: from twice the height of a jump on
		*loud = speed > 360;
		hurt = ( speed - 500 ) / 8;
		break;
	case ERA_HL:			// multiplayer, mp_falldamage 0: always ten points
		*loud = speed > 350;
		hurt = speed > 580 ? 10 : 0;
		break;
	case ERA_AVP:			// guessed: the Predator lands on his feet
	case ERA_TUROK:			// none of its damage calls is a fall
		*loud = speed > 320;
		break;
	default:				// Unreal, its units are 1.25 times ours
		*loud = speed > 364;
		hurt = 0.15f * ( speed * 1.25f - 1025 );
		break;
	}
	return hurt;
}

int BG_EraFall( int era, float speed ) {
	qboolean	loud;
	float		hurt = PM_EraFall( era, speed, &loud );

	return hurt <= 0 ? 0 : hurt < 1 ? 1 : hurt > 250 ? 250 : (int)hurt;
}

static qboolean PM_EraLand( float speed ) {
	const int	era = BG_Era( pm->ps->generic1 );
	qboolean	loud;
	float		hurt;

	if ( pm->waterlevel || ( pml.groundTrace.surfaceFlags & SURF_NODAMAGE ) ) {
		return qfalse;
	}
	hurt = PM_EraFall( era, speed, &loud );
	if ( hurt > 0 && pm->ps->stats[STAT_HEALTH] > 0 ) {
		BG_AddPredictableEventToPlayerstate( hurt > 12 ? EV_FALL_FAR : EV_FALL_MEDIUM, BG_EraFall( era, speed ), pm->ps );
	} else {
		PM_AddEvent( loud ? EV_FALL_SHORT : PM_FootstepForSurface() );
	}
	return qtrue;
}

static void PM_CrashLand( void ) {
	float		delta;
	float		dist;
	float		vel, acc;
	float		t;
	float		a, b, c, den;

	if ( pm->ps->pm_flags & PMF_GRAPPLE_PULL ) {	// gezogen, nicht gefallen
		return;
	}

	// decide which landing animation to use
	if ( pm->ps->pm_flags & PMF_BACKWARDS_JUMP ) {
		PM_ForceLegsAnim( LEGS_LANDB );
	} else {
		PM_ForceLegsAnim( LEGS_LAND );
	}

	pm->ps->legsTimer = TIMER_LAND;

	// calculate the exact velocity on landing
	dist = pm->ps->origin[2] - pml.previous_origin[2];
	vel = pml.previous_velocity[2];
	acc = -pm->ps->gravity;

	a = acc / 2;
	b = vel;
	c = -dist;

	den =  b * b - 4 * a * c;
	if ( den < 0 ) {
		return;
	}
	t = (-b - sqrt( den ) ) / ( 2 * a );

	delta = vel + t * acc;
	if ( pm->eraReal && BG_Era( pm->ps->generic1 ) != ERA_Q3 && PM_EraLand( -delta ) ) {
		pm->ps->bobCycle = 0;
		return;
	}
	delta = delta*delta * 0.0001;

	// ducking while falling doubles damage
	if ( pm->ps->pm_flags & PMF_DUCKED ) {
		delta *= 2;
	}

	// never take falling damage if completely underwater
	if ( pm->waterlevel == 3 ) {
		return;
	}

	// reduce falling damage if there is standing water
	if ( pm->waterlevel == 2 ) {
		delta *= 0.25;
	}
	if ( pm->waterlevel == 1 ) {
		delta *= 0.5;
	}

	if ( delta < 1 ) {
		return;
	}

	// create a local entity event to play the sound

	// SURF_NODAMAGE is used for bounce pads where you don't ever
	// want to take damage or play a crunch sound
	if ( !(pml.groundTrace.surfaceFlags & SURF_NODAMAGE) )  {
		if ( delta > 60 ) {	// Quake 3 zieht immer 10 ab. Vom Turm auf Facing Worlds zählt darum die Regel von Unreal, sie beginnt bei denselben 10
			int	hurt = 0.1875f * ( sqrt( delta * 10000 ) - 820 );

			BG_AddPredictableEventToPlayerstate( EV_FALL_FAR, hurt > 10 ? MIN( hurt, 250 ) : 0, pm->ps );
		} else if ( delta > 40 ) {
			// this is a pain grunt, so don't play it if dead
			if ( pm->ps->stats[STAT_HEALTH] > 0 ) {
				PM_AddEvent( EV_FALL_MEDIUM );
			}
		} else if ( delta > 7 ) {
			PM_AddEvent( EV_FALL_SHORT );
		} else {
			PM_AddEvent( PM_FootstepForSurface() );
		}
	}

	// start footstep cycle over
	pm->ps->bobCycle = 0;
}

/*
=============
PM_CheckStuck
=============
*/
/*
void PM_CheckStuck(void) {
	trace_t trace;

	pm->trace (&trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin, pm->ps->clientNum, pm->tracemask);
	if (trace.allsolid) {
		//int shit = qtrue;
	}
}
*/

/*
=============
PM_CorrectAllSolid
=============
*/
static int PM_CorrectAllSolid( trace_t *trace ) {
	int			i, j, k;
	vec3_t		point;

	if ( pm->debugLevel ) {
		Com_Printf("%i:allsolid\n", c_pmove);
	}

	// jitter around
	for (i = -1; i <= 1; i++) {
		for (j = -1; j <= 1; j++) {
			for (k = -1; k <= 1; k++) {
				VectorCopy(pm->ps->origin, point);
				point[0] += (float) i;
				point[1] += (float) j;
				point[2] += (float) k;
				pm->trace (trace, point, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
				if ( !trace->allsolid ) {
					point[0] = pm->ps->origin[0];
					point[1] = pm->ps->origin[1];
					point[2] = pm->ps->origin[2] - 0.25;

					pm->trace (trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
					pml.groundTrace = *trace;
					return qtrue;
				}
			}
		}
	}

	pm->ps->groundEntityNum = ENTITYNUM_NONE;
	pml.groundPlane = qfalse;
	pml.walking = qfalse;

	return qfalse;
}


/*
=============
PM_GroundTraceMissed

The ground trace didn't hit a surface, so we are in freefall
=============
*/
static void PM_GroundTraceMissed( void ) {
	trace_t		trace;
	vec3_t		point;

	if ( pm->ps->groundEntityNum != ENTITYNUM_NONE ) {
		// we just transitioned into freefall
		if ( pm->debugLevel ) {
			Com_Printf("%i:lift\n", c_pmove);
		}

		// if they aren't in a jumping animation and the ground is a ways away, force into it
		// if we didn't do the trace, the player would be backflipping down staircases
		VectorCopy( pm->ps->origin, point );
		point[2] -= 64;

		pm->trace (&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
		if ( trace.fraction == 1.0 ) {
			if ( pm->cmd.forwardmove >= 0 ) {
				PM_ForceLegsAnim( LEGS_JUMP );
				pm->ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
			} else {
				PM_ForceLegsAnim( LEGS_JUMPB );
				pm->ps->pm_flags |= PMF_BACKWARDS_JUMP;
			}
		}
	}

	pm->ps->groundEntityNum = ENTITYNUM_NONE;
	pml.groundPlane = qfalse;
	pml.walking = qfalse;
}


/*
=============
PM_GroundTrace
=============
*/
static void PM_GroundTrace( void ) {
	vec3_t		point;
	trace_t		trace;

	point[0] = pm->ps->origin[0];
	point[1] = pm->ps->origin[1];
	point[2] = pm->ps->origin[2] - 0.25;

	pm->trace (&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
	pml.groundTrace = trace;

	// do something corrective if the trace starts in a solid...
	if ( trace.allsolid ) {
		if ( !PM_CorrectAllSolid(&trace) )
			return;
	}

	// if the trace didn't hit anything, we are in free fall
	if ( trace.fraction == 1.0 ) {
		PM_GroundTraceMissed();
		pml.groundPlane = qfalse;
		pml.walking = qfalse;
		return;
	}

	// check if getting thrown off the ground
	if ( pm->ps->velocity[2] > 0 && DotProduct( pm->ps->velocity, trace.plane.normal ) > 10 ) {
		if ( pm->debugLevel ) {
			Com_Printf("%i:kickoff\n", c_pmove);
		}
		// go into jump animation
		if ( pm->cmd.forwardmove >= 0 ) {
			PM_ForceLegsAnim( LEGS_JUMP );
			pm->ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
		} else {
			PM_ForceLegsAnim( LEGS_JUMPB );
			pm->ps->pm_flags |= PMF_BACKWARDS_JUMP;
		}

		pm->ps->groundEntityNum = ENTITYNUM_NONE;
		pml.groundPlane = qfalse;
		pml.walking = qfalse;
		return;
	}
	
	// slopes that are too steep will not be considered onground
	if ( trace.plane.normal[2] < MIN_WALK_NORMAL ) {
		if ( pm->debugLevel ) {
			Com_Printf("%i:steep\n", c_pmove);
		}
		// FIXME: if they can't slide down the slope, let them
		// walk (sharp crevices)
		pm->ps->groundEntityNum = ENTITYNUM_NONE;
		pml.groundPlane = qtrue;
		pml.walking = qfalse;
		return;
	}

	pml.groundPlane = qtrue;
	pml.walking = qtrue;

	// hitting solid ground will end a waterjump
	if (pm->ps->pm_flags & PMF_TIME_WATERJUMP)
	{
		pm->ps->pm_flags &= ~(PMF_TIME_WATERJUMP | PMF_TIME_LAND);
		pm->ps->pm_time = 0;
	}

	if ( pm->ps->groundEntityNum == ENTITYNUM_NONE ) {
		// just hit the ground
		if ( pm->debugLevel ) {
			Com_Printf("%i:Land\n", c_pmove);
		}
		
		PM_CrashLand();
		if ( PM_Unreal() && ( (int)pm->ps->grapplePoint[0] & DODGE_BITS ) ) {
			{	// both Unreals stop you after a dodge
				pm->ps->velocity[0] *= 0.1f;
				pm->ps->velocity[1] *= 0.1f;
			}
			pm->ps->grapplePoint[0] = (int)pm->ps->grapplePoint[0] & 15;
			pm->ps->grapplePoint[2] = pm->ps->commandTime + 350;
		}

		// don't do landing time if we were just going down a slope
		if ( pml.previous_velocity[2] < -200 ) {
			// don't allow another jump for a little while
			pm->ps->pm_flags |= PMF_TIME_LAND;
			pm->ps->pm_time = !PM_Real( ERA_Q2 ) ? 250 : pml.previous_velocity[2] < -400 ? 200 : 144;
		}
	}

	pm->ps->groundEntityNum = trace.entityNum;

	// don't reset the z velocity for slopes
//	pm->ps->velocity[2] = 0;

	PM_AddTouchEnt( trace.entityNum );
}


/*
=============
PM_SetWaterLevel	FIXME: avoid this twice?  certainly if not moving
=============
*/
static void PM_SetWaterLevel( void ) {
	vec3_t		point;
	int			cont;
	int			sample1;
	int			sample2;

	//
	// get waterlevel, accounting for ducking
	//
	pm->waterlevel = 0;
	pm->watertype = 0;

	point[0] = pm->ps->origin[0];
	point[1] = pm->ps->origin[1];
	point[2] = pm->ps->origin[2] + MINS_Z + 1;	
	cont = pm->pointcontents( point, pm->ps->clientNum );

	if ( cont & MASK_WATER ) {
		sample2 = pm->ps->viewheight - MINS_Z;
		sample1 = sample2 / 2;

		pm->watertype = cont;
		pm->waterlevel = 1;
		point[2] = pm->ps->origin[2] + MINS_Z + sample1;
		cont = pm->pointcontents (point, pm->ps->clientNum );
		if ( cont & MASK_WATER ) {
			pm->waterlevel = 2;
			point[2] = pm->ps->origin[2] + MINS_Z + sample2;
			cont = pm->pointcontents (point, pm->ps->clientNum );
			if ( cont & MASK_WATER ){
				pm->waterlevel = 3;
			}
		}
	}

}

/*
==============
PM_CheckDuck

Sets mins, maxs, and pm->ps->viewheight
==============
*/
static void PM_CheckDuck (void)
{
	trace_t	trace;

	if ( pm->ps->powerups[PW_INVULNERABILITY] ) {
		if ( pm->ps->pm_flags & PMF_INVULEXPAND ) {
			// invulnerability sphere has a 42 units radius
			VectorSet( pm->mins, -INVUL_RADIUS, -INVUL_RADIUS, -INVUL_RADIUS );
			VectorSet( pm->maxs, INVUL_RADIUS, INVUL_RADIUS, INVUL_RADIUS );
		}
		else {
			VectorSet( pm->mins, -PLAYER_WIDTH, -PLAYER_WIDTH, MINS_Z );
			VectorSet( pm->maxs, PLAYER_WIDTH, PLAYER_WIDTH, 16 );
		}
		pm->ps->pm_flags |= PMF_DUCKED;
		pm->ps->viewheight = CROUCH_VIEWHEIGHT;
		return;
	}
	pm->ps->pm_flags &= ~PMF_INVULEXPAND;

	pm->mins[0] = -PLAYER_WIDTH;
	pm->mins[1] = -PLAYER_WIDTH;

	pm->maxs[0] = PLAYER_WIDTH;
	pm->maxs[1] = PLAYER_WIDTH;

	pm->mins[2] = MINS_Z;

	if (pm->ps->pm_type == PM_DEAD)
	{
		pm->maxs[2] = DEAD_HEIGHT;
		pm->ps->viewheight = QUAKE1( BG_Era( pm->ps->generic1 ) ) ? -8 : BG_Era( pm->ps->generic1 ) == ERA_Q2 ? -2 : DEAD_VIEWHEIGHT;
		return;
	}

	// Quadverse: Ducken ist f�r alle �ren aus
	if ( pm->ps->powerups[PW_SHRUNK] > pm->ps->commandTime ) {	// geschrumpft: so niedrig wie geduckt, aufstehen geht erst danach
		pm->ps->pm_flags |= PMF_DUCKED;
		pm->maxs[2] = CROUCH_HEIGHT;
		pm->ps->viewheight = -8;
		return;
	}

	{	// stand up if possible
		if (pm->ps->pm_flags & PMF_DUCKED)
		{
			// try to stand up
			pm->maxs[2] = DEFAULT_HEIGHT;
			pm->trace (&trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin, pm->ps->clientNum, pm->tracemask );
			if (!trace.allsolid)
				pm->ps->pm_flags &= ~PMF_DUCKED;
		}
	}

	if (pm->ps->pm_flags & PMF_DUCKED)
	{
		pm->maxs[2] = CROUCH_HEIGHT;
		pm->ps->viewheight = CROUCH_VIEWHEIGHT;
	}
	else
	{
		pm->maxs[2] = DEFAULT_HEIGHT;
		pm->ps->viewheight = pm_era->viewheight;
	}
}



//===================================================================


/*
===============
PM_Footsteps
===============
*/
static void PM_Footsteps( void ) {
	float		bobmove;
	int			old;
	qboolean	footstep;

	//
	// calculate speed and cycle to be used for
	// all cyclic walking effects
	//
	pm->xyspeed = sqrt( pm->ps->velocity[0] * pm->ps->velocity[0]
		+  pm->ps->velocity[1] * pm->ps->velocity[1] );

	if ( pm->ps->groundEntityNum == ENTITYNUM_NONE ) {

		if ( pm->ps->powerups[PW_INVULNERABILITY] ) {
			PM_ContinueLegsAnim( LEGS_IDLECR );
		}
		// airborne leaves position in cycle intact, but doesn't advance
		if ( pm->waterlevel > 1 ) {
			PM_ContinueLegsAnim( LEGS_SWIM );
		}
		return;
	}

	// if not trying to move
	if ( !pm->cmd.forwardmove && !pm->cmd.rightmove ) {
		if (  pm->xyspeed < 5 ) {
			pm->ps->bobCycle = 0;	// start at beginning of cycle again
			if ( pm->ps->pm_flags & PMF_DUCKED ) {
				PM_ContinueLegsAnim( LEGS_IDLECR );
			} else {
				PM_ContinueLegsAnim( LEGS_IDLE );
			}
		}
		return;
	}
	

	footstep = qfalse;

	if ( pm->ps->pm_flags & PMF_DUCKED ) {
		bobmove = 0.5;	// ducked characters bob much faster
		if ( pm->ps->pm_flags & PMF_BACKWARDS_RUN ) {
			PM_ContinueLegsAnim( LEGS_BACKCR );
		}
		else {
			PM_ContinueLegsAnim( LEGS_WALKCR );
		}
		// ducked characters never play footsteps
	/*
	} else 	if ( pm->ps->pm_flags & PMF_BACKWARDS_RUN ) {
		if ( !( pm->cmd.buttons & BUTTON_WALKING ) ) {
			bobmove = 0.4;	// faster speeds bob faster
			footstep = qtrue;
		} else {
			bobmove = 0.3;
		}
		PM_ContinueLegsAnim( LEGS_BACK );
	*/
	} else {
		if ( !( pm->cmd.buttons & BUTTON_WALKING ) ) {
			bobmove = 0.4f;	// faster speeds bob faster
			if ( pm->ps->pm_flags & PMF_BACKWARDS_RUN ) {
				PM_ContinueLegsAnim( LEGS_BACK );
			}
			else {
				PM_ContinueLegsAnim( LEGS_RUN );
			}
			footstep = qtrue;
		} else {
			bobmove = 0.3f;	// walking bobs slow
			if ( pm->ps->pm_flags & PMF_BACKWARDS_RUN ) {
				PM_ContinueLegsAnim( LEGS_BACKWALK );
			}
			else {
				PM_ContinueLegsAnim( LEGS_WALK );
			}
		}
	}

	// check for footstep / splash sounds
	old = pm->ps->bobCycle;
	pm->ps->bobCycle = (int)( old + bobmove * pml.msec ) & 255;

	// if we just crossed a cycle boundary, play an appropriate footstep event
	if ( ( ( old + 64 ) ^ ( pm->ps->bobCycle + 64 ) ) & 128 ) {
		if ( pm->waterlevel == 0 ) {
			// on ground will only play sounds if running
			if ( footstep && !pm->noFootsteps ) {
				PM_AddEvent( PM_FootstepForSurface() );
			}
		} else if ( pm->waterlevel == 1 ) {
			// splashing
			PM_AddEvent( EV_FOOTSPLASH );
		} else if ( pm->waterlevel == 2 ) {
			// wading / swimming at surface
			PM_AddEvent( EV_SWIM );
		} else if ( pm->waterlevel == 3 ) {
			// no sound when completely underwater

		}
	}
}

/*
==============
PM_WaterEvents

Generate sound events for entering and leaving water
==============
*/
static void PM_WaterEvents( void ) {		// FIXME?
	//
	// if just entered a water volume, play a sound
	//
	if (!pml.previous_waterlevel && pm->waterlevel) {
		PM_AddEvent( EV_WATER_TOUCH );
	}

	//
	// if just completely exited a water volume, play a sound
	//
	if (pml.previous_waterlevel && !pm->waterlevel) {
		PM_AddEvent( EV_WATER_LEAVE );
	}

	//
	// check for head just going under water
	//
	if (pml.previous_waterlevel != 3 && pm->waterlevel == 3) {
		PM_AddEvent( EV_WATER_UNDER );
	}

	//
	// check for head just coming out of water
	//
	if (pml.previous_waterlevel == 3 && pm->waterlevel != 3) {
		PM_AddEvent( EV_WATER_CLEAR );
	}
}


/*
===============
PM_BeginWeaponChange
===============
*/
static void PM_BeginWeaponChange( int weapon ) {
	int		drop, raise;

	if ( weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS ) {
		return;
	}

	if ( !( pm->ps->stats[STAT_WEAPONS] & ( 1 << weapon ) ) ) {
		return;
	}
	
	if ( pm->ps->weaponstate == WEAPON_DROPPING ) {
		return;
	}

	PM_AddEvent( EV_CHANGE_WEAPON );
	pm->ps->weaponstate = WEAPON_DROPPING;
	BG_EraSwitchTime( pm->ps->generic1, pm->eraReal, &drop, &raise );
	pm->ps->weaponTime += drop;
	PM_StartTorsoAnim( TORSO_DROP );
}


/*
===============
PM_FinishWeaponChange
===============
*/
static void PM_FinishWeaponChange( void ) {
	int		weapon, drop, raise;

	weapon = pm->cmd.weapon;
	if ( weapon < WP_NONE || weapon >= WP_NUM_WEAPONS ) {
		weapon = WP_NONE;
	}

	if ( !( pm->ps->stats[STAT_WEAPONS] & ( 1 << weapon ) ) ) {
		weapon = WP_NONE;
	}

	pm->ps->weapon = weapon;
	pm->ps->weaponstate = WEAPON_RAISING;
	BG_EraSwitchTime( pm->ps->generic1, pm->eraReal, &drop, &raise );
	pm->ps->weaponTime += raise;
	PM_StartTorsoAnim( TORSO_RAISE );
}


/*
==============
PM_TorsoAnimation

==============
*/
static void PM_TorsoAnimation( void ) {
	if ( pm->ps->weaponstate == WEAPON_READY ) {
		if ( pm->ps->weapon == WP_GAUNTLET ) {
			PM_ContinueTorsoAnim( TORSO_STAND2 );
		} else {
			PM_ContinueTorsoAnim( TORSO_STAND );
		}
		return;
	}
}


// Ein Stolperdraht braucht eine Wand vor der Nase
static qboolean PM_WallAhead( void ) {
	vec3_t	eye, end, forward;
	trace_t	tr;

	VectorCopy( pm->ps->origin, eye );
	eye[2] += pm->ps->viewheight;
	AngleVectors( pm->ps->viewangles, forward, NULL, NULL );
	VectorMA( eye, BOMB_REACH, forward, end );
	pm->trace( &tr, eye, vec3_origin, vec3_origin, end, pm->ps->clientNum, MASK_SOLID );
	return tr.fraction < 1 && tr.entityNum == ENTITYNUM_WORLD && !( tr.surfaceFlags & SURF_NOIMPACT );
}

/*
==============
PM_Weapon

Generates weapon events and modifes the weapon counter
==============
*/
/*
Chaingun_Fire aus Quake 2, ein Bild je 100 ms: vier Bilder mit einem Schuss, fünf mit zwei, dann drei. Einmal angetippt läuft sie bis dahin weiter,
danach läuft sie aus. STAT_SPIN: Bild mal 4 plus die Schüsse, die in diesem noch kommen. Gibt die Zeit bis zum nächsten Schuss, 0 heißt: steht.
*/
static int PM_Chaingun( void ) {
	int			*spin = &pm->ps->stats[STAT_SPIN], frame = *spin >> 2, left = *spin & 3;
	qboolean	held = ( pm->cmd.buttons & BUTTON_ATTACK ) != 0;

	if ( !left ) {
		if ( frame == 17 ) {
			*spin = 0;
			pm->ps->weaponTime = 900;
			return 0;
		}
		if ( ( frame == 0 || frame == 9 ) && !held ) {
			*spin = 0;
			return 0;
		}
		frame = frame == 16 && held ? 10 : frame + 1;
	}
	if ( !left ) {
		left = frame <= 4 || ( frame <= 9 && !held ) ? 1 : frame <= 9 ? 2 : 3;
	}
	*spin = frame << 2 | ( left - 1 );
	return frame <= 4 || ( frame <= 9 && !held ) ? 100 : frame <= 9 ? 50 : 33;
}

static void PM_Weapon( void ) {
	int		spin = 0, addTime, cost, pool, parm = 0, rest = 0;
	bomb_t	bomb;
	const eraAlt_t	*alt = NULL;

	// don't allow attack until all buttons are up
	if ( pm->ps->pm_flags & PMF_RESPAWNED ) {
		return;
	}

	// ignore if spectator
	if ( pm->ps->persistant[PERS_TEAM] == TEAM_SPECTATOR ) {
		return;
	}

	// check for dead player
	if ( pm->ps->stats[STAT_HEALTH] <= 0 ) {
		pm->ps->weapon = WP_NONE;
		return;
	}

	// Elite Force II: Der Phaser lädt sich in den Feuerpausen selbst auf, 60 Einheiten je Sekunde
	if ( bg_arsenal && BG_Era( pm->ps->generic1 ) == ERA_EF && ( pm->ps->weapon != WP_LIGHTNING || pm->ps->weaponstate != WEAPON_FIRING ) && pm->ps->ammo[WP_LIGHTNING] < 200 ) {
		pm->ps->ammo[WP_LIGHTNING] = MIN( 200, pm->ps->ammo[WP_LIGHTNING] + pm->ps->commandTime * 3 / 50 - ( pm->ps->commandTime - pml.msec ) * 3 / 50 );
	}

	// Half-Life: In der Hivehand wachsen Hornissen nach, jede halbe Sekunde eine
	if ( bg_arsenal == ORIGINAL && BG_Era( pm->ps->generic1 ) == ERA_HL && ( pm->ps->stats[STAT_WEAPONS] & 1 << WP_PLASMAGUN ) && pm->ps->ammo[WP_PLASMAGUN] < 8 ) {
		pm->ps->ammo[WP_PLASMAGUN] += pm->ps->commandTime / 500 - ( pm->ps->commandTime - pml.msec ) / 500;
	}

	// Der Disruptor aus Elite Force II ebenso, vier Einheiten je Fünftelsekunde
	if ( bg_arsenal == ORIGINAL && BG_Era( pm->ps->generic1 ) == ERA_EF && ( pm->ps->stats[STAT_WEAPONS] & 1 << WP_ERA_FOUR ) && ( pm->ps->weapon != WP_ERA_FOUR || pm->ps->weaponstate != WEAPON_FIRING ) && pm->ps->ammo[WP_ERA_FOUR] < 200 ) {
		pm->ps->ammo[WP_ERA_FOUR] = MIN( 200, pm->ps->ammo[WP_ERA_FOUR] + pm->ps->commandTime / 50 - ( pm->ps->commandTime - pml.msec ) / 50 );
	}

	// check for item using
	if ( pm->cmd.buttons & BUTTON_USE_HOLDABLE ) {
		if ( ! ( pm->ps->pm_flags & PMF_USE_ITEM_HELD ) ) {
			if ( bg_itemlist[pm->ps->stats[STAT_HOLDABLE_ITEM]].giTag == HI_MEDKIT
				&& pm->ps->stats[STAT_HEALTH] >= (pm->ps->stats[STAT_MAX_HEALTH] + 25) ) {
				// don't use medkit if at max health
			} else {
				pm->ps->pm_flags |= PMF_USE_ITEM_HELD;
				PM_AddEvent( EV_USE_ITEM0 + bg_itemlist[pm->ps->stats[STAT_HOLDABLE_ITEM]].giTag );
				pm->ps->stats[STAT_HOLDABLE_ITEM] = 0;
			}
			return;
		}
	} else {
		pm->ps->pm_flags &= ~PMF_USE_ITEM_HELD;
	}


	// make weapon function
	if ( pm->ps->weaponTime > 0 ) {
		pm->ps->weaponTime -= pml.msec;
	}

	// check for weapon change
	// can't change if weapon is firing, but can change
	// again if lowering or raising
	if ( pm->ps->stats[STAT_LOAD] || ( pm->cmd.buttons & ( BUTTON_ALT | BUTTON_ATTACK ) ) == BUTTON_ALT ) {
		alt = BG_EraAlt( pm->ps->weapon, pm->ps->generic1 );
	}
	if ( !alt || !alt->load ) {
		pm->ps->stats[STAT_LOAD] = 0;	// Ära gewechselt
	}
	if ( !pm->ps->stats[STAT_LOAD] && !pm->ps->stats[STAT_SPIN] && ( pm->ps->weaponTime <= 0 || pm->ps->weaponstate != WEAPON_FIRING ) ) {
		if ( pm->ps->weapon != pm->cmd.weapon ) {
			PM_BeginWeaponChange( pm->cmd.weapon );
		}
	}

	// Geladenes fliegt beim Loslassen sofort. Der Rest des Ladens hängt hinter dem Schuss, sonst schösse Tippen schneller als Laden
	if ( pm->ps->stats[STAT_LOAD] && !( pm->cmd.buttons & BUTTON_ALT ) && pm->ps->weaponTime > 0 ) {
		rest = pm->ps->weaponTime;
		pm->ps->weaponTime = 0;
	}
	if ( pm->ps->weaponTime > 0 ) {
		return;
	}

	if ( bg_arsenal != ORIGINAL || BG_Era( pm->ps->generic1 ) != ERA_Q2 || pm->ps->weapon != WP_ERA_SIDEARM || pm->ps->weaponstate == WEAPON_DROPPING
		|| pm->ps->weaponstate == WEAPON_RAISING || !BG_EraShots( pm->ps, pm->ps->weapon ) ) {
		pm->ps->stats[STAT_SPIN] = 0;
	} else {
		spin = PM_Chaingun();
		if ( !spin ) {
			pm->ps->weaponstate = pm->ps->weaponTime > 0 ? WEAPON_FIRING : WEAPON_READY;
			return;
		}
	}

	// change weapon if time
	if ( pm->ps->weaponstate == WEAPON_DROPPING ) {
		PM_FinishWeaponChange();
		return;
	}

	if ( pm->ps->weaponstate == WEAPON_RAISING ) {
		pm->ps->weaponstate = WEAPON_READY;
		if ( pm->ps->weapon == WP_GAUNTLET ) {
			PM_StartTorsoAnim( TORSO_STAND2 );
		} else {
			PM_StartTorsoAnim( TORSO_STAND );
		}
		return;
	}

	// check for fire
	bomb = BG_EraBomb( pm->ps->weapon, pm->ps->generic1 );
	if ( ( alt ? !alt->time : !spin && !( pm->cmd.buttons & BUTTON_ATTACK ) ) || pm->ps->powerups[PW_SHRUNK] > pm->ps->commandTime || ( bomb == BOMB_WIRE && !PM_WallAhead() ) ) {
		pm->ps->weaponTime = 0;
		pm->ps->weaponstate = WEAPON_READY;
		return;
	}

	if ( pm->ps->weapon == SLIP_GUN ) {		// die Pause steckt nicht in weaponTime, sonst ließe sich so lange keine andere Waffe ziehen
		if ( pm->ps->powerups[PW_SLIP] > pm->ps->commandTime ) {
			pm->ps->weaponTime = 0;
			pm->ps->weaponstate = WEAPON_READY;
			return;
		}
		pm->ps->powerups[PW_SLIP] = pm->ps->commandTime + SLIP_RELOAD;
	}

	// start the animation even if out of ammo
	if ( pm->ps->weapon == WP_GAUNTLET && BLASTER( BG_Era( pm->ps->generic1 ) ) ) {
		PM_StartTorsoAnim( TORSO_ATTACK );	// Blaster
	} else if ( pm->ps->weapon == WP_GAUNTLET ) {
		// the guantlet only "fires" when it actually hits something
		// Faust und Axt schlagen auch ins Leere
		if ( !pm->gauntletHit && BG_Era( pm->ps->generic1 ) == ERA_Q3 ) {
			pm->ps->weaponTime = 0;
			pm->ps->weaponstate = WEAPON_READY;
			return;
		}
		PM_StartTorsoAnim( TORSO_ATTACK2 );
	} else {
		PM_StartTorsoAnim( TORSO_ATTACK );
	}

	pm->ps->weaponstate = WEAPON_FIRING;

	// check for out of ammo
	pool = BG_EraPool( pm->ps->weapon, pm->ps->generic1, &cost );
	if ( alt ) {
		int	*load = &pm->ps->stats[STAT_LOAD], ammo = pm->ps->ammo[pool];

		if ( alt->load && ( pm->cmd.buttons & BUTTON_ALT ) && *load < alt->load && ( ammo < 0 || ammo >= alt->cost ) ) {
			if ( ammo > 0 ) {
				pm->ps->ammo[pool] -= alt->cost;
			}
			++*load;
			PM_AddEvent( EV_ERA_LOAD );
			pm->ps->weaponTime += alt->loadTime;
			return;
		}
		cost = *load ? 0 : alt->cost;	// Geladenes ist schon bezahlt
		parm = 1 + *load;
		*load = 0;
	}
	if ( !alt && bomb == BOMB_REMOTE && pm->ps->stats[STAT_BOMB] > 0 ) {	// zünden kostet nichts
		cost = 0;
		parm = DETONATE;
	}
	if ( alt ? pm->ps->ammo[pool] >= 0 && pm->ps->ammo[pool] < cost : !BG_EraShots( pm->ps, pm->ps->weapon ) ) {
		PM_AddEvent( EV_NOAMMO );
		pm->ps->weaponTime += 500;
		return;
	}

	// take an ammo away if not infinite
	if ( pm->ps->ammo[ pool ] != -1 ) {
		pm->ps->ammo[ pool ] -= cost;
		if ( BG_EraPool2( pm->ps->weapon, pm->ps->generic1 ) ) {
			pm->ps->ammo[BG_EraPool2( pm->ps->weapon, pm->ps->generic1 )] -= cost;
		}
	}

	// fire weapon
	BG_AddPredictableEventToPlayerstate( WINDUP( pm->ps->weapon, BG_Era( pm->ps->generic1 ) ) && pm->ps->weapon == WP_ROCKET_LAUNCHER ? EV_ERA_LOAD : EV_FIRE_WEAPON, parm, pm->ps );	// 0 = erstes Feuer, 1 = zweites, mehr = geladene Schüsse + 1

	switch( pm->ps->weapon ) {
	default:
	case WP_GAUNTLET:
	case WP_SHOTGUN:
	case WP_MACHINEGUN:
	case WP_ROCKET_LAUNCHER:
	case WP_PLASMAGUN:
	case WP_RAILGUN:
	case WP_LIGHTNING:
	case WP_GRENADE_LAUNCHER:
		addTime = BG_EraFireTime( pm->ps->weapon, pm->ps->generic1, pm->eraSSG ) + BG_EraPause( pm->ps->weapon, pm->ps->generic1, pm->ps->ammo[pool] );
		break;
	case WP_GRAPPLING_HOOK:
		addTime = 400;
		break;
#ifdef MISSIONPACK
	case WP_NAILGUN:
		addTime = 1000;
		break;
	case WP_PROX_LAUNCHER:
		addTime = 800;
		break;
	case WP_CHAINGUN:
		addTime = 30;
		break;
#endif
	}

	if ( alt ) {
		addTime = alt->time;
	}
	if ( spin ) {
		addTime = spin;
	}
	if ( WINDUP( pm->ps->weapon, BG_Era( pm->ps->generic1 ) ) && BG_Era( pm->ps->generic1 ) == ERA_ET ) {	// in Dooms Takt steckt es schon
		addTime += 750;
	}

#ifdef MISSIONPACK
	if( bg_itemlist[pm->ps->stats[STAT_PERSISTANT_POWERUP]].giTag == PW_SCOUT ) {
		addTime /= 1.5;
	}
	else
	if( bg_itemlist[pm->ps->stats[STAT_PERSISTANT_POWERUP]].giTag == PW_AMMOREGEN ) {
		addTime /= 1.3;
	}
	else
#endif
	if ( pm->ps->powerups[PW_HASTE] ) {
		addTime /= 1.3;
	}

	pm->ps->weaponTime += addTime + rest;
}

/*
================
PM_Animate
================
*/

static void PM_Animate( void ) {
	if ( pm->cmd.buttons & BUTTON_GESTURE ) {
		if ( pm->ps->torsoTimer == 0 ) {
			PM_StartTorsoAnim( TORSO_GESTURE );
			pm->ps->torsoTimer = TIMER_GESTURE;
			PM_AddEvent( EV_TAUNT );
		}
#ifdef MISSIONPACK
	} else if ( pm->cmd.buttons & BUTTON_GETFLAG ) {
		if ( pm->ps->torsoTimer == 0 ) {
			PM_StartTorsoAnim( TORSO_GETFLAG );
			pm->ps->torsoTimer = 600;	//TIMER_GESTURE;
		}
	} else if ( pm->cmd.buttons & BUTTON_GUARDBASE ) {
		if ( pm->ps->torsoTimer == 0 ) {
			PM_StartTorsoAnim( TORSO_GUARDBASE );
			pm->ps->torsoTimer = 600;	//TIMER_GESTURE;
		}
	} else if ( pm->cmd.buttons & BUTTON_PATROL ) {
		if ( pm->ps->torsoTimer == 0 ) {
			PM_StartTorsoAnim( TORSO_PATROL );
			pm->ps->torsoTimer = 600;	//TIMER_GESTURE;
		}
	} else if ( pm->cmd.buttons & BUTTON_FOLLOWME ) {
		if ( pm->ps->torsoTimer == 0 ) {
			PM_StartTorsoAnim( TORSO_FOLLOWME );
			pm->ps->torsoTimer = 600;	//TIMER_GESTURE;
		}
	} else if ( pm->cmd.buttons & BUTTON_AFFIRMATIVE ) {
		if ( pm->ps->torsoTimer == 0 ) {
			PM_StartTorsoAnim( TORSO_AFFIRMATIVE);
			pm->ps->torsoTimer = 600;	//TIMER_GESTURE;
		}
	} else if ( pm->cmd.buttons & BUTTON_NEGATIVE ) {
		if ( pm->ps->torsoTimer == 0 ) {
			PM_StartTorsoAnim( TORSO_NEGATIVE );
			pm->ps->torsoTimer = 600;	//TIMER_GESTURE;
		}
#endif
	}
}


/*
================
PM_DropTimers
================
*/
static void PM_DropTimers( void ) {
	// drop misc timing counter
	if ( pm->ps->pm_time ) {
		if ( pml.msec >= pm->ps->pm_time ) {
			pm->ps->pm_flags &= ~PMF_ALL_TIMES;
			pm->ps->pm_time = 0;
		} else {
			pm->ps->pm_time -= pml.msec;
		}
	}

	// drop animation counter
	if ( pm->ps->legsTimer > 0 ) {
		pm->ps->legsTimer -= pml.msec;
		if ( pm->ps->legsTimer < 0 ) {
			pm->ps->legsTimer = 0;
		}
	}

	if ( pm->ps->torsoTimer > 0 ) {
		pm->ps->torsoTimer -= pml.msec;
		if ( pm->ps->torsoTimer < 0 ) {
			pm->ps->torsoTimer = 0;
		}
	}
}

/*
================
PM_UpdateViewAngles

This can be used as another entry point when only the viewangles
are being updated instead of a full move
================
*/
void PM_UpdateViewAngles( playerState_t *ps, const usercmd_t *cmd ) {
	short		temp;
	int		i;

	if ( ps->pm_type == PM_INTERMISSION || ps->pm_type == PM_SPINTERMISSION) {
		return;		// no view changes at all
	}

	if ( ps->pm_type != PM_SPECTATOR && ps->stats[STAT_HEALTH] <= 0 ) {
		return;		// no view changes at all
	}

	// circularly clamp the angles with deltas
	for (i=0 ; i<3 ; i++) {
		temp = cmd->angles[i] + ps->delta_angles[i];
		if ( i == PITCH ) {
			if ( bg_pureDoom == 2 && ps->pm_type == PM_NORMAL ) {	// die Waffe zielt selbst in der Höhe, siehe DoomAim
				ps->delta_angles[i] = -cmd->angles[i];
				temp = 0;
			}
			// don't let the player look up or down more than 90 degrees
			if ( temp > 16000 ) {
				ps->delta_angles[i] = 16000 - cmd->angles[i];
				temp = 16000;
			} else if ( temp < -16000 ) {
				ps->delta_angles[i] = -16000 - cmd->angles[i];
				temp = -16000;
			}
		}
		ps->viewangles[i] = SHORT2ANGLE(temp);
	}

}


/*
================
PmoveSingle

================
*/
void trap_SnapVector( float *v );

void PmoveSingle (pmove_t *pmove) {
	pm = pmove;
	pm_era = BG_EraPhysics( pm->ps->generic1, pm->eraReal );

	// this counter lets us debug movement problems with a journal
	// by setting a conditional breakpoint fot the previous frame
	c_pmove++;

	// clear results
	pm->numtouch = 0;
	pm->watertype = 0;
	pm->waterlevel = 0;

	if ( pm->ps->stats[STAT_HEALTH] <= 0 ) {
		pm->tracemask &= ~CONTENTS_BODY;	// corpses can fly through bodies
	}

	// make sure walking button is clear if they are running, to avoid
	// proxy no-footsteps cheats
	if ( abs( pm->cmd.forwardmove ) > 64 || abs( pm->cmd.rightmove ) > 64 ) {
		pm->cmd.buttons &= ~BUTTON_WALKING;
	}

	// set the talk balloon flag
	if ( pm->cmd.buttons & BUTTON_TALK ) {
		pm->ps->eFlags |= EF_TALK;
	} else {
		pm->ps->eFlags &= ~EF_TALK;
	}

	// set the firing flag for continuous beam weapons
	if ( !(pm->ps->pm_flags & PMF_RESPAWNED) && pm->ps->pm_type != PM_INTERMISSION && pm->ps->pm_type != PM_NOCLIP
		&& ( pm->cmd.buttons & BUTTON_ATTACK ) && BG_EraShots( pm->ps, pm->ps->weapon ) ) {
		pm->ps->eFlags |= EF_FIRING;
	} else {
		pm->ps->eFlags &= ~EF_FIRING;
	}
	if ( !( pm->ps->pm_flags & PMF_RESPAWNED ) && pm->ps->pm_type == PM_NORMAL && ( pm->cmd.buttons & BUTTON_ALT )
		&& ( SCOPED( pm->ps->weapon, BG_Era( pm->ps->generic1 ) ) || !( pm->cmd.buttons & BUTTON_ATTACK ) )	// durchs Zielfernrohr wird geschossen
		&& ( pm->ps->weaponstate == WEAPON_READY || pm->ps->weaponstate == WEAPON_FIRING )
		&& BG_EraAlt( pm->ps->weapon, pm->ps->generic1 ) && BG_EraShots( pm->ps, pm->ps->weapon ) ) {
		pm->ps->eFlags |= EF_ALTFIRE;
	} else {
		pm->ps->eFlags &= ~EF_ALTFIRE;
	}

	// clear the respawned flag if attack and use are cleared
	if ( pm->ps->stats[STAT_HEALTH] > 0 && 
		!( pm->cmd.buttons & (BUTTON_ATTACK | BUTTON_USE_HOLDABLE) ) ) {
		pm->ps->pm_flags &= ~PMF_RESPAWNED;
	}

	// if talk button is down, dissallow all other input
	// this is to prevent any possible intercept proxy from
	// adding fake talk balloons
	if ( pmove->cmd.buttons & BUTTON_TALK ) {
		// keep the talk button set tho for when the cmd.serverTime > 66 msec
		// and the same cmd is used multiple times in Pmove
		pmove->cmd.buttons = BUTTON_TALK;
		pmove->cmd.forwardmove = 0;
		pmove->cmd.rightmove = 0;
		pmove->cmd.upmove = 0;
	}

	// clear all pmove local vars
	memset (&pml, 0, sizeof(pml));

	// determine the time
	pml.msec = pmove->cmd.serverTime - pm->ps->commandTime;
	if ( pml.msec < 1 ) {
		pml.msec = 1;
	} else if ( pml.msec > 200 ) {
		pml.msec = 200;
	}
	pm->ps->commandTime = pmove->cmd.serverTime;

	// save old org in case we get stuck
	VectorCopy (pm->ps->origin, pml.previous_origin);

	// save old velocity for crashlanding
	VectorCopy (pm->ps->velocity, pml.previous_velocity);

	pml.frametime = pml.msec * 0.001;
	PM_Sprint();

	// update the viewangles
	PM_UpdateViewAngles( pm->ps, &pm->cmd );

	AngleVectors (pm->ps->viewangles, pml.forward, pml.right, pml.up);

	if ( pm->cmd.upmove < 10 ) {
		// not holding jump
		pm->ps->pm_flags &= ~PMF_JUMP_HELD;
	}

	// decide if backpedaling animations should be used
	if ( pm->cmd.forwardmove < 0 ) {
		pm->ps->pm_flags |= PMF_BACKWARDS_RUN;
	} else if ( pm->cmd.forwardmove > 0 || ( pm->cmd.forwardmove == 0 && pm->cmd.rightmove ) ) {
		pm->ps->pm_flags &= ~PMF_BACKWARDS_RUN;
	}

	if ( pm->ps->pm_type >= PM_DEAD ) {
		pm->cmd.forwardmove = 0;
		pm->cmd.rightmove = 0;
		pm->cmd.upmove = 0;
	}

	if ( pm->ps->pm_type == PM_SPECTATOR ) {
		PM_CheckDuck ();
		PM_FlyMove ();
		PM_DropTimers ();
		return;
	}

	if ( pm->ps->pm_type == PM_NOCLIP ) {
		PM_NoclipMove ();
		PM_DropTimers ();
		return;
	}

	if (pm->ps->pm_type == PM_FREEZE) {
		return;		// no movement at all
	}

	if ( pm->ps->pm_type == PM_INTERMISSION || pm->ps->pm_type == PM_SPINTERMISSION) {
		return;		// no movement at all
	}

	// set watertype, and waterlevel
	PM_SetWaterLevel();
	pml.previous_waterlevel = pmove->waterlevel;

	// set mins, maxs, and viewheight
	PM_CheckDuck ();

	// set groundentity
	PM_GroundTrace();

	if ( pm->ps->pm_type == PM_DEAD ) {
		PM_DeadMove ();
	}

	PM_DropTimers();

	if ( PM_Unreal() && pm->ps->pm_type == PM_NORMAL ) {
		PM_Dodge();
	}

#ifdef MISSIONPACK
	if ( pm->ps->powerups[PW_INVULNERABILITY] ) {
		PM_InvulnerabilityMove();
	} else
#endif
	if ( pm->ps->powerups[PW_FLIGHT] ) {
		// flight powerup doesn't allow jump and has different friction
		PM_FlyMove();
	} else if (pm->ps->pm_flags & PMF_GRAPPLE_PULL) {
		PM_GrappleMove();
		// We can wiggle a bit
		PM_AirMove();
	} else if (pm->ps->pm_flags & PMF_TIME_WATERJUMP) {
		PM_WaterJumpMove();
	} else if ( PM_LadderMove() ) {
		// climbing, it has moved the player already
	} else if ( pm->waterlevel > 1 ) {
		// swimming
		PM_WaterMove();
	} else if ( pml.walking ) {
		// walking on ground
		PM_WalkMove();
	} else {
		// airborne
		PM_AirMove();
	}

	PM_Animate();

	// set groundentity, watertype, and waterlevel
	PM_GroundTrace();
	PM_SetWaterLevel();

	// weapons
	PM_Weapon();

	// torso animation
	PM_TorsoAnimation();

	// footstep events / legs animations
	PM_Footsteps();

	// entering / leaving water splashes
	PM_WaterEvents();

	// snap some parts of playerstate to save network bandwidth
	// Quadverse: Q3 rundet das Tempo hier auf ganze Zahlen. Bei festen 8 ms springt man dadurch 3 Einheiten
	// zu hoch, und Dooms Ausrollen bliebe stehen. Deshalb bleibt der genaue Wert.
}


/*
================
Pmove

Can be called by either the server or the client
================
*/
void Pmove (pmove_t *pmove) {
	int			finalTime;

	finalTime = pmove->cmd.serverTime;

	if ( finalTime < pmove->ps->commandTime ) {
		return;	// should not happen
	}

	if ( finalTime > pmove->ps->commandTime + 1000 ) {
		pmove->ps->commandTime = finalTime - 1000;
	}

	pmove->ps->pmove_framecount = (pmove->ps->pmove_framecount+1) & ((1<<PS_PMOVEFRAMECOUNTBITS)-1);

	// chop the move up if it is too long, to prevent framerate
	// dependent behavior
	while ( pmove->ps->commandTime != finalTime ) {
		int		msec;

		msec = finalTime - pmove->ps->commandTime;

		if ( pmove->pmove_fixed ) {
			if ( msec > pmove->pmove_msec ) {
				msec = pmove->pmove_msec;
			}
		}
		else {
			if ( msec > 66 ) {
				msec = 66;
			}
		}
		pmove->cmd.serverTime = pmove->ps->commandTime + msec;
		PmoveSingle( pmove );

		if ( pmove->ps->pm_flags & PMF_JUMP_HELD ) {
			pmove->cmd.upmove = 20;
		}
	}

	//PM_CheckStuck();

}

