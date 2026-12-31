// Prüft den Rückstoß und die Startwerte an der echten Spiellogik: G_Damage, G_ExplodeMissile und ClientSpawn, nur die Engine ist nachgestellt.
#include "../game/code/game/g_local.h"

void dllEntry( intptr_t (QDECL *)( intptr_t arg, ... ) );
void G_ExplodeMissile( gentity_t *ent );
static gclient_t clients[2];
static gentity_t *ich = &g_entities[0], *ziel = &g_entities[1], *kugel = &g_entities[70];
static int fehler, leer;	// leer: niemand steht im Weg
static intptr_t QDECL Engine( intptr_t was, ... ) {
	intptr_t a[7]; va_list l; va_start( l, was ); for ( int i = 0; i < 7; i++ ) a[i] = va_arg( l, intptr_t ); va_end( l );
	if ( was == G_ERROR ) { printf( "FEHL G_Error: %s\n", (char *)a[0] ); exit( 1 ); }
	if ( was == G_ENTITIES_IN_BOX && !leer ) { ( (int *)a[2] )[0] = 0; ( (int *)a[2] )[1] = 1; return 2; }
	if ( was == G_TRACE ) { trace_t *t = (trace_t *)a[0]; memset( t, 0, sizeof( *t ) ); t->fraction = 1; t->entityNum = ENTITYNUM_NONE; VectorCopy( (float *)a[4], t->endpos ); }
	if ( was == G_GET_USERINFO ) *(char *)a[1] = 0;
	if ( was == G_GET_USERCMD ) memset( (void *)a[1], 0, sizeof( usercmd_t ) );
	return 0;
}
static void Pruefe( const char *name, float ist, float soll, float tol ) {
	int ok = fabs( ist - soll ) <= tol; printf( "%s %-46s %8.2f (soll %.2f)\n", ok ? "ok  " : "FEHL", name, ist, soll ); fehler += !ok;
}
static void Figur( gentity_t *e, int nr, float x ) {
	memset( e, 0, sizeof( *e ) ); memset( &clients[nr], 0, sizeof( clients[nr] ) );
	e->client = &clients[nr]; e->s.number = nr; e->inuse = e->takedamage = qtrue; e->health = e->client->ps.stats[STAT_HEALTH] = 30000; e->client->ps.stats[STAT_MAX_HEALTH] = 100; e->client->pers.maxHealth = 100; e->client->pers.connected = CON_CONNECTED;
	e->client->ps.groundEntityNum = ENTITYNUM_NONE; e->client->ps.clientNum = nr; e->r.currentOrigin[0] = x; VectorSet( e->r.mins, -15, -15, -24 ); VectorSet( e->r.maxs, 15, 15, 32 ); VectorAdd( e->r.currentOrigin, e->r.mins, e->r.absmin ); VectorAdd( e->r.currentOrigin, e->r.maxs, e->r.absmax );
}
static void Neu( int era, int waffe ) { Figur( ich, 0, 0 ); Figur( ziel, 1, 200 ); clients[0].ps.generic1 = era; ich->s.weapon = waffe; }
static float *V( gentity_t *e ) { return e->client->ps.velocity; }
// Kugel, Strahl oder Nahkampf entlang x. Danach steht der Stoß in V( ziel )
static float Kugel( int era, int waffe, int schaden, int mod ) { vec3_t d = { 1, 0, 0 }; Neu( era, waffe ); G_Damage( ziel, ich, ich, d, ziel->r.currentOrigin, schaden, 0, mod ); return V( ziel )[0]; }
static void Geschoss( int era, int waffe, int schaden, float x, float z ) {
	memset( kugel, 0, sizeof( *kugel ) ); kugel->s.number = 70; kugel->inuse = qtrue; kugel->s.eType = ET_MISSILE; kugel->s.weapon = waffe; kugel->s.generic1 = era; kugel->parent = ich; kugel->damage = kugel->splashDamage = schaden; kugel->splashRadius = 150; kugel->splashMethodOfDeath = MOD_ROCKET_SPLASH;
	VectorSet( kugel->r.currentOrigin, x, 0, z ); VectorSet( kugel->s.pos.trBase, x, 0, z ); kugel->s.pos.trType = TR_STATIONARY;
}
// Geschoss trifft das Ziel. Der Schütze ist inzwischen in einer anderen Ära, es zählt die des Geschosses
static float Treffer( int era, int waffe, int schaden, int mod ) { vec3_t d = { 1, 0, 0 }; Neu( ERA_Q3, WP_GAUNTLET ); Geschoss( era, waffe, schaden, 184, 0 ); kugel->splashDamage = 0; G_Damage( ziel, kugel, ich, d, kugel->r.currentOrigin, schaden, 0, mod ); return V( ziel )[0]; }
// Explosion 40 unter der eigenen Mitte. Der volle Schaden sind 100, denn die Füße sind keine 24 entfernt
static float Sprung( int era, int waffe, int boden ) { Neu( ERA_Q3, WP_GAUNTLET ); Geschoss( era, waffe, 120, 0, -40 ); kugel->splashRadius = 96; if ( boden ) clients[0].ps.groundEntityNum = ENTITYNUM_WORLD; G_ExplodeMissile( kugel ); return V( ich )[2]; }

