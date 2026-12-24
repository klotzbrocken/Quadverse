// Quadverse: Rundenablauf, Übernahme beim Tod, Verbündete.
#include "g_local.h"

#define COUNTDOWN_TIME	3000
#define RESULT_TIME		8000
#define REVENGE_TIME	3000	// Sturz oder Lava kurz nach einem Treffer zählt für den Gegner
#define ROUND_BONUS		3
#define DUEL_ROUNDS		15

static struct {
	roundPhase_t	phase;
	int				endTime;	// Ende von Countdown, Kampf (0 = kein Limit) oder Ergebnis
	int				round;
	int				winner;
	qboolean		contested;	// waren in dieser Runde schon mindestens zwei Ären im Spiel?
	char			published[MAX_INFO_STRING];
} round_;

static qboolean Playing( int i ) {
	return level.clients[i].pers.connected == CON_CONNECTED && level.clients[i].sess.sessionTeam == TEAM_FREE;
}

static int CountEras( int count[ERA_COUNT] ) {
	int	i, n = 0;

	memset( count, 0, sizeof( int ) * ERA_COUNT );
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( Playing( i ) ) {
			count[BG_Era( level.clients[i].pers.era )]++;
			n++;
		}
	}
	return n;
}

// Die kleinste Ära. Während einer Runde zählen nur Ären, die noch leben. Bei Gleichstand die späteste.
static int SmallestEra( qboolean aliveOnly ) {
	int	i, best = -1, count[ERA_COUNT];

	CountEras( count );
	for ( i = ERA_COUNT - 1 ; i >= 0 ; i-- ) {
		if ( ( count[i] || !aliveOnly ) && ( best < 0 || count[i] < count[best] ) ) {
			best = i;
		}
	}
	return best < 0 ? ERA_Q3 : best;
}

void Era_Init( void ) {
	memset( &round_, 0, sizeof( round_ ) );
	round_.winner = -1;
}

qboolean Era_WeaponsLocked( void ) {
	return round_.phase == ROUND_COUNTDOWN;
}

qboolean Era_Friends( gentity_t *a, gentity_t *b ) {
	return g_eraFriendly.integer && a != b && a->client && b->client
		&& BG_Era( a->client->ps.generic1 ) == BG_Era( b->client->ps.generic1 );
}

// Ära, mit der ein Treffer zählt: die, zu der der Schütze jetzt gehört. Wurde er übernommen, während sein Geschoss
// noch flog, ist das schon die neue. ps.generic1 zeigt bis zum Respawn noch die alte.
int Era_OfHit( gentity_t *attacker ) {
	return BG_Era( attacker->client->pers.era );
}

void Era_ClientBegin( gclient_t *client ) {
	// Mitten in der Runde kommt jeder in die kleinste noch lebende Ära und erhält keinen Startbonus
	qboolean late = round_.phase == ROUND_FIGHT || round_.phase == ROUND_RESULT;

	client->pers.bonusEra = -1;
	client->pers.connected = CON_CONNECTING;	// sich selbst nicht mitzählen
	client->pers.era = late || client->pers.startEra < 0 ? SmallestEra( late ) : client->pers.startEra;
	client->pers.connected = CON_CONNECTED;
	if ( !late ) {
		client->pers.bonusEra = client->pers.era;
	}
}

// Wer ist schuld? Nach einem Treffer rettet kein Sprung in die Lava vor der Übernahme.
gentity_t *Era_Killer( gentity_t *self, gentity_t *attacker ) {
	gclient_t	*c = self->client;

	if ( ( !attacker || !attacker->client || attacker == self ) && c->eraHurtTime && level.time - c->eraHurtTime < REVENGE_TIME
		&& level.clients[c->eraHurtBy].pers.connected == CON_CONNECTED ) {
		return &g_entities[c->eraHurtBy];
	}
	return attacker;
}

void Era_Killed( gentity_t *self, gentity_t *attacker ) {
	int	era;

	if ( !attacker || !attacker->client || attacker == self ) {
		return;
	}
	era = Era_OfHit( attacker );
	G_LogPrintf( "EraKill: %i %i %i %i %i\n", level.time, era, attacker->s.weapon,
		BG_Era( self->client->pers.era ), (int)Distance( self->r.currentOrigin, attacker->r.currentOrigin ) );
	if ( round_.phase == ROUND_FIGHT ) {
		self->client->pers.era = era;
	}
}

static void ResetItems( void ) {
	int			i;
	gentity_t	*ent;

	for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
		ent = &g_entities[i];
		if ( !ent->inuse ) {
			continue;
		}
		if ( ent->s.eType == ET_MISSILE || ( ent->s.eType == ET_ITEM && ( ent->flags & FL_DROPPED_ITEM ) ) ) {
			G_FreeEntity( ent );
		} else if ( ent->s.eType == ET_ITEM && ent->think == RespawnItem ) {
			ent->nextthink = level.time;
		}
	}
}

