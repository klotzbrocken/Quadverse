// Prüft Aufheben, Fallenlassen und Ärenwechsel am echten Spielcode, nur die Engine ist nachgestellt.
#include "../game/code/game/g_local.h"

void dllEntry( intptr_t (QDECL *)( intptr_t arg, ... ) );
static gclient_t clients[1];
static gentity_t *ich = &g_entities[0];
static playerState_t *ps = &clients[0].ps;
static int fehler;
static intptr_t QDECL Engine( intptr_t was, ... ) {
	intptr_t a[7]; va_list l; va_start( l, was ); for ( int i = 0; i < 7; i++ ) a[i] = va_arg( l, intptr_t ); va_end( l );
	if ( was == G_ERROR ) { printf( "FEHL G_Error: %s\n", (char *)a[0] ); exit( 1 ); }
	if ( was == G_TRACE ) { trace_t *t = (trace_t *)a[0]; memset( t, 0, sizeof( *t ) ); t->fraction = 1; t->entityNum = ENTITYNUM_NONE; }
	return 0;
}
static void Pruefe( const char *name, float ist, float soll ) {
	if ( fabs( ist - soll ) > 0.5f ) { printf( "FEHL %-52s %8.2f (soll %.2f)\n", name, ist, soll ); fehler++; }
}
static void Neu( int era, int waffen ) { memset( ps, 0, sizeof( *ps ) ); ps->generic1 = clients[0].pers.era = era; ps->stats[STAT_WEAPONS] = waffen; ps->stats[STAT_HEALTH] = ich->health = 100; ps->ammo[WP_GAUNTLET] = -1; clients[0].found = clients[0].foundMap = clients[0].exact = clients[0].slipPools = 0; clients[0].slipTime = 0; }
static int Darf( const char *name ) { entityState_t s = { 0 }; s.modelindex = BG_FindItem( name ) - bg_itemlist; return BG_CanItemBeGrabbed( GT_FFA, &s, ps ); }
static void Nimm( const char *name, int liegt ) { gentity_t e; memset( &e, 0, sizeof( e ) ); e.inuse = qtrue; e.item = BG_FindItem( name ); e.s.modelindex = e.item - bg_itemlist; e.flags = liegt ? 0 : FL_DROPPED_ITEM; Era_Give( &e, ich ); }
static const char *Laesst( int waffe ) {	// was fällt, NULL: nichts
	level.num_entities = MAX_CLIENTS; for ( int i = MAX_CLIENTS; i < MAX_GENTITIES; i++ ) g_entities[i].inuse = qfalse;
	ich->s.weapon = ps->weapon = waffe; TossClientItems( ich );
	return level.num_entities > MAX_CLIENTS ? g_entities[MAX_CLIENTS].classname : "nichts";
}
static void Heisst( const char *name, const char *ist, const char *soll ) { if ( strcmp( ist, soll ) ) { printf( "FEHL %-52s %s (soll %s)\n", name, ist, soll ); fehler++; } }

