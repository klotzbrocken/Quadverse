// Prüft Sterben und Wiederkommen am echten player_die, body_die und ClientThink, nur die Engine ist nachgestellt.
#include "../game/code/game/g_local.h"

void dllEntry( intptr_t (QDECL *)( intptr_t arg, ... ) );
static gclient_t clients[1];
static gentity_t *ich = &g_entities[0], *leiche;
static int fehler, wand, knopf, fest;	// fest: ab hier nur Ereignisse, die niemand abholt
static const char *N[] = { "Doom", "Q1", "Q2", "Q3", "UT", "Duke", "UT2004", "Turok 2", "Hexen II", "ET", "Elite Force II", "Blood", "Half-Life", "Unreal", "Blood II", "AvP", "SiN", "Deus Ex" };
static intptr_t QDECL Engine( intptr_t was, ... ) {
	intptr_t a[7]; va_list l; va_start( l, was ); for ( int i = 0; i < 7; i++ ) a[i] = va_arg( l, intptr_t ); va_end( l );
	if ( was == G_ERROR ) { printf( "FEHL G_Error: %s\n", (char *)a[0] ); exit( 1 ); }
	if ( was == G_TRACE ) { trace_t *t = (trace_t *)a[0]; memset( t, 0, sizeof( *t ) ); t->fraction = 1; t->entityNum = ENTITYNUM_NONE; VectorCopy( (float *)a[4], t->endpos ); if ( wand ) { t->fraction = 0.5f; t->entityNum = ENTITYNUM_WORLD; t->plane.normal[0] = -1; } }
	if ( was == G_GET_USERINFO ) *(char *)a[1] = 0;
	if ( was == G_GET_USERCMD ) { usercmd_t *c = (usercmd_t *)a[1]; memset( c, 0, sizeof( *c ) ); c->serverTime = level.time; c->buttons = knopf; }
	return 0;
}
static void Pruefe( const char *was, int era, float ist, float soll ) { if ( ist != soll ) { printf( "FEHL %-15s %-30s %8.2f (soll %.2f)\n", N[era], was, ist, soll ); fehler++; } }
static void Lebt( int era ) {
	for ( int i = fest; i < level.num_entities; i++ ) g_entities[i].inuse = qfalse;
	level.num_entities = fest;
	memset( ich, 0, sizeof( *ich ) ); memset( clients, 0, sizeof( clients ) ); ich->client = clients; ich->inuse = ich->takedamage = qtrue; ich->classname = "player";
	clients[0].pers.connected = CON_CONNECTED; clients[0].pers.maxHealth = 100; clients[0].sess.sessionTeam = TEAM_FREE; clients[0].ps.generic1 = clients[0].pers.era = ich->s.generic1 = era;
}
// Stirbt mit dieser Health. Zurück: 1, wenn es ihn zerreißt. Client und Server müssen sich dabei einig sein
static int Stirbt( int era, int health, int schaden, int mod ) {
	entityState_t s; int weg;
	Lebt( era ); ich->health = health; player_die( ich, ich, ich, schaden, mod ); weg = ich->s.eType == ET_INVISIBLE;
	clients[0].ps.stats[STAT_HEALTH] = ich->health; clients[0].ps.pm_type = PM_DEAD; memset( &s, 0, sizeof( s ) ); BG_PlayerStateToEntityState( &clients[0].ps, &s, qtrue ); Pruefe( "Client sieht dasselbe", era, s.eType == ET_INVISIBLE, weg );
	return weg;
}
static float Anteil( int era, int health, int schaden, int mod ) { int n = 0; for ( int i = 0; i < 2000; i++ ) n += Stirbt( era, health, schaden, mod ); return n / 2000.0f; }
static void Denkt( int ms, int knoepfe ) { level.time += ms; knopf = knoepfe; ClientThink( 0 ); }
static int Tot( void ) { return ich->health <= 0; }