static void StartRound( void ) {
	int	i;

	round_.phase = ROUND_COUNTDOWN;
	round_.endTime = level.time + COUNTDOWN_TIME;
	round_.round++;
	round_.winner = -1;
	round_.contested = qfalse;
	ResetItems();
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gclient_t *c = &level.clients[i];
		if ( !Playing( i ) ) {
			continue;
		}
		if ( c->pers.startEra >= 0 ) {
			c->pers.era = c->pers.startEra;
		}
		c->pers.bonusEra = c->pers.era;
		c->eraHurtTime = 0;
		trap_UnlinkEntity( &g_entities[i] );
	}
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( Playing( i ) ) {
			ClientSpawn( &g_entities[i] );
		}
	}
}

static void EndRound( int winner ) {
	int	i;

	round_.phase = ROUND_RESULT;
	round_.endTime = level.time + RESULT_TIME;
	round_.winner = winner;
	G_LogPrintf( "EraRound: %i %i\n", round_.round, winner );
	if ( g_eraFriendly.integer ) {
		for ( i = 0 ; i < level.maxclients ; i++ ) {
			if ( Playing( i ) && level.clients[i].pers.bonusEra == winner ) {
				AddScore( &g_entities[i], g_entities[i].r.currentOrigin, ROUND_BONUS );
			}
		}
	}
}

// Erst anfangen, wenn alle geladen haben. Sonst startet die Runde mit den Bots, bevor der Mensch da ist.
static qboolean Ready( int players ) {
	int			i;
	qboolean	human = trap_Cvar_VariableIntegerValue( "dedicated" ) != 0;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[i].pers.connected == CON_CONNECTING ) {
			return qfalse;
		}
		if ( level.clients[i].pers.connected == CON_CONNECTED && !( g_entities[i].r.svFlags & SVF_BOT ) ) {
			human = qtrue;
		}
	}
	return human && players > 1 && level.time - level.startTime > 1500;
}

static void Publish( int players ) {
	char	digits[MAX_CLIENTS + 1], s[MAX_INFO_STRING];
	int		i;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		digits[i] = Playing( i ) ? '0' + BG_Era( level.clients[i].pers.era ) : '-';
	}
	digits[i] = 0;
	Com_sprintf( s, sizeof( s ), "%i %i %i %i %i %s", round_.phase, round_.endTime, round_.round,
		players == 2 ? DUEL_ROUNDS : g_eraRounds.integer, round_.winner, digits );
	if ( strcmp( s, round_.published ) ) {
		Q_strncpyz( round_.published, s, sizeof( round_.published ) );
		trap_SetConfigstring( CS_ERA, s );
	}
}

void Era_RunFrame( void ) {
	int	i, players, alive = 0, best = 0, tied = 0, count[ERA_COUNT];

	if ( level.intermissiontime || level.intermissionQueued ) {
		return;
	}
	players = CountEras( count );
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		alive += count[i] > 0;
		if ( count[i] > count[best] ) {
			best = i;
		}
	}
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		tied += count[i] == count[best];
	}

	switch ( round_.phase ) {
	case ROUND_IDLE:
		if ( Ready( players ) ) {
			StartRound();
		}
		break;
	case ROUND_COUNTDOWN:
		if ( level.time >= round_.endTime ) {
			round_.phase = ROUND_FIGHT;
			G_LogPrintf( "EraFight: %i, %i players\n", round_.round, players );
			round_.endTime = g_timelimit.integer > 0 ? level.time + g_timelimit.integer * 60000 : 0;
		}
		break;
	case ROUND_FIGHT:
		round_.contested |= alive > 1;
		if ( round_.contested && alive == 1 ) {
			EndRound( best );
		} else if ( round_.endTime && level.time >= round_.endTime && tied == 1 ) {
			EndRound( best );	// bei Gleichstand entscheidet der nächste Kill, der ihn auflöst
		}
		break;
	case ROUND_RESULT:
		if ( level.time < round_.endTime ) {
			break;
		}
		if ( round_.round >= ( players == 2 ? DUEL_ROUNDS : g_eraRounds.integer ) ) {
			LogExit( "All rounds played." );
		} else {
			round_.phase = ROUND_IDLE;
		}
		break;
	}
	Publish( players );
}

// Q3-Items ohne Platz in den fünf Slots. NULL heißt: bleibt weg.
const char *Era_ReplaceItem( const char *classname ) {
	static const char *table[][2] = {
		{ "weapon_railgun", "weapon_plasmagun" }, { "weapon_lightning", "weapon_plasmagun" },
		{ "weapon_grenadelauncher", "weapon_shotgun" }, { "weapon_bfg", "weapon_rocketlauncher" },
		{ "ammo_slugs", "ammo_cells" }, { "ammo_lightning", "ammo_cells" },
		{ "ammo_grenades", "ammo_shells" }, { "ammo_bfg", "ammo_rockets" },
		{ "holdable_teleporter", NULL }, { "holdable_medkit", NULL }, { "item_haste", NULL },
		{ "item_regen", NULL }, { "item_enviro", NULL }, { "item_invis", NULL }, { "item_flight", NULL },
	};
	int	i;

	for ( i = 0 ; i < ARRAY_LEN( table ) ; i++ ) {
		if ( !Q_stricmp( classname, table[i][0] ) ) {
			return table[i][1];
		}
	}
	return classname;
}
