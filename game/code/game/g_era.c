// Quadverse: Rundenablauf, Übernahme beim Tod, Verbündete.
#include "g_local.h"

#define COUNTDOWN_TIME	3000
#define RESULT_TIME		8000
#define REVENGE_TIME	3000	// Sturz oder Lava kurz nach einem Treffer zählt für den Gegner
#define ROUND_BONUS		3
#define DUEL_ROUNDS		15
#define SLIP_PAUSE		400		// ms zwischen zwei Wechseln
#define ZONE_INSET		24		// so weit muss man in der neuen Zone stehen
#define CHAOS_WARNING	3000	// so lange vorher zählt die Anzeige herunter
#define CHAOS_REST		300		// ms ohne Schuss nach dem Tausch, bis die neue Waffe auch beim Client gewählt ist

static struct {
	roundPhase_t	phase;
	int				endTime;	// Ende von Countdown, Kampf (0 = kein Limit) oder Ergebnis
	int				round;
	int				winner;
	int				chaosTime;	// nächster Tausch in Absolute Chaos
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

// Die kleinste Ära, die in dieser Partie erlaubt ist. Während einer Runde zählen nur Ären, die noch leben. Bei Gleichstand die späteste.
static int SmallestEra( qboolean aliveOnly ) {
	int	i, best = -1, count[ERA_COUNT];

	CountEras( count );
	for ( i = ERA_COUNT - 1 ; i >= 0 ; i-- ) {
		if ( ( g_eraWorlds.integer & ( 1 << i ) ) && ( count[i] || !aliveOnly ) && ( best < 0 || count[i] < count[best] ) ) {
			best = i;
		}
	}
	return best < 0 ? ERA_Q3 : best;
}

void Era_Init( void ) {
	memset( &round_, 0, sizeof( round_ ) );
	round_.winner = -1;
}

static int	zoneAxis;

static int CompareSpots( const void *a, const void *b ) {
	float	d = ( *(gentity_t **)a )->s.origin[zoneAxis] - ( *(gentity_t **)b )->s.origin[zoneAxis];

	return d < 0 ? -1 : d > 0;
}

static float	mapBox[4];

// Teilt entlang der längeren Seite, bis jede Ära ihren Anteil hat: auf halbem Weg zwischen gleich viel Fläche und gleich vielen Orten.
static void SplitZones( gentity_t **spots, int numSpots, const int *eras, int numEras, const float *box, char *out, int size ) {
	float	first[4], second[4], at;
	int		a, left = numEras / 2, cut = numSpots * left / numEras;

	if ( numEras == 1 ) {	// am Rand der Map offen
		Q_strcat( out, size, va( "%i %.0f %.0f %.0f %.0f ", eras[0], box[0] == mapBox[0] ? -99999 : box[0], box[1] == mapBox[1] ? -99999 : box[1],
			box[2] == mapBox[2] ? 99999 : box[2], box[3] == mapBox[3] ? 99999 : box[3] ) );
		return;
	}
	a = zoneAxis = box[3] - box[1] > box[2] - box[0];
	qsort( spots, numSpots, sizeof( *spots ), CompareSpots );
	at = box[a] + ( box[a + 2] - box[a] ) * left / numEras;
	if ( cut > 0 ) {
		at = ( at + ( spots[cut - 1]->s.origin[a] + spots[cut]->s.origin[a] ) / 2 ) / 2;
	}
	at = floor( at );
	for ( cut = 0 ; cut < numSpots && spots[cut]->s.origin[a] < at ; cut++ ) {
	}
	memcpy( first, box, sizeof( first ) );
	memcpy( second, box, sizeof( second ) );
	first[a + 2] = second[a] = at;
	SplitZones( spots, cut, eras, left, first, out, size );
	SplitZones( spots + cut, numSpots - cut, eras + left, numEras - left, second, out, size );
}

// Multiverse: legt die Zonen fest, sobald alle Gegenstände und Startplätze der Map da sind
void Era_InitZones( void ) {
	gentity_t	*spots[MAX_GENTITIES];
	char		s[MAX_INFO_STRING] = "";
	int			i, a, numSpots = 0, numEras = 0, eras[ERA_COUNT];

	if ( g_eraMode.integer == 4 ) {
		mapBox[0] = mapBox[1] = 99999;
		mapBox[2] = mapBox[3] = -99999;
		for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
			if ( g_entities[i].inuse && ( g_entities[i].item || !Q_stricmp( g_entities[i].classname, "info_player_deathmatch" ) ) ) {
				spots[numSpots++] = &g_entities[i];
				for ( a = 0 ; a < 2 ; a++ ) {
					mapBox[a] = MIN( mapBox[a], g_entities[i].s.origin[a] );
					mapBox[a + 2] = MAX( mapBox[a + 2], g_entities[i].s.origin[a] );
				}
			}
		}
		for ( i = 0 ; i < ERA_COUNT ; i++ ) {
			if ( g_eraWorlds.integer & ( 1 << i ) ) {
				eras[numEras++] = i;
			}
		}
		if ( numEras ) {
			SplitZones( spots, numSpots, eras, numEras, mapBox, s, sizeof( s ) );
		}
		G_LogPrintf( "EraZones: %s\n", s );
	}
	trap_SetConfigstring( CS_ZONES, s );
	BG_ZonesParse( s );
}

