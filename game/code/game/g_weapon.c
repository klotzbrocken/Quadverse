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
// g_weapon.c 
// perform the server side effects of a weapon firing

#include "g_local.h"

static	float	s_quadFactor;
static	vec3_t	forward, right, up;
static	vec3_t	muzzle;
static	int		s_alt;		// Zweitfeuer: 1, geladen: Schüsse + 1
static	qboolean	s_loaded;	// der Schuss nach G_Windup

#define NUM_NAILSHOTS 15

// Was sofort trifft, geht dorthin, wo das Fadenkreuz steht: aus Augenhöhe der Ära. Geschosse starten in jeder Ära auf derselben Höhe, sonst änderten sich Raketensprünge
void CalcMuzzlePointOrigin( gentity_t *ent, vec3_t origin, vec3_t localForward, vec3_t localRight, vec3_t localUp, vec3_t muzzlePoint );

static void EyeMuzzle( gentity_t *ent ) {
	CalcMuzzlePointOrigin( ent, ent->client->oldOrigin, forward, right, up, muzzle );
	if ( ent->client->ps.viewheight > 0 ) {
		muzzle[2] += ent->client->ps.viewheight - DEFAULT_VIEWHEIGHT;
	}
}

/*
================
G_BounceProjectile
================
*/
void G_BounceProjectile( vec3_t start, vec3_t impact, vec3_t dir, vec3_t endout ) {
	vec3_t v, newv;
	float dot;

	VectorSubtract( impact, start, v );
	dot = DotProduct( v, dir );
	VectorMA( v, -2*dot, dir, newv );

	VectorNormalize(newv);
	VectorMA(impact, 8192, newv, endout);
}


/*
======================================================================

GAUNTLET

======================================================================
*/

// Regel „Original“: Werte der Waffe in der Hand, NULL beim Zweitfeuer (siehe Alt) und wenn Quake 3 seine eigenen behält
static const eraOrig_t *Orig( gentity_t *ent ) {
	const eraOrig_t	*o = BG_EraOrig( ent->client->ps.weapon, ent->client->ps.generic1 );

	return o && o->min && ( !s_alt || ent->client->ps.weapon == WP_BFG ) ? o : NULL;
}

// Schaden eines Treffers: gewürfelt wie im Original, sonst der ausgewogene
static int Hurt( gentity_t *ent, int fair ) {
	const eraOrig_t	*o = Orig( ent );

	return o ? o->min + o->step * ( rand() % ( ( o->max - o->min ) / o->step + 1 ) ) : fair;
}

static int Alt( int fair, int original ) {
	return bg_arsenal == ORIGINAL ? original : fair;
}

// Bringt die �ra des Sch�tzen ans Projektil. Es beh�lt sie, auch wenn der Sch�tze inzwischen �bernommen wurde.
static void EraMissile( gentity_t *ent, gentity_t *m, int weapon ) {
	int era = BG_Era( ent->client->ps.generic1 );
	const eraOrig_t	*o = Orig( ent );

	m->s.generic1 = ent->client->ps.generic1;		// samt MARINE, daran erkennt der Client seine Rakete
	m->s.weapon = weapon;
	VectorScale( forward, BG_EraMissileSpeed( weapon, era, g_eraPhysics.integer ), m->s.pos.trDelta );
	SnapVector( m->s.pos.trDelta );
	if ( o ) {
		m->damage = Hurt( ent, 0 );
		m->splashDamage = o->splash;
		m->splashRadius = o->radius;
	}
}

// Bolzen ohne Splash: Q2-Blaster und die fliegenden N�gel aus Quake 1
qboolean CheckGauntletAttack( gentity_t *ent );

static gentity_t *EraBolt( gentity_t *ent, int weapon, int damage, int mod ) {
	gentity_t	*m = fire_plasma( ent, muzzle, forward );

	EraMissile( ent, m, weapon );
	m->damage = Hurt( ent, damage ) * s_quadFactor;
	m->splashDamage = 0;
	m->methodOfDeath = mod;
	return m;
}

// Mehrere Bolzen nebeneinander: Armbrust und Raven Staff aus Hexen II
static void EraFan( gentity_t *ent, int weapon, int count, float gap, int damage, int mod ) {
	vec3_t	middle;
	int		i;

	VectorCopy( forward, middle );
	for ( i = 0 ; i < count ; i++ ) {
		VectorMA( middle, gap * ( i - ( count - 1 ) * 0.5f ), right, forward );
		VectorNormalize( forward );
		EraBolt( ent, weapon, damage, mod );
	}
	VectorCopy( middle, forward );
}

// Cerebral Bore aus Turok 2: Das Geschoss biegt auf den Kopf des nächsten sichtbaren Gegners vor ihm ein
void G_ExplodeMissile( gentity_t *ent );
static void Bore_Think( gentity_t *m ) {
	gentity_t	*best = NULL;
	vec3_t		dir, d, head;
	float		len, speed = VectorNormalize2( m->s.pos.trDelta, dir ), bestLen = 2000;
	trace_t		tr;
	int			i;

	if ( level.time > m->timestamp ) {
		G_ExplodeMissile( m );
		return;
	}
	m->nextthink = level.time + 50;
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gentity_t	*p = &g_entities[i];

		if ( !p->inuse || !p->client || p == m->parent || p->health <= 0 || p->client->sess.sessionTeam == TEAM_SPECTATOR || Era_Friends( m->parent, p ) ) {
			continue;
		}
		VectorCopy( p->r.currentOrigin, head );
		head[2] += p->client->ps.viewheight;
		VectorSubtract( head, m->r.currentOrigin, d );
		len = VectorNormalize( d );
		if ( len >= bestLen || DotProduct( d, dir ) < 0.5f ) {
			continue;
		}
		trap_Trace( &tr, m->r.currentOrigin, NULL, NULL, head, m->s.number, MASK_SOLID );
		if ( tr.fraction < 1 ) {
			continue;
		}
		best = p;
		bestLen = len;
	}
	if ( !best ) {
		return;
	}
	VectorCopy( best->r.currentOrigin, head );
	head[2] += best->client->ps.viewheight;
	VectorSubtract( head, m->r.currentOrigin, d );
	VectorNormalize( d );
	VectorMA( dir, 0.25f, d, dir );		// höchstens 14 Grad je Schritt, wer dicht um eine Ecke geht, entkommt
	VectorNormalize( dir );
	VectorCopy( m->r.currentOrigin, m->s.pos.trBase );
	SnapVector( m->s.pos.trBase );
	m->s.pos.trTime = level.time;
	VectorScale( dir, speed, m->s.pos.trDelta );
	SnapVector( m->s.pos.trDelta );
}

// Quake 3 checks the gauntlet before the move (g_active.c). Every other era swings first and hits then.
void Weapon_Gauntlet( gentity_t *ent ) {
	int	era = BG_Era( ent->client->ps.generic1 );

	if ( BLASTER( era ) ) {
		EraBolt( ent, WP_GAUNTLET, 15, MOD_PLASMA );
	} else if ( era != ERA_Q3 ) {
		CheckGauntletAttack( ent );
	}
}

/*
===============
CheckGauntletAttack
===============
*/
qboolean CheckGauntletAttack( gentity_t *ent ) {
	trace_t		tr;
	vec3_t		end;
	gentity_t	*tent;
	gentity_t	*traceEnt;
	int			damage, era = BG_Era( ent->client->ps.generic1 );

	// set aiming directions
	AngleVectors (ent->client->ps.viewangles, forward, right, up);

	CalcMuzzlePoint ( ent, forward, right, up, muzzle );

	// Doom and Quake 1 reach 64 units from the player's middle, the muzzle is 14 in front of it
	VectorMA (muzzle, era == ERA_Q3 ? 32 : 50, forward, end);

	trap_Trace (&tr, muzzle, NULL, NULL, end, ent->s.number, MASK_SHOT);
	if ( tr.surfaceFlags & SURF_NOIMPACT ) {
		return qfalse;
	}

	if ( ent->client->noclip ) {
		return qfalse;
	}

	traceEnt = &g_entities[ tr.entityNum ];

	// send blood impact
	if ( traceEnt->takedamage && traceEnt->client ) {
		tent = G_TempEntity( tr.endpos, EV_MISSILE_HIT );
		tent->s.otherEntityNum = traceEnt->s.number;
		tent->s.eventParm = DirToByte( tr.plane.normal );
		tent->s.weapon = era == ERA_Q3 ? ent->s.weapon : WP_NONE;
		tent->s.generic1 = era;
		tent->s.frame = ent->s.weapon;	// für den Klang: Faust oder Säge
	} else if ( era != ERA_Q3 && tr.fraction < 1 ) {
		tent = G_TempEntity( tr.endpos, EV_MISSILE_MISS );
		tent->s.eventParm = DirToByte( tr.plane.normal );
		tent->s.weapon = WP_NONE;	// melee
	}

	if ( !traceEnt->takedamage) {
		return qfalse;
	}

	if (ent->client->ps.powerups[PW_QUAD] ) {
		G_AddEvent( ent, EV_POWERUP_QUAD, 0 );
		s_quadFactor = g_quadfactor.value;
	} else {
		s_quadFactor = 1;
	}
#ifdef MISSIONPACK
	if( ent->client->persistantPowerup && ent->client->persistantPowerup->item && ent->client->persistantPowerup->item->giTag == PW_DOUBLER ) {
		s_quadFactor *= 2;
	}
#endif

	damage = Hurt( ent, ent->client->ps.weapon == WP_ERA_EXTRA ? 14 : ent->client->ps.weapon == WP_ERA_FIVE ? 65 : ent->client->ps.weapon == WP_GAUNTLET ? 50 : era == ERA_UT ? 18 : 45 );	// chainsaw: many small bites
	if ( s_alt ) {
		damage = era == ERA_EF ? Alt( 100, 80 ) : era == ERA_B2 ? Alt( 100, 35 + rand() % 26 ) : era == ERA_AVP ? Alt( 100, 70 ) : ent->client->ps.weapon == WP_ERA_FOUR ? Alt( 90, 165 ) : Alt( 25, 30 );
	} else if ( era == ERA_HEXEN && ent->client->ps.weapon == WP_ERA_FOUR && ent->client->ps.ammo[WP_PLASMAGUN] >= 2 ) {	// Vorpal Sword: der Treffer zehrt vom blauen Mana
		ent->client->ps.ammo[WP_PLASMAGUN] -= 2;
		damage += 10 + rand() % 11;
	}
	damage *= s_quadFactor;
	if ( era == ERA_ET && bg_arsenal == ORIGINAL && traceEnt->client ) {	// das Messer von hinten
		vec3_t	theirs;
		AngleVectors( traceEnt->client->ps.viewangles, theirs, NULL, NULL );
		if ( DotProduct( theirs, forward ) > 0.6f ) {
			damage = 100 * s_quadFactor;
		}
	}
	G_Damage( traceEnt, ent, ent, forward, tr.endpos,
		damage, 0, MOD_GAUNTLET );

	return qtrue;
}


/*
======================================================================

MACHINEGUN

======================================================================
*/

/*
======================
SnapVectorTowards

Round a vector to integers for more efficient network
transmission, but make sure that it rounds towards a given point
rather than blindly truncating.  This prevents it from truncating 
into a wall.
======================
*/
void SnapVectorTowards( vec3_t v, vec3_t to ) {
	int		i;

	for ( i = 0 ; i < 3 ; i++ ) {
		if ( to[i] <= v[i] ) {
			v[i] = floor(v[i]);
		} else {
			v[i] = ceil(v[i]);
		}
	}
}

#ifdef MISSIONPACK
#define CHAINGUN_SPREAD		600
#define CHAINGUN_DAMAGE		7
#endif
#define MACHINEGUN_SPREAD	200
#define	MACHINEGUN_DAMAGE	7
#define	MACHINEGUN_TEAM_DAMAGE	5		// wimpier MG in teamplay

// Enemy Territory: Drehen und Schießen machen die Waffe unruhig, Stillhalten beruhigt sie. PM_AdjustAimSpreadScale
static float AimWeight( int weapon ) {
	switch ( weapon ) {
	case WP_ERA_SIDEARM:	return 0.4f;	// Luger, Colt
	case WP_MACHINEGUN:							// MP40, Thompson
	case WP_PLASMAGUN:		return 0.6f;	// FG42
	case WP_ERA_EXTRA:		return 0.9f;	// MG42
	default:				return 0;
	}
}