int main( void ) {
	//                                 Doom  Q1   Q2   Q3   UT  Duke U4  Tk  H2   ET   EF  Bl  HL  U1  B2  AvP SiN DX
	static const int	grenze[] = { -101, -41, -41, -40, -81, 0, 0, -40, -41, -175, -40, 0, -31, -81, -40, -40, -40, -40 };	// 0: nicht nach Health
	static const int	warten[] = { 100, 0, 1000, 1700, 1000, 833, 1000, 1700, 1200, 800, 1000, 933, 900, 1000, 1000, 1000, 1000, 1000 };
	dllEntry( Engine ); srand( 1 ); level.clients = clients; level.maxclients = 1; level.time = 100000; level.num_entities = 71; g_blood.integer = 1; g_eraMode.integer = 1; g_gametype.integer = GT_FFA; g_maxclients.integer = 1; g_synchronousClients.integer = 0; g_forcerespawn.integer = 20; g_speed.value = 320; g_gravity.value = 800;
	g_entities[60].classname = "info_player_deathmatch"; g_entities[60].inuse = qtrue; InitBodyQue(); fest = level.num_entities; leiche = level.bodyQue[0];

	for ( int e = 0; e < ERA_COUNT; e++ ) {
		if ( grenze[e] ) { Pruefe( "in Stuecken", e, Stirbt( e, grenze[e], 200, MOD_ROCKET_SPLASH ), 1 ); if ( e != ERA_UT && e != ERA_U1 ) Pruefe( "gerade noch ganz", e, Stirbt( e, grenze[e] + 1, 200, MOD_ROCKET_SPLASH ), 0 ); }
		Pruefe( "Telefrag", e, Stirbt( e, -999, 100000, MOD_TELEFRAG ), 1 ); Pruefe( "Selbstmord", e, Stirbt( e, -999, 100000, MOD_SUICIDE ), 1 );
		g_blood.integer = 0; Pruefe( "ohne Blut", e, Stirbt( e, -500, 200, MOD_ROCKET ), 0 ); g_blood.integer = 1;

		// Wiederkommen: gedrückt halten zählt nur in Quake 3, sonst erst ein neuer Druck nach der Wartezeit
		Stirbt( e, -5, 10, MOD_MACHINEGUN ); if ( e != ERA_Q1 ) Pruefe( "Wartezeit", e, clients[0].respawnTime - level.time, warten[e] ); else Pruefe( "Wartezeit nach Bildern", e, clients[0].respawnTime - level.time >= 800 && clients[0].respawnTime - level.time <= 1400, 1 );
		int w = clients[0].respawnTime - level.time; Denkt( w / 2, BUTTON_ATTACK ); Pruefe( "zu frueh", e, Tot(), 1 ); Denkt( w, BUTTON_ATTACK ); Pruefe( "gehalten", e, Tot(), e != ERA_Q3 );
		if ( e != ERA_Q3 ) { Denkt( 50, 0 ); Pruefe( "losgelassen", e, Tot(), 1 ); Denkt( 50, BUTTON_ATTACK ); Pruefe( "neu gedrueckt", e, Tot(), 0 ); }
		Pruefe( "Leiche behaelt die Aera", e, level.bodyQue[( level.bodyQueIndex + BODY_QUEUE_SIZE - 1 ) % BODY_QUEUE_SIZE]->s.generic1, e );

		// Leiche: tiefer als die Grenze reißt es sie auseinander, bei UT, Duke, Blood und Half-Life nicht mit Kugeln
		memset( leiche, 0, sizeof( *leiche ) ); leiche->s.number = leiche - g_entities; leiche->s.eType = ET_PLAYER; leiche->takedamage = qtrue; leiche->s.generic1 = e; leiche->health = -300; body_die( leiche, ich, ich, 30, MOD_MACHINEGUN );
		{ int bleibt = e == ERA_UT || e == ERA_U1 || e == ERA_DUKE || e == ERA_BLOOD || e == ERA_HL; Pruefe( "Kugel auf Leiche", e, leiche->s.eType != ET_INVISIBLE, bleibt ); if ( bleibt ) { Pruefe( "  Health ueber der Grenze", e, leiche->health > BG_EraGibHealth( e ), 1 ); leiche->health = -300; body_die( leiche, ich, ich, 60, MOD_ROCKET_SPLASH ); Pruefe( "  Rakete", e, leiche->s.eType, ET_INVISIBLE ); } }
	}
	// Deus Ex: Ein geworfenes LAM zündet nach LAM_FUSE, eines an der Wand bleibt als Mine kleben
	for ( wand = 0; wand < 2; wand++ ) {
		vec3_t vor = { 1, 0, 0 }, ort = { 0, 0, 0 }; gentity_t *lam;
		Lebt( ERA_DX ); ich->health = 100; clients[0].ps.weapon = ich->s.weapon = WP_ERA_FOUR; Era_ThrowBomb( ich, ort, vor, 1 ); for ( lam = g_entities; !lam->inuse || !lam->classname || strcmp( lam->classname, "bomb" ); lam++ ) ;
		Pruefe( wand ? "LAM klebt" : "LAM fliegt", ERA_DX, lam->s.pos.trType == TR_STATIONARY, wand ); level.time += LAM_FUSE - 100; G_RunThink( lam ); Pruefe( "LAM noch da", ERA_DX, lam->s.eType == ET_MISSILE, 1 );
		level.time += 200; G_RunThink( lam ); Pruefe( "LAM danach noch da", ERA_DX, lam->s.eType == ET_MISSILE, wand ); lam->inuse = qfalse;
	}
	wand = 0;
	{ int k[] = { ERA_UT, ERA_U1, ERA_DUKE, ERA_BLOOD, ERA_HL }; for ( int i = 0; i < 5; i++ ) Pruefe( "Kugel zerreisst nie", k[i], Stirbt( k[i], -300, 300, MOD_SHOTGUN ), 0 ); }
	Pruefe( "Explosion immer", ERA_DUKE, Stirbt( ERA_DUKE, -1, 20, MOD_ROCKET_SPLASH ), 1 ); Pruefe( "Explosion ab 9", ERA_BLOOD, Stirbt( ERA_BLOOD, -1, 9, MOD_GRENADE_SPLASH ), 1 ); Pruefe( "  darunter", ERA_BLOOD, Stirbt( ERA_BLOOD, -1, 8, MOD_GRENADE_SPLASH ), 0 );
	Pruefe( "unter -40: sechs von zehn", ERA_UT, fabs( Anteil( ERA_UT, -60, 100, MOD_ROCKET ) - 0.6f ) < 0.05f, 1 ); Pruefe( "ueber -40 nie", ERA_UT, Anteil( ERA_UT, -40, 100, MOD_ROCKET ), 0 );
	Pruefe( "Wucht 110: die Haelfte", ERA_U4, fabs( Anteil( ERA_U4, -20, 110, MOD_ROCKET ) - 0.5f ) < 0.05f, 1 ); Pruefe( "Wucht 50: nie", ERA_U4, Anteil( ERA_U4, -200, 50, MOD_MACHINEGUN ), 0 );
	Stirbt( ERA_Q1, -100, 200, MOD_ROCKET ); Pruefe( "zerrissen: gleich", ERA_Q1, clients[0].respawnTime - level.time, 100 ); Stirbt( ERA_DUKE, -100, 200, MOD_ROCKET ); Pruefe( "zerrissen: kuerzer", ERA_DUKE, clients[0].respawnTime - level.time, 500 );
	if ( !fehler ) puts( "ok    Sterben und Wiederkommen je Aera" );
	return fehler != 0;
}