// Ära, in der jemand an diesem Ort startet
void Era_Spawn( gclient_t *client, const vec3_t origin ) {
	int	era = BG_ZoneEra( origin, 0 );

	if ( era >= 0 ) {
		client->pers.era = era;
	}
	client->ps.generic1 = client->pers.era;
}

qboolean Era_WeaponsLocked( void ) {
	return round_.phase == ROUND_COUNTDOWN;
}

qboolean Era_Friends( gentity_t *a, gentity_t *b ) {
	return g_eraFriendly.integer && !g_eraMode.integer && a != b && a->client && b->client
		&& BG_Era( a->client->ps.generic1 ) == BG_Era( b->client->ps.generic1 );
}

// Ära, mit der ein Treffer zählt: die, zu der der Schütze jetzt gehört. Wurde er übernommen, während sein Geschoss
// noch flog, ist das schon die neue. ps.generic1 zeigt bis zum Respawn noch die alte.
int Era_OfHit( gentity_t *attacker ) {
	return BG_Era( attacker->client->pers.era );
}

void Era_ClientBegin( gclient_t *client ) {
	// Mitten in der Runde kommt jeder in die kleinste noch lebende Ära und erhält keinen Startbonus
	qboolean late = !g_eraMode.integer && ( round_.phase == ROUND_FIGHT || round_.phase == ROUND_RESULT );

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
	if ( round_.phase == ROUND_FIGHT && !g_eraMode.integer ) {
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
		if ( level.clients[i].pers.connected == CON_CONNECTING && !round_.round ) {	// später hält ein Nachzügler niemanden mehr auf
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
	Com_sprintf( s, sizeof( s ), "%i %i %i %i %i %s %i", round_.phase, round_.endTime, round_.round,
		g_eraMode.integer ? 0 : players == 2 ? DUEL_ROUNDS : g_eraRounds.integer, round_.winner, digits,
		g_eraMode.integer == 3 && round_.phase == ROUND_FIGHT && level.time >= round_.chaosTime - CHAOS_WARNING ? round_.chaosTime : 0 );
	if ( strcmp( s, round_.published ) ) {
		Q_strncpyz( round_.published, s, sizeof( round_.published ) );
		trap_SetConfigstring( CS_ERA, s );
	}
}

static void Flash( gentity_t *ent ) {
	gentity_t	*te = G_TempEntity( ent->client->ps.origin, EV_PLAYER_TELEPORT_IN );

	te->s.clientNum = ent->s.clientNum;
}

// Zeit bis zum nächsten Tausch. Lange Partien tauschen seltener, aber öfter insgesamt: im Mittel alle 40 s bei 5 Minuten,
// 60 s bei 10, 100 s bei 20. Jede Pause schwankt um 40 %. Ein Fraglimit zählt ein Viertel als Minuten: 20 Frags sind mit vier Bots nach gut 4 Minuten erreicht.
static int ChaosPause( void ) {
	int	time = g_timelimit.integer > 0 ? g_timelimit.integer : 0, frags = g_fraglimit.integer > 0 ? MAX( 1, g_fraglimit.integer / 4 ) : 0;
	int	minutes = time && frags ? MIN( time, frags ) : time + frags;

	return ( 20 + 4 * ( minutes ? MIN( minutes, 20 ) : 10 ) ) * ( 600 + 800 * random() );
}

// Zwei Spieler tauschen Ära und Inventar: Waffen, Munition, Rüstung, Powerups. Ort und Leben behält jeder.
static void ChaosSwap( gentity_t *a, gentity_t *b ) {
	playerState_t	*p = &a->client->ps, *q = &b->client->ps, old = *p;
	int				i;

#define SWAP( field )	( p->field = q->field, q->field = old.field )
	SWAP( generic1 );
	SWAP( weapon );
	SWAP( stats[STAT_WEAPONS] );
	SWAP( stats[STAT_ARMOR] );
	SWAP( stats[STAT_HOLDABLE_ITEM] );
	for ( i = 0 ; i < MAX_WEAPONS ; i++ ) {
		SWAP( ammo[i] );
	}
	for ( i = 0 ; i < MAX_POWERUPS ; i++ ) {
		SWAP( powerups[i] );
	}
#undef SWAP
	for ( i = 0 ; i < 2 ; i++ ) {
		gentity_t	*ent = i ? b : a, *other = i ? a : b;

		ent->client->pers.era = ent->client->ps.generic1;
		ent->client->ps.stats[STAT_LOAD] = 0;
		ent->client->ps.weaponstate = WEAPON_FIRING;
		ent->client->ps.weaponTime = CHAOS_REST;
		Flash( ent );
		trap_SendServerCommand( ent - g_entities, va( "cp \"%s\nYou swapped with %s\n\"", eraName[BG_Era( ent->client->ps.generic1 )], other->client->pers.netname ) );
	}
	G_LogPrintf( "EraSwap: %i %i %i %i %i\n", level.time, a->s.number, b->s.number, a->client->pers.era, b->client->pers.era );
}

// Lost alle Lebenden zu Paaren aus zwei verschiedenen Ären aus. Einer kommt immer aus der größten Ära, so bleiben möglichst wenige übrig.
static int ChaosRound( void ) {
	int	i, big, first, second, pairs = 0, count[ERA_COUNT], era[MAX_CLIENTS];

	memset( count, 0, sizeof( count ) );
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		era[i] = Playing( i ) && g_entities[i].health > 0 ? BG_Era( level.clients[i].pers.era ) : -1;
		if ( era[i] >= 0 ) {
			count[era[i]]++;
		}
	}
	while ( 1 ) {
		int	seenFirst = 0, seenSecond = 0;

		big = 0;
		for ( i = 1 ; i < ERA_COUNT ; i++ ) {
			if ( count[i] > count[big] ) {
				big = i;
			}
		}
		first = second = -1;
		for ( i = 0 ; i < level.maxclients ; i++ ) {	// jeder Kandidat mit gleicher Wahrscheinlichkeit
			if ( era[i] == big && rand() % ++seenFirst == 0 ) {
				first = i;
			} else if ( era[i] >= 0 && era[i] != big && rand() % ++seenSecond == 0 ) {
				second = i;
			}
		}
		if ( first < 0 || second < 0 ) {
			return pairs;
		}
		count[era[first]]--;
		count[era[second]]--;
		era[first] = era[second] = -1;
		ChaosSwap( &g_entities[first], &g_entities[second] );
		pairs++;
	}
}

// Ende eines Deathmatchs (g_eraMode 1 bis 4): Fraglimit, oder Zeitlimit mit einem alleinigen Ersten
static qboolean MatchDecided( void ) {
	int	i, score, best = -9999, leaders = 0;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( !Playing( i ) ) {
			continue;
		}
		score = level.clients[i].ps.persistant[PERS_SCORE];
		if ( score > best ) {
			best = score;
			leaders = 0;
		}
		leaders += score == best;
	}
	return ( g_fraglimit.integer > 0 && best >= g_fraglimit.integer )
		|| ( round_.endTime && level.time >= round_.endTime && leaders == 1 );
}

