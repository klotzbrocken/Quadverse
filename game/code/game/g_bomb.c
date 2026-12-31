/*
Gelegtes und Geworfenes: Annäherungsminen (Blood, Turok 2), Ladungen mit Fernzünder (Blood, Half-Life), Stolperdraht (Duke, Half-Life), Snarks, dazu der Ion Painter und das Schrumpfen.
Alles ist ein Geschoss (ET_MISSILE). s.weapon und s.generic1 sagen, was es ist (BG_EraBomb), s.frame, was es tut: FLYING, LYING, ARMED. s.origin2 ist das Ende des Strahls.
shortcut: Bomben hängen nur an festen Wänden. Was auf einem Aufzug landet, bleibt in der Luft stehen, wenn er wegfährt.
*/
#include "g_local.h"

enum { FLYING, LYING, ARMED };
#define	MAX_BOMBS	8		// je Spieler, sonst liefe die Karte voll. Die älteste geht hoch

static bomb_t Kind( const gentity_t *m ) {
	return m->inuse && m->s.eType == ET_MISSILE ? BG_EraBomb( m->s.weapon, m->s.generic1 ) : BOMB_NONE;
}

static void Recount( gentity_t *owner ) {
	int	i, n = 0;

	for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
		n += Kind( &g_entities[i] ) == BOMB_REMOTE && g_entities[i].parent == owner;
	}
	owner->client->ps.stats[STAT_BOMB] = n;
}

static void Boom( gentity_t *m ) {
	const bomb_t	kind = Kind( m );
	gentity_t		*owner = m->parent;

	m->takedamage = qfalse;
	m->r.contents = 0;
	G_ExplodeMissile( m );
	if ( kind == BOMB_REMOTE ) {
		Recount( owner );
	}
}

static void Fuse( gentity_t *m, int msec ) {
	m->takedamage = qfalse;
	m->think = Boom;
	m->nextthink = level.time + msec;
}

// getroffen: Eine Ladung zündet die nächste
static void Hit( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage, int mod ) {
	Fuse( self, 100 );
}

static qboolean Foe( gentity_t *owner, gentity_t *p ) {
	return p->inuse && p->client && p != owner && p->health > 0 && p->client->sess.sessionTeam != TEAM_SPECTATOR && !Era_Friends( owner, p );
}

static gentity_t *Nearest( gentity_t *m, float range ) {
	gentity_t	*best = NULL;
	trace_t		tr;
	vec3_t		from;
	int			i;

	VectorCopy( m->r.currentOrigin, from );
	from[2] += 4;
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gentity_t	*p = &g_entities[i];
		float		dist = Distance( p->r.currentOrigin, from );

		if ( dist > range || !Foe( m->parent, p ) ) {
			continue;
		}
		trap_Trace( &tr, from, NULL, NULL, p->r.currentOrigin, m->s.number, MASK_SOLID );
		if ( tr.fraction == 1 ) {
			best = p;
			range = dist;
		}
	}
	return best;
}

static void Prox_Think( gentity_t *m ) {
	m->s.frame = ARMED;
	m->nextthink = level.time + 100;
	if ( Nearest( m, 100 ) ) {
		G_AddEvent( m, EV_GRENADE_BOUNCE, 1 );	// es klickt
		Fuse( m, 250 );
	}
}

static void Wire_Think( gentity_t *m ) {
	trace_t	tr;
	vec3_t	end;

	if ( m->s.frame != ARMED ) {
		VectorMA( m->r.currentOrigin, 2048, m->movedir, end );
		trap_Trace( &tr, m->r.currentOrigin, NULL, NULL, end, m->s.number, MASK_SOLID );
		VectorCopy( tr.endpos, m->s.origin2 );
		m->s.frame = ARMED;
	}
	m->nextthink = level.time + 50;
	trap_Trace( &tr, m->r.currentOrigin, NULL, NULL, m->s.origin2, m->s.number, MASK_SHOT );
	if ( tr.entityNum < level.maxclients && ( &g_entities[tr.entityNum] == m->parent || Foe( m->parent, &g_entities[tr.entityNum] ) ) ) {	// auch der Besitzer
		Boom( m );
	}
}

