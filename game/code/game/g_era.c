// Quadverse: Rundenablauf, Übernahme beim Tod, Verbündete.
#include "g_local.h"

#define COUNTDOWN_TIME	3000
#define RESULT_TIME		8000
#define REVENGE_TIME	3000	// Sturz oder Lava kurz nach einem Treffer zählt für den Gegner
#define ROUND_BONUS		3
#define DUEL_ROUNDS		15
#define DUEL_PAUSE		1500	// ms vom Tod bis zum nächsten Paar, kürzer als die Sperre vor dem Wiedereinstieg
#define RETURN_PAUSE	4000	// ms zwischen Hinrunde und Rückspiel
#define SLIP_PAUSE		400		// ms zwischen zwei Wechseln
#define ZONE_LARGE		3400	// ab dieser Länge der Map sind drei Ären zugleich voreingestellt, sonst zwei
#define ZONE_PAUSE		2000	// ms bis zum nächsten Wechsel, sonst flackert die Map im Kampf an der Grenze
#define ZONE_INSET		64		// so weit muss man in der neuen Zone stehen
#define CHAOS_WARNING	3000	// so lange vorher zählt die Anzeige herunter
#define EXILE_TIME		10000	// so lange dauert eine Verbannung höchstens
#define EXILE_SHELTER	5000	// danach kann einen so lange niemand wieder verbannen
#define EXILE_FRAG		500		// ms zwischen dem Frag und der Heimkehr, sonst nennt die Todesmeldung schon die Waffe von zu Hause
#define CHAOS_REST		300		// ms ohne Schuss nach dem Tausch, bis die neue Waffe auch beim Client gewählt ist

static struct {
	roundPhase_t	phase;
	int				endTime;	// Ende von Countdown, Kampf (0 = kein Limit) oder Ergebnis
	int				round;
	int				winner;
	int				matchEnd;	// g_eraDuel: Ende der Partie, sie läuft über alle Duelle
	int				turns;		// g_eraDuel: die nächste Nummer in der Schlange
	int				before[MAX_CLIENTS];	// g_eraReturn: Punkte aus der Hinrunde
	int				chaosTime;	// nächster Tausch in Absolute Chaos
	qboolean		contested;	// waren in dieser Runde schon mindestens zwei Ären im Spiel?
	char			published[MAX_INFO_STRING];
} round_;

static qboolean Playing( int i ) {
	return level.clients[i].pers.connected == CON_CONNECTED && level.clients[i].sess.sessionTeam != TEAM_SPECTATOR;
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
	round_.turns = 2 * MAX_CLIENTS;
}

// Multiverse: Streifen quer zur längeren Seite der Map, siehe BG_ZoneBand. Nur der Server kennt sie, jeder sieht die ganze Map in seiner Ära.
static struct {
	int		num, axis;			// 0 Streifen: ein anderer Modus
	float	from, size;
	int		eras[ERA_COUNT], numEras;
} zones;

// Legt die Streifen fest, sobald alle Gegenstände und Startplätze der Map da sind
void Era_InitZones( void ) {
	float	mins[2] = { 99999, 99999 }, maxs[2] = { -99999, -99999 };
	char	s[MAX_INFO_STRING] = "";
	int		i, a, other;

	memset( &zones, 0, sizeof( zones ) );
	if ( g_eraMode.integer != 4 ) {
		return;
	}
	for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
		if ( g_entities[i].inuse && ( g_entities[i].item || !Q_stricmp( g_entities[i].classname, "info_player_deathmatch" ) ) ) {
			for ( a = 0 ; a < 2 ; a++ ) {
				mins[a] = MIN( mins[a], g_entities[i].s.origin[a] );
				maxs[a] = MAX( maxs[a], g_entities[i].s.origin[a] );
			}
		}
	}
	zones.axis = maxs[1] - mins[1] > maxs[0] - mins[0];
	zones.from = mins[zones.axis];
	zones.size = MAX( 1, maxs[zones.axis] - mins[zones.axis] );
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {	// gemischt, damit nicht jede Partie gleich beginnt
		if ( g_eraWorlds.integer & ( 1 << i ) ) {
			other = rand() % ( zones.numEras + 1 );
			zones.eras[zones.numEras++] = zones.eras[other];
			zones.eras[other] = i;
		}
	}
	zones.num = g_eraZones.integer > 0 ? g_eraZones.integer : zones.size > ZONE_LARGE ? 3 : 2;
	zones.num = MIN( MIN( zones.num, 4 ), zones.numEras );
	for ( i = 0 ; i < zones.numEras ; i++ ) {
		Q_strcat( s, sizeof( s ), va( " %i", zones.eras[i] ) );
	}
	G_LogPrintf( "EraZones: %i of%s\n", zones.num, s );
}

// Ära an diesem Ort, -1 näher als „inset“ an einer Grenze. So flackert die Ära nicht, wenn jemand auf der Grenze steht.
static int ZoneEra( const vec3_t at, float inset ) {
	int	msec = level.time - level.startTime, band;

	if ( !zones.num ) {
		return -1;
	}
	band = BG_ZoneBand( ( at[zones.axis] - inset - zones.from ) / zones.size, msec, zones.num );
	if ( band != BG_ZoneBand( ( at[zones.axis] + inset - zones.from ) / zones.size, msec, zones.num ) ) {
		return -1;
	}
	return zones.eras[band % zones.numEras];
}

// Was in ps.generic1 steht: die Ära, bei Aliens versus Predator dazu, ob er den Marine spielt
static int Generic( const gclient_t *client, int era ) {
	return era == ERA_AVP && client->pers.figure == 1 ? era | MARINE : era;
}

// Ära, in der jemand an diesem Ort startet
void Era_Spawn( gclient_t *client, const vec3_t origin ) {
	int	era = ZoneEra( origin, 0 );

	if ( era >= 0 ) {
		client->pers.era = era;
	}
	client->ps.generic1 = Generic( client, client->pers.era );
}

qboolean Era_WeaponsLocked( void ) {
	return round_.phase == ROUND_COUNTDOWN;
}

qboolean Era_Friends( gentity_t *a, gentity_t *b ) {
	if ( g_gametype.integer >= GT_TEAM ) {	// Capture the Flag: Teams sind Farben, keine Ären
		return a != b && OnSameTeam( a, b );
	}
	return g_eraFriendly.integer && !g_eraMode.integer && a != b && a->client && b->client
		&& BG_Era( a->client->ps.generic1 ) == BG_Era( b->client->ps.generic1 );
}

// Ära, mit der ein Treffer zählt: die, zu der der Schütze jetzt gehört. Wurde er übernommen, während sein Geschoss
// noch flog, ist das schon die neue. ps.generic1 zeigt bis zum Respawn noch die alte.
int Era_OfHit( gentity_t *attacker ) {
	return BG_Era( attacker->client->pers.era );
}

/*
Rocket Arena eins gegen eins (g_eraDuel): Zwei spielen, die anderen schauen zu und warten. Wer stirbt, stellt sich hinten an.
Jeder hat eine Nummer, die beiden niedrigsten spielen. Der Sieger behält seine und bleibt damit.
*/
qboolean Era_Duel( void ) {
	return g_eraDuel.integer && g_eraMode.integer == 1 && g_gametype.integer < GT_TEAM;
}

int Era_Score( const gclient_t *client ) {
	return Era_Duel() && client->sess.sessionTeam == TEAM_SPECTATOR ? client->pers.duelScore : client->ps.persistant[PERS_SCORE];
}

// Wie viele sind vor ihm dran?
static int DuelAhead( const gclient_t *client ) {
	int	i, n = 0;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		n += level.clients[i].pers.connected == CON_CONNECTED && level.clients[i].pers.duelTurn < client->pers.duelTurn;
	}
	return n;
}

static void DuelNews( const gclient_t *client ) {
	int	ahead = DuelAhead( client ) - 2;

	trap_SendServerCommand( client - level.clients, ahead > 0 ? va( "cp \"%i ahead of you\n\"", ahead ) : "cp \"You are next\n\"" );
}

static void DuelSit( gclient_t *client ) {
	const qboolean	bot = ( g_entities[client - level.clients].r.svFlags & SVF_BOT ) != 0;

	client->sess.sessionTeam = TEAM_SPECTATOR;
	client->sess.spectatorState = bot ? SPECTATOR_FREE : SPECTATOR_FOLLOW;
	client->sess.spectatorClient = bot ? 0 : -1;	// -1: folgt immer einem der beiden, Feuer wechselt zum anderen
	ClientUserinfoChanged( client - level.clients );
}