static void ZoneFrame( void );

void Era_RunFrame( void ) {
	int	i, players, alive = 0, best = 0, tied = 0, count[ERA_COUNT];

	if ( level.intermissiontime || level.intermissionQueued ) {
		return;
	}
	ZoneFrame();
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
			round_.chaosTime = level.time + ChaosPause();
		}
		break;
	case ROUND_FIGHT:
		if ( g_eraMode.integer ) {
			if ( MatchDecided() ) {
				LogExit( "Deathmatch decided." );
			} else if ( g_eraMode.integer == 3 && level.time >= round_.chaosTime ) {
				// Sind gerade zu viele tot, eine Sekunde später noch einmal. Spielen alle dieselbe Ära, gibt es nichts zu tauschen.
				round_.chaosTime = level.time + ( ChaosRound() || alive < 2 ? ChaosPause() : 1000 );
			}
			break;
		}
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

	for ( i = bg_arsenal ? 8 : 0 ; i < ARRAY_LEN( table ) ; i++ ) {	// die ersten acht sind Waffen und Munition
		if ( !Q_stricmp( classname, table[i][0] ) ) {
			return table[i][1];
		}
	}
	return classname;
}

/*
Alle Waffen der Welt (g_arsenal): Jeder startet damit, Fundstücke füllen nur noch die Munition auf.
*/
static int AmmoGift( int pool, int era ) {
	switch ( pool ) {
	case WP_MACHINEGUN:			return 50;
	case WP_SHOTGUN:			return 10;
	case WP_GRENADE_LAUNCHER:
	case WP_ROCKET_LAUNCHER:	return 5;
	case WP_RAILGUN:			return 5;
	case WP_BFG:				return 2;
	case WP_LIGHTNING:			return 60;
	case WP_PLASMAGUN:			return 40;
	}
	return 0;
}