// Nach jedem Schritt des Spielers: Wer loslässt, beginnt eine neue Salve. before: wohin er vorher sah
void Era_Aim( gentity_t *ent, const vec3_t before, int msec ) {
	gclient_t	*c = ent->client;
	const int	era = BG_Era( c->ps.generic1 );
	float		weight = AimWeight( c->ps.weapon ), dt = msec * 0.001f, turn;

	if ( !( c->pers.cmd.buttons & ( BUTTON_ATTACK | BUTTON_ALT ) ) && era != ERA_U4 ) {	// UT2004 misst die Zeit seit dem letzten Schuss
		c->burst = 0;
	}
	if ( c->aimWeapon != c->ps.weapon ) {	// frisch gezogen: am ungenauesten
		c->aimWeapon = c->ps.weapon;
		c->aimSpread = 255;
	}
	if ( era != ERA_ET || !weight || dt <= 0 ) {
		return;
	}
	if ( c->ps.pm_flags & PMF_DUCKED ) {
		weight *= 0.5f;
	}
	turn = fabs( AngleSubtract( c->ps.viewangles[PITCH], before[PITCH] ) ) + fabs( AngleSubtract( c->ps.viewangles[YAW], before[YAW] ) );
	turn = Com_Clamp( 0, 1, ( turn / dt - 30 / weight ) / ( 120 / weight ) );
	c->aimSpread = Com_Clamp( 0, 255, c->aimSpread + dt * ( turn * 800 - 200 / weight ) );
}

// Regel „Original“: Wohin fliegt diese Kugel? Tangens mal 8192 wie DEFAULT_SHOTGUN_SPREAD. qfalse: wie in Quake 3
static qboolean EraSpread( gentity_t *ent, float *r, float *u ) {
	enum { BOX, TRIANGLE, BALL }	form = BOX;	// gleichmäßig; Summe zweier Würfel, also meist in die Mitte; Kugel, Radius gewürfelt
	gclient_t	*c = ent->client;
	const int	era = BG_Era( c->ps.generic1 ), weapon = ent->s.weapon, kind = weapon * 2 + ( s_alt != 0 );
	float		side, height = -1;
	int			n;

	if ( bg_arsenal != ORIGINAL ) {
		return qfalse;
	}
	if ( c->burstKind != kind || ( era == ERA_U4 && level.time - c->burstTime > 500 ) ) {
		c->burst = 0;
	}
	c->burstKind = kind;
	c->burstTime = level.time;
	n = c->burst++;		// so viele Schüsse gingen diesem voraus

	switch ( era ) {
	case ERA_DOOM:		// P_GunShot: nur zur Seite. Die Pistole trifft beim ersten Schuss genau, die Chaingun bei den ersten beiden
		form = TRIANGLE;
		side = n < ( weapon == WP_MACHINEGUN ? 2 : 1 ) ? 0 : 811;
		height = 0;
		break;
	case ERA_SIN:		// geschätzt
	case ERA_DX:
		if ( weapon == WP_RAILGUN ) {
			return qfalse;
		}
		side = weapon == WP_MACHINEGUN ? 300 : 100;
		break;
	case ERA_Q2:		// DEFAULT_BULLET_HSPREAD, _VSPREAD
		side = 300;
		height = 500;
		break;
	case ERA_UT:
	case ERA_U1:		// TraceFire( Accuracy ): 409,6 je Einheit
		if ( weapon == WP_RAILGUN ) {
			return qfalse;
		}
		if ( weapon == WP_MACHINEGUN ) {
			side = era == ERA_UT ? s_alt ? 0.95f : 0.2f : s_alt ? 0.8f : 0.1f;
		} else {		// Enforcer und AutoMag, quer gehalten mit jedem Schuss schlechter
			side = s_alt ? 0.4f + 0.5f * MIN( n, 6 ) : era == ERA_UT ? 0.2f : 0;
			if ( weapon == WP_ERA_FIVE ) {
				side = Com_Clamp( 0.75f, 3, side * 3 );
			}
		}
		side *= 409.6f;
		break;
	case ERA_DUKE:		// shoot(): 16 von 2048 Teilen des Kreises, 128 zvel
		side = 402;
		height = 256;
		break;
	case ERA_U4:		// XWeapons: Spread mal 8192
		form = BALL;
		if ( weapon == WP_MACHINEGUN ) {
			side = s_alt ? 246 : 655;
		} else if ( weapon == WP_ERA_SIDEARM || weapon == WP_ERA_FOUR ) {	// Assault Rifle: 0,02 mehr je Schuss, höchstens 0,12
			side = 164 * MIN( n + 1, 6 );
		} else {
			return qfalse;
		}
		break;
	case ERA_ET:		// g_weapon.c, mal Unruhe
		if ( weapon == WP_SHOTGUN ) {
			side = 250;	// Garand und K43 streuen immer gleich
			break;
		}
		if ( !AimWeight( weapon ) ) {
			return qfalse;
		}
		side = weapon == WP_ERA_SIDEARM ? 600 : weapon == WP_MACHINEGUN ? 400 : weapon == WP_PLASMAGUN ? 500 : c->ps.pm_flags & PMF_DUCKED ? 1500 : 2500;
		side *= c->ps.groundEntityNum == ENTITYNUM_NONE ? 2 : MIN( 1, c->aimSpread / 255 + 0.15f );
		c->aimSpread = MIN( 255, c->aimSpread + 3 * ( weapon == WP_MACHINEGUN ? 15 + rand() % 10 : weapon == WP_PLASMAGUN ? 100 : 20 ) );
		break;
	case ERA_EF:		// bulletspread durch bulletrange aus weapondata.tik
		if ( weapon == WP_MACHINEGUN ) {	// worldmodel-burstrifle.tik: nur nach oben und unten
			side = 0;
			height = 426;
		} else if ( weapon == WP_ERA_SIDEARM || weapon == WP_ERA_FOUR ) {
			side = weapon == WP_ERA_FOUR ? 108 : 164;
		} else {
			return qfalse;
		}
		break;
	case ERA_BLOOD:		// Tommy Gun: Random3( 1200 ), Random3( 400 )
		if ( weapon != WP_MACHINEGUN ) {
			return qfalse;
		}
		form = TRIANGLE;
		side = 600;
		height = 200;
		break;
	case ERA_HL:		// VECTOR_CONE_6DEGREES im Mehrspieler, .357 mit 1 Grad, Glock 0,01 und 0,1
		if ( weapon == WP_RAILGUN ) {
			return qfalse;
		}
		form = TRIANGLE;
		side = weapon == WP_MACHINEGUN ? 429 : weapon == WP_ERA_EXTRA ? 72 : s_alt ? 819 : 82;
		break;
	default:			// Quake 3. Turok 2 und Blood II: kein Beleg, geschätzt wie Quake 3
		return qfalse;
	}
	if ( height < 0 ) {
		height = side;
	}
	if ( form == BALL ) {
		const float	z = crandom(), turn = random() * M_PI * 2, far = random();

		*r = side * far * sqrt( 1 - z * z ) * cos( turn );
		*u = side * far * z;
	} else if ( form == TRIANGLE ) {
		*r = side * ( random() - random() );
		*u = height * ( random() - random() );
	} else {
		*r = side * crandom();
		*u = height * crandom();
	}
	return qtrue;
}

void Bullet_Fire (gentity_t *ent, float spread, int damage, int mod ) {
	trace_t		tr;
	vec3_t		end;
#ifdef MISSIONPACK
	vec3_t		impactpoint, bouncedir;
#endif
	float		r;
	float		u;
	gentity_t	*tent;
	gentity_t	*traceEnt;
	int			i, passent;

	EyeMuzzle( ent );
	damage = Hurt( ent, damage ) * s_quadFactor;

	if ( !EraSpread( ent, &r, &u ) ) {
		r = random() * M_PI * 2.0f;
		u = sin(r) * crandom() * spread;
		r = cos(r) * crandom() * spread;
	}
	VectorMA (muzzle, 8192*16, forward, end);
	VectorMA (end, r * 16, right, end);
	VectorMA (end, u * 16, up, end);

	passent = ent->s.number;
	for (i = 0; i < 10; i++) {

		trap_Trace (&tr, muzzle, NULL, NULL, end, passent, MASK_SHOT);
		if ( tr.surfaceFlags & SURF_NOIMPACT ) {	// into the sky: no impact, but the tracer is still drawn
			SnapVectorTowards( tr.endpos, muzzle );
			tent = G_TempEntity( tr.endpos, EV_BULLET_HIT_WALL );
			tent->s.eventParm = 255;
			tent->s.otherEntityNum = ent->s.number;
			return;
		}

		traceEnt = &g_entities[ tr.entityNum ];

		// snap the endpos to integers, but nudged towards the line
		SnapVectorTowards( tr.endpos, muzzle );

		// send bullet impact
		if ( traceEnt->takedamage && traceEnt->client ) {
			tent = G_TempEntity( tr.endpos, EV_BULLET_HIT_FLESH );
			tent->s.eventParm = traceEnt->s.number;
			if( LogAccuracyHit( traceEnt, ent ) ) {
				COUNT_HITS( ent->client, ent, 1 );
			}
		} else {
			tent = G_TempEntity( tr.endpos, EV_BULLET_HIT_WALL );
			tent->s.eventParm = DirToByte( tr.plane.normal );
		}
		tent->s.otherEntityNum = ent->s.number;

		if ( traceEnt->takedamage) {
			// Kopfschuss des Scharfschützengewehrs, nur mit den Werten der Originale: sonst wäre es die stärkste Waffe von allen
			if ( mod == MOD_RAILGUN && ( bg_arsenal == ORIGINAL ? UNREAL( BG_Era( ent->client->ps.generic1 ) ) || BG_Era( ent->client->ps.generic1 ) == ERA_ET : g_eraPhysics.integer ) && traceEnt->client && tr.endpos[2] > traceEnt->r.currentOrigin[2] + 24 ) {
				damage = ( BG_Era( ent->client->ps.generic1 ) == ERA_ET || BG_Era( ent->client->ps.generic1 ) == ERA_U1 ? 100 : Alt( 100, BG_Era( ent->client->ps.generic1 ) == ERA_U4 ? 120 : 150 ) ) * s_quadFactor;
				level.headShot = qtrue;
			} else if ( bg_arsenal == ORIGINAL && BG_Era( ent->client->ps.generic1 ) == ERA_ET && traceEnt->client && tr.endpos[2] > traceEnt->r.currentOrigin[2] + 24 ) {
				damage = MAX( 50 * s_quadFactor, damage * 2 );	// jede Kugel, G_DamageHead
			}
#ifdef MISSIONPACK
			if ( traceEnt->client && traceEnt->client->invulnerabilityTime > level.time ) {
				if (G_InvulnerabilityEffect( traceEnt, forward, tr.endpos, impactpoint, bouncedir )) {
					G_BounceProjectile( muzzle, impactpoint, bouncedir, end );
					VectorCopy( impactpoint, muzzle );
					// the player can hit him/herself with the bounced rail
					passent = ENTITYNUM_NONE;
				}
				else {
					VectorCopy( tr.endpos, muzzle );
					passent = traceEnt->s.number;
				}
				continue;
			}
			else {
#endif
				G_Damage( traceEnt, ent, ent, forward, tr.endpos,
					damage, 0, mod);
				level.headShot = qfalse;
#ifdef MISSIONPACK
			}
#endif
		}
		break;
	}
}


/*
======================================================================

BFG

======================================================================
*/

static gentity_t *BFG_Fire ( gentity_t *ent ) {
	gentity_t	*m;

	m = fire_bfg (ent, muzzle, forward);
	EraMissile( ent, m, WP_BFG );
	if ( !Orig( ent ) && BG_EraFireTime( WP_BFG, BG_Era( ent->client->ps.generic1 ), 0 ) > 200 ) {	// one big ball instead of a stream, see also Era_Bfg
		m->damage = 200;
		m->splashDamage = 150;
		m->splashRadius = MESH( BG_Era( ent->client->ps.generic1 ) ) ? 300 : 200;	// Redeemer, Nuke
	}
	if ( BG_Era( ent->client->ps.generic1 ) == ERA_ET ) {	// Mörser: im Bogen
		m->s.pos.trType = TR_GRAVITY;
		m->s.pos.trDelta[2] += 200;
	}
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
	return m;
}