static void DuelStand( gclient_t *client ) {
	client->sess.sessionTeam = TEAM_FREE;
	client->sess.spectatorState = SPECTATOR_NOT;
	client->sess.spectatorClient = 0;
	client->ps.clientNum = client - level.clients;
	client->ps.pm_flags &= ~PMF_FOLLOW;
	memset( client->ps.persistant, 0, sizeof( client->ps.persistant ) );
	client->ps.persistant[PERS_SCORE] = client->pers.duelScore;
	ClientUserinfoChanged( client - level.clients );
}

// Setzt die nächsten beiden ein und gibt zurück, wie viele spielen
static int DuelSeat( void ) {
	int	i, n = 0;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gclient_t	*c = &level.clients[i];
		qboolean	play;

		if ( c->pers.connected != CON_CONNECTED ) {
			continue;
		}
		play = DuelAhead( c ) < 2;
		n += play;
		if ( play == Playing( i ) ) {
			continue;
		}
		if ( play ) {
			DuelStand( c );
		} else {
			c->pers.duelScore = c->ps.persistant[PERS_SCORE];
			DuelSit( c );
		}
		trap_UnlinkEntity( &g_entities[i] );
		ClientSpawn( &g_entities[i] );
	}
	CalculateRanks();
	return n;
}

// Wer tot ist, stellt sich hinten an. Gibt zurück, ob das Duell vorbei ist
static qboolean DuelDecided( void ) {
	int	i, alive = 0;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		alive += Playing( i ) && g_entities[i].health > 0;
	}
	for ( i = 0 ; i < level.maxclients && alive < 2 ; i++ ) {
		if ( Playing( i ) && g_entities[i].health <= 0 ) {
			level.clients[i].pers.duelTurn = round_.turns++;
		}
	}
	return alive < 2;
}

// Zur Punktetafel stehen alle wieder auf, auch für die nächste Partie
void Era_DuelOver( void ) {
	int	i;

	if ( !Era_Duel() ) {
		return;
	}
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[i].pers.connected == CON_CONNECTED && !Playing( i ) ) {
			DuelStand( &level.clients[i] );
		}
	}
	CalculateRanks();
}

void Era_ClientBegin( gclient_t *client ) {
	// Mitten in der Runde kommt jeder in die kleinste noch lebende Ära und erhält keinen Startbonus
	int			i;
	qboolean	late = !g_eraMode.integer && ( round_.phase == ROUND_FIGHT || round_.phase == ROUND_RESULT );

	client->pers.bonusEra = -1;
	client->pers.connected = CON_CONNECTING;	// sich selbst nicht mitzählen
	client->pers.era = late || client->pers.startEra < 0 ? SmallestEra( late ) : client->pers.startEra;
	client->pers.connected = CON_CONNECTED;
	if ( !late ) {
		client->pers.bonusEra = client->pers.era;
	}
	if ( Era_Duel() ) {	// am Anfang sind die Menschen vor den Bots dran, wer später kommt, stellt sich an
		i = client - level.clients;
		client->pers.duelTurn = round_.round ? round_.turns++ : g_entities[i].r.svFlags & SVF_BOT ? i + MAX_CLIENTS : i;
		if ( round_.round && !level.intermissiontime ) {
			DuelSit( client );
		}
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

// Reborn: irgendeine erlaubte Ära außer der jetzigen, jede gleich wahrscheinlich. Gibt es keine, bleibt es dabei.
static void Reborn( gentity_t *ent ) {
	int	i, seen = 0, era = BG_Era( ent->client->pers.era ), other = era;

	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		if ( i != era && ( g_eraWorlds.integer & ( 1 << i ) ) && rand() % ++seen == 0 ) {
			other = i;
		}
	}
	ent->client->pers.era = other;	// gilt ab dem Respawn, siehe Era_Spawn
	G_LogPrintf( "EraReborn: %i %i %i\n", ent->s.number, era, other );
}

// Gibt zurück, wie viele Punkte dieser Tod dem Täter bringt
int Era_Killed( gentity_t *self, gentity_t *attacker ) {
	int			era, was = BG_Era( self->client->pers.era ), worth = 1;
	gclient_t	*c = self->client;

	if ( c->exileEnd ) {	// der Tod bringt nach Hause, dort steigt man mit neuer Ausrüstung ein
		c->exileEnd = 0;
		c->pers.era = c->home.era;
		worth = 2;
	}

	if ( !attacker || !attacker->client || attacker == self ) {
		if ( round_.phase == ROUND_FIGHT && g_eraMode.integer == 5 ) {	// auch ein Sturz bringt eine neue
			Reborn( self );
		}
		return worth;
	}
	if ( attacker->client->exileEnd ) {
		attacker->client->exileEnd = attacker->client->ps.powerups[PW_EXILE] = MIN( attacker->client->exileEnd, level.time + EXILE_FRAG );
	}
	era = Era_OfHit( attacker );
	G_LogPrintf( "EraKill: %i %i %i %i %i\n", level.time, era, attacker->s.weapon,
		was, (int)Distance( self->r.currentOrigin, attacker->r.currentOrigin ) );
	if ( round_.phase == ROUND_FIGHT && g_eraMode.integer == 5 ) {
		Reborn( self );
	} else if ( round_.phase == ROUND_FIGHT && !g_eraMode.integer ) {
		self->client->pers.era = era;
	}
	return worth;
}

static void ResetItems( void ) {
	int			i;
	gentity_t	*ent;

	for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
		ent = &g_entities[i];
		if ( !ent->inuse ) {
			continue;
		}
		if ( ent->s.eType == ET_MISSILE && ent->s.weapon == WP_GRAPPLING_HOOK ) {
			Weapon_HookFree( ent );		// löst auch den Zeiger beim Spieler
		} else if ( ent->s.eType == ET_MISSILE || ( ent->s.eType == ET_ITEM && ( ent->flags & FL_DROPPED_ITEM ) ) ) {
			G_FreeEntity( ent );
		} else if ( ent->s.eType == ET_ITEM && ent->think == RespawnItem ) {
			ent->nextthink = level.time;
		}
	}
}

// Zu zweit, jeder in seiner Ära: Nach der Hinrunde tauschen beide die Ären, am Ende zählt die Summe
static qboolean Return( int players ) {
	return g_eraReturn.integer && g_eraMode.integer == 1 && g_gametype.integer == GT_FFA && !Era_Duel() && players == 2;
}