// Alle Waffen der jetzigen Ära. Ein Vorrat wird je Leben nur einmal gefüllt, sonst gäbe jeder Slip neue Munition.
static void GiveArsenal( gclient_t *client ) {
	int	w, cost, pool, era = client->ps.generic1;

	client->ps.stats[STAT_WEAPONS] = BG_EraWeapons( era );
	for ( w = WP_MACHINEGUN ; w < WP_NUM_WEAPONS ; w++ ) {
		if ( client->ps.stats[STAT_WEAPONS] & ( 1 << w ) ) {
			pool = BG_EraPool( w, era, &cost );
			if ( pool != WP_GAUNTLET && !( client->slipPools & ( 1 << pool ) ) ) {	// Kettensäge
				client->slipPools |= 1 << pool;
				client->ps.ammo[pool] = pool == WP_MACHINEGUN ? 100 : pool == WP_SHOTGUN ? 20 : pool == WP_PLASMAGUN ? 50 : AmmoGift( pool, era );
			}
		}
	}
}

void Era_Loadout( gclient_t *client ) {
	client->slipPools = 0;
	if ( g_rocketArena.integer ) {
		memset( client->ps.ammo, 0, sizeof( client->ps.ammo ) );
		client->ps.stats[STAT_WEAPONS] = 1 << WP_ROCKET_LAUNCHER;
		client->ps.ammo[WP_ROCKET_LAUNCHER] = -1;
		client->ps.stats[STAT_ARMOR] = 100;
		return;
	}

	memset( client->ps.ammo, 0, sizeof( client->ps.ammo ) );
	client->ps.ammo[WP_GAUNTLET] = -1;
	GiveArsenal( client );
}

static void EnterEra( gentity_t *ent, int era ) {
	gclient_t	*client = ent->client;

	client->pers.era = client->ps.generic1 = era;
	if ( bg_arsenal ) {
		GiveArsenal( client );
		if ( !( client->ps.stats[STAT_WEAPONS] & ( 1 << client->ps.weapon ) ) ) {
			client->ps.weapon = WP_MACHINEGUN;
			client->ps.weaponstate = WEAPON_READY;
		}
	}
	G_LogPrintf( "EraSlip: %i %i\n", ent->s.number, era );
}