/*
======================================================================

SHOTGUN

======================================================================
*/

// DEFAULT_SHOTGUN_SPREAD and DEFAULT_SHOTGUN_COUNT	are in bg_public.h, because
// client predicts same spreads
#define	DEFAULT_SHOTGUN_DAMAGE	10

qboolean ShotgunPellet( vec3_t start, vec3_t end, gentity_t *ent ) {
	trace_t		tr;
	int			damage, i, passent;
	gentity_t	*traceEnt;
#ifdef MISSIONPACK
	vec3_t		impactpoint, bouncedir;
#endif
	vec3_t		tr_start, tr_end;
	qboolean	hitClient = qfalse;

	passent = ent->s.number;
	VectorCopy( start, tr_start );
	VectorCopy( end, tr_end );
	for (i = 0; i < 10; i++) {
		trap_Trace (&tr, tr_start, NULL, NULL, tr_end, passent, MASK_SHOT);
		traceEnt = &g_entities[ tr.entityNum ];

		// send bullet impact
		if (  tr.surfaceFlags & SURF_NOIMPACT ) {
			return qfalse;
		}

		if ( traceEnt->takedamage) {
			damage = Hurt( ent, ent->s.weapon == WP_ERA_SHOTGUN ? 8 : BG_Era( ent->client->ps.generic1 ) == ERA_DOOM && g_doomSSG.integer ? 16 : DEFAULT_SHOTGUN_DAMAGE ) * s_quadFactor;
#ifdef MISSIONPACK
			if ( traceEnt->client && traceEnt->client->invulnerabilityTime > level.time ) {
				if (G_InvulnerabilityEffect( traceEnt, forward, tr.endpos, impactpoint, bouncedir )) {
					G_BounceProjectile( tr_start, impactpoint, bouncedir, tr_end );
					VectorCopy( impactpoint, tr_start );
					// the player can hit him/herself with the bounced rail
					passent = ENTITYNUM_NONE;
				}
				else {
					VectorCopy( tr.endpos, tr_start );
					passent = traceEnt->s.number;
				}
				continue;
			}
#endif
			if( LogAccuracyHit( traceEnt, ent ) ) {
				hitClient = qtrue;
			}
			G_Damage( traceEnt, ent, ent, forward, tr.endpos, damage, 0, MOD_SHOTGUN);
			return hitClient;
		}
		if ( ent->s.weapon == WP_ERA_FOUR && passent != ENTITYNUM_NONE && tr.fraction < 1 ) {	// Shredder: Jedes Korn prallt einmal ab
			vec3_t	dir;

			VectorSubtract( tr_end, tr_start, dir );
			VectorNormalize( dir );
			VectorMA( dir, -2 * DotProduct( dir, tr.plane.normal ), tr.plane.normal, dir );
			VectorAdd( tr.endpos, tr.plane.normal, tr_start );
			VectorMA( tr_start, 1500, dir, tr_end );
			passent = ENTITYNUM_NONE;
			continue;
		}
		return qfalse;
	}
	return qfalse;
}

// this should match CG_ShotgunPattern
void ShotgunPattern( vec3_t origin, vec3_t origin2, int seed, gentity_t *ent ) {
	int			i;
	float		r, u, spreadR, spreadU;
	vec3_t		end;
	vec3_t		localForward, localRight, localUp;
	qboolean	hitClient = qfalse;

	BG_EraShotgunSpread( ent->s.weapon, ent->client->ps.generic1, g_eraPhysics.integer, &spreadR, &spreadU );

	// derive the right and up vectors from the forward vector, because
	// the client won't have any other information
	VectorNormalize2( origin2, localForward );
	BG_ShotgunAxis( localForward, localRight, localUp );

	// generate the "random" spread pattern
	for ( i = 0 ; i < BG_EraPellets( ent->s.weapon, ent->client->ps.generic1 ) ; i++ ) {
		r = BG_EraScatter( ent->client->ps.generic1, &seed ) * spreadR * 16;
		u = BG_EraScatter( ent->client->ps.generic1, &seed ) * spreadU * 16;
		VectorMA( origin, 8192 * 16, localForward, end);
		VectorMA (end, r, localRight, end);
		VectorMA (end, u, localUp, end);
		if( ShotgunPellet( origin, end, ent ) && !hitClient ) {
			hitClient = qtrue;
			COUNT_HITS( ent->client, ent, 1 );
		}
	}
}


void weapon_supershotgun_fire (gentity_t *ent) {
	gentity_t		*tent;

	// send shotgun blast
	EyeMuzzle( ent );
	tent = G_TempEntity( muzzle, EV_SHOTGUN );
	VectorScale( forward, 4096, tent->s.origin2 );
	SnapVector( tent->s.origin2 );
	tent->s.eventParm = rand() & 255;		// seed for spread pattern
	tent->s.otherEntityNum = ent->s.number;
	tent->s.generic1 = ent->client->ps.generic1;
	tent->s.weapon = ent->s.weapon;

	ShotgunPattern( tent->s.pos.trBase, tent->s.origin2, tent->s.eventParm, ent );
}


/*
======================================================================

GRENADE LAUNCHER

======================================================================
*/

static gentity_t *weapon_grenadelauncher_fire (gentity_t *ent) {
	gentity_t	*m;

	qboolean	rifle = BG_Era( ent->client->ps.generic1 ) == ERA_ET && ent->client->ps.weapon == WP_ERA_SHOTGUN;	// Gewehrgranate

	// extra vertical velocity
	forward[2] += rifle ? 0.05f : 0.2f;
	VectorNormalize( forward );

	m = fire_grenade (ent, muzzle, forward);
	EraMissile( ent, m, WP_GRENADE_LAUNCHER );
	if ( rifle ) {
		VectorScale( forward, BG_EraMissileSpeed( WP_ERA_SHOTGUN, ERA_ET, g_eraPhysics.integer ), m->s.pos.trDelta );
		SnapVector( m->s.pos.trDelta );
		m->s.frame = ERA_SHELL;
	}
	if ( BG_Era( ent->client->ps.generic1 ) == ERA_B2 ) {	// Howitzer: explodiert beim Aufprall
		m->s.eFlags &= ~EF_BOUNCE_HALF;
	}
	if ( bg_arsenal == ORIGINAL && ( BG_Era( ent->client->ps.generic1 ) == ERA_ET || BG_Era( ent->client->ps.generic1 ) == ERA_HL ) ) {
		m->nextthink = level.time + ( BG_Era( ent->client->ps.generic1 ) == ERA_HL ? 3000 : 4000 );
	}
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
	return m;
}

/*
======================================================================

ROCKET

======================================================================
*/