int main( void ) {
	static const char *N[] = { "Doom", "Q1", "Q2", "Q3", "UT", "Duke", "UT2004", "Turok 2", "Hexen II", "ET", "Elite Force II", "Blood", "Half-Life", "Unreal", "Blood II", "AvP", "SiN", "Deus Ex" };
	char b[80];
	dllEntry( Engine ); level.clients = clients; level.maxclients = 2; level.time = 100000; level.num_entities = 71; g_knockback.value = 1000; g_quadfactor.value = 3; g_eraMode.integer = 1; g_gametype.integer = GT_FFA; g_maxclients.integer = 2;

	// Ausgewogen wie bisher: 5 je Schaden, höchstens 200, Explosionen etwas nach oben, in jeder Ära und mit jeder Waffe
	{ int anders = 0;
	for ( int e = 0; e < ERA_COUNT; e++ ) for ( int w = 1; w < WP_NUM_WEAPONS; w++ ) for ( int d = 1; d < 400; d += 57 ) {
		float soll = 5 * MIN( d, 200 ), v = Kugel( e, w, d, MOD_MACHINEGUN ); int t = clients[1].ps.pm_time; anders += fabs( v - soll ) > 0.01 || V( ziel )[1] || V( ziel )[2] || t != Com_Clamp( 50, 200, 2 * MIN( d, 200 ) );
		anders += fabs( Treffer( e, w, d, MOD_ROCKET ) - soll ) > 0.01;
	}
	Pruefe( "Ausgewogen: Treffer wie bisher", anders, 0, 0 ); anders = 0; float q3 = Sprung( ERA_Q3, WP_ROCKET_LAUNCHER, 1 );
	for ( int e = 0; e < ERA_COUNT; e++ ) anders += Sprung( e, WP_ROCKET_LAUNCHER, 1 ) != q3;
	Pruefe( "  Explosionen auch", anders, 0, 0 ); Pruefe( "  Bots duerfen springen", Era_RocketJump( ERA_DOOM ), 1, 0 ); }

	g_eraKnockback.integer = 1;
	for ( int e = 0; e < ERA_COUNT; e++ ) if ( e == ERA_Q3 || e == ERA_TUROK || e == ERA_ET || e == ERA_EF || e == ERA_AVP ) { Com_sprintf( b, sizeof( b ), "%s bleibt ausgewogen", N[e] ); Pruefe( b, Kugel( e, WP_MACHINEGUN, 300, MOD_MACHINEGUN ), 1000, 0.01 ); }
	Pruefe( "Doom: 4,375 je Schaden, ohne Grenze", Kugel( ERA_DOOM, WP_SHOTGUN, 400, MOD_SHOTGUN ), 1750, 0.1 ); Pruefe( "  Kettensaege", Kugel( ERA_DOOM, WP_ERA_EXTRA, 50, MOD_GAUNTLET ), 0, 0 ); Pruefe( "  Faust", Kugel( ERA_DOOM, WP_GAUNTLET, 20, MOD_GAUNTLET ), 87.5, 0.1 );
	Pruefe( "Quake: 8 je Schaden", Kugel( ERA_Q1, WP_SHOTGUN, 100, MOD_SHOTGUN ), 800, 0.1 ); Pruefe( "Hexen II: ebenso", Kugel( ERA_HEXEN, WP_GAUNTLET, 100, MOD_GAUNTLET ), 800, 0.1 );
	Pruefe( "Quake 2 Railgun: fester Stoss", Kugel( ERA_Q2, WP_RAILGUN, 100, MOD_RAILGUN ), 500, 0.1 ); Pruefe( "  anderer Schaden", Kugel( ERA_Q2, WP_RAILGUN, 50, MOD_RAILGUN ), 500, 0.1 ); Pruefe( "  Machinegun", Kugel( ERA_Q2, WP_MACHINEGUN, 8, MOD_MACHINEGUN ), 5, 0.1 ); Pruefe( "  Blaster", Treffer( ERA_Q2, WP_GAUNTLET, 15, MOD_PLASMA ), 2.5, 0.1 ); Pruefe( "  Rakete direkt", Treffer( ERA_Q2, WP_ROCKET_LAUNCHER, 110, MOD_ROCKET ), 0, 0 );
	Pruefe( "Duke Kugel: 3,25", Kugel( ERA_DUKE, WP_MACHINEGUN, 100, MOD_MACHINEGUN ), 325, 0.1 ); Pruefe( "  Rakete: 6,5", Treffer( ERA_DUKE, WP_ROCKET_LAUNCHER, 100, MOD_ROCKET ), 650, 0.1 );
	Kugel( ERA_HL, WP_MACHINEGUN, 100, MOD_MACHINEGUN ); Pruefe( "Half-Life: 5 je Schaden", VectorLength( V( ziel ) ), 500, 0.1 ); Kugel( ERA_HL, WP_MACHINEGUN, 400, MOD_MACHINEGUN ); Pruefe( "  hoechstens 1000", VectorLength( V( ziel ) ), 1000, 0.1 );
	Pruefe( "UT Rakete 80000", Treffer( ERA_UT, WP_ROCKET_LAUNCHER, 75, MOD_ROCKET ), 640, 0.1 ); Pruefe( "  Shock-Strahl 60000", Kugel( ERA_UT, WP_ERA_EXTRA, 40, MOD_RAILGUN ), 480, 0.1 ); Pruefe( "  Minigun 500 je Schaden", Kugel( ERA_UT, WP_MACHINEGUN, 20, MOD_MACHINEGUN ), 80, 0.1 );
	Pruefe( "UT2004 Rakete 50000", Treffer( ERA_U4, WP_ROCKET_LAUNCHER, 90, MOD_ROCKET ), 360, 0.1 ); Pruefe( "  Assault Rifle", Kugel( ERA_U4, WP_ERA_SIDEARM, 7, MOD_MACHINEGUN ), 0, 0 ); Pruefe( "Unreal Rifle 30000", Kugel( ERA_U1, WP_RAILGUN, 45, MOD_RAILGUN ), 240, 0.1 );
	Neu( ERA_UT, WP_ERA_EXTRA ); clients[1].ps.groundEntityNum = ENTITYNUM_WORLD; { vec3_t d = { 1, 0, 0 }; G_Damage( ziel, ich, ich, d, ziel->r.currentOrigin, 40, 0, MOD_RAILGUN ); } Pruefe( "UT am Boden: 0,4 nach oben", V( ziel )[2], 192, 0.1 );
	Neu( ERA_UT, WP_ERA_EXTRA ); V( ziel )[2] = 400; { vec3_t d = { 0, 0, 1 }; G_Damage( ziel, ich, ich, d, ziel->r.currentOrigin, 40, 0, MOD_RAILGUN ); } Pruefe( "  steigt er schon schnell: die Haelfte", V( ziel )[2], 640, 0.1 );
	for ( int e = 0; e < ERA_COUNT; e++ ) if ( e == ERA_UT || e == ERA_U4 || e == ERA_U1 || e == ERA_BLOOD || e == ERA_Q2 ) { int n = BG_EraPellets( WP_SHOTGUN, e ); float v = 0; for ( int i = 0; i < n; i++ ) v += Kugel( e, WP_SHOTGUN, 10, MOD_SHOTGUN ); Com_sprintf( b, sizeof( b ), "%s: volle Schrotladung", N[e] ); Pruefe( b, v, e == ERA_Q2 ? 600 : e == ERA_BLOOD ? 409.6 : e == ERA_U4 ? 648 : 640, 0.5 ); }

	// Die eigene Rakete: 120 Schaden an den Füßen, wie weit trägt sie?
	Pruefe( "Rakete unter sich: Doom", Sprung( ERA_DOOM, WP_ROCKET_LAUNCHER, 1 ), 0, 0 ); Pruefe( "  Duke", Sprung( ERA_DUKE, WP_ROCKET_LAUNCHER, 1 ), 0, 0 );
	{ float d = 120 * ( 1 - 16.0f / 96 ); int punkte = d; Pruefe( "  Quake: 4 je Schaden", Sprung( ERA_Q1, WP_ROCKET_LAUNCHER, 1 ), 4 * punkte, 0.1 ); Pruefe( "  Quake 2: 4 je Schaden", Sprung( ERA_Q2, WP_ROCKET_LAUNCHER, 1 ), 4 * punkte, 0.1 ); Pruefe( "  Quake 3: 5 je Schaden", Sprung( ERA_Q3, WP_ROCKET_LAUNCHER, 1 ), 5 * punkte, 0.1 );
	Pruefe( "  Hexen II an der Wand: wie Quake", Sprung( ERA_HEXEN, WP_ROCKET_LAUNCHER, 1 ), 4 * punkte, 0.1 );
	Pruefe( "  UT: 80000, selbst 0,6, mit dem Abstand weniger", Sprung( ERA_UT, WP_ROCKET_LAUNCHER, 1 ), 384 * punkte / 120.0f, 0.1 ); Pruefe( "  UT2004", Sprung( ERA_U4, WP_ROCKET_LAUNCHER, 1 ), 216 * punkte / 120.0f, 0.1 ); }
	{ float seite; Neu( ERA_Q3, WP_GAUNTLET ); Geschoss( ERA_DOOM, WP_ROCKET_LAUNCHER, 128, 140, -20 ); G_ExplodeMissile( kugel ); seite = V( ziel )[0]; Pruefe( "Doom Explosion schiebt nur zur Seite", seite > 100 && !V( ziel )[2], 1, 0 ); }
	Pruefe( "Danach explodiert nichts mehr", level.blast != NULL, 0, 0 );
	for ( int e = 0; e < ERA_COUNT; e++ ) { Com_sprintf( b, sizeof( b ), "%s: Bot springt mit Raketen", N[e] ); Pruefe( b, Era_RocketJump( e ), Sprung( e, WP_ROCKET_LAUNCHER, 1 ) >= 5 * 99, 0 ); }

	// Capture the Flag: Einen Geschrumpften zertritt nur der Gegner. Früher stürzte der Server hier ab
	g_gametype.integer = GT_CTF;
	for ( int freund = 0; freund < 2; freund++ ) {
		Neu( ERA_DUKE, WP_GAUNTLET ); ziel->r.currentOrigin[0] = 20; clients[1].ps.powerups[PW_SHRUNK] = level.time + 5000; clients[0].sess.sessionTeam = TEAM_RED; clients[1].sess.sessionTeam = freund ? TEAM_RED : TEAM_BLUE; int vorher = ziel->health;
		Era_Stomp(); Pruefe( freund ? "CTF: Mitspieler zertritt nicht" : "CTF: Gegner zertritt", ziel->health < vorher, !freund, 0 );
	}
	g_gametype.integer = GT_FFA;

	// Startwert: hängt nur an g_eraHealth, nicht an den Waffen
	leer = 1;
	g_entities[60].classname = "info_player_deathmatch"; g_entities[60].inuse = qtrue;
	for ( bg_arsenal = 0; bg_arsenal < 3; bg_arsenal++ ) for ( bg_eraHealth = 0; bg_eraHealth < 2; bg_eraHealth++ ) for ( int e = ERA_DOOM; e <= ERA_Q3; e += ERA_Q3 ) {
		Figur( ich, 0, 0 ); clients[0].pers.maxHealth = 100; clients[0].ps.generic1 = clients[0].pers.era = e; clients[0].sess.sessionTeam = TEAM_FREE; ClientSpawn( ich );
		Com_sprintf( b, sizeof( b ), "Start %s, Waffen %d, Health %d", N[BG_Era( clients[0].ps.generic1 )], bg_arsenal, bg_eraHealth ); Pruefe( b, ich->health, bg_eraHealth && e != ERA_Q3 ? 100 : 125, 0 );
	}
	return fehler;
}