// Slipstream: Der Spieler wechselt lebend die Ära. Ort, Leben, Rüstung, Waffen und Munition bleiben.
void Era_Slip( gentity_t *ent, int step ) {
	gclient_t	*client = ent->client;
	int			i, era;

	if ( g_eraMode.integer != 2 ) {
		trap_SendServerCommand( ent - g_entities, "print \"Changing the era needs the Slipstream mode.\n\"" );
		return;
	}
	if ( client->sess.sessionTeam == TEAM_SPECTATOR || ent->health <= 0 || level.intermissiontime || level.time < client->slipTime + SLIP_PAUSE ) {
		return;
	}
	era = BG_Era( client->ps.generic1 );
	for ( i = 1 ; i < ERA_COUNT ; i++ ) {
		era = ( era + step + ERA_COUNT ) % ERA_COUNT;
		if ( g_eraWorlds.integer & ( 1 << era ) ) {
			break;
		}
	}
	client->slipTime = level.time;
	EnterEra( ent, era );
	Flash( ent );
}

// Multiverse: Wer weit genug in einer anderen Zone steht, gehört zu ihrer Ära.
static void ZoneFrame( void ) {
	int	i, era;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( Playing( i ) && g_entities[i].health > 0 ) {
			era = BG_ZoneEra( level.clients[i].ps.origin, ZONE_INSET );
			if ( era >= 0 && era != BG_Era( level.clients[i].ps.generic1 ) ) {
				EnterEra( &g_entities[i], era );
			}
		}
	}
}

void Era_GiveAmmo( gentity_t *item, gentity_t *other ) {
	playerState_t	*ps = &other->client->ps;
	int				cost, pool = BG_EraPool( BG_EraItemWeapon( item->item->giTag, ps->generic1 ), ps->generic1, &cost );

	if ( ps->ammo[pool] >= 0 ) {
		ps->ammo[pool] = MIN( BG_EraMaxAmmo( pool ), ps->ammo[pool] + AmmoGift( pool, ps->generic1 ) );
	}
}

// Dooms BFG trifft beim Einschlag alles, was der Schütze vor sich sieht. Die Kugel aus Quake 2 schießt unterwegs auf alles in der Nähe.
void Era_Bfg( gentity_t *ball, qboolean exploded ) {
	int			i, era = ball->s.generic1;
	gentity_t	*owner = ball->parent, *from = era == ERA_DOOM ? owner : ball;
	vec3_t		forward, d;
	trace_t		tr;

	if ( !bg_arsenal || ball->s.weapon != WP_BFG || !owner || !owner->client || era != ( exploded ? ERA_DOOM : ERA_Q2 ) ) {
		return;
	}
	if ( !exploded ) {
		if ( level.time < ball->timestamp ) {
			return;
		}
		ball->timestamp = level.time + 100;
	}
	AngleVectors( owner->client->ps.viewangles, forward, NULL, NULL );
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gentity_t	*t = &g_entities[i];

		if ( t == owner || !t->inuse || !t->client || !t->takedamage || t->health <= 0 || Era_Friends( owner, t ) ) {
			continue;
		}
		VectorSubtract( t->r.currentOrigin, from->r.currentOrigin, d );
		if ( VectorNormalize( d ) > ( exploded ? 1024 : 256 ) || ( exploded && DotProduct( d, forward ) < 0.7f ) ) {
			continue;
		}
		trap_Trace( &tr, from->r.currentOrigin, NULL, NULL, t->r.currentOrigin, from->s.number, MASK_SOLID );
		if ( tr.fraction == 1 ) {
			G_Damage( t, ball, owner, d, t->r.currentOrigin, exploded ? 60 : 10, 0, MOD_BFG_SPLASH );
		}
	}
}