static void StartRound( void ) {
	int	i, count[ERA_COUNT], other = -1;
	qboolean	back = round_.round == 1 && Return( CountEras( count ) );

	round_.phase = ROUND_COUNTDOWN;
	round_.endTime = level.time + COUNTDOWN_TIME;
	round_.round++;
	round_.winner = -1;
	round_.contested = qfalse;
	Team_ResetFlags();	// vor ResetItems: eine liegende Flagge muss zurück an ihren Platz
	ResetItems();
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gclient_t *c = &level.clients[i];
		if ( !Playing( i ) ) {
			continue;
		}
		if ( c->pers.startEra >= 0 ) {
			c->pers.era = c->pers.startEra;
		}
		round_.before[i] = Era_Score( c );
		if ( back && other < 0 ) {
			other = i;
		} else if ( back ) {
			int	era = c->pers.era;

			c->pers.era = level.clients[other].pers.era;
			level.clients[other].pers.era = level.clients[other].pers.bonusEra = era;
		}
		c->pers.bonusEra = c->pers.era;
		c->eraHurtTime = 0;
		c->pers.teamState.state = TEAM_BEGIN;	// Capture the Flag: jeder beginnt in seiner Basis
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

/*
Spielen auf einer Doom-Map alle Doom, mit Originalwaffen und ohne Wechsel der Ära, gilt dort, was in Doom lag: jede Flinte für sich,
der Rucksack, die Mengen aus GiveDoom und 30 Sekunden bis zur Wiederkehr. Kommt jemand aus einer anderen Ära dazu, gilt wieder die gemeinsame Übersetzung.
*/
static const struct { int type; const char *shared, *pure; } doomItems[] = {
	{ 2001, "weapon_shotgun", "weapon_grenadelauncher" }, { 8, "ammo_shells", "ammo_lightning" } };	// was auf Doom-Maps sonst nicht vorkommt

static gitem_t *DoomItem( const gentity_t *ent, qboolean pure ) {
	int		i, k;

	for ( i = 0 ; i < ARRAY_LEN( doomItems ) ; i++ ) {
		if ( doomItems[i].type == ent->doomType ) {
			for ( k = 1 ; k < bg_numItems ; k++ ) {
				if ( !strcmp( bg_itemlist[k].classname, pure ? doomItems[i].pure : doomItems[i].shared ) ) {
					return &bg_itemlist[k];
				}
			}
		}
	}
	return NULL;
}

void Era_DoomSpawn( gentity_t *ent ) {
	gitem_t	*item = DoomItem( ent, qtrue );

	level.doomMap = qtrue;
	bg_mapEra = ERA_DOOM;
	ent->s.generic1 = ent->doomType == 2007 || ent->doomType == 2008 || ent->doomType == 2010 || ent->doomType == 2047;	// das kleine Bild, siehe CG_EraItem
	if ( item ) {
		RegisterItem( item );
	}
}

/*
In der Ära der Map gibt eine Packung Munition keine Waffe her, die dort selbst irgendwo liegt. Spielen alle in dieser Ära, gibt keine eine:
Dann liegt nur, was im Original lag.
*/
void Era_MapItems( void ) {
	int			i, players = 0, guns = 0;
	qboolean	pure = bg_mapEra >= 0 && bg_arsenal == ORIGINAL && g_eraMode.integer == 1;
	gitem_t		*item;

	for ( i = 0 ; i < level.maxclients && pure ; i++ ) {
		if ( Playing( i ) ) {
			players++;
			pure = BG_Era( level.clients[i].pers.era ) == bg_mapEra;
		}
	}
	pure = pure && players;
	for ( i = MAX_CLIENTS ; i < level.num_entities && bg_mapEra >= 0 && !pure ; i++ ) {
		if ( g_entities[i].inuse && g_entities[i].item && g_entities[i].item->giType == IT_WEAPON && !( g_entities[i].flags & FL_DROPPED_ITEM ) ) {
			guns |= 1 << BG_ItemGun( &g_entities[i].s, bg_mapEra, 0 );
		}
	}
	bg_mapGuns = pure ? -1 : guns;
	pure = pure && level.doomMap;
	if ( pure == !!bg_pureDoom ) {
		return;
	}
	bg_pureDoom = pure && g_doomStrict.integer ? 2 : pure;
	for ( i = MAX_CLIENTS ; i < level.num_entities ; i++ ) {
		item = g_entities[i].inuse && g_entities[i].item ? DoomItem( &g_entities[i], pure ) : NULL;
		if ( item ) {
			g_entities[i].item = item;
			g_entities[i].s.modelindex = item - bg_itemlist;
		}
	}
}

static void Publish( int players ) {
	char	digits[MAX_CLIENTS + 1], s[MAX_INFO_STRING];
	int		i;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		digits[i] = Playing( i ) ? 'a' + BG_Era( level.clients[i].pers.era ) : '-';
	}
	digits[i] = 0;
	Com_sprintf( s, sizeof( s ), "%i %i %i %i %i %s %i %i %i %i", round_.phase, round_.endTime, round_.round,
		g_eraMode.integer ? 0 : players == 2 ? DUEL_ROUNDS : g_eraRounds.integer, round_.winner, digits,
		g_eraMode.integer == 3 && round_.phase == ROUND_FIGHT && level.time >= round_.chaosTime - CHAOS_WARNING ? round_.chaosTime : 0, bg_pureDoom, bg_mapEra, bg_mapGuns );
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

// Ausgewogene Waffen: Doom, Quake 1 und Duke haben keine Railgun. Wer mit einer dorthin wechselt, bekommt sie in der nächsten Ära zurück, die sie kennt.
static void Era_FitRail( gclient_t *client ) {
	playerState_t	*ps = &client->ps;

	if ( bg_arsenal ) {
		return;
	}
	if ( BG_EraWeapons( ps->generic1 ) & 1 << WP_RAILGUN ) {
		ps->stats[STAT_WEAPONS] |= client->rail;
		client->rail = 0;
	} else if ( ps->stats[STAT_WEAPONS] & 1 << WP_RAILGUN ) {
		client->rail = 1 << WP_RAILGUN;
		ps->stats[STAT_WEAPONS] &= ~client->rail;
		if ( ps->weapon == WP_RAILGUN ) {
			ps->weapon = ps->stats[STAT_WEAPONS] & 1 << WP_ROCKET_LAUNCHER && ps->ammo[WP_ROCKET_LAUNCHER] ? WP_ROCKET_LAUNCHER : WP_MACHINEGUN;
			ps->weaponstate = WEAPON_READY;
		}
	}
}

// Was in der alten Ära angefangen war, endet hier: geladene Schüsse und was in grapplePoint steht (Ausweichen, Sprungpausen, Ausdauer).
// Die Ausdauer aus Enemy Territory wartet auf die Rückkehr, sonst gäbe jeder Wechsel einen frischen Sprint.
static void EndAction( gclient_t *client, int from ) {
	float	*state = client->ps.pm_flags & PMF_GRAPPLE_PULL ? client->toolSaved : client->ps.grapplePoint;	// am Haken steht dort sein Ort

	client->ps.stats[STAT_LOAD] = 0;
	if ( from == ERA_ET ) {
		client->sprintUsed = Com_Clamp( 0, 4000, state[1] );
		client->sprintTime = level.time;
	}
	VectorClear( state );
	if ( BG_Era( client->ps.generic1 ) == ERA_ET ) {
		state[1] = MAX( 0, client->sprintUsed - 0.1f * ( level.time - client->sprintTime ) );
	}
}

// Zwei Spieler tauschen Ära und Inventar: Waffen, Munition, Rüstung, Powerups. Ort und Leben behält jeder.
static void ChaosSwap( gentity_t *a, gentity_t *b ) {
	playerState_t	*p = &a->client->ps, *q = &b->client->ps, old = *p;
	int				i, rail = a->client->rail;

	a->client->rail = b->client->rail;
	b->client->rail = rail;
#define SWAP( field )	( p->field = q->field, q->field = old.field )
	SWAP( generic1 );
	SWAP( weapon );
	SWAP( stats[STAT_WEAPONS] );
	SWAP( stats[STAT_ARMOR] );
	SWAP( stats[STAT_ARMOR_KIND] );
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

		ent->client->pers.era = BG_Era( ent->client->ps.generic1 );	// der Marine tauscht auch seine Gestalt
		Era_FitRail( ent->client );
		EndAction( ent->client, BG_Era( other->client->ps.generic1 ) );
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

// Ende eines Deathmatchs (g_eraMode 1 bis 6): Fraglimit, oder Zeitlimit mit einem alleinigen Ersten. Capture the Flag: dasselbe mit den Flaggen der Teams
static qboolean MatchDecided( void ) {
	int	i, score, best = -9999, leaders = 0, leg = 0, count[ERA_COUNT];

	if ( g_gametype.integer == GT_CTF ) {
		best = MAX( level.teamScores[TEAM_RED], level.teamScores[TEAM_BLUE] );
		return ( g_capturelimit.integer > 0 && best >= g_capturelimit.integer )
			|| ( round_.endTime && level.time >= round_.endTime && level.teamScores[TEAM_RED] != level.teamScores[TEAM_BLUE] );
	}
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( !Playing( i ) && !( Era_Duel() && level.clients[i].pers.connected == CON_CONNECTED ) ) {
			continue;
		}
		score = Era_Score( &level.clients[i] );
		if ( score > best ) {
			best = score;
			leaders = 0;
		}
		leaders += score == best;
		leg = MAX( leg, score - round_.before[i] );
	}
	if ( Return( CountEras( count ) ) ) {	// die Hinrunde darf unentschieden enden, die Summe nicht
		return ( ( g_fraglimit.integer > 0 && leg >= g_fraglimit.integer ) || ( round_.endTime && level.time >= round_.endTime ) ) && ( round_.round == 1 || leaders == 1 );
	}
	return ( g_fraglimit.integer > 0 && best >= g_fraglimit.integer )
		|| ( round_.endTime && level.time >= round_.endTime && leaders == 1 );
}

static void ZoneFrame( void );
static void ExileFrame( void );

void Era_RunFrame( void ) {
	int	i, players, alive = 0, best = 0, tied = 0, count[ERA_COUNT];

	if ( level.intermissiontime || level.intermissionQueued ) {
		return;
	}
	ZoneFrame();
	ExileFrame();
	Era_Stomp();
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
		if ( Era_Duel() ? Ready( level.numConnectedClients ) && DuelSeat() > 1 : Ready( players ) ) {
			StartRound();
		}
		break;
	case ROUND_COUNTDOWN:
		if ( level.time >= round_.endTime ) {
			round_.phase = ROUND_FIGHT;
			G_LogPrintf( "EraFight: %i, %i players\n", round_.round, players );
			round_.endTime = g_timelimit.integer > 0 ? level.time + g_timelimit.integer * 60000 : 0;
			if ( Era_Duel() ) {
				round_.matchEnd = round_.round > 1 ? round_.matchEnd : round_.endTime;
				round_.endTime = round_.matchEnd;
				for ( i = 0 ; i < level.maxclients ; i++ ) {
					if ( Playing( i ) ) {
						G_LogPrintf( "EraDuel: %i %i %i\n", round_.round, i, Era_Score( &level.clients[i] ) );
					} else if ( level.clients[i].pers.connected == CON_CONNECTED ) {
						DuelNews( &level.clients[i] );
					}
				}
			}
			round_.chaosTime = level.time + ChaosPause();
		}
		break;
	case ROUND_FIGHT:
		if ( g_eraMode.integer ) {
			if ( MatchDecided() && round_.round == 1 && Return( players ) ) {
				round_.phase = ROUND_RESULT;
				round_.endTime = level.time + RETURN_PAUSE;
				G_LogPrintf( "EraReturn:\n" );
				trap_SendServerCommand( -1, "cp \"Return match\nYou swap eras, both scores count\n\"" );
			} else if ( MatchDecided() ) {
				LogExit( "Deathmatch decided." );
			} else if ( Era_Duel() && DuelDecided() ) {
				round_.phase = ROUND_RESULT;
				round_.endTime = level.time + DUEL_PAUSE;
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
		if ( !Era_Duel() && round_.round >= ( players == 2 ? DUEL_ROUNDS : g_eraRounds.integer ) ) {
			LogExit( "All rounds played." );
		} else {
			round_.phase = ROUND_IDLE;
		}
		break;
	}
#ifdef SPUR
	{ void G_CheckMap( void ); G_CheckMap(); }
#endif
#ifdef SPUR	// tests/ctf.py: wo steht wer, einmal je Sekunde. make OUT=<Ordner> ZIEL="-arch arm64 -DSPUR"
	if ( level.time / 1000 != level.previousTime / 1000 ) {
		for ( i = 0 ; i < level.maxclients ; i++ ) {
			if ( Playing( i ) ) {
				G_LogPrintf( "Pos: %i %i %i %i %i %i %i\n", level.time, i, level.clients[i].sess.sessionTeam, level.clients[i].ps.stats[STAT_HEALTH],
					(int)level.clients[i].ps.origin[0], (int)level.clients[i].ps.origin[1], (int)level.clients[i].ps.origin[2] );
			}
		}
	}
#endif
	Era_MapItems();
	Publish( players );
}

// Q3-Items ohne Platz in den fünf Slots. NULL heißt: bleibt weg.
const char *Era_ReplaceItem( const char *classname ) {
	static const char *table[][2] = {
		{ "weapon_lightning", "weapon_plasmagun" },
		{ "weapon_grenadelauncher", "weapon_shotgun" }, { "weapon_bfg", "weapon_rocketlauncher" },
		{ "ammo_lightning", "ammo_cells" },
		{ "ammo_grenades", "ammo_shells" }, { "ammo_bfg", "ammo_rockets" },
		{ "holdable_teleporter", NULL }, { "holdable_medkit", NULL }, { "item_haste", NULL },
		{ "item_regen", NULL }, { "item_enviro", NULL }, { "item_invis", NULL }, { "item_flight", NULL },
	};
	int	i;

	for ( i = bg_arsenal ? 6 : 0 ; i < ARRAY_LEN( table ) ; i++ ) {	// die ersten sechs sind Waffen und Munition. Die Railgun bleibt, siehe BG_EraItemWeapon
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
	int	w, cost;

	if ( bg_arsenal == ORIGINAL ) {	// eine Packung
		for ( w = WP_GAUNTLET ; w < WP_NUM_WEAPONS ; w++ ) {
			if ( ( BG_EraWeapons( era ) & ( 1 << w ) ) && BG_EraPool( w, era, &cost ) == pool && BG_EraOrig( w, era )->box ) {
				return BG_EraOrig( w, era )->box;
			}
		}
		return 0;
	}
	if ( era == ERA_HEXEN ) {
		return 30;	// Mana
	}
	if ( era == ERA_EF && pool == WP_LIGHTNING ) {
		return 200;	// Phaser, lädt sich selbst
	}
	switch ( pool ) {
	case WP_MACHINEGUN:			return 50;
	case WP_ERA_SHOTGUN:		return 40;	// Idryll, sonst hat hier niemand einen Vorrat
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

// Regel „Original“: Startwaffen der Ära und was die Fundstücke dieses Lebens in ihr bedeuten. So geht beim Wechsel der Ära nichts verloren.
static void GiveOriginal( gclient_t *client ) {
	int				w, cost, pool, gun, era = client->ps.generic1, owned = BG_EraStart( era );
	const qboolean	home = BG_EraArms( era ) == bg_mapEra;
	const unsigned	found = client->found | ( home ? 0 : client->foundMap );

	if ( home ) {
		owned |= client->exact;
	}
	for ( w = 0 ; w < 32 ; w++ ) {
		if ( found & ( 1u << w ) ) {
			gun = BG_EraItemGun( w < 16 ? IT_WEAPON : IT_AMMO, w & 15, era, 0 );
			if ( w >= 16 && home && ( bg_mapGuns & 1 << gun ) ) {
				continue;	// wie in BG_ItemGun
			}
			owned |= 1 << gun;
		}
	}
	client->ps.stats[STAT_WEAPONS] = owned &= ~1;
	for ( w = WP_GAUNTLET ; w < WP_NUM_WEAPONS ; w++ ) {
		const eraOrig_t	*o = BG_EraOrig( w, era );

		pool = BG_EraPool( w, era, &cost );
		if ( ( owned & ( 1 << w ) ) && o->limit ) {
			if ( !( client->slipPools & ( 1 << pool ) ) ) {
				client->slipPools |= 1 << pool;
				client->ps.ammo[pool] = o->start ? o->start : o->give;
			}
			if ( BG_EraPool2( w, era ) && !( client->slipPools & ( 1 << BG_EraPool2( w, era ) ) ) ) {
				client->slipPools |= 1 << BG_EraPool2( w, era );
				client->ps.ammo[BG_EraPool2( w, era )] = o->give;
			}
			client->ps.ammo[pool] = MIN( client->ps.ammo[pool], BG_EraLimit( &client->ps, pool ) );
		} else if ( owned & ( 1 << w ) ) {
			client->ps.ammo[w] = -1;
		}
	}
}

// Alle Waffen der jetzigen Ära. Ein Vorrat wird je Leben nur einmal gefüllt, sonst gäbe jeder Slip neue Munition.
static void GiveArsenal( gclient_t *client ) {
	int	w, cost, pool, era = client->ps.generic1;

	if ( bg_arsenal == ORIGINAL ) {
		GiveOriginal( client );
		return;
	}
	client->ps.stats[STAT_WEAPONS] = BG_EraWeapons( era );
	for ( w = WP_MACHINEGUN ; w < WP_NUM_WEAPONS ; w++ ) {
		if ( client->ps.stats[STAT_WEAPONS] & ( 1 << w ) ) {
			pool = BG_EraPool( w, era, &cost );
			if ( pool != WP_GAUNTLET && !( client->slipPools & ( 1 << pool ) ) ) {	// Kettensäge
				client->slipPools |= 1 << pool;
				client->ps.ammo[pool] = era == ERA_HEXEN ? 90 : pool == WP_MACHINEGUN ? 100 : pool == WP_SHOTGUN ? 20 : pool == WP_PLASMAGUN ? 50 : AmmoGift( pool, era );
			}
		}
	}
}

void Era_Loadout( gclient_t *client ) {
	client->slipPools = client->found = client->foundMap = client->exact = 0;
	if ( g_rocketArena.integer ) {
		const int	gun = bg_instagib ? SLIP_GUN : WP_ROCKET_LAUNCHER;

		memset( client->ps.ammo, 0, sizeof( client->ps.ammo ) );
		client->ps.stats[STAT_WEAPONS] = 1 << gun;
		client->ps.ammo[gun] = -1;
		client->ps.stats[STAT_ARMOR] = bg_instagib ? 0 : 100;
		return;
	}

	memset( client->ps.ammo, 0, sizeof( client->ps.ammo ) );
	client->ps.ammo[WP_GAUNTLET] = -1;
	GiveArsenal( client );
}

// Womit man anfängt: mit allen Waffen das Maschinengewehr, sonst die letzte, die weder Nahkampf noch Bombe ist
int Era_Best( const playerState_t *ps ) {
	int	w, cost;

	if ( bg_instagib ) {
		return SLIP_GUN;
	}
	for ( w = bg_arsenal == 1 ? WP_MACHINEGUN : WP_NUM_WEAPONS - 1 ; w > WP_GAUNTLET ; w-- ) {
		if ( w != SLIP_GUN && ( ps->stats[STAT_WEAPONS] & 1 << w ) && BG_EraPool( w, ps->generic1, &cost ) != WP_GAUNTLET && !BG_EraBomb( w, ps->generic1 ) ) {
			return w;
		}
	}
	return ps->stats[STAT_WEAPONS] & 1 << WP_GAUNTLET ? WP_GAUNTLET : WP_NONE;
}

static void EnterEra( gentity_t *ent, int era ) {
	gclient_t	*client = ent->client;
	int			from = BG_Era( client->ps.generic1 );

	client->pers.era = era;
	client->ps.generic1 = Generic( client, era );
	EndAction( client, from );
	Era_FitRail( client );
	if ( bg_arsenal ) {
		GiveArsenal( client );
		if ( !( client->ps.stats[STAT_WEAPONS] & ( 1 << client->ps.weapon ) ) ) {
			client->ps.weapon = Era_Best( &client->ps );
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
		if ( Playing( i ) && g_entities[i].health > 0 && level.time >= level.clients[i].slipTime + ZONE_PAUSE ) {
			era = ZoneEra( level.clients[i].ps.origin, ZONE_INSET );
			if ( era >= 0 && era != BG_Era( level.clients[i].ps.generic1 ) ) {
				level.clients[i].slipTime = level.time;
				EnterEra( &g_entities[i], era );
			}
		}
	}
}

// Exile: Jeder trägt von Anfang an die Slipstream, sie braucht keine Munition
void Era_Arm( gclient_t *client ) {
	if ( g_eraMode.integer == 6 && !g_rocketArena.integer ) {
		client->ps.stats[STAT_WEAPONS] |= 1 << SLIP_GUN;
		client->ps.ammo[SLIP_GUN] = -1;
	}
}

// Wohin? Bei den Originalwaffen in eine der drei schwächsten Ären, sonst sind alle etwa gleich gut. -1: Es gibt keine fremde.
static int ExileEra( int home ) {
	int	i, era, seen = 0, pick = -1;

	for ( i = 0 ; i < ERA_COUNT && !( bg_arsenal == ORIGINAL && seen == 3 ) ; i++ ) {
		era = bg_arsenal == ORIGINAL ? bg_eraWeakest[i] : i;
		if ( era != home && ( g_eraWorlds.integer & ( 1 << era ) ) && rand() % ++seen == 0 ) {
			pick = era;
		}
	}
	return pick;
}

// Nach der Reise zieht auch der Client erst die Waffe, die er jetzt hat
static void Arrive( gentity_t *ent, int from ) {
	EndAction( ent->client, from );
	ent->client->ps.weaponstate = WEAPON_FIRING;
	ent->client->ps.weaponTime = CHAOS_REST;
	Flash( ent );
}

// Ein Treffer mit der Slipstream: Das Opfer landet mit der Startwaffe in einer fremden Ära, Ort, Leben, Rüstung und Powerups behält es.
// shortcut: Was es dort aufsammelt, verliert es bei der Heimkehr. Mit „Weapon Stay“ liegt dieselbe Waffe erst im nächsten Leben wieder für es da.
void Era_Exile( gentity_t *ent, gentity_t *by ) {
	gclient_t		*c = ent->client;
	playerState_t	*ps = &c->ps;
	int				era, cost;

	if ( g_eraMode.integer != 6 || round_.phase != ROUND_FIGHT || !by || !by->client || ent->health <= 0 || c->exileEnd || ps->powerups[PW_SHELTER] > level.time ) {
		return;
	}
	c->home.era = BG_Era( c->pers.era );
	era = ExileEra( c->home.era );
	if ( era < 0 ) {
		return;
	}
	c->home.weapon = ps->weapon;
	c->home.weapons = ps->stats[STAT_WEAPONS];
	c->home.rail = c->rail;
	c->home.found = c->found;
	c->home.foundMap = c->foundMap;
	c->home.exact = c->exact;
	c->home.slipPools = c->slipPools;
	memcpy( c->home.ammo, ps->ammo, sizeof( c->home.ammo ) );

	c->pers.era = era;
	ps->generic1 = Generic( c, era );
	c->rail = c->found = c->foundMap = c->exact = c->slipPools = 0;
	memset( ps->ammo, 0, sizeof( ps->ammo ) );
	ps->ammo[WP_GAUNTLET] = -1;
	if ( bg_arsenal == ORIGINAL ) {
		GiveOriginal( c );
		ps->weapon = Era_Best( ps );
	} else {
		ps->weapon = WP_MACHINEGUN;
		ps->stats[STAT_WEAPONS] = 1 << WP_GAUNTLET | 1 << WP_MACHINEGUN;
		ps->ammo[BG_EraPool( WP_MACHINEGUN, era, &cost )] = 100;
		if ( BG_EraPool2( WP_MACHINEGUN, era ) ) {
			ps->ammo[BG_EraPool2( WP_MACHINEGUN, era )] = 100;
		}
	}
	c->exileEnd = ps->powerups[PW_EXILE] = level.time + EXILE_TIME;
	c->eraHurtBy = by->s.number;	// wer vor Schreck in die Lava springt, zählt für den Schützen
	c->eraHurtTime = level.time;
	Arrive( ent, c->home.era );
	by->client->ps.persistant[PERS_HITS]++;		// die Waffe macht keinen Schaden, also sonst auch keinen Ton
	trap_SendServerCommand( by - g_entities, va( "cp \"%s ^7is in exile\n2 points if you finish the job\n\"", c->pers.netname ) );
	G_LogPrintf( "EraExile: %i %i %i %i %i\n", level.time, ent->s.number, by->s.number, c->home.era, era );
}

static void ExileFrame( void ) {
	int	i, from;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gclient_t		*c = &level.clients[i];
		playerState_t	*ps = &c->ps;

		if ( !Playing( i ) || !c->exileEnd || level.time < c->exileEnd ) {
			continue;
		}
		from = BG_Era( ps->generic1 );
		c->exileEnd = ps->powerups[PW_EXILE] = 0;
		c->pers.era = c->home.era;
		ps->generic1 = Generic( c, c->home.era );
		ps->weapon = c->home.weapon;
		ps->stats[STAT_WEAPONS] = c->home.weapons;
		c->rail = c->home.rail;
		c->found = c->home.found;
		c->foundMap = c->home.foundMap;
		c->exact = c->home.exact;
		c->slipPools = c->home.slipPools;
		memcpy( ps->ammo, c->home.ammo, sizeof( ps->ammo ) );
		ps->powerups[PW_SHELTER] = level.time + EXILE_SHELTER;
		Arrive( &g_entities[i], from );
		G_LogPrintf( "EraHome: %i %i %i\n", level.time, i, c->home.era );
	}
}

static void AddPool( playerState_t *ps, int weapon, int amount ) {
	int	cost, pool;

	for ( pool = BG_EraPool( weapon, ps->generic1, &cost ) ; pool ; pool = pool == BG_EraPool2( weapon, ps->generic1 ) ? 0 : BG_EraPool2( weapon, ps->generic1 ) ) {
		if ( ps->ammo[pool] >= 0 ) {
			ps->ammo[pool] = MIN( BG_EraLimit( ps, pool ), ps->ammo[pool] + ( amount ? amount : AmmoGift( pool, ps->generic1 ) ) );
		}
	}
}

// Munition einer Doom-Map, P_GiveAmmo in linuxdoom 1.10. Der Rucksack gibt von allem ein Magazin und verdoppelt den Platz
static void GiveDoom( const gentity_t *item, playerState_t *ps ) {
	static const struct { int type, pool, amount; } ammo[] = {
		{ 2007, WP_MACHINEGUN, 10 }, { 2048, WP_MACHINEGUN, 50 }, { 2008, WP_SHOTGUN, 4 }, { 2049, WP_SHOTGUN, 20 }, { 2010, WP_ROCKET_LAUNCHER, 1 }, { 2046, WP_ROCKET_LAUNCHER, 5 },
		{ 2047, WP_PLASMAGUN, 20 }, { 17, WP_PLASMAGUN, 100 }, { 8, WP_MACHINEGUN, 10 }, { 8, WP_SHOTGUN, 4 }, { 8, WP_ROCKET_LAUNCHER, 1 }, { 8, WP_PLASMAGUN, 20 } };
	int		i;

	if ( item->doomType == 8 ) {
		ps->stats[STAT_PACK] = 1;
	}
	for ( i = 0 ; i < ARRAY_LEN( ammo ) ; i++ ) {
		if ( ammo[i].type == item->doomType ) {
			ps->ammo[ammo[i].pool] = MIN( BG_EraLimit( ps, ammo[i].pool ), ps->ammo[ammo[i].pool] + ammo[i].amount );
		}
	}
}

// Waffe oder Munition aufgehoben
void Era_Give( gentity_t *item, gentity_t *other ) {
	gclient_t	*client = other->client;
	int			era = client->ps.generic1, tag = item->item->giTag, type = item->item->giType, cost, gun, give, pool, pools, exact, i;

	if ( bg_arsenal != ORIGINAL ) {
		AddPool( &client->ps, BG_EraItemWeapon( tag, era ), 0 );
		return;
	}
	if ( bg_pureDoom && item->doomType && type == IT_AMMO ) {
		GiveDoom( item, &client->ps );
		return;
	}
	gun = BG_ItemGun( &item->s, era, client->ps.stats[STAT_WEAPONS] );
	if ( gun ) {
		exact = bg_mapEra >= 0 ? item->s.time2 & 31 : 0;	// was es in der Ära der Map ist, auch wenn eine andere es aufhebt
		*( exact ? &client->foundMap : &client->found ) |= 1u << ( type == IT_WEAPON ? tag : tag + 16 );
		client->ps.stats[STAT_WEAPONS] |= 1 << gun;
		if ( exact && exact < 16 ) {
			client->exact |= 1 << exact;
			i = ( bg_mapEra == ERA_SIN && exact == WP_ERA_EXTRA ) || ( bg_mapEra == ERA_DX && exact == WP_MACHINEGUN ) ? WP_GRENADE_LAUNCHER : 0;	// das zweite Feuer von HV Gun und Sturmgewehr ist hier eine eigene Waffe
			client->exact |= i ? 1 << i : 0;
			if ( i && BG_EraArms( era ) == bg_mapEra && !( client->ps.stats[STAT_WEAPONS] & 1 << i ) ) {
				client->ps.stats[STAT_WEAPONS] |= 1 << i;
				client->slipPools |= 1 << BG_EraPool( i, era, &cost );
				AddPool( &client->ps, i, BG_EraOrig( i, era )->give );
			}
		}
		client->slipPools |= 1 << BG_EraPool( gun, era, &cost ) | 1 << BG_EraPool2( gun, era );
		give = BG_EraOrig( gun, era )->give;
		if ( era == ERA_Q3 && type == IT_WEAPON && !( item->flags & FL_DROPPED_ITEM ) && g_gametype.integer != GT_TEAM ) {	// füllt nur auf, siehe Pickup_Weapon
			give = MAX( 1, give - client->ps.ammo[BG_EraPool( gun, era, &cost )] );
		}
		if ( give ) {
			AddPool( &client->ps, gun, give );
		}
		return;
	}
	pools = BG_ItemPools( &item->s, era );
	for ( pool = 0 ; pool < WP_NUM_WEAPONS ; pool++ ) {
		if ( ( pools & 1 << pool ) && client->ps.ammo[pool] >= 0 ) {
			client->ps.ammo[pool] = MIN( BG_EraMaxAmmo( pool, era ), client->ps.ammo[pool] + AmmoGift( pool, era ) );
		}
	}
}

// A_BFGSpray: 40 Strahlen über 90 Grad in der Richtung der Kugel, aber von dort, wo der Schütze jetzt steht. Jeder trifft den Nächsten, 15 mal 1 bis 8
static void Era_BfgSpray( gentity_t *spray ) {
	gentity_t	*owner = spray->parent;
	int			ray, i, n, hurt[MAX_CLIENTS] = { 0 };
	vec3_t		dir, d, end;
	trace_t		tr;

	spray->think = G_FreeEntity;
	spray->nextthink = level.time;
	if ( !owner->inuse || owner->client->ps.persistant[PERS_SPAWN_COUNT] != spray->count ) {
		return;		// nicht von der neuen Figur aus
	}
	for ( ray = 0 ; ray < 40 ; ray++ ) {
		int		hit = -1;
		float	along, best = 1024;

		VectorSet( d, 0, vectoyaw( spray->movedir ) - 45 + ray * 90 / 40.0f, 0 );
		AngleVectors( d, dir, NULL, NULL );
		for ( i = 0 ; i < level.maxclients ; i++ ) {
			gentity_t	*t = &g_entities[i];

			if ( t == owner || !t->inuse || !t->client || !t->takedamage || t->health <= 0 || Era_Friends( owner, t ) ) {
				continue;
			}
			VectorSubtract( t->r.currentOrigin, owner->r.currentOrigin, d );
			along = DotProduct( d, dir );
			if ( along <= 0 || along >= best || fabs( d[2] ) > along * 0.625f || fabs( d[0] * dir[1] - d[1] * dir[0] ) > 16 ) {
				continue;
			}
			VectorMA( owner->r.currentOrigin, along, dir, end );
			end[2] = t->r.currentOrigin[2];
			trap_Trace( &tr, owner->r.currentOrigin, NULL, NULL, end, owner->s.number, MASK_SOLID );
			if ( tr.fraction == 1 ) {
				best = along;
				hit = i;
			}
		}
		for ( n = 0 ; hit >= 0 && n < 15 ; n++ ) {
			hurt[hit] += 1 + rand() % 8;
		}
	}
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( hurt[i] ) {
			VectorSubtract( g_entities[i].r.currentOrigin, owner->r.currentOrigin, d );
			VectorNormalize( d );
			G_Damage( &g_entities[i], spray, owner, d, g_entities[i].r.currentOrigin, hurt[i], 0, MOD_BFG_SPLASH );
		}
	}
}

// Dooms BFG trifft beim Einschlag alles, was der Schütze vor sich sieht, mit Originalwaffen erst kurz danach. Die Kugel aus Quake 2 schießt unterwegs auf alles in der Nähe.
void Era_Bfg( gentity_t *ball, qboolean exploded ) {
	int			i, era = ball->s.generic1;
	gentity_t	*owner = ball->parent, *from = era == ERA_DOOM ? owner : ball;
	vec3_t		forward, d;
	trace_t		tr;
	float		dist;

	if ( !bg_arsenal || ball->s.weapon != WP_BFG || !owner || !owner->client || ( exploded ? era != ERA_DOOM && !( era == ERA_Q2 && bg_arsenal == ORIGINAL ) : era != ERA_Q2 ) ) {
		return;
	}
	if ( !exploded ) {
		if ( level.time < ball->timestamp ) {
			return;
		}
		ball->timestamp = level.time + 100;
	}
	if ( exploded && era == ERA_DOOM && bg_arsenal == ORIGINAL ) {
		gentity_t	*spray = G_Spawn();

		spray->classname = "bfg spray";
		spray->parent = owner;
		spray->count = ball->spawnflags;
		VectorCopy( ball->movedir, spray->movedir );
		spray->think = Era_BfgSpray;
		spray->nextthink = level.time + ( 16 - rand() % 4 ) * 1000 / 35;
		return;
	}
	AngleVectors( owner->client->ps.viewangles, forward, NULL, NULL );
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		gentity_t	*t = &g_entities[i];

		if ( t == owner || !t->inuse || !t->client || !t->takedamage || t->health <= 0 || Era_Friends( owner, t ) ) {
			continue;
		}
		VectorSubtract( t->r.currentOrigin, from->r.currentOrigin, d );
		dist = VectorNormalize( d );
		if ( dist > ( exploded ? 1000 : 256 ) || ( exploded && era == ERA_DOOM && DotProduct( d, forward ) < 0.7f ) ) {
			continue;
		}
		trap_Trace( &tr, from->r.currentOrigin, NULL, NULL, t->r.currentOrigin, from->s.number, MASK_SOLID );
		if ( tr.fraction == 1 ) {
			int	hurt = exploded ? 60 : 10;

			if ( bg_arsenal == ORIGINAL ) {	// Quake 2: 5 im Flug, am Ende 200 mal ( 1 - Wurzel des Abstands )
				hurt = !exploded ? 5 : 200 * ( 1 - sqrt( dist / 1000 ) );
			}
			G_Damage( t, ball, owner, d, t->r.currentOrigin, hurt, 0, MOD_BFG_SPLASH );
		}
	}
}

// Der Grund vieler Abgründe ist fest: Himmel, oder Boden in einer Todeszone. Beides rettet niemanden
static qboolean Era_Deadly( gentity_t *ent, const trace_t *tr ) {
	int		touch[MAX_GENTITIES], i;
	vec3_t	mins, maxs;

	if ( tr->surfaceFlags & SURF_SKY ) {
		return qtrue;
	}
	VectorAdd( tr->endpos, ent->r.mins, mins );
	VectorAdd( tr->endpos, ent->r.maxs, maxs );
	for ( i = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES ) - 1 ; i >= 0 ; i-- ) {
		if ( g_entities[touch[i]].damage >= 100 && !Q_stricmp( g_entities[touch[i]].classname, "trigger_hurt" ) && trap_EntityContact( mins, maxs, &g_entities[touch[i]] ) ) {
			return qtrue;
		}
	}
	return qfalse;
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
		if ( tr.startsolid ) {
			return qfalse;
		}
		if ( tr.fraction < 1 && tr.plane.normal[2] >= 0.7f ) {
			return Era_Deadly( ent, &tr );
		}
		VectorCopy( tr.endpos, p );
		if ( tr.fraction < 1 ) {
			VectorMA( v, -1.01f * DotProduct( v, tr.plane.normal ), tr.plane.normal, v );
		}
	}
	VectorCopy( p, next );
	next[2] -= 1500;
	trap_Trace( &tr, p, ent->r.mins, ent->r.maxs, next, ent->s.number, MASK_PLAYERSOLID );
	return tr.fraction == 1 || Era_Deadly( ent, &tr );
}

// shortcut: Bots legen keine Stolperdrähte, dafür müssten sie Wände suchen
qboolean Era_BotCan( const playerState_t *ps, int weapon ) {
	const int	era = BG_Era( ps->generic1 );
	int			cost;

	return ( ps->stats[STAT_WEAPONS] & 1 << weapon ) && BG_EraShots( ps, weapon ) && BG_EraBomb( weapon, era ) != BOMB_WIRE
		&& ( weapon < WP_ERA_FOUR || BG_EraPool( weapon, era, &cost ) != WP_GAUNTLET );
}

// Regel „Original“: Welche Waffe seiner Ära nimmt ein Bot, wenn er zum Maschinengewehr greift und keines hat? 0: hat eines oder gar nichts
int Era_BotGun( const playerState_t *ps ) {
	static const int	guns[5] = { WP_ERA_FIVE, WP_ERA_FOUR, WP_ERA_SHOTGUN, WP_ERA_SIDEARM, WP_ERA_EXTRA };
	int					i;

	if ( bg_arsenal != ORIGINAL || ( ( ps->stats[STAT_WEAPONS] & ( 1 << WP_MACHINEGUN ) ) && BG_EraShots( ps, WP_MACHINEGUN ) ) ) {
		return 0;
	}
	for ( i = 0 ; i < ARRAY_LEN( guns ) ; i++ ) {
		if ( Era_BotCan( ps, guns[i] ) ) {
			return guns[i];
		}
	}
	return 0;
}

// In welchem Abstand taugt eine Waffe? Näher trifft sich der Schütze selbst, weiter streut sie zu sehr, reicht nicht oder fliegt zu lange
void Era_BotRange( const playerState_t *ps, int weapon, int *nearest, int *farthest ) {
	const int	era = BG_Era( ps->generic1 );
	const eraOrig_t	*o = BG_EraOrig( weapon, era );

	*nearest = 0;
	*farthest = 99999;
	if ( BG_EraBomb( weapon, era ) ) {
		*nearest = 200;
		*farthest = 600;
		weapon = WP_NONE;
	}
	switch ( weapon ) {
	case WP_ROCKET_LAUNCHER:
		*nearest = 200;
		break;
	case WP_BFG:
		*nearest = era == ERA_HL ? 0 : 200;	// die Tau Cannon trifft sofort
		break;
	case WP_GRENADE_LAUNCHER:
		*nearest = 200;
		*farthest = 900;
		break;
	case WP_LIGHTNING:
		*farthest = FLAMES( era ) ? FLAME_RANGE : LIGHTNING_RANGE;
		break;
	case WP_SHOTGUN:
		*farthest = era == ERA_ET || era == ERA_AVP ? 99999 : 900;	// Garand, Speargun und Pistole schießen eine Kugel
		break;
	case WP_ERA_SHOTGUN:
		if ( era == ERA_ET ) {	// Gewehrgranate
			*nearest = 250;
			*farthest = 900;
		} else if ( era == ERA_DOOM || QUAKE1( era ) || era == ERA_Q2 || era == ERA_DX ) {
			*farthest = 900;
		}
		break;
	case WP_ERA_FOUR:
		*farthest = era == ERA_TUROK ? 900 : 99999;	// Shredder
		break;
	}
	if ( *nearest && o && o->radius > *nearest ) {
		*nearest = MIN( o->radius, 450 );	// weiter weg als die eigene Explosion reicht
	}
}

// Taugt das zweite Feuer der Waffe in der Hand für diesen Abstand? 2: ist hier das bessere
int Era_BotAlt( const playerState_t *ps, int dist ) {
	const int		era = BG_Era( ps->generic1 ), weapon = ps->weapon;
	const eraAlt_t	*alt = BG_EraAlt( weapon, ps->generic1 );
	int				cost, pool = BG_EraPool( weapon, ps->generic1, &cost );

	if ( !alt || !alt->time || ( pool != WP_GAUNTLET && ps->ammo[pool] >= 0 && ps->ammo[pool] < alt->cost ) ) {
		return 0;
	}
	if ( weapon == WP_SHOTGUN && ( era == ERA_HL || era == ERA_BLOOD || era == ERA_B2 ) ) {
		return dist < 300 ? 2 : 0;	// beide Läufe
	}
	if ( era == ERA_BLOOD && ( weapon == WP_MACHINEGUN || weapon == WP_RAILGUN ) ) {
		return weapon == WP_MACHINEGUN && dist < 200;	// der Schwenk trifft nur nah, die Puppe wäre danach leer
	}
	if ( era == ERA_HL && weapon == WP_BFG ) {
		return 0;	// der Rückstoß würfe sie in Abgründe
	}
	if ( era == ERA_BLOOD && ( weapon == WP_PLASMAGUN || weapon == WP_LIGHTNING ) ) {
		return dist > 220 && dist < 600;	// explodiert
	}
	if ( BG_EraBomb( weapon, era ) || weapon == WP_ROCKET_LAUNCHER || weapon == WP_GRENADE_LAUNCHER || weapon == WP_BFG
		|| ( weapon == WP_SHOTGUN && UNREAL( era ) )	// Flak-Schale
		|| ( weapon == WP_MACHINEGUN && ( era == ERA_HL || era == ERA_B2 || era == ERA_AVP ) )	// Granate
		|| ( era == ERA_U4 && ( weapon == WP_ERA_SIDEARM || weapon == WP_ERA_FOUR ) ) ) {
		return dist > 220 && dist < 900;
	}
	if ( weapon == WP_PLASMAGUN && UNREAL( era ) && era != ERA_U1 ) {
		return dist < LIGHTNING_RANGE;	// Strahl
	}
	return 1;
}

/*
Bots cannot see an abyss: their paths know ledges, but not how far a world carries them. Before a bot
walks or jumps off, its flight is computed. Unless it lands within a second, or there is floor right below
it then, it goes along the edge. In the air it brakes while there still is floor below, except after a hit:
shooting bots off a tower has to work.
*/
void Era_BotEdge( gentity_t *ent, usercmd_t *cmd ) {
	playerState_t	*ps = &ent->client->ps;
	vec3_t			angles, forward, right, wish, v, slow;
	int				i, side;

	if ( !( ent->r.svFlags & SVF_BOT ) || ps->pm_type != PM_NORMAL ) {
		return;
	}
	if ( ps->pm_flags & PMF_GRAPPLE_PULL ) {	// am Haken über einem Abgrund ist er sicher
		return;
	}
	if ( cmd->weapon == WP_MACHINEGUN && Era_BotGun( ps ) ) {
		cmd->weapon = Era_BotGun( ps );
	}
	if ( bg_instagib ) {
		cmd->weapon = SLIP_GUN;
	}
	// Zweitfeuer: ob, entscheidet BotCheckAttack, und nur für die Waffe, die er dabei in der Hand hatte
	if ( ( cmd->buttons & BUTTON_ATTACK ) && ent->client->botAlt == ps->weapon ) {
		cmd->buttons ^= BUTTON_ATTACK | BUTTON_ALT;
	}
	if ( ps->groundEntityNum == ENTITYNUM_NONE ) {
		if ( g_eraPhysics.integer && BG_Era( ps->generic1 ) == ERA_TUROK && ps->velocity[2] > 0 && ( ps->pm_flags & PMF_JUMP_HELD ) ) {
			cmd->upmove = 127;	// Bots tippen nur, damit springt Turok 18 statt 58 hoch
		}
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
	} else {
		VectorMA( v, 0.15f, wish, v );	// the speed after this step: from a stand he falls off an edge that he leaps at a run
	}
	if ( Era_Abyss( ent, v ) || ( cmd->upmove <= 0 && Era_Abyss( ent, wish ) ) ) {
		cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
		VectorClear( ps->velocity );
		// go along the edge instead of standing there for good, for some seconds to one side, then to the other
		side = ( level.time / 3000 + ent->s.number ) & 1 ? 1 : -1;
		for ( i = 1 ; i < 7 && VectorLengthSquared( wish ) > 1 ; i++ ) {
			RotatePointAroundVector( v, axisDefault[2], wish, ( i & 1 ? side : -side ) * ( i + 1 ) / 2 * 50 );
			VectorScale( v, 0.15f, slow );
			if ( !Era_Abyss( ent, v ) && !Era_Abyss( ent, slow ) ) {
				cmd->forwardmove = 127 * DotProduct( v, forward ) / ps->speed;
				cmd->rightmove = 127 * DotProduct( v, right ) / ps->speed;
				break;
			}
		}
	}
}

/*
Capture the Flag: Haken oder Translocator, je nach Ära, auf einer eigenen Taste und ohne die Waffe zu wechseln.
Haken: zieht, solange die Taste unten ist. Scheibe: antippen wirft sie, noch einmal antippen springt hin, halten holt sie zurück.
Beide stehen in client->hook.
*/
#define TOOL_PAUSE		400		// bis zum nächsten Schuss oder Wurf
#define DISC_RECALL		400		// so lange halten holt die Scheibe zurück

static void ToolEvent( gentity_t *ent, int what ) {	// -1: gesprungen, das hört man am Teleporter
	if ( what >= 0 ) {
		G_AddEvent( ent, EV_TOOL, what );
	}
#ifdef SPUR
	G_LogPrintf( "Tool: %i %i\n", ent->s.number, what );
#endif
}

static void DiscThink( gentity_t *disc ) {
	disc->nextthink = level.time + 500;
	if ( disc->r.currentOrigin[2] < -16000 || ( trap_PointContents( disc->r.currentOrigin, -1 ) & CONTENTS_NODROP ) ) {
		Weapon_HookFree( disc );	// ins Leere gefallen
	}
}

// Unreal Tournament wirft mit 830 in Blickrichtung und 200 nach oben, hier 0,8 davon
void Era_DiscFlight( const vec3_t dir, vec3_t velocity ) {
	VectorScale( dir, 664, velocity );
	velocity[2] += 160;
	SnapVector( velocity );
}

// Wo steht man, wenn man zur Scheibe springt? Sie liegt am Boden, klemmt an einer Wand oder fliegt noch
qboolean Era_DiscSpot( gentity_t *ent, const vec3_t disc, vec3_t at ) {
	static const float	up[] = { 25, 34, 1, -34 }, side[] = { 0, 16, -16 };
	trace_t				tr;
	int					i, x, y;

	for ( i = 0 ; i < ARRAY_LEN( up ) ; i++ ) {
		for ( x = 0 ; x < 3 ; x++ ) {
			for ( y = 0 ; y < 3 ; y++ ) {
				VectorSet( at, disc[0] + side[x], disc[1] + side[y], disc[2] + up[i] );
				trap_Trace( &tr, at, ent->r.mins, ent->r.maxs, at, ent->s.number, MASK_PLAYERSOLID );
				if ( tr.startsolid && !( g_entities[tr.entityNum].client && !OnSameTeam( ent, &g_entities[tr.entityNum] ) ) ) {
					continue;	// Gegner erschlägt man dabei wie im Original, die eigenen Leute nicht
				}
				trap_Trace( &tr, disc, NULL, NULL, at, ent->s.number, MASK_SOLID | CONTENTS_PLAYERCLIP );
				if ( tr.fraction == 1 && !tr.startsolid ) {
					return qtrue;
				}
			}
		}
	}
	return qfalse;
}

static void Translocate( gentity_t *ent, gentity_t *disc ) {
	playerState_t	*ps = &ent->client->ps;
	vec3_t			at, keep = { 1000000, 0, 0 };
	int				p;

	if ( !Era_DiscSpot( ent, disc->r.currentOrigin, at ) ) {
		ToolEvent( ent, TOOL_FAIL );
		return;
	}
	Weapon_HookFree( disc );
	ToolEvent( ent, -1 );
	for ( p = PW_REDFLAG ; p <= PW_BLUEFLAG ; p++ ) {	// die Flagge kommt nicht mit
		if ( ps->powerups[p] ) {
			Drop_Item( ent, BG_FindItemForPowerup( p ), 0 );
			ps->powerups[p] = 0;
		}
	}
	at[2] -= 1;		// TeleportPlayer hebt um 1
	TeleportPlayer( ent, at, keep );
	VectorClear( ps->velocity );
}

void Era_Tool( gentity_t *ent, const usercmd_t *cmd ) {
	gclient_t	*c = ent->client;
	gentity_t	*out = c->hook;
	const int	bot = c->botTool;
	vec3_t		start, dir;
	qboolean	down, pressed;

	if ( g_gametype.integer != GT_CTF || c->ps.pm_type != PM_NORMAL ) {
		return;
	}
	down = ( ( cmd->buttons & BUTTON_TOOL ) && !( cmd->buttons & BUTTON_TALK ) ) || bot == 1;
	if ( Era_WeaponsLocked() ) {
		down = qfalse;
	}
	pressed = down && !c->toolHeld;
	if ( pressed ) {
		c->toolTime = level.time;
		c->toolSpent = qfalse;
	}
	if ( BG_EraPorter( c->ps.generic1 ) ) {
		if ( out && ( bot == 3 || ( down && !c->toolSpent && level.time - c->toolTime > DISC_RECALL ) ) ) {
			ToolEvent( ent, TOOL_RECALL );
			Weapon_HookFree( out );
			c->toolSpent = qtrue;
		} else if ( out && ( bot == 2 || ( !down && c->toolHeld && !c->toolSpent ) ) ) {
			c->toolNext = level.time + TOOL_PAUSE;
			Translocate( ent, out );
		}
	} else if ( out && !down ) {
		if ( c->ps.pm_flags & PMF_GRAPPLE_PULL ) {
			ToolEvent( ent, TOOL_LETGO );
		}
		Weapon_HookFree( out );
		c->toolNext = level.time + TOOL_PAUSE;
	}
	if ( pressed && !out && level.time >= c->toolNext ) {
		VectorCopy( c->ps.origin, start );
		start[2] += c->ps.viewheight;
		if ( bot ) {
			VectorCopy( c->toolDir, dir );
		} else {
			AngleVectors( c->ps.viewangles, dir, NULL, NULL );
		}
		c->toolSpent = qtrue;
		c->toolNext = level.time + TOOL_PAUSE;
		out = fire_grapple( ent, start, dir );
		if ( BG_EraPorter( c->ps.generic1 ) ) {
			Era_DiscFlight( dir, out->s.pos.trDelta );
			out->classname = "disc";
			out->s.pos.trType = TR_GRAVITY;
			out->s.eFlags = EF_BOUNCE_HALF;
			out->clipmask = MASK_SOLID | CONTENTS_PLAYERCLIP;
			VectorSet( out->r.mins, -3, -3, -1 );
			VectorSet( out->r.maxs, 3, 3, 2 );
			out->think = DiscThink;
			out->nextthink = level.time + 500;
		}
		ToolEvent( ent, BG_EraPorter( c->ps.generic1 ) ? TOOL_THROW : TOOL_SHOOT );
	}
	c->toolHeld = down;
	c->ps.stats[STAT_TOOL] = c->hook != NULL;
}