static void Snark_Think( gentity_t *m ) {
	gentity_t	*prey = Nearest( m, 600 );
	vec3_t		dir;

	if ( level.time > m->timestamp ) {
		Boom( m );
		return;
	}
	m->nextthink = level.time + 100;
	if ( prey ) {
		VectorSubtract( prey->r.currentOrigin, m->r.currentOrigin, dir );
		if ( VectorNormalize( dir ) < 48 && level.time > m->pain_debounce_time ) {
			m->pain_debounce_time = level.time + 500;
			G_AddEvent( m, EV_GRENADE_BOUNCE, 1 );
			G_Damage( prey, m, m->parent, dir, m->r.currentOrigin, m->damage, DAMAGE_NO_KNOCKBACK, MOD_GRENADE );
		}
	} else if ( m->s.pos.trType != TR_STATIONARY ) {
		return;
	} else {
		VectorSet( dir, crandom(), crandom(), 0 );
	}
	if ( level.time < m->fly_sound_debounce_time ) {	// noch im Sprung
		return;
	}
	m->fly_sound_debounce_time = level.time + 400;
	dir[2] = 0;
	VectorNormalize( dir );
	VectorCopy( m->r.currentOrigin, m->s.pos.trBase );
	SnapVector( m->s.pos.trBase );
	VectorScale( dir, 300, m->s.pos.trDelta );
	m->s.pos.trDelta[2] = prey ? Com_Clamp( 120, 300, 2 * ( prey->r.currentOrigin[2] - m->r.currentOrigin[2] ) ) : 120;
	SnapVector( m->s.pos.trDelta );
	m->s.pos.trType = TR_GRAVITY;
	m->s.pos.trTime = level.time;
}

static void Vulnerable( gentity_t *m ) {
	VectorSet( m->r.mins, -4, -4, -4 );
	VectorSet( m->r.maxs, 4, 4, 4 );
	m->r.contents = CONTENTS_CORPSE;	// Kugeln treffen, Spieler laufen hindurch
	m->takedamage = qtrue;
	m->health = 1;
	m->die = Hit;
	trap_LinkEntity( m );
}

void Era_ThrowBomb( gentity_t *ent, vec3_t muzzle, vec3_t forward, float quad ) {
	const int			era = BG_Era( ent->client->ps.generic1 ), weapon = ent->client->ps.weapon;
	const bomb_t		kind = BG_EraBomb( weapon, era );
	const eraOrig_t		*o = BG_EraOrig( weapon, era );
	gentity_t			*m, *old = NULL;
	vec3_t				dir, end;
	trace_t				tr;
	int					i, n = 0;

	const qboolean		lam = era == ERA_DX;		// Deus Ex: an die Wand geklebt eine Mine, geworfen eine Handgranate
	qboolean			wall = kind == BOMB_WIRE;

	if ( wall || lam ) {
		VectorCopy( ent->client->ps.origin, dir );
		dir[2] += ent->client->ps.viewheight;
		VectorMA( dir, BOMB_REACH + 8, forward, end );
		trap_Trace( &tr, dir, NULL, NULL, end, ent->s.number, MASK_SOLID );
		if ( tr.fraction == 1 || tr.entityNum != ENTITYNUM_WORLD || ( lam && ( tr.surfaceFlags & SURF_NOIMPACT ) ) ) {
			if ( wall ) {
				return;
			}
		} else {
			wall = qtrue;
		}
	}
	for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
		m = &g_entities[i];
		if ( Kind( m ) && m->parent == ent && m->think != Boom ) {
			n++;
			if ( !old || m->s.time2 < old->s.time2 ) {
				old = m;
			}
		}
	}
	if ( n >= MAX_BOMBS ) {
		Fuse( old, 50 );
	}

	VectorCopy( forward, dir );
	dir[2] += 0.2f;
	m = fire_grenade( ent, muzzle, dir );
	m->classname = "bomb";
	m->s.weapon = weapon;
	m->s.generic1 = era;
	m->s.frame = FLYING;
	m->s.time2 = level.time;
	m->count = WP_GRENADE_LAUNCHER;		// so sieht die Explosion aus
	m->damage = kind == BOMB_SNARK ? 10 : 0;
	m->splashDamage = ( kind == BOMB_SNARK ? 15 : o ? o->splash : kind == BOMB_WIRE ? 120 : 100 ) * quad;
	m->splashRadius = kind == BOMB_SNARK ? 50 : o ? o->radius : 150;
	VectorScale( dir, kind == BOMB_SNARK ? 350 : era == ERA_HL ? 330 : 600, m->s.pos.trDelta );
	SnapVector( m->s.pos.trDelta );
	m->think = Boom;
	m->nextthink = level.time + 60000;	// fällt nirgends hin
	if ( lam && !wall ) {
		m->nextthink = level.time + LAM_FUSE;
		return;
	}
	switch ( wall ? BOMB_WIRE : kind ) {
	case BOMB_WIRE:
		VectorAdd( tr.endpos, tr.plane.normal, end );
		SnapVectorTowards( end, muzzle );
		G_SetOrigin( m, end );
		VectorCopy( tr.plane.normal, m->movedir );
		vectoangles( tr.plane.normal, m->s.angles );
		m->s.frame = LYING;
		m->think = lam ? Prox_Think : Wire_Think;
		m->nextthink = level.time + 1500;
		if ( lam ) {
			VectorCopy( tr.plane.normal, m->s.origin2 );	// so liegt sie an, siehe Bomb in cg_era.c
		}
		Vulnerable( m );
		break;
	case BOMB_SNARK:
		m->think = Snark_Think;
		m->nextthink = level.time + 300;
		m->timestamp = level.time + 15000;
		Vulnerable( m );
		break;
	case BOMB_REMOTE:
		Recount( ent );
		break;
	default:
		break;
	}
}