static gentity_t *Weapon_RocketLauncher_Fire (gentity_t *ent) {
	gentity_t	*m;

	m = fire_rocket (ent, muzzle, forward);
	EraMissile( ent, m, WP_ROCKET_LAUNCHER );
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;
	return m;

//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}


/*
======================================================================

PLASMA GUN

======================================================================
*/

void Weapon_Plasmagun_Fire (gentity_t *ent) {
	gentity_t	*m;

	m = fire_plasma (ent, muzzle, forward);
	EraMissile( ent, m, WP_PLASMAGUN );
	if ( bg_arsenal == ORIGINAL && BG_Era( ent->client->ps.generic1 ) == ERA_HL ) {	// Hornissen finden ihr Ziel
		m->timestamp = level.time + 5000;
		m->think = Bore_Think;
		m->nextthink = level.time + 100;
	}
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}

/*
======================================================================

RAILGUN

======================================================================
*/


/*
=================
weapon_railgun_fire
=================
*/
#define	MAX_RAIL_HITS	4

// Shock Combo: Trifft der Strahl die eigene Shock-Kugel, endet er dort und sie explodiert.
void G_ExplodeMissile( gentity_t *ent );
static gentity_t *combo;
static void ShockCombo( gentity_t *ent, vec3_t end ) {
	trace_t	tr;
	float	best;
	int		i;

	combo = NULL;
	trap_Trace( &tr, muzzle, NULL, NULL, end, ent->s.number, MASK_SOLID );
	best = Distance( muzzle, tr.endpos );
	for ( i = level.maxclients ; i < level.num_entities ; i++ ) {
		gentity_t	*b = &g_entities[i];
		vec3_t		d, p;
		float		vor;

		if ( !b->inuse || b->s.eType != ET_MISSILE || b->s.weapon != WP_ERA_EXTRA || b->parent != ent ) {
			continue;
		}
		VectorSubtract( b->r.currentOrigin, muzzle, d );
		vor = DotProduct( d, forward );
		VectorMA( muzzle, vor, forward, p );
		if ( vor > 0 && vor < best && Distance( p, b->r.currentOrigin ) < 18 ) {
			best = vor;
			combo = b;
			VectorCopy( p, end );
		}
	}
	if ( combo ) {
		combo->count = WP_ROCKET_LAUNCHER;
		combo->s.EF_LOOK = COMBO_LOOK;
		combo->splashDamage = Alt( 150, BG_Era( ent->client->ps.generic1 ) == ERA_U4 ? 200 : 247 ) * s_quadFactor;
		combo->splashRadius = 200;
	}
}
void weapon_railgun_fire (gentity_t *ent) {
	vec3_t		end;
#ifdef MISSIONPACK
	vec3_t impactpoint, bouncedir;
#endif
	trace_t		trace;
	gentity_t	*tent;
	gentity_t	*traceEnt;
	int			damage;
	int			i;
	int			hits;
	qboolean	beam = BG_Era( ent->client->ps.generic1 ) == ERA_EF;	// Kompressionsgewehr, Arc Launcher und I-Mod: endet am ersten Treffer
	int			unlinked;
	int			passent;
	gentity_t	*unlinkedEntities[MAX_RAIL_HITS];

	EyeMuzzle( ent );
	combo = NULL;
	damage = ( s_alt ? BG_Era( ent->client->ps.generic1 ) == ERA_HL ? 40 * MAX( 1, s_alt - 1 ) : Alt( 75, 60 ) : Hurt( ent, beam ? ent->s.weapon == WP_PLASMAGUN ? 32 : ent->s.weapon == WP_ERA_SHOTGUN ? 12 : 40 : ent->s.weapon == WP_ERA_EXTRA ? 40 : 100 ) ) * s_quadFactor;	// UT shock rifle

	VectorMA (muzzle, 8192, forward, end);
	if ( ent->s.weapon == WP_ERA_EXTRA && !beam ) {
		ShockCombo( ent, end );
	}

	// trace only against the solids, so the railgun will go through people
	unlinked = 0;
	hits = 0;
	passent = ent->s.number;
	do {
		trap_Trace (&trace, muzzle, NULL, NULL, end, passent, MASK_SHOT );
		if ( trace.entityNum >= ENTITYNUM_MAX_NORMAL ) {
			break;
		}
		traceEnt = &g_entities[ trace.entityNum ];
		if ( traceEnt->takedamage ) {
#ifdef MISSIONPACK
			if ( traceEnt->client && traceEnt->client->invulnerabilityTime > level.time ) {
				if ( G_InvulnerabilityEffect( traceEnt, forward, trace.endpos, impactpoint, bouncedir ) ) {
					G_BounceProjectile( muzzle, impactpoint, bouncedir, end );
					// snap the endpos to integers to save net bandwidth, but nudged towards the line
					SnapVectorTowards( trace.endpos, muzzle );
					// send railgun beam effect
					tent = G_TempEntity( trace.endpos, EV_RAILTRAIL );
					// set player number for custom colors on the railtrail
					tent->s.clientNum = ent->s.clientNum;
					VectorCopy( muzzle, tent->s.origin2 );
					// move origin a bit to come closer to the drawn gun muzzle
					VectorMA( tent->s.origin2, 4, right, tent->s.origin2 );
					VectorMA( tent->s.origin2, -1, up, tent->s.origin2 );
					tent->s.eventParm = 255;	// don't make the explosion at the end
					//
					VectorCopy( impactpoint, muzzle );
					// the player can hit him/herself with the bounced rail
					passent = ENTITYNUM_NONE;
				}
			}
			else {
				if( LogAccuracyHit( traceEnt, ent ) ) {
					hits++;
				}
				G_Damage (traceEnt, ent, ent, forward, trace.endpos, damage, 0, MOD_RAILGUN);
			}
#else
				if( LogAccuracyHit( traceEnt, ent ) ) {
					hits++;
				}
				level.headShot = bg_arsenal == ORIGINAL && ent->s.weapon == WP_RAILGUN && BG_Era( ent->client->ps.generic1 ) == ERA_U4
					&& traceEnt->client && trace.endpos[2] > traceEnt->r.currentOrigin[2] + 24;
				G_Damage (traceEnt, ent, ent, forward, trace.endpos, level.headShot ? 2 * damage : damage, 0, beam ? MOD_PLASMA : MOD_RAILGUN);
				level.headShot = qfalse;
#endif
		}
		if ( beam || ( trace.contents & CONTENTS_SOLID ) ) {
			break;		// we hit something solid enough to stop the beam
		}
		// unlink this entity, so the next trace will go past it
		trap_UnlinkEntity( traceEnt );
		unlinkedEntities[unlinked] = traceEnt;
		unlinked++;
	} while ( unlinked < MAX_RAIL_HITS );

	// link back in any entities we unlinked
	for ( i = 0 ; i < unlinked ; i++ ) {
		trap_LinkEntity( unlinkedEntities[i] );
	}

	// the final trace endpos will be the terminal point of the rail trail

	// snap the endpos to integers to save net bandwidth, but nudged towards the line
	SnapVectorTowards( trace.endpos, muzzle );

	// send railgun beam effect
	tent = G_TempEntity( trace.endpos, EV_RAILTRAIL );
	tent->r.svFlags |= SVF_BROADCAST;	// ein Fehlschuss endet oft im Himmel, wo niemand hinsieht: Dann fehlte der ganze Strahl

	// set player number for custom colors on the railtrail
	tent->s.clientNum = ent->s.clientNum;
	tent->s.weapon = ent->s.weapon;
	tent->s.generic1 = ent->client->ps.generic1;

	VectorCopy( muzzle, tent->s.origin2 );
	// move origin a bit to come closer to the drawn gun muzzle
	VectorMA( tent->s.origin2, 4, right, tent->s.origin2 );
	VectorMA( tent->s.origin2, -1, up, tent->s.origin2 );

	// no explosion at end if SURF_NOIMPACT, but still make the trail
	if ( trace.surfaceFlags & SURF_NOIMPACT ) {
		tent->s.eventParm = 255;	// don't make the explosion at the end
	} else {
		tent->s.eventParm = DirToByte( trace.plane.normal );
	}
	tent->s.clientNum = ent->s.clientNum;
	if ( combo ) {
		G_ExplodeMissile( combo );
	}

	// give the shooter a reward sound if they have made two railgun hits in a row
	if ( beam ) {
		COUNT_HITS( ent->client, ent, hits );
	} else if ( hits == 0 ) {
		// complete miss
		ent->client->accurateCount = 0;
	} else {
		// check for "impressive" reward sound
		ent->client->accurateCount += hits;
		if ( ent->client->accurateCount >= 2 ) {
			ent->client->accurateCount -= 2;
			ent->client->ps.persistant[PERS_IMPRESSIVE_COUNT]++;
			// add the sprite over the player's head
			ent->client->ps.eFlags &= ~(EF_AWARD_IMPRESSIVE | EF_AWARD_EXCELLENT | EF_AWARD_GAUNTLET | EF_AWARD_ASSIST | EF_AWARD_DEFEND | EF_AWARD_CAP );
			ent->client->ps.eFlags |= EF_AWARD_IMPRESSIVE;
			ent->client->rewardTime = level.time + REWARD_SPRITE_TIME;
		}
		COUNT_HITS( ent->client, ent, 1 );
	}

}


/*
======================================================================

GRAPPLING HOOK

======================================================================
*/

void Weapon_GrapplingHook_Fire (gentity_t *ent)
{
	if (!ent->client->fireHeld && !ent->client->hook)
		fire_grapple (ent, muzzle, forward);

	ent->client->fireHeld = qtrue;
}

void Weapon_HookFree (gentity_t *ent)
{
	playerState_t	*ps = &ent->parent->client->ps;

	ent->parent->client->hook = NULL;
	if ( ps->pm_flags & PMF_GRAPPLE_PULL ) {	// Ausweichen, Ausdauer und Sprungpausen der Ären stehen im selben Feld
		VectorCopy( ent->parent->client->toolSaved, ps->grapplePoint );
	}
	ps->pm_flags &= ~PMF_GRAPPLE_PULL;
	G_FreeEntity( ent );
}

void Weapon_HookThink (gentity_t *ent)
{
	if ( ent->enemy && ( !ent->enemy->inuse || ent->enemy->health <= 0 ) ) {	// der Gefangene ist tot
		Weapon_HookFree( ent );
		return;
	}
	ent->nextthink = level.time + FRAMETIME;
	if (ent->enemy) {
		vec3_t v, oldorigin;

		VectorCopy(ent->r.currentOrigin, oldorigin);
		v[0] = ent->enemy->r.currentOrigin[0] + (ent->enemy->r.mins[0] + ent->enemy->r.maxs[0]) * 0.5;
		v[1] = ent->enemy->r.currentOrigin[1] + (ent->enemy->r.mins[1] + ent->enemy->r.maxs[1]) * 0.5;
		v[2] = ent->enemy->r.currentOrigin[2] + (ent->enemy->r.mins[2] + ent->enemy->r.maxs[2]) * 0.5;
		SnapVectorTowards( v, oldorigin );	// save net bandwidth

		G_SetOrigin( ent, v );
	}

	VectorCopy( ent->r.currentOrigin, ent->parent->client->ps.grapplePoint);
}

/*
======================================================================

LIGHTNING GUN

======================================================================
*/

void Weapon_LightningFire( gentity_t *ent ) {
	trace_t		tr;
	vec3_t		end;
#ifdef MISSIONPACK
	vec3_t impactpoint, bouncedir;
#endif
	gentity_t	*traceEnt, *tent;
	int			damage, i, passent;

	EyeMuzzle( ent );
	damage = ( s_alt ? BG_Era( ent->client->ps.generic1 ) == ERA_EF ? Alt( 12, 3 ) : Alt( 16, BG_Era( ent->client->ps.generic1 ) == ERA_U4 ? 8 : 11 ) : Hurt( ent, 8 ) ) * s_quadFactor;		// the beam of the Pulse and Link Gun hurts every 100 ms

	passent = ent->s.number;
	for (i = 0; i < 10; i++) {
		VectorMA( muzzle, FLAMES( BG_Era( ent->client->ps.generic1 ) ) ? FLAME_RANGE : LIGHTNING_RANGE, forward, end );

		trap_Trace( &tr, muzzle, NULL, NULL, end, passent, MASK_SHOT );

#ifdef MISSIONPACK
		// if not the first trace (the lightning bounced of an invulnerability sphere)
		if (i) {
			// add bounced off lightning bolt temp entity
			// the first lightning bolt is a cgame only visual
			//
			tent = G_TempEntity( muzzle, EV_LIGHTNINGBOLT );
			VectorCopy( tr.endpos, end );
			SnapVector( end );
			VectorCopy( end, tent->s.origin2 );
		}
#endif
		if ( tr.entityNum == ENTITYNUM_NONE ) {
			return;
		}

		traceEnt = &g_entities[ tr.entityNum ];

		if ( traceEnt->takedamage) {
#ifdef MISSIONPACK
			if ( traceEnt->client && traceEnt->client->invulnerabilityTime > level.time ) {
				if (G_InvulnerabilityEffect( traceEnt, forward, tr.endpos, impactpoint, bouncedir )) {
					G_BounceProjectile( muzzle, impactpoint, bouncedir, end );
					VectorCopy( impactpoint, muzzle );
					VectorSubtract( end, impactpoint, forward );
					VectorNormalize(forward);
					// the player can hit him/herself with the bounced lightning
					passent = ENTITYNUM_NONE;
				}
				else {
					VectorCopy( tr.endpos, muzzle );
					passent = traceEnt->s.number;
				}
				continue;
			}
#endif
			if( LogAccuracyHit( traceEnt, ent ) ) {
				COUNT_HITS( ent->client, ent, 1 );
			}
			G_Damage( traceEnt, ent, ent, forward, tr.endpos, damage, 0, MOD_LIGHTNING);
		}

		if ( traceEnt->takedamage && traceEnt->client ) {
			tent = G_TempEntity( tr.endpos, EV_MISSILE_HIT );
			tent->s.otherEntityNum = traceEnt->s.number;
			tent->s.eventParm = DirToByte( tr.plane.normal );
			tent->s.weapon = ent->s.weapon;
		} else if ( !( tr.surfaceFlags & SURF_NOIMPACT ) ) {
			tent = G_TempEntity( tr.endpos, EV_MISSILE_MISS );
			tent->s.eventParm = DirToByte( tr.plane.normal );
			tent->s.weapon = ent->s.weapon;		// without it other eras hear an axe
		}

		break;
	}
}

#ifdef MISSIONPACK
/*
======================================================================

NAILGUN

======================================================================
*/

void Weapon_Nailgun_Fire (gentity_t *ent) {
	gentity_t	*m;
	int			count;

	for( count = 0; count < NUM_NAILSHOTS; count++ ) {
		m = fire_nail (ent, muzzle, forward, right, up );
		m->damage *= s_quadFactor;
		m->splashDamage *= s_quadFactor;
	}

//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}


/*
======================================================================

PROXIMITY MINE LAUNCHER

======================================================================
*/

void weapon_proxlauncher_fire (gentity_t *ent) {
	gentity_t	*m;

	// extra vertical velocity
	forward[2] += 0.2f;
	VectorNormalize( forward );

	m = fire_prox (ent, muzzle, forward);
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}

#endif

//======================================================================


/*
===============
LogAccuracyHit
===============
*/
qboolean LogAccuracyHit( gentity_t *target, gentity_t *attacker ) {
	if( !target->takedamage ) {
		return qfalse;
	}

	if ( target == attacker ) {
		return qfalse;
	}

	if( !target->client ) {
		return qfalse;
	}

	if( !attacker->client ) {
		return qfalse;
	}

	if( target->client->ps.stats[STAT_HEALTH] <= 0 ) {
		return qfalse;
	}

	if ( OnSameTeam( target, attacker ) ) {
		return qfalse;
	}

	return qtrue;
}


/*
===============
CalcMuzzlePoint

set muzzle location relative to pivoting eye
===============
*/
void CalcMuzzlePoint ( gentity_t *ent, vec3_t localForward, vec3_t localRight, vec3_t localUp, vec3_t muzzlePoint ) {
	VectorCopy( ent->s.pos.trBase, muzzlePoint );
	muzzlePoint[2] += DEFAULT_VIEWHEIGHT;
	VectorMA( muzzlePoint, 14, localForward, muzzlePoint );
	// snap to integer coordinates for more efficient network bandwidth usage
	SnapVector( muzzlePoint );
}

/*
===============
CalcMuzzlePointOrigin

set muzzle location relative to pivoting eye
===============
*/
void CalcMuzzlePointOrigin ( gentity_t *ent, vec3_t origin, vec3_t localForward, vec3_t localRight, vec3_t localUp, vec3_t muzzlePoint ) {
	VectorCopy( ent->s.pos.trBase, muzzlePoint );
	muzzlePoint[2] += DEFAULT_VIEWHEIGHT;
	VectorMA( muzzlePoint, 14, localForward, muzzlePoint );
	// snap to integer coordinates for more efficient network bandwidth usage
	SnapVector( muzzlePoint );
}



/*
===============
DoomAim

Vertikale Zielhilfe wie in Doom: nur nach oben und unten, nie zur Seite.
===============
*/
static void DoomAim( gentity_t *ent ) {
	int			i;
	const qboolean	strict = bg_pureDoom == 2;
	float		range = strict ? 1024 : 8192, best = range, maxPitch = strict ? 32 : g_eraPhysics.integer ? 10 : 5, yaw = 0;	// P_AimLineAttack: Steigung bis 100/160
	vec3_t		flat, target, angles;
	trace_t		tr;

	VectorSet( flat, forward[0], forward[1], 0 );
	if ( VectorNormalize( flat ) < 0.1 ) {
		return;
	}
again:
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gentity_t	*t = &g_entities[i];
		vec3_t		d, a;
		float		dist;

		if ( t == ent || !t->inuse || !t->client || !t->takedamage || t->health <= 0 || Era_Friends( ent, t ) ) {
			continue;
		}
		VectorSubtract( t->r.currentOrigin, muzzle, d );
		dist = d[0] * flat[0] + d[1] * flat[1];
		if ( dist < 16 || dist > best || fabs( d[0] * flat[1] - d[1] * flat[0] ) > 15 ) {
			continue;
		}
		vectoangles( d, a );
		if ( fabs( AngleSubtract( a[PITCH], ent->client->ps.viewangles[PITCH] ) ) > maxPitch ) {
			continue;
		}
		trap_Trace( &tr, muzzle, NULL, NULL, t->r.currentOrigin, ent->s.number, MASK_SHOT );
		if ( tr.entityNum != t->s.number ) {
			continue;
		}
		best = dist;
		VectorCopy( a, target );
	}
	if ( strict && best == range && yaw > -5 ) {	// dann links, dann rechts daneben, 1 << 26
		yaw = yaw ? -5.625f : 5.625f;
		VectorSet( angles, 0, ent->client->ps.viewangles[YAW] + yaw, 0 );
		AngleVectors( angles, flat, NULL, NULL );
		goto again;
	}
	if ( best < range ) {
		VectorCopy( ent->client->ps.viewangles, angles );
		angles[PITCH] = target[PITCH];
		if ( ent->s.weapon == WP_ROCKET_LAUNCHER || ent->s.weapon == WP_PLASMAGUN || ent->s.weapon == WP_BFG ) {	// nur Geschosse fliegen auch zur Seite
			angles[YAW] += yaw;
		}
		AngleVectors( angles, forward, right, up );
	}
}

/*
======================================================================

Zweitfeuer von Unreal Tournament und UT2004. Die Werte sind so gewählt, dass es nicht mehr Schaden je Sekunde macht als das erste.

======================================================================
*/

// Fliegt im Bogen und explodiert wie eine Rakete: Flak-Schale, Granaten
static gentity_t *Shell( gentity_t *ent, vec3_t dir, float speed, int damage, int radius, qboolean bounce ) {
	vec3_t		d;
	gentity_t	*m;

	VectorCopy( dir, d );
	d[2] += 0.2f;
	m = fire_grenade( ent, muzzle, d );
	m->s.generic1 = BG_Era( ent->client->ps.generic1 );
	m->s.frame = ERA_SHELL;
	m->count = WP_ROCKET_LAUNCHER;
	if ( !bounce ) {
		m->s.eFlags &= ~EF_BOUNCE_HALF;
	}
	m->damage = m->splashDamage = damage * s_quadFactor;
	m->splashRadius = radius;
	VectorScale( d, speed, m->s.pos.trDelta );
	SnapVector( m->s.pos.trDelta );
	return m;
}

// Der Redeemer und der Torpedo des Quantum Burst folgen dem Fadenkreuz ihres Schützen.
// shortcut: gelenkt wird aus den eigenen Augen, das Original schaut aus der Rakete. Kamera einbauen, falls das fehlt.
static void Guide( gentity_t *m ) {
	gentity_t	*ent = m->parent;
	vec3_t		start, end, dir, want;
	trace_t		tr;
	float		speed = VectorLength( m->s.pos.trDelta );

	m->nextthink = level.time + 50;
	if ( level.time > m->timestamp ) {
		G_ExplodeMissile( m );
		return;
	}
	if ( !ent->inuse || !ent->client || ent->health <= 0 || !( ent->client->buttons & BUTTON_ALT ) || ent->client->ps.weapon != m->s.weapon || BG_Era( ent->client->ps.generic1 ) != m->s.generic1 ) {
		return;		// losgelassen: fliegt geradeaus weiter
	}
	VectorCopy( ent->client->ps.origin, start );
	start[2] += ent->client->ps.viewheight;
	AngleVectors( ent->client->ps.viewangles, dir, NULL, NULL );
	VectorMA( start, 8192, dir, end );
	trap_Trace( &tr, start, NULL, NULL, end, ent->s.number, MASK_SHOT );
	VectorSubtract( tr.endpos, m->r.currentOrigin, want );
	VectorNormalize( want );
	VectorNormalize2( m->s.pos.trDelta, dir );
	VectorMA( dir, 0.25f, want, dir );
	VectorNormalize( dir );
	VectorCopy( m->r.currentOrigin, m->s.pos.trBase );
	m->s.pos.trTime = level.time;
	VectorScale( dir, speed, m->s.pos.trDelta );
	SnapVector( m->s.pos.trDelta );
}

// Zweitfeuer aus Elite Force II, Längen mal 0,65
static void FireAltEF( gentity_t *ent ) {
	static const struct { short look, speed, damage[2], splash[2], radius[2]; } ball[WP_NUM_WEAPONS] = {	// fair, Original
		[WP_SHOTGUN] = { 1, 1300, { 60, 75 }, { 50, 75 }, { 100, 98 } },
		[WP_PLASMAGUN] = { 2, 877, { 35, 35 }, { 40, 45 }, { 120, 146 } },
		[WP_ERA_SIDEARM] = { 3, 1950, { 40, 40 } },
		[WP_ERA_SHOTGUN] = { 4, 1625, { 0, 0 }, { 100, 150 }, { 180, 292 } } };
	gentity_t	*m;
	int			i = bg_arsenal == ORIGINAL;

	switch ( ent->s.weapon ) {
	case WP_ERA_FOUR: {		// Romulan Disruptor, bis zu viermal geladen
		static const short	hurt[2][4] = { { 20, 45, 70, 95 }, { 25, 75, 125, 175 } }, splash[2][4] = { { 20, 40, 60, 80 }, { 40, 80, 120, 160 } };
		const int			n = Com_Clamp( 0, 3, s_alt - 2 );

		m = EraBolt( ent, WP_ERA_FOUR, 0, MOD_PLASMA );
		m->s.EF_LOOK = 5;
		m->s.frame = n;
		m->damage = hurt[i][n] * s_quadFactor;
		m->splashDamage = splash[i][n] * s_quadFactor;
		m->splashRadius = 98;
		break;
	}
	case WP_ERA_FIVE:		// Drull Staff: ein Stoß rundum
		m = G_TempEntity( ent->client->ps.origin, EV_MISSILE_MISS );
		m->s.weapon = WP_ERA_FIVE;
		m->s.generic1 = ERA_EF;
		m->s.EF_LOOK = 6;
		m->s.eventParm = DirToByte( axisDefault[2] );
		G_RadiusDamage( ent->client->ps.origin, ent, Alt( 40, 7 ) * s_quadFactor, 195, ent, MOD_PLASMA_SPLASH );
		break;
	case WP_GAUNTLET:
		CheckGauntletAttack( ent );
		break;
	case WP_LIGHTNING:
		Weapon_LightningFire( ent );
		break;
	case WP_ERA_EXTRA:
		weapon_railgun_fire( ent );
		break;
	case WP_MACHINEGUN:
		Shell( ent, forward, 829, Alt( 70, 60 ), 130, qfalse );
		break;
	case WP_ROCKET_LAUNCHER:
		m = Weapon_RocketLauncher_Fire( ent );
		m->think = Guide;
		m->nextthink = level.time + 50;
		m->timestamp = level.time + 8000;
		break;
	case WP_SHOTGUN:
	case WP_PLASMAGUN:
	case WP_ERA_SIDEARM:
	case WP_ERA_SHOTGUN:
		m = EraBolt( ent, ent->s.weapon, 0, MOD_PLASMA );
		m->s.EF_LOOK = ball[ent->s.weapon].look;
		m->damage = ball[ent->s.weapon].damage[i] * s_quadFactor;
		m->splashDamage = ball[ent->s.weapon].splash[i] * s_quadFactor;
		m->splashRadius = ball[ent->s.weapon].radius[i];
		VectorScale( forward, ball[ent->s.weapon].speed, m->s.pos.trDelta );
		if ( ent->s.weapon == WP_ERA_SIDEARM ) {
			m->s.eFlags |= EF_BOUNCE;
			m->nextthink = level.time + 2000;
		} else if ( ent->s.weapon == WP_ERA_SHOTGUN ) {
			m->s.pos.trType = TR_GRAVITY;
		}
		SnapVector( m->s.pos.trDelta );
		break;
	}
}

// Die zuletzt dazugekommenen Waffen. qfalse: keine davon
static qboolean FireLate( gentity_t *ent ) {
	const int	era = BG_Era( ent->client->ps.generic1 ), weapon = ent->s.weapon;

	if ( BG_EraBomb( weapon, era ) ) {
		if ( s_alt == DETONATE ) {
			Era_Detonate( ent );
		} else {
			Era_ThrowBomb( ent, muzzle, forward, s_quadFactor );
		}
		return qtrue;
	}
	if ( weapon == WP_ERA_SHOTGUN && era == ERA_U4 ) {	// altes Scharfschützengewehr
		Bullet_Fire( ent, 0, 55, MOD_RAILGUN );
		return qtrue;
	}
	if ( weapon < WP_ERA_FOUR || ( s_alt && era == ERA_EF ) ) {
		return qfalse;
	}
	switch ( era ) {
	case ERA_DUKE:
		if ( weapon == WP_ERA_FOUR ) {
			EraBolt( ent, WP_ERA_FOUR, 0, MOD_PLASMA );
		} else {
			Bullet_Fire( ent, 100, 14, MOD_MACHINEGUN );
		}
		break;
	case ERA_UT:	// die Kettensäge, im zweiten Feuer der Hieb, oder zwei Enforcer
		if ( weapon == WP_ERA_FOUR ) {
			CheckGauntletAttack( ent );
		} else if ( s_alt ) {
			Bullet_Fire( ent, 1000, Alt( 9, 17 ), MOD_MACHINEGUN );
		} else {
			Bullet_Fire( ent, MACHINEGUN_SPREAD, 17, MOD_MACHINEGUN );
		}
		break;
	case ERA_U4:	// zwei Assault Rifles
		if ( s_alt ) {
			Shell( ent, forward, 800, 70, Alt( 110, 158 ), qtrue )->nextthink = level.time + 1500;
		} else {
			Bullet_Fire( ent, 500, MACHINEGUN_DAMAGE, MOD_MACHINEGUN );
		}
		break;
	case ERA_TUROK:	// Shredder
		weapon_supershotgun_fire( ent );
		break;
	case ERA_HEXEN:	// Vorpal Sword, Kriegshammer
		CheckGauntletAttack( ent );
		break;
	case ERA_EF:	// Romulan Disruptor, Drull Staff
		if ( weapon == WP_ERA_FOUR ) {
			Bullet_Fire( ent, 33, 25, MOD_MACHINEGUN );
		} else {
			EraBolt( ent, WP_ERA_FIVE, 30, MOD_PLASMA );
		}
		break;
	}
	return qtrue;
}

// Zweitfeuer aus Blood II, Längen mal 0,7. Geschätzt: vier Napalmkugeln, weil ein Schuss zehn Einheiten kostet, und acht Leuchtkugeln
static void FireAltB2( gentity_t *ent ) {
	gentity_t	*m;
	vec3_t		d;
	int			i;

	switch ( ent->s.weapon ) {
	case WP_GAUNTLET:
		CheckGauntletAttack( ent );
		break;
	case WP_ERA_SIDEARM:
		Bullet_Fire( ent, 700, Alt( 9, 10 + rand() % 11 ), MOD_MACHINEGUN );
		break;
	case WP_MACHINEGUN:
		Shell( ent, forward, 1050, Alt( 70, 100 + rand() % 41 ), 140, qfalse );
		break;
	case WP_SHOTGUN:	// beide Läufe, jeder mit dem Schaden des ersten Feuers
		s_alt = 0;
		weapon_supershotgun_fire( ent );
		weapon_supershotgun_fire( ent );
		break;
	case WP_ERA_SHOTGUN:
		EraFan( ent, WP_ERA_SHOTGUN, 8, 0.05f, Alt( 16, 20 + rand() % 11 ), MOD_PLASMA );
		break;
	case WP_PLASMAGUN:	// Kugelblitz
	case WP_LIGHTNING:	// das Spray, angezündet
		m = EraBolt( ent, ent->s.weapon, ent->s.weapon == WP_LIGHTNING ? Alt( 70, 60 + rand() % 21 ) : Alt( 90, 100 + rand() % 51 ), MOD_PLASMA );
		m->s.frame = 1;
		if ( ent->s.weapon == WP_PLASMAGUN ) {
			m->splashDamage = m->damage;
			m->splashRadius = 105;
		}
		VectorScale( forward, ent->s.weapon == WP_LIGHTNING ? 1050 : 700, m->s.pos.trDelta );
		SnapVector( m->s.pos.trDelta );
		break;
	case WP_ROCKET_LAUNCHER:
		for ( i = 0 ; i < 4 ; i++ ) {
			VectorMA( forward, 0.08f * ( i - 1.5f ), right, d );
			VectorNormalize( d );
			Shell( ent, d, 630, Alt( 40, 30 + rand() % 11 ), Alt( 100, 175 ), qfalse )->s.EF_LOOK = 1;	// brennt, siehe Blood2Missile
		}
		break;
	case WP_GRENADE_LAUNCHER:
		Shell( ent, forward, 700, Alt( 100, 50 + rand() % 26 ), 140, qtrue )->nextthink = level.time + 1500;
		break;
	}
}

// Feuert aus dem Flug weiter: von dort in diese Richtung, mit dem Schaden des Geschosses, das sich teilt
static void FromMissile( gentity_t *m, const vec3_t dir ) {
	s_alt = 1;		// keine Werte des ersten Feuers
	s_quadFactor = 1;	// steckt schon im Schaden
#ifdef SPUR
	spur_now = m->spur;
#endif
	VectorCopy( m->r.currentOrigin, muzzle );
	VectorCopy( dir, forward );
}

// Starburst: Die Leuchtkugel zerspringt nach einer Viertelsekunde in acht
static void StarBurst( gentity_t *m ) {
	vec3_t		dir, side, up, d;
	gentity_t	*b;
	int			i;

	VectorNormalize2( m->s.pos.trDelta, dir );
	PerpendicularVector( side, dir );
	CrossProduct( dir, side, up );
	for ( i = 0 ; i < 8 ; i++ ) {
		VectorMA( dir, 0.12f * cos( i * M_PI / 4 ), side, d );
		VectorMA( d, 0.12f * sin( i * M_PI / 4 ), up, d );
		VectorNormalize( d );
		FromMissile( m, d );
		b = EraBolt( m->parent, WP_ERA_SIDEARM, 0, MOD_PLASMA );
		b->s.generic1 = m->s.generic1;
		b->damage = m->damage;
	}
	G_FreeEntity( m );
}

// Napalm aus Blood: Jede Explosion wirft zwei neue Kugeln hoch. shortcut: dreimal, also sieben Explosionen, im Original teilt sich die Munition bis zum letzten Schuss
static void NapalmSplit( gentity_t *m ) {
	vec3_t		d;
	gentity_t	*b;
	int			i;

	for ( i = 0 ; i < 2 && m->timestamp > 0 ; i++ ) {
		VectorSet( d, crandom(), crandom(), 1.2f );
		VectorNormalize( d );
		FromMissile( m, d );
		b = Shell( m->parent, d, 260, m->damage, m->splashRadius, qtrue );
		b->s.generic1 = m->s.generic1;
		b->s.EF_LOOK = 2;
		b->timestamp = m->timestamp - 1;
		b->think = NapalmSplit;
		b->nextthink = level.time + 600 + 100 * i;
	}
	G_ExplodeMissile( m );
}

// Zweitfeuer aus Blood, Längen durch 16. Geschätzt: Schaden von Starburst, Napalm und Kugelblitz.
// shortcut: Dynamit und Life Leech haben keins, der Life Leech wurde dort zum selbst schießenden Wächter
static void FireAltBlood( gentity_t *ent ) {
	gentity_t	*m, *t;
	vec3_t		d;
	float		dist;
	trace_t		tr;
	int			i, *ammo = &ent->client->ps.ammo[WP_RAILGUN];

	switch ( ent->s.weapon ) {
	case WP_MACHINEGUN:	// schwenkt in 15 Schüssen knapp zehn Grad nach beiden Seiten
		VectorMA( forward, 0.0246f * ( level.time / MAX( 1, BG_EraAlt( WP_MACHINEGUN, ERA_BLOOD )->time ) % 15 - 7 ), right, forward );
		VectorNormalize( forward );
		Bullet_Fire( ent, 200, Alt( MACHINEGUN_DAMAGE, 12 ), MOD_MACHINEGUN );
		break;
	case WP_ERA_SIDEARM:
		m = EraBolt( ent, WP_ERA_SIDEARM, 20, MOD_PLASMA );
		m->think = StarBurst;
		m->nextthink = level.time + 250;
		break;
	case WP_ROCKET_LAUNCHER:
		m = Shell( ent, forward, 600, Alt( 40, 50 ), Alt( 110, 150 ), qtrue );
		m->s.EF_LOOK = 2;
		m->timestamp = 2;
		m->think = NapalmSplit;
		m->nextthink = level.time + 900;
		break;
	case WP_PLASMAGUN:
		m = EraBolt( ent, WP_PLASMAGUN, Alt( 90, 120 ), MOD_PLASMA );
		m->s.frame = 1;
		m->splashDamage = m->damage;
		m->splashRadius = 150;
		break;
	case WP_LIGHTNING:
		m = Shell( ent, forward, 700, 100, Alt( 120, 150 ), qfalse );
		m->s.EF_LOOK = 1;
		m->count = WP_GRENADE_LAUNCHER;
		break;
	case WP_RAILGUN:	// alle in Sicht. Im Original wird mit der Entfernung schwächer, was die Puppe noch hergibt, und danach ist sie leer
		for ( i = 0 ; i < level.maxclients ; i++ ) {
			t = &g_entities[i];
			if ( t == ent || !t->inuse || !t->r.linked || !t->takedamage || t->health <= 0 ) {
				continue;
			}
			VectorSubtract( t->r.currentOrigin, muzzle, d );
			dist = VectorNormalize( d );
			if ( dist >= 3200 || DotProduct( d, forward ) < 0.8f ) {
				continue;
			}
			trap_Trace( &tr, muzzle, NULL, NULL, t->r.currentOrigin, ent->s.number, CONTENTS_SOLID );
			if ( tr.fraction < 1 ) {
				continue;
			}
			if ( LogAccuracyHit( t, ent ) ) {
				COUNT_HITS( ent->client, ent, 1 );
			}
			G_Damage( t, ent, ent, d, t->r.currentOrigin, Alt( 60, 2 * ( *ammo + 1 ) * ( 1 - dist / 3200 ) ) * s_quadFactor, 0, MOD_RAILGUN );
		}
		if ( bg_arsenal == ORIGINAL && *ammo > 0 ) {
			*ammo = 0;
		}
		break;
	}
}

static void FireAlt( gentity_t *ent ) {
	int			era = BG_Era( ent->client->ps.generic1 ), n = s_alt - 1, i;
	gentity_t	*m;
	vec3_t		d;

	if ( era == ERA_EF ) {
		FireAltEF( ent );
		return;
	}
	if ( IS_MARINE( ent->client->ps.generic1 ) ) {	// Granate der Pulse Rifle
		Shell( ent, forward, 800, Alt( 100, 70 ), 130, qfalse );
		return;
	}
	if ( era == ERA_HL || era == ERA_BLOOD ) {
		if ( ent->s.weapon == WP_SHOTGUN ) {	// beide Läufe
			s_alt = 0;		// jeder mit dem Schaden des ersten Feuers
			weapon_supershotgun_fire( ent );
			weapon_supershotgun_fire( ent );
		} else if ( era == ERA_BLOOD ) {
			FireAltBlood( ent );
		} else if ( ent->s.weapon == WP_MACHINEGUN ) {
			Shell( ent, forward, 800, 100, Alt( 130, 250 ), qfalse );
		} else if ( ent->s.weapon == WP_PLASMAGUN ) {	// schnelle Hornissen, die geradeaus fliegen
			m = EraBolt( ent, WP_PLASMAGUN, 10, MOD_PLASMA );
			VectorScale( forward, 1200, m->s.pos.trDelta );
			SnapVector( m->s.pos.trDelta );
		} else if ( ent->s.weapon == WP_BFG ) {	// Tau Cannon, geladen. Im Original stößt sie den Schützen zurück
			weapon_railgun_fire( ent );
			if ( bg_arsenal == ORIGINAL ) {
				VectorMA( ent->client->ps.velocity, -200 * n, forward, ent->client->ps.velocity );
			}
		} else {
			Bullet_Fire( ent, 700, Alt( 9, 12 ), MOD_MACHINEGUN );
		}
		return;
	}
	if ( era == ERA_B2 ) {
		FireAltB2( ent );
		return;
	}
	if ( era == ERA_AVP && ent->s.weapon == WP_PLASMAGUN ) {	// Plasma Caster, geladen
		m = EraBolt( ent, WP_PLASMAGUN, Alt( 90, 120 ), MOD_PLASMA );
		m->s.frame = 1;
		m->splashDamage = Alt( 90, 60 ) * s_quadFactor;
		m->splashRadius = Alt( 105, 195 );
		return;
	}
	switch ( ent->s.weapon ) {
	case WP_GAUNTLET:	// schwächer, aber doppelt so schnell
		if ( era == ERA_U1 ) {	// Dispersion Pistol, bis zu fünfmal geladen
			m = EraBolt( ent, WP_GAUNTLET, 15 * ( n + 1 ), MOD_PLASMA );
			m->splashDamage = 15 * n * s_quadFactor;
			m->splashRadius = 20 + 12 * n;
			m->s.frame = n;
			break;
		}
		CheckGauntletAttack( ent );
		break;
	case WP_ERA_SIDEARM:
		if ( era == ERA_U4 ) {
			Shell( ent, forward, 800, 70, Alt( 110, 158 ), qtrue )->nextthink = level.time + 1500;
		} else {	// Enforcer quer gehalten
			Bullet_Fire( ent, 1000, Alt( 9, 17 ), MOD_MACHINEGUN );
		}
		break;
	case WP_MACHINEGUN:
		if ( era == ERA_U4 ) {
			Bullet_Fire( ent, 100, Alt( 14, 15 ), MOD_MACHINEGUN );
		} else {
			Bullet_Fire( ent, 500, Alt( 5, era == ERA_U1 ? 5 : 17 ), MOD_MACHINEGUN );
		}
		break;
	case WP_SHOTGUN:
		Shell( ent, forward, 960, Alt( 90, era == ERA_U4 ? 90 : era == ERA_U1 ? 70 : 105 ), Alt( 120, era == ERA_U4 ? 158 : 120 ), qfalse );
		break;
	case WP_PLASMAGUN:
		if ( era == ERA_U1 ) {	// Stinger: fünf Splitter auf einmal
			EraFan( ent, WP_PLASMAGUN, 5, 0.06f, Alt( 20, 14 ), MOD_PLASMA );
			break;
		}
		Weapon_LightningFire( ent );
		break;
	case WP_GRENADE_LAUNCHER:	// ein Klumpen aus allem, was geladen ist
		m = weapon_grenadelauncher_fire( ent );
		m->damage = m->splashDamage = Alt( 40 + 30 * n, era == ERA_U4 ? 39 + 34 * n : era == ERA_U1 ? 40 + 35 * n : 112 + 74 * n ) * s_quadFactor;
		m->s.frame = n;
		break;
	case WP_ROCKET_LAUNCHER:
		for ( i = 0 ; i < n ; i++ ) {
			float	quer = 0.06f * ( i - ( n - 1 ) * 0.5f );
			VectorMA( forward, quer, right, d );
			VectorNormalize( d );
			if ( era == ERA_U4 ) {
				m = fire_rocket( ent, muzzle, d );
				EraMissile( ent, m, WP_ROCKET_LAUNCHER );
				VectorScale( d, VectorLength( m->s.pos.trDelta ), m->s.pos.trDelta );
				SnapVector( m->s.pos.trDelta );
				m->damage = m->splashDamage = Alt( 100, 90 ) * s_quadFactor;
				m->splashRadius = Alt( 120, 158 );
			} else {
				Shell( ent, d, 650 + 40 * ( i & 1 ), Alt( 100, era == ERA_U1 ? 100 : 120 ), Alt( 120, 160 ), qtrue );
			}
		}
		break;
	case WP_ERA_SHOTGUN:	// Ripper: explodiert, statt abzuprallen
		if ( era == ERA_U1 ) {	// Razorjack: Die Klinge folgt dem Blick
			m = EraBolt( ent, WP_ERA_SHOTGUN, 30, MOD_PLASMA );
			VectorScale( forward, 600, m->s.pos.trDelta );
			SnapVector( m->s.pos.trDelta );
			m->think = Guide;
			m->nextthink = level.time + 50;
			m->timestamp = level.time + 6000;
			break;
		}
		m = EraBolt( ent, WP_ERA_SHOTGUN, Alt( 60, 51 ), MOD_PLASMA );
		m->splashDamage = Alt( 60, 51 ) * s_quadFactor;
		m->splashRadius = Alt( 90, 144 );
		m->count = WP_ROCKET_LAUNCHER;
		break;
	case WP_ERA_EXTRA:		// Shock-Kugel, siehe ShockCombo
		m = EraBolt( ent, WP_ERA_EXTRA, Alt( 45, era == ERA_U4 ? 45 : era == ERA_U1 ? 55 : 82 ), MOD_PLASMA );
		m->splashDamage = Alt( 30, era == ERA_U4 ? 45 : era == ERA_U1 ? 55 : 82 ) * s_quadFactor;
		m->splashRadius = Alt( 60, era == ERA_U4 ? 108 : 56 );
		VectorScale( forward, 820, m->s.pos.trDelta );
		SnapVector( m->s.pos.trDelta );
		break;
	case WP_BFG:
		m = BFG_Fire( ent );
		m->think = Guide;
		m->nextthink = level.time + 50;
		m->timestamp = level.time + 15000;
		break;
	}
}

// BFG, Mörser und Panzerfaust haben fertig geladen
static void Loaded( gentity_t *load ) {
	gentity_t	*ent = load->parent;

	load->think = G_FreeEntity;
	load->nextthink = level.time;
	if ( !ent->inuse || ent->health <= 0 || ent->client->ps.persistant[PERS_SPAWN_COUNT] != load->count
		|| ent->client->ps.weapon != load->s.weapon || BG_Era( ent->client->ps.generic1 ) != load->s.generic1 ) {
		return;
	}
	if ( load->s.weapon == WP_ROCKET_LAUNCHER ) {	// bei den anderen klang und blitzte es schon beim Drücken
		G_AddEvent( ent, EV_FIRE_WEAPON, 0 );
	}
	s_loaded = qtrue;
	FireWeapon( ent, 0 );
	s_loaded = qfalse;
}

void G_Windup( gentity_t *ent ) {
	gentity_t	*load = G_Spawn();

	load->classname = "windup";
	load->parent = ent;
	load->count = ent->client->ps.persistant[PERS_SPAWN_COUNT];
	load->s.weapon = ent->s.weapon;
	load->s.generic1 = BG_Era( ent->client->ps.generic1 );
	load->think = Loaded;
	load->nextthink = level.time + ( load->s.generic1 == ERA_DOOM ? 857 : 750 );	// A_BFGsound bis A_FireBFG: 30 Tics. fireDelayTime in ammoTableMP
}

/*
===============
FireWeapon
===============
*/
// Trifft sofort wie eine Railgun, aber nur den Ersten. In Exile ohne Schaden, was der Treffer dort tut, steht in Era_Exile. In Instagib tödlich
static void Weapon_Slipstream_Fire( gentity_t *ent ) {
	vec3_t		end;
	trace_t		tr;
	gentity_t	*tent;

	VectorMA( muzzle, 8192, forward, end );
	trap_Trace( &tr, muzzle, NULL, NULL, end, ent->s.number, MASK_SHOT );
	if ( bg_instagib ) {
		if ( g_entities[tr.entityNum].takedamage ) {
			G_Damage( &g_entities[tr.entityNum], ent, ent, forward, tr.endpos, 1000, DAMAGE_NO_ARMOR, MOD_RAILGUN );
		}
	} else if ( tr.entityNum < level.maxclients ) {
		Era_Exile( &g_entities[tr.entityNum], ent );
	}
	SnapVectorTowards( tr.endpos, muzzle );
	tent = G_TempEntity( tr.endpos, EV_RAILTRAIL );
	tent->r.svFlags |= SVF_BROADCAST;
	tent->s.clientNum = ent->s.clientNum;
	tent->s.weapon = SLIP_GUN;
	tent->s.generic1 = ent->client->ps.generic1;
	VectorMA( muzzle, 10, forward, tent->s.origin2 );
	VectorMA( tent->s.origin2, 6, right, tent->s.origin2 );
	VectorMA( tent->s.origin2, -6, up, tent->s.origin2 );
	tent->s.eventParm = ( tr.surfaceFlags & SURF_NOIMPACT ) ? 255 : DirToByte( tr.plane.normal );
}

void FireWeapon( gentity_t *ent, int alt ) {
	gentity_t	*m;

	s_alt = alt == DETONATE || ( alt && BG_EraAlt( ent->s.weapon, ent->client->ps.generic1 ) ) ? alt : 0;
	if (ent->client->ps.powerups[PW_QUAD] ) {
		s_quadFactor = g_quadfactor.value;
	} else {
		s_quadFactor = 1;
	}
#ifdef MISSIONPACK
	if( ent->client->persistantPowerup && ent->client->persistantPowerup->item && ent->client->persistantPowerup->item->giTag == PW_DOUBLER ) {
		s_quadFactor *= 2;
	}
#endif

	// track shots taken for accuracy tracking.  Grapple is not a weapon and gauntet is just not tracked
	if( ent->s.weapon != WP_GRAPPLING_HOOK && ent->s.weapon != WP_GAUNTLET && !( s_loaded && ent->s.weapon == WP_BFG ) ) {
#ifdef MISSIONPACK
		if( ent->s.weapon == WP_NAILGUN ) {
			ent->client->accuracy_shots += NUM_NAILSHOTS;
		} else {
			ent->client->accuracy_shots++;
		}
#else
		ent->client->accuracy_shots++;
#endif
#ifdef SPUR
		spur_arms[ent->s.number][ent->s.weapon].shots++;
#endif
	}
#ifdef SPUR
	{ static int number; ent->spur = spur_now = ++number << 5 | ent->s.weapon; }
#endif

	// set aiming directions
	AngleVectors (ent->client->ps.viewangles, forward, right, up);

	CalcMuzzlePointOrigin ( ent, ent->client->oldOrigin, forward, right, up, muzzle );

	if ( BG_Era( ent->client->ps.generic1 ) == ERA_DOOM && ( ent->s.weapon == WP_MACHINEGUN || ent->s.weapon == WP_SHOTGUN || ent->s.weapon == WP_ERA_SHOTGUN || ent->s.weapon == WP_ERA_SIDEARM
		|| ( bg_pureDoom == 2 && ( ent->s.weapon == WP_ROCKET_LAUNCHER || ent->s.weapon == WP_PLASMAGUN || ent->s.weapon == WP_BFG ) ) ) ) {
		DoomAim( ent );
	}

	if ( FireLate( ent ) ) {
		return;
	}
	if ( s_alt ) {
		FireAlt( ent );
		return;
	}

	// fire the specific weapon
	switch( ent->s.weapon ) {
	case WP_GAUNTLET:
		Weapon_Gauntlet( ent );
		break;
	case WP_LIGHTNING:
		Weapon_LightningFire( ent );
		break;
	case WP_SHOTGUN:
		if ( BG_Era( ent->client->ps.generic1 ) == ERA_ET || BG_Era( ent->client->ps.generic1 ) == ERA_AVP ) {	// Garand und K43: eine Kugel. Speargun: ein Speer
			Bullet_Fire( ent, 100, 50, MOD_SHOTGUN );
			break;
		}
		weapon_supershotgun_fire( ent );
		break;
	case WP_MACHINEGUN:
		if ( ( g_eraPhysics.integer || bg_arsenal == ORIGINAL ) && QUAKE1( BG_Era( ent->client->ps.generic1 ) ) ) {
			EraBolt( ent, WP_MACHINEGUN, MACHINEGUN_DAMAGE, MOD_MACHINEGUN );
		} else if ( ent->client->ps.generic1 == ERA_AVP ) {	// Plasma Pistol, nicht die Pulse Rifle: halb so oft wie ein Maschinengewehr, doppelter Schaden
			EraBolt( ent, WP_MACHINEGUN, 2 * ( g_gametype.integer != GT_TEAM ? MACHINEGUN_DAMAGE : MACHINEGUN_TEAM_DAMAGE ), MOD_MACHINEGUN );
		} else if ( g_gametype.integer != GT_TEAM ) {
			Bullet_Fire( ent, MACHINEGUN_SPREAD, MACHINEGUN_DAMAGE, MOD_MACHINEGUN );
		} else {
			Bullet_Fire( ent, MACHINEGUN_SPREAD, MACHINEGUN_TEAM_DAMAGE, MOD_MACHINEGUN );
		}
		break;
	case WP_ERA_SHOTGUN:
		if ( BG_Era( ent->client->ps.generic1 ) == ERA_UT || BG_Era( ent->client->ps.generic1 ) == ERA_U1 ) {	// ripper: the blade bounces off walls
			gentity_t *m = EraBolt( ent, WP_ERA_SHOTGUN, 30, MOD_PLASMA );
			m->s.eFlags |= EF_BOUNCE;
			m->nextthink = level.time + 3000;
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_HEXEN ) {	// crossbow
			EraFan( ent, WP_ERA_SHOTGUN, 3, 0.035f, 14, MOD_PLASMA );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_ET ) {
			weapon_grenadelauncher_fire( ent );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_EF ) {	// Arc Launcher
			weapon_railgun_fire( ent );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_B2 || BG_Era( ent->client->ps.generic1 ) == ERA_SIN ) {	// Flare Gun, Speargun
			EraBolt( ent, WP_ERA_SHOTGUN, 60, MOD_PLASMA );
		} else {
			weapon_supershotgun_fire( ent );
		}
		break;
	case WP_ERA_SIDEARM:
		if ( BG_Era( ent->client->ps.generic1 ) == ERA_DOOM ) {
			Bullet_Fire( ent, MACHINEGUN_SPREAD, 15, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_UT || BG_Era( ent->client->ps.generic1 ) == ERA_U1 ) {
			Bullet_Fire( ent, MACHINEGUN_SPREAD, 17, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_ET ) {	// Colt, Luger
			Bullet_Fire( ent, MACHINEGUN_SPREAD, 18, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_EF ) {	// Tetryon Gatling Gun
			Bullet_Fire( ent, 400, 5, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_DUKE ) {
			Bullet_Fire( ent, MACHINEGUN_SPREAD, 10, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_HL || BG_Era( ent->client->ps.generic1 ) == ERA_B2 || BG_Era( ent->client->ps.generic1 ) == ERA_SIN || BG_Era( ent->client->ps.generic1 ) == ERA_DX ) {	// Glock, Beretta, Magnum
			Bullet_Fire( ent, 100, 18, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_AVP ) {	// zwei Pistolen
			Bullet_Fire( ent, 200, 25, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_BLOOD ) {	// Leuchtpistole
			EraBolt( ent, WP_ERA_SIDEARM, 60, MOD_PLASMA );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_TUROK ) {	// Plasma Rifle: ein einzelner schneller Bolzen
			EraBolt( ent, WP_ERA_SIDEARM, 60, MOD_PLASMA )->s.weapon = WP_PLASMAGUN;
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_HEXEN ) {	// ice mace
			gentity_t *m = EraBolt( ent, WP_ERA_SIDEARM, 12, MOD_PLASMA );
			m->s.eFlags |= EF_BOUNCE;
			m->nextthink = level.time + 1500;
		} else {
			Bullet_Fire( ent, 500, MACHINEGUN_DAMAGE, MOD_MACHINEGUN );
		}
		break;
	case WP_ERA_EXTRA:	// Doom: chainsaw
		if ( BG_Era( ent->client->ps.generic1 ) == ERA_DOOM ) {
			CheckGauntletAttack( ent );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_Q2 ) {
			weapon_grenadelauncher_fire( ent );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_ET ) {	// MG 42
			Bullet_Fire( ent, Alt( 500, 2500 ), 7, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_AVP ) {	// Minigun
			Bullet_Fire( ent, 500, 7, MOD_MACHINEGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_HL || BG_Era( ent->client->ps.generic1 ) == ERA_SIN ) {	// .357 Magnum, HV Gun
			Bullet_Fire( ent, 50, 40, MOD_MACHINEGUN );
		} else if ( UNREAL( BG_Era( ent->client->ps.generic1 ) ) || BG_Era( ent->client->ps.generic1 ) == ERA_EF || BG_Era( ent->client->ps.generic1 ) == ERA_B2 ) {	// Death-Ray
			weapon_railgun_fire( ent );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_DX ) {	// Mini-Crossbow
			EraBolt( ent, WP_ERA_EXTRA, 60, MOD_PLASMA );
		} else {	// Turok 2: das Razor Wind prallt ab wie die Klingen des Ripper. Hexen II: die Axt
			qboolean	axe = BG_Era( ent->client->ps.generic1 ) == ERA_HEXEN;
			gentity_t *m = EraBolt( ent, WP_ERA_EXTRA, axe ? 45 : 70, MOD_PLASMA );
			m->s.eFlags |= EF_BOUNCE;
			m->nextthink = level.time + ( axe ? 2000 : 3000 );
		}
		break;
	case WP_GRENADE_LAUNCHER:
		weapon_grenadelauncher_fire( ent );
		break;
	case WP_ROCKET_LAUNCHER:
		Weapon_RocketLauncher_Fire( ent );
		break;
	case WP_PLASMAGUN:
		if ( BG_Era( ent->client->ps.generic1 ) == ERA_ET || IS_MARINE( ent->client->ps.generic1 ) ) {	// FG 42 und Smartgun: Kugeln treffen sofort, dafür mit weniger Schaden
			Bullet_Fire( ent, Alt( 300, 500 ), 13, MOD_PLASMA );
			break;
		}
		if ( BG_Era( ent->client->ps.generic1 ) == ERA_EF ) {	// Kompressionsgewehr
			weapon_railgun_fire( ent );
			break;
		}
		Weapon_Plasmagun_Fire( ent );
		break;
	case WP_RAILGUN:
		if ( SNIPER( BG_Era( ent->client->ps.generic1 ) ) ) {
			Bullet_Fire( ent, 0, 45, MOD_RAILGUN );
		} else if ( BG_Era( ent->client->ps.generic1 ) == ERA_TUROK ) {
			gentity_t *m = EraBolt( ent, WP_RAILGUN, 100, MOD_RAILGUN );
			m->timestamp = level.time + 8000;
			m->think = Bore_Think;
			m->nextthink = level.time + 100;
		} else {
			weapon_railgun_fire( ent );
		}
		break;
	case WP_BFG:
		if ( BG_Era( ent->client->ps.generic1 ) == ERA_HEXEN ) {	// raven staff: five birds side by side
			EraFan( ent, WP_BFG, 5, 0.05f, 40, MOD_BFG );
			break;
		}
		if ( BG_Era( ent->client->ps.generic1 ) == ERA_HL ) {	// Tau Cannon
			weapon_railgun_fire( ent );
			break;
		}
		if ( WINDUP( WP_BFG, BG_Era( ent->client->ps.generic1 ) ) ) {
			if ( !s_loaded ) {
				G_Windup( ent );
				break;
			}
			m = BFG_Fire( ent );
			m->spawnflags = ent->client->ps.persistant[PERS_SPAWN_COUNT];	// count bestimmt bei Geschossen die Explosion
			VectorCopy( forward, m->movedir );	// in diese Richtung gehen später die Strahlen, siehe Era_Bfg
			break;
		}
		BFG_Fire( ent );
		break;
	case WP_GRAPPLING_HOOK:
		Weapon_Slipstream_Fire( ent );
		break;
#ifdef MISSIONPACK
	case WP_NAILGUN:
		Weapon_Nailgun_Fire( ent );
		break;
	case WP_PROX_LAUNCHER:
		weapon_proxlauncher_fire( ent );
		break;
	case WP_CHAINGUN:
		Bullet_Fire( ent, CHAINGUN_SPREAD, CHAINGUN_DAMAGE, MOD_CHAINGUN );
		break;
#endif
	default:
// FIXME		G_Error( "Bad ent->s.weapon" );
		break;
	}
}


#ifdef MISSIONPACK

/*
===============
KamikazeRadiusDamage
===============
*/
static void KamikazeRadiusDamage( vec3_t origin, gentity_t *attacker, float damage, float radius ) {
	float		dist;
	gentity_t	*ent;
	int			entityList[MAX_GENTITIES];
	int			numListedEntities;
	vec3_t		mins, maxs;
	vec3_t		v;
	vec3_t		dir;
	int			i, e;

	if ( radius < 1 ) {
		radius = 1;
	}

	for ( i = 0 ; i < 3 ; i++ ) {
		mins[i] = origin[i] - radius;
		maxs[i] = origin[i] + radius;
	}

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES );

	for ( e = 0 ; e < numListedEntities ; e++ ) {
		ent = &g_entities[entityList[ e ]];

		if (!ent->takedamage) {
			continue;
		}

		// don't hit things we have already hit
		if( ent->kamikazeTime > level.time ) {
			continue;
		}

		// find the distance from the edge of the bounding box
		for ( i = 0 ; i < 3 ; i++ ) {
			if ( origin[i] < ent->r.absmin[i] ) {
				v[i] = ent->r.absmin[i] - origin[i];
			} else if ( origin[i] > ent->r.absmax[i] ) {
				v[i] = origin[i] - ent->r.absmax[i];
			} else {
				v[i] = 0;
			}
		}

		dist = VectorLength( v );
		if ( dist >= radius ) {
			continue;
		}

//		if( CanDamage (ent, origin) ) {
			VectorSubtract (ent->r.currentOrigin, origin, dir);
			// push the center of mass higher than the origin so players
			// get knocked into the air more
			dir[2] += 24;
			G_Damage( ent, NULL, attacker, dir, origin, damage, DAMAGE_RADIUS|DAMAGE_NO_TEAM_PROTECTION, MOD_KAMIKAZE );
			ent->kamikazeTime = level.time + 3000;
//		}
	}
}

/*
===============
KamikazeShockWave
===============
*/
static void KamikazeShockWave( vec3_t origin, gentity_t *attacker, float damage, float push, float radius ) {
	float		dist;
	gentity_t	*ent;
	int			entityList[MAX_GENTITIES];
	int			numListedEntities;
	vec3_t		mins, maxs;
	vec3_t		v;
	vec3_t		dir;
	int			i, e;

	if ( radius < 1 )
		radius = 1;

	for ( i = 0 ; i < 3 ; i++ ) {
		mins[i] = origin[i] - radius;
		maxs[i] = origin[i] + radius;
	}

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES );

	for ( e = 0 ; e < numListedEntities ; e++ ) {
		ent = &g_entities[entityList[ e ]];

		// don't hit things we have already hit
		if( ent->kamikazeShockTime > level.time ) {
			continue;
		}

		// find the distance from the edge of the bounding box
		for ( i = 0 ; i < 3 ; i++ ) {
			if ( origin[i] < ent->r.absmin[i] ) {
				v[i] = ent->r.absmin[i] - origin[i];
			} else if ( origin[i] > ent->r.absmax[i] ) {
				v[i] = origin[i] - ent->r.absmax[i];
			} else {
				v[i] = 0;
			}
		}

		dist = VectorLength( v );
		if ( dist >= radius ) {
			continue;
		}

//		if( CanDamage (ent, origin) ) {
			VectorSubtract (ent->r.currentOrigin, origin, dir);
			dir[2] += 24;
			G_Damage( ent, NULL, attacker, dir, origin, damage, DAMAGE_RADIUS|DAMAGE_NO_TEAM_PROTECTION, MOD_KAMIKAZE );
			//
			dir[2] = 0;
			VectorNormalize(dir);
			if ( ent->client ) {
				ent->client->ps.velocity[0] = dir[0] * push;
				ent->client->ps.velocity[1] = dir[1] * push;
				ent->client->ps.velocity[2] = 100;
			}
			ent->kamikazeShockTime = level.time + 3000;
//		}
	}
}

/*
===============
KamikazeDamage
===============
*/
static void KamikazeDamage( gentity_t *self ) {
	int i;
	float t;
	gentity_t *ent;
	vec3_t newangles;

	self->count += 100;

	if (self->count >= KAMI_SHOCKWAVE_STARTTIME) {
		// shockwave push back
		t = self->count - KAMI_SHOCKWAVE_STARTTIME;
		KamikazeShockWave(self->s.pos.trBase, self->activator, 25, 400,	(int) (float) t * KAMI_SHOCKWAVE_MAXRADIUS / (KAMI_SHOCKWAVE_ENDTIME - KAMI_SHOCKWAVE_STARTTIME) );
	}
	//
	if (self->count >= KAMI_EXPLODE_STARTTIME) {
		// do our damage
		t = self->count - KAMI_EXPLODE_STARTTIME;
		KamikazeRadiusDamage( self->s.pos.trBase, self->activator, 400,	(int) (float) t * KAMI_BOOMSPHERE_MAXRADIUS / (KAMI_IMPLODE_STARTTIME - KAMI_EXPLODE_STARTTIME) );
	}

	// either cycle or kill self
	if( self->count >= KAMI_SHOCKWAVE_ENDTIME ) {
		G_FreeEntity( self );
		return;
	}
	self->nextthink = level.time + 100;

	// add earth quake effect
	newangles[0] = crandom() * 2;
	newangles[1] = crandom() * 2;
	newangles[2] = 0;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		ent = &g_entities[i];
		if (!ent->inuse)
			continue;
		if (!ent->client)
			continue;

		if (ent->client->ps.groundEntityNum != ENTITYNUM_NONE) {
			ent->client->ps.velocity[0] += crandom() * 120;
			ent->client->ps.velocity[1] += crandom() * 120;
			ent->client->ps.velocity[2] = 30 + random() * 25;
		}

		ent->client->ps.delta_angles[0] += ANGLE2SHORT(newangles[0] - self->movedir[0]);
		ent->client->ps.delta_angles[1] += ANGLE2SHORT(newangles[1] - self->movedir[1]);
		ent->client->ps.delta_angles[2] += ANGLE2SHORT(newangles[2] - self->movedir[2]);
	}
	VectorCopy(newangles, self->movedir);
}

/*
===============
G_StartKamikaze
===============
*/
void G_StartKamikaze( gentity_t *ent ) {
	gentity_t	*explosion;
	gentity_t	*te;
	vec3_t		snapped;

	// start up the explosion logic
	explosion = G_Spawn();

	explosion->s.eType = ET_EVENTS + EV_KAMIKAZE;
	explosion->eventTime = level.time;

	if ( ent->client ) {
		VectorCopy( ent->s.pos.trBase, snapped );
	}
	else {
		VectorCopy( ent->activator->s.pos.trBase, snapped );
	}
	SnapVector( snapped );		// save network bandwidth
	G_SetOrigin( explosion, snapped );

	explosion->classname = "kamikaze";
	explosion->s.pos.trType = TR_STATIONARY;

	explosion->kamikazeTime = level.time;

	explosion->think = KamikazeDamage;
	explosion->nextthink = level.time + 100;
	explosion->count = 0;
	VectorClear(explosion->movedir);

	trap_LinkEntity( explosion );

	if (ent->client) {
		//
		explosion->activator = ent;
		//
		ent->s.eFlags &= ~EF_KAMIKAZE;
		// nuke the guy that used it
		G_Damage( ent, ent, ent, NULL, NULL, 100000, DAMAGE_NO_PROTECTION, MOD_KAMIKAZE );
	}
	else {
		if ( !strcmp(ent->activator->classname, "bodyque") ) {
			explosion->activator = &g_entities[ent->activator->r.ownerNum];
		}
		else {
			explosion->activator = ent->activator;
		}
	}

	// play global sound at all clients
	te = G_TempEntity(snapped, EV_GLOBAL_TEAM_SOUND );
	te->r.svFlags |= SVF_BROADCAST;
	te->s.eventParm = GTS_KAMIKAZE;
}
#endif