static qboolean Era_Abyss( gentity_t *ent, const vec3_t start ) {
	vec3_t	v, p, next;
	trace_t	tr;
	int		i;

	VectorCopy( start, v );
	VectorCopy( ent->client->ps.origin, p );
	p[2] += 1;
	for ( i = 0 ; i < 9 ; i++ ) {
		VectorMA( p, 0.1f, v, next );
		v[2] -= ent->client->ps.gravity * 0.1f;
		trap_Trace( &tr, p, ent->r.mins, ent->r.maxs, next, ent->s.number, MASK_PLAYERSOLID );
		if ( tr.startsolid || ( tr.fraction < 1 && tr.plane.normal[2] >= 0.7f ) ) {
			return qfalse;
		}
		VectorCopy( tr.endpos, p );
		if ( tr.fraction < 1 ) {
			VectorMA( v, -1.01f * DotProduct( v, tr.plane.normal ), tr.plane.normal, v );
		}
	}
	VectorCopy( p, next );
	next[2] -= 1500;
	trap_Trace( &tr, p, ent->r.mins, ent->r.maxs, next, ent->s.number, MASK_PLAYERSOLID );
	return tr.fraction == 1;
}

/*
Bots cannot see an abyss: their paths know ledges, but not how far a world carries them. Before a bot
walks or jumps off, its flight is computed. Unless it lands within a second, or there is floor right below
it then, it goes along the edge. In the air it brakes while there still is floor below, except after a hit:
shooting bots off a tower has to work.
*/
void Era_BotEdge( gentity_t *ent, usercmd_t *cmd ) {
	playerState_t	*ps = &ent->client->ps;
	vec3_t			angles, forward, right, wish, v;
	int				i, side;
	const eraAlt_t	*alt;

	if ( !( ent->r.svFlags & SVF_BOT ) || ps->pm_type != PM_NORMAL ) {
		return;
	}
	// Jede vierte Zeitspanne von zwei Sekunden schießen Bots mit dem Zweitfeuer, sofern sie eines haben
	if ( ( cmd->buttons & BUTTON_ATTACK ) && ( level.time / 2000 + ent->s.number ) % 4 == 0 && ( alt = BG_EraAlt( ps->weapon, ps->generic1 ) ) != NULL && alt->time ) {
		cmd->buttons ^= BUTTON_ATTACK | BUTTON_ALT;
	}
	if ( ps->groundEntityNum == ENTITYNUM_NONE ) {
		VectorSet( v, 0, 0, ps->velocity[2] );
		if ( ps->velocity[2] < 300 && ent->pain_debounce_time + 1500 < level.time && Era_Abyss( ent, ps->velocity ) && !Era_Abyss( ent, v ) ) {
			cmd->forwardmove = cmd->rightmove = 0;
			ps->velocity[0] = ps->velocity[1] = 0;
		}
		return;
	}
	// a jump pad has just pushed: it knows where it throws
	if ( ps->velocity[2] > 300 ) {
		return;
	}
	VectorSet( angles, 0, SHORT2ANGLE( cmd->angles[YAW] + ps->delta_angles[YAW] ), 0 );
	AngleVectors( angles, forward, right, NULL );
	for ( i = 0 ; i < 3 ; i++ ) {
		wish[i] = forward[i] * cmd->forwardmove + right[i] * cmd->rightmove;
	}
	VectorNormalize( wish );
	VectorScale( wish, ps->speed, wish );
	VectorCopy( ps->velocity, v );
	if ( cmd->upmove > 0 ) {
		v[2] = BG_EraPhysics( ps->generic1, g_eraPhysics.integer )->jump;
	}
	if ( Era_Abyss( ent, v ) || ( cmd->upmove <= 0 && Era_Abyss( ent, wish ) ) ) {
		cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
		VectorClear( ps->velocity );
		// go along the edge instead of standing there for good, for some seconds to one side, then to the other
		side = ( level.time / 3000 + ent->s.number ) & 1 ? 1 : -1;
		for ( i = 1 ; i < 7 && VectorLengthSquared( wish ) > 1 ; i++ ) {
			RotatePointAroundVector( v, axisDefault[2], wish, ( i & 1 ? side : -side ) * ( i + 1 ) / 2 * 50 );
			if ( !Era_Abyss( ent, v ) ) {
				cmd->forwardmove = 127 * DotProduct( v, forward ) / ps->speed;
				cmd->rightmove = 127 * DotProduct( v, right ) / ps->speed;
				break;
			}
		}
	}
}