// Alles mit Fernzünder. Wer stirbt, zündet nicht mehr, wer geht, nimmt auch den Rest mit
void Era_Detonate( gentity_t *ent ) {
	int	i;

	for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
		if ( Kind( &g_entities[i] ) == BOMB_REMOTE && g_entities[i].parent == ent ) {
			Fuse( &g_entities[i], 50 );
		}
	}
	ent->client->ps.stats[STAT_BOMB] = 0;
}

void Era_ClearBombs( gentity_t *ent, qboolean all ) {
	int	i;

	for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
		bomb_t	kind = Kind( &g_entities[i] );

		if ( g_entities[i].parent == ent && ( kind == BOMB_REMOTE || ( all && ( kind || ( g_entities[i].classname && !strcmp( g_entities[i].classname, "ion" ) ) ) ) ) ) {
			G_FreeEntity( &g_entities[i] );
		}
	}
	ent->client->ps.stats[STAT_BOMB] = 0;
}

// Bomben und Snarks explodieren nicht beim Aufprall. qtrue: erledigt
qboolean Era_BombHit( gentity_t *m, trace_t *tr ) {
	gentity_t	*other = &g_entities[tr->entityNum];

	if ( m->s.weapon == WP_ERA_FOUR && m->s.generic1 == ERA_DUKE ) {	// Schrumpfer
		if ( other->client && other->health > 0 && !Era_Friends( m->parent, other ) && !other->client->ps.powerups[PW_SHRUNK] && !other->client->ps.powerups[PW_BATTLESUIT] ) {
			other->client->ps.powerups[PW_SHRUNK] = level.time + SHRINK_TIME;
		}
		return qfalse;
	}
	if ( !Kind( m ) ) {
		return qfalse;
	}
	if ( other->takedamage ) {	// fällt an Spielern und anderen Bomben herunter
		VectorCopy( m->r.currentOrigin, m->s.pos.trBase );
		VectorScale( m->s.pos.trDelta, -0.2f, m->s.pos.trDelta );
		m->s.pos.trDelta[2] = 0;
		m->s.pos.trTime = level.time;
		return qtrue;
	}
	G_BounceMissile( m, tr );
	if ( Kind( m ) == BOMB_SNARK ) {
		return qtrue;
	}
	G_AddEvent( m, EV_GRENADE_BOUNCE, 0 );
	if ( m->s.pos.trType == TR_STATIONARY && m->s.frame == FLYING ) {
		m->s.frame = LYING;
		Vulnerable( m );
		if ( m->s.generic1 == ERA_DX ) {	// die Zeit läuft schon
		} else if ( Kind( m ) == BOMB_PROX ) {
			m->think = Prox_Think;
			m->nextthink = level.time + 1000;
		} else {
			m->nextthink = level.time + 0x7000000;
		}
	}
	return qtrue;
}

// Was liegt, braucht G_RunMissile nicht: Es stieße immer wieder an seine eigene Wand
qboolean Era_BombRests( gentity_t *m ) {
	if ( m->s.pos.trType != TR_STATIONARY || !( Kind( m ) || ( m->s.weapon == WP_ERA_FIVE && m->s.generic1 == ERA_U4 ) ) ) {
		return qfalse;
	}
	G_RunThink( m );
	return qtrue;
}