int main( void ) {
	int	seed = 1; float summe = 0;

	dllEntry( Engine ); level.clients = clients; level.maxclients = 1; level.time = 100000; level.num_entities = MAX_CLIENTS;
	ich->client = &clients[0]; ich->inuse = qtrue; g_eraWorlds.integer = ( 1 << ERA_COUNT ) - 1; bg_arsenal = ORIGINAL;

	Neu( ERA_ET, 1 << WP_MACHINEGUN | 1 << WP_ERA_SIDEARM ); ps->ammo[WP_MACHINEGUN] = 120;
	Pruefe( "ET 120/0: Kiste", Darf( "Bullets" ), 1 ); Nimm( "Bullets", 1 ); Pruefe( "  Pistole gefuellt", ps->ammo[WP_ERA_SIDEARM], 16 ); Pruefe( "  MP40 bleibt voll", ps->ammo[WP_MACHINEGUN], 120 );
	ps->ammo[WP_ERA_SIDEARM] = 32; Pruefe( "ET 120/32: Kiste bleibt liegen", Darf( "Bullets" ), 0 );
	Neu( ERA_DUKE, 1 << WP_MACHINEGUN ); ps->ammo[WP_MACHINEGUN] = 200; Pruefe( "Duke 200/0: Kiste", Darf( "Bullets" ), 1 );
	Neu( ERA_HEXEN, 1 << WP_MACHINEGUN ); ps->ammo[WP_PLASMAGUN] = 90; ps->ammo[WP_SHOTGUN] = 10; Pruefe( "Hexen: ein Mana fehlt", Darf( "Bullets" ), 1 ); ps->ammo[WP_SHOTGUN] = 90; Pruefe( "  beide voll", Darf( "Bullets" ), 0 );
	// Was sich aufheben lässt, bringt auch etwas, und umgekehrt: jede Ära, jede Regel, jede Packung, alle Waffen schon da
	for ( bg_arsenal = 1; bg_arsenal <= ORIGINAL; bg_arsenal++ ) for ( int e = 0; e < ERA_COUNT; e++ ) for ( int i = 1; i < bg_numItems; i++ ) if ( bg_itemlist[i].giType == IT_AMMO ) for ( int voll = 0; voll < 2; voll++ ) {
		int vorher[MAX_WEAPONS], anders = 0, darf;
		Neu( e, -1 ); for ( int p = 1; p < WP_NUM_WEAPONS; p++ ) ps->ammo[p] = voll ? BG_EraMaxAmmo( p, e ) : 0;
		memcpy( vorher, ps->ammo, sizeof( vorher ) ); darf = Darf( bg_itemlist[i].pickup_name ); Nimm( bg_itemlist[i].pickup_name, 1 );
		for ( int p = 1; p < WP_NUM_WEAPONS; p++ ) anders |= vorher[p] != ps->ammo[p];
		if ( darf != anders ) { printf( "FEHL Regel %d Aera %d %s voll %d: darf %d, bringt %d\n", bg_arsenal, e, bg_itemlist[i].pickup_name, voll, darf, anders ); fehler++; }
	}
	bg_arsenal = ORIGINAL;

	Neu( ERA_Q3, -1 ); ps->ammo[WP_ROCKET_LAUNCHER] = 3; Nimm( "Rocket Launcher", 1 ); Pruefe( "Q3 Raketenwerfer 3", ps->ammo[WP_ROCKET_LAUNCHER], 10 );
	ps->ammo[WP_ROCKET_LAUNCHER] = 12; Nimm( "Rocket Launcher", 1 ); Pruefe( "  12", ps->ammo[WP_ROCKET_LAUNCHER], 13 ); Nimm( "Rocket Launcher", 0 ); Pruefe( "  fallen gelassen: voll", ps->ammo[WP_ROCKET_LAUNCHER], 23 );
	Neu( ERA_Q2, -1 ); ps->ammo[WP_ROCKET_LAUNCHER] = 12; Nimm( "Rocket Launcher", 1 ); Pruefe( "Q2 wie bisher", ps->ammo[WP_ROCKET_LAUNCHER], 17 );

	Neu( ERA_DOOM, -1 ); ps->ammo[WP_SHOTGUN] = 5; Heisst( "Doom einfache Flinte faellt", Laesst( WP_ERA_SHOTGUN ), "weapon_grenadelauncher" );
	ps->ammo[WP_SHOTGUN] = 0; ps->ammo[WP_GRENADE_LAUNCHER] = 9; Heisst( "  leer faellt sie nicht", Laesst( WP_ERA_SHOTGUN ), "nichts" );
	ps->ammo[WP_MACHINEGUN] = 5; Heisst( "  Pistole nie", Laesst( WP_ERA_SIDEARM ), "nichts" );
	Neu( ERA_Q3, -1 ); ps->ammo[WP_RAILGUN] = 1; Heisst( "Q3 Railgun", Laesst( WP_RAILGUN ), "weapon_railgun" );

	// Doom-Map, alle Doom: jedes Ding zählt wie dort. Mit einem Quaker im Spiel gilt wieder die gemeinsame Übersetzung
	{
		static const int art[] = { 2010, 2046, 2001, 82, 8, 17 }; static const char *name[] = { "ammo_rockets", "ammo_rockets", "weapon_shotgun", "weapon_shotgun", "ammo_shells", "ammo_cells" };
		gentity_t *e = &g_entities[MAX_CLIENTS]; int k;

		for ( int i = 0; i < 6; i++ ) { memset( &e[i], 0, sizeof( *e ) ); e[i].inuse = qtrue; e[i].doomType = art[i]; for ( k = 1; strcmp( bg_itemlist[k].classname, name[i] ); k++ ) ; e[i].item = &bg_itemlist[k]; e[i].s.modelindex = k; Era_DoomSpawn( &e[i] ); }
		level.num_entities = MAX_CLIENTS + 6; g_eraMode.integer = 1; clients[0].pers.connected = CON_CONNECTED; ich->takedamage = qtrue;
		Neu( ERA_DOOM, 1 << WP_ERA_SIDEARM ); Era_MapItems(); Pruefe( "Doom unter sich", bg_pureDoom, 1 );
		Era_Give( &e[0], ich ); Pruefe( "  eine Rakete", ps->ammo[WP_ROCKET_LAUNCHER], 1 ); Era_Give( &e[1], ich ); Pruefe( "  Kiste dazu", ps->ammo[WP_ROCKET_LAUNCHER], 6 );
		Era_Give( &e[2], ich ); Pruefe( "  2001 ist die einfache Flinte", ps->stats[STAT_WEAPONS], 1 << WP_ERA_SIDEARM | 1 << WP_ERA_SHOTGUN ); Era_Give( &e[3], ich ); Pruefe( "  82 die doppelte", ps->stats[STAT_WEAPONS] >> WP_SHOTGUN & 1, 1 );
		ps->ammo[WP_ROCKET_LAUNCHER] = 50; Pruefe( "  Raketen voll", BG_CanItemBeGrabbed( GT_FFA, &e[0].s, ps ), 0 ); Pruefe( "  Rucksack geht immer", BG_CanItemBeGrabbed( GT_FFA, &e[4].s, ps ), 1 );
		k = ps->ammo[WP_SHOTGUN]; Era_Give( &e[4], ich ); Pruefe( "  Rucksack: Raketen", ps->ammo[WP_ROCKET_LAUNCHER], 51 ); Pruefe( "  Patronen", ps->ammo[WP_SHOTGUN], k + 4 ); Pruefe( "  Zellen", ps->ammo[WP_PLASMAGUN], 20 ); Pruefe( "  doppelter Platz", BG_EraLimit( ps, WP_ROCKET_LAUNCHER ), 100 );
		Era_Give( &e[5], ich ); Pruefe( "  Zellenpack", ps->ammo[WP_PLASMAGUN], 120 );
		g_weaponRespawn.integer = 5; e[3].wait = 5; Touch_Item( &e[3], ich, NULL ); Pruefe( "  Flinte kommt nach 30 Sekunden", ( e[3].nextthink - level.time ) / 1000, 30 );
		clients[0].pers.era = ERA_Q1; Era_MapItems(); Pruefe( "mit Quake 1: gemeinsame Regeln", bg_pureDoom, 0 ); Heisst( "  Flinte", e[2].item->classname, "weapon_shotgun" ); Heisst( "  Rucksack", e[4].item->classname, "ammo_shells" );
		e[2].wait = 5; e[2].r.contents = 1; Neu( ERA_Q1, -1 ); Touch_Item( &e[2], ich, NULL ); Pruefe( "  nach 5 Sekunden", ( e[2].nextthink - level.time ) / 1000, 5 ); Nimm( "Rockets", 1 ); Pruefe( "  Kiste gibt, was sie dort gibt", ps->ammo[WP_ROCKET_LAUNCHER], 5 );
		clients[0].pers.era = ERA_DOOM; bg_arsenal = 1; Era_MapItems(); Pruefe( "volles Arsenal: gemeinsame Regeln", bg_pureDoom, 0 ); bg_arsenal = ORIGINAL; level.doomMap = qfalse; Era_MapItems(); Pruefe( "andere Map oder alter Import", bg_pureDoom, 0 );
	}

	// UT-Map mit Ripper, seiner Munition und Bio-Gel: Für UT liegt da der Ripper, für alle anderen, was dort bisher lag
	{
		static const char *name[] = { "weapon_shotgun", "ammo_shells", "ammo_grenades", "weapon_lightning" }; static const int gun[] = { WP_ERA_SHOTGUN, WP_ERA_SHOTGUN | 16, 0, WP_ERA_EXTRA };
		gentity_t *e = &g_entities[MAX_CLIENTS]; int k;

		for ( int i = 0; i < 4; i++ ) { memset( &e[i], 0, sizeof( *e ) ); e[i].inuse = qtrue; for ( k = 1; strcmp( bg_itemlist[k].classname, name[i] ); k++ ) ; e[i].item = &bg_itemlist[k]; e[i].s.modelindex = k; e[i].s.time2 = gun[i]; }
		level.num_entities = MAX_CLIENTS + 4; bg_mapEra = ERA_UT; g_eraMode.integer = 0; Neu( ERA_UT, 1 << WP_ERA_SIDEARM ); Era_MapItems();
		Pruefe( "UT-Map gemischt: diese Waffen liegen dort", bg_mapGuns, 1 << WP_ERA_SHOTGUN | 1 << WP_ERA_EXTRA ); Pruefe( "  Gel gibt keinen Ripper", BG_ItemGun( &e[2].s, ERA_UT, 0 ), 0 ); Pruefe( "  in Unreal wie bisher", BG_ItemGun( &e[2].s, ERA_U1, 0 ), BG_EraItemGun( IT_AMMO, WP_GRENADE_LAUNCHER, ERA_U1, 0 ) );
		Era_Give( &e[0], ich ); Pruefe( "  Ripper statt Flak Cannon", ps->stats[STAT_WEAPONS], 1 << WP_ERA_SIDEARM | 1 << WP_ERA_SHOTGUN ); k = ps->ammo[WP_ERA_SHOTGUN];
		Era_Give( &e[1], ich ); Pruefe( "  Klingen", ps->ammo[WP_ERA_SHOTGUN] > k, 1 ); Pruefe( "  keine Flak-Munition", ps->ammo[WP_SHOTGUN], 0 );
		for ( int m = 0; m < 2; m++ ) {
			g_eraMode.integer = m; Era_MapItems(); Neu( ERA_UT, 1 << WP_ERA_SIDEARM | 1 << WP_ERA_SHOTGUN | 1 << WP_GRENADE_LAUNCHER ); ps->ammo[WP_ERA_SHOTGUN] = 15;
			Pruefe( m ? "  alle in UT: Gel aufheben" : "  Gel aufheben", BG_CanItemBeGrabbed( GT_FFA, &e[2].s, ps ), 1 ); Era_Give( &e[2], ich ); Pruefe( "    fuellt die Bio Rifle", ps->ammo[WP_GRENADE_LAUNCHER] > 0, 1 ); Pruefe( "    und keine Klingen", ps->ammo[WP_ERA_SHOTGUN], 15 );
			ps->ammo[WP_GRENADE_LAUNCHER] = BG_EraMaxAmmo( WP_GRENADE_LAUNCHER, ERA_UT ); Pruefe( "    volles Gel, leere Klingen: bleibt liegen", BG_CanItemBeGrabbed( GT_FFA, &e[2].s, ps ), 0 );
		}
		// Ärenwechsel: Aus einem Fund wird in jeder Ära genau eine Waffe
		{
			const int welten = g_eraWorlds.integer, start = BG_EraStart( ERA_UT ) & ~1;
			gentity_t flak = e[0]; flak.s.time2 = WP_SHOTGUN;
			g_eraMode.integer = 2; g_eraWorlds.integer = 1 << ERA_UT | 1 << ERA_Q3; Era_MapItems();
			#define REISE	for ( int r = 0; r < 4; r++ ) { level.time += 5000; Era_Slip( ich, 1 ); }
			Neu( ERA_UT, start ); Era_Give( &e[0], ich ); ps->ammo[WP_ERA_SHOTGUN] = 3; REISE Pruefe( "Ripper, zweimal hin und zurueck", ps->stats[STAT_WEAPONS], start | 1 << WP_ERA_SHOTGUN ); Pruefe( "  kein neues Magazin", ps->ammo[WP_ERA_SHOTGUN], 3 );
			Neu( ERA_UT, start ); Era_Give( &e[0], ich ); level.time += 5000; Era_Slip( ich, 1 ); Pruefe( "  in Quake 3 seine Flinte", ps->stats[STAT_WEAPONS] >> WP_SHOTGUN & 1, 1 );
			Neu( ERA_UT, start ); Era_Give( &flak, ich ); REISE Pruefe( "Flak allein", ps->stats[STAT_WEAPONS], start | 1 << WP_SHOTGUN );
			Neu( ERA_UT, start ); Era_Give( &flak, ich ); Era_Give( &e[0], ich ); REISE Pruefe( "Flak und Ripper", ps->stats[STAT_WEAPONS], start | 1 << WP_SHOTGUN | 1 << WP_ERA_SHOTGUN );
			Neu( ERA_UT, start ); Era_Give( &e[0], ich ); Era_Give( &flak, ich ); REISE Pruefe( "Ripper und Flak", ps->stats[STAT_WEAPONS], start | 1 << WP_SHOTGUN | 1 << WP_ERA_SHOTGUN );
			Neu( ERA_Q3, BG_EraStart( ERA_Q3 ) & ~1 ); Era_Give( &e[0], ich ); level.time += 5000; Era_Slip( ich, 1 ); Pruefe( "Ripper in Quake 3 aufgehoben, dann UT", ps->stats[STAT_WEAPONS], start | 1 << WP_ERA_SHOTGUN );
			Neu( ERA_Q3, BG_EraStart( ERA_Q3 ) & ~1 ); Era_Give( &e[2], ich ); level.time += 5000; Era_Slip( ich, 1 ); Pruefe( "Gel in Quake 3 aufgehoben, dann UT: keine Waffe", ps->stats[STAT_WEAPONS], start );
			g_eraMode.integer = 0; g_eraWorlds.integer = welten; Era_MapItems();
		}
		Neu( ERA_Q2, 1 << WP_GAUNTLET ); Era_Give( &e[0], ich ); Pruefe( "  Quake 2 findet seine Flinte", ps->stats[STAT_WEAPONS], 1 << WP_GAUNTLET | 1 << WP_SHOTGUN );
		bg_arsenal = 0; Pruefe( "  ausgewogen: wie bisher", BG_ItemGun( &e[0].s, ERA_UT, 0 ), WP_SHOTGUN ); bg_arsenal = ORIGINAL;
		Neu( ERA_UT, 1 << WP_ERA_SIDEARM ); g_eraMode.integer = 1; Era_MapItems(); Pruefe( "  alle in UT: keine Packung gibt Waffen", BG_ItemGun( &(entityState_t){ .modelindex = BG_FindItem( "Rockets" ) - bg_itemlist }, ERA_UT, 0 ), 0 );
		bg_mapEra = -1; Era_MapItems();
	}

	g_eraMode.integer = 2; g_eraWorlds.integer = 1 << ERA_ET | 1 << ERA_U1;
	Neu( ERA_U1, -1 ); ps->stats[STAT_LOAD] = 6; ps->grapplePoint[1] = 98765; Era_Slip( ich, 1 );
	Pruefe( "Wechsel: Geladenes ist weg", ps->stats[STAT_LOAD], 0 ); Pruefe( "  Aera", ps->generic1, ERA_ET ); Pruefe( "  frisch in ET: Ausdauer voll", ps->grapplePoint[1], 0 );
	ps->grapplePoint[1] = 3500; level.time += 1000; Era_Slip( ich, 1 ); level.time += 1000; Era_Slip( ich, 1 ); Pruefe( "  zurueck: kein geschenkter Sprint", ps->grapplePoint[1], 3400 );
	ps->pm_flags |= PMF_GRAPPLE_PULL; VectorSet( clients[0].toolSaved, 0, 2000, 0 ); VectorSet( ps->grapplePoint, 7, 8, 9 ); level.time += 1000; Era_Slip( ich, 1 );
	Pruefe( "  am Haken: Ort bleibt", ps->grapplePoint[1], 8 ); Pruefe( "  am Haken: Gemerktes", clients[0].toolSaved[1], 0 ); Pruefe( "  Ausdauer gemerkt", clients[0].sprintUsed, 2000 );

	Pruefe( "Doom Schritt stumm", BG_EraSilent( EV_FOOTSTEP, ERA_DOOM ), 1 ); Pruefe( "Q3 Schritt hoerbar", BG_EraSilent( EV_FOOTSTEP, ERA_Q3 ), 0 ); Pruefe( "Quake platscht", BG_EraSilent( EV_FOOTSPLASH, ERA_Q1 ), 0 ); Pruefe( "Doom Schuss hoerbar", BG_EraSilent( EV_FIRE_WEAPON, ERA_DOOM ), 0 );
	Pruefe( "Doppelflinte 51 Tics", BG_EraFireTime( WP_SHOTGUN, ERA_DOOM, 1 ), 51 * 1000 / 35.0f );
	for ( int i = 0; i < 20000; i++ ) summe += fabs( BG_EraScatter( ERA_DOOM, &seed ) ); Pruefe( "Doom Schrot dreieckig (mal 100)", summe / 200, 33.3f );
	summe = 0; for ( int i = 0; i < 20000; i++ ) summe += fabs( BG_EraScatter( ERA_Q3, &seed ) ); Pruefe( "Q3 Schrot gleichmaessig (mal 100)", summe / 200, 50 );
	bg_arsenal = 1; Pruefe( "Ausgewogen: Doppelflinte wie bisher", BG_EraFireTime( WP_SHOTGUN, ERA_DOOM, 1 ), 1600 );
	summe = 0; for ( int i = 0; i < 20000; i++ ) summe += fabs( BG_EraScatter( ERA_DOOM, &seed ) ); Pruefe( "Ausgewogen: Schrot wie bisher (mal 100)", summe / 200, 50 );
	if ( !fehler ) puts( "ok    Aufheben, Fallenlassen, Aerenwechsel, Geraeusche, Doppelflinte" );
	return fehler != 0;
}