/*
Ion Painter: Wer 1,2 Sekunden auf dieselbe Stelle unter freiem Himmel hält, ruft den Satelliten. s.frame: 0 malt, 1 feuert.
Lässt man vorher los, ist der Schuss nicht verbraucht. Danach sechs Wellen, jede weiter als die vorige.
*/
static void Ion_Think( gentity_t *m ) {
	static const float	reach[6] = { 0.125f, 0.3f, 0.475f, 0.65f, 0.825f, 1 };
	gentity_t			*ent = m->parent, *blast;
	const eraOrig_t		*o = BG_EraOrig( WP_ERA_FIVE, ERA_U4 );
	vec3_t				eye, dir, end;
	trace_t				tr;
	int					cost;

	m->nextthink = level.time + 50;
	if ( m->s.frame ) {
		VectorCopy( m->r.currentOrigin, end );
		end[2] += 100;
		G_RadiusDamage( end, ent, ( o ? o->splash : 40 ) * m->random, ( o ? o->radius : 600 ) * reach[m->count], NULL, MOD_BFG_SPLASH );
		if ( !m->count ) {
			blast = G_TempEntity( m->r.currentOrigin, EV_MISSILE_MISS );
			blast->r.svFlags |= SVF_BROADCAST;
			blast->s.eventParm = DirToByte( axisDefault[2] );
			blast->s.weapon = WP_BFG;
			blast->s.generic1 = ERA_U4;
		}
		m->nextthink = level.time + 200;
		if ( ++m->count == ARRAY_LEN( reach ) ) {
			G_FreeEntity( m );
		}
		return;
	}
	if ( !( ent->client->buttons & BUTTON_ATTACK ) || ent->health <= 0 || ent->client->ps.weapon != WP_ERA_FIVE || BG_Era( ent->client->ps.generic1 ) != ERA_U4 ) {
		ent->client->ps.ammo[BG_EraPool( WP_ERA_FIVE, ERA_U4, &cost )]++;
		G_FreeEntity( m );
		return;
	}
	VectorCopy( ent->client->ps.origin, eye );
	eye[2] += ent->client->ps.viewheight;
	AngleVectors( ent->client->ps.viewangles, dir, NULL, NULL );
	VectorMA( eye, 7200, dir, end );
	trap_Trace( &tr, eye, NULL, NULL, end, ent->s.number, MASK_SHOT );
	if ( Distance( tr.endpos, m->r.currentOrigin ) > 50 ) {
		m->timestamp = level.time;
	}
	if ( level.time - m->timestamp < 1200 ) {
		if ( m->timestamp == level.time ) {
			SnapVectorTowards( tr.endpos, eye );
			G_SetOrigin( m, tr.endpos );
			trap_LinkEntity( m );
		}
		return;
	}
	VectorMA( m->r.currentOrigin, 8, tr.plane.normal, eye );
	VectorCopy( eye, end );
	end[2] += 16384;
	trap_Trace( &tr, eye, NULL, NULL, end, m->s.number, MASK_SOLID );
	if ( !( tr.surfaceFlags & SURF_SKY ) ) {
		return;		// unter einem Dach
	}
	VectorCopy( tr.endpos, m->s.origin2 );
	m->s.frame = 1;
	m->count = 0;
	m->nextthink = level.time + 500;
}

void Era_Paint( gentity_t *ent, float quad ) {
	gentity_t	*m = G_Spawn();

	m->classname = "ion";
	m->s.eType = ET_MISSILE;
	m->s.weapon = WP_ERA_FIVE;
	m->s.generic1 = ERA_U4;
	m->s.otherEntityNum = ent->s.number;
	m->r.ownerNum = ent->s.number;
	m->r.svFlags = SVF_USE_CURRENT_ORIGIN | SVF_BROADCAST;
	m->parent = ent;
	m->random = quad;
	m->timestamp = level.time;
	m->think = Ion_Think;
	m->nextthink = level.time + 50;
	G_SetOrigin( m, ent->client->ps.origin );
	trap_LinkEntity( m );
}

// Geschrumpfte lassen sich zertreten
void Era_Stomp( void ) {
	int	i, k;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gentity_t	*small = &g_entities[i];

		if ( !small->inuse || !small->client || small->health <= 0 || small->client->ps.powerups[PW_SHRUNK] <= level.time ) {
			continue;
		}
		for ( k = 0 ; k < level.maxclients ; k++ ) {
			gentity_t	*big = &g_entities[k];
			vec3_t		d;

			if ( big == small || !Foe( small, big ) || big->client->ps.powerups[PW_SHRUNK] > level.time || big->client->ps.pm_type != PM_NORMAL ) {
				continue;
			}
			VectorSubtract( big->r.currentOrigin, small->r.currentOrigin, d );
			if ( d[0] * d[0] + d[1] * d[1] < 44 * 44 && d[2] > -24 && d[2] < 50 ) {
				G_Damage( small, big, big, NULL, NULL, 1000, DAMAGE_NO_PROTECTION, MOD_CRUSH );
				break;
			}
		}
	}
}
