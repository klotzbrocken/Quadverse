// Prüft die Streuung der Kugelwaffen am echten FireWeapon, nur die Engine ist nachgestellt: Sie merkt sich, wohin jede Kugel zielt.
#include "../game/code/game/g_local.h"

void dllEntry( intptr_t (QDECL *)( intptr_t arg, ... ) );
static gclient_t clients[1];
static gentity_t *ich = &g_entities[0];
static int fehler;
static float seite, hoch;	// letzte Kugel, Tangens mal 8192
static intptr_t QDECL Engine( intptr_t was, ... ) {
	intptr_t a[7]; va_list l; va_start( l, was ); for ( int i = 0; i < 7; i++ ) a[i] = va_arg( l, intptr_t ); va_end( l );
	if ( was == G_ERROR ) { printf( "FEHL G_Error: %s\n", (char *)a[0] ); exit( 1 ); }
	if ( was == G_TRACE ) { trace_t *t = (trace_t *)a[0]; float *von = (float *)a[1], *bis = (float *)a[4], *d = t->endpos; memset( t, 0, sizeof( *t ) ); t->entityNum = ENTITYNUM_WORLD; t->surfaceFlags = SURF_NOIMPACT; VectorCopy( bis, d ); seite = ( bis[1] - von[1] ) / ( bis[0] - von[0] ) * 8192; hoch = ( bis[2] - von[2] ) / ( bis[0] - von[0] ) * 8192; }
	return 0;
}
static void Pruefe( const char *name, float ist, float soll, float tol ) {
	int ok = fabs( ist - soll ) <= tol; if ( !ok ) printf( "FEHL %-46s %8.2f (soll %.2f)\n", name, ist, soll ); fehler += !ok;
}
static void Schuss( int era, int waffe, int alt ) { clients[0].ps.generic1 = era; clients[0].ps.weapon = ich->s.weapon = waffe; FireWeapon( ich, alt ); level.num_entities = MAX_CLIENTS; for ( int i = MAX_CLIENTS; i < MAX_GENTITIES; i++ ) g_entities[i].inuse = qfalse; }
// 3000 Schüsse, denen n andere vorausgingen. Die weitesten müssen fast an die Grenze reichen, keiner darüber. mitte: mittlerer Abstand durch Grenze, 0,5 gleichmäßig, 0,33 dreieckig
static void Streut( const char *name, int era, int waffe, int alt, int n, float ruhe, float s, float h, float mitte ) {
	char b[120]; float ms = 0, mh = 0, summe = 0;
	for ( int i = 0; i < 3000; i++ ) { clients[0].burst = n; clients[0].burstKind = waffe * 2 + alt; clients[0].burstTime = level.time; clients[0].aimSpread = ruhe; Schuss( era, waffe, alt ); ms = MAX( ms, fabs( seite ) ); mh = MAX( mh, fabs( hoch ) ); summe += fabs( s ? seite : hoch ); }
	Com_sprintf( b, sizeof( b ), "%s: zur Seite", name ); Pruefe( b, ms, s * 0.96f, s * 0.045f + 0.5f );
	Com_sprintf( b, sizeof( b ), "%s: nach oben", name ); Pruefe( b, mh, h * 0.96f, h * 0.045f + 0.5f );
	if ( mitte ) { Com_sprintf( b, sizeof( b ), "%s: Verteilung", name ); Pruefe( b, summe / 3000 / ( s ? s : h ), mitte, 0.03f ); }
}

int main( void ) {
	usercmd_t *cmd = &clients[0].pers.cmd; vec3_t vorher = { 0, 0, 0 };
	dllEntry( Engine ); srand( 1 ); level.clients = clients; level.maxclients = 1; level.time = 100000; level.num_entities = MAX_CLIENTS; g_quadfactor.value = 3; g_eraMode.integer = 1;
	ich->client = &clients[0]; ich->inuse = qtrue; ich->health = 100; clients[0].ps.groundEntityNum = ENTITYNUM_WORLD;

	bg_arsenal = ORIGINAL;
	Streut( "Doom Pistole, erster Schuss", ERA_DOOM, WP_ERA_SIDEARM, 0, 0, 0, 0, 0, 0 ); Streut( "  danach", ERA_DOOM, WP_ERA_SIDEARM, 0, 1, 0, 811, 0, 0.33f );
	Streut( "Doom Chaingun, zweiter Schuss", ERA_DOOM, WP_MACHINEGUN, 0, 1, 0, 0, 0, 0 ); Streut( "  dritter", ERA_DOOM, WP_MACHINEGUN, 0, 2, 0, 811, 0, 0.33f );
	Streut( "Quake 2 Machinegun", ERA_Q2, WP_MACHINEGUN, 0, 0, 0, 300, 500, 0.5f ); Streut( "Quake 2 Chaingun", ERA_Q2, WP_ERA_SIDEARM, 0, 9, 0, 300, 500, 0.5f );
	Streut( "UT Enforcer", ERA_UT, WP_ERA_SIDEARM, 0, 9, 0, 82, 82, 0.5f ); Streut( "  quer", ERA_UT, WP_ERA_SIDEARM, 1, 0, 0, 164, 164, 0.5f ); Streut( "  quer, siebter", ERA_UT, WP_ERA_SIDEARM, 1, 9, 0, 1393, 1393, 0.5f );
	Streut( "UT zwei Enforcer", ERA_UT, WP_ERA_FIVE, 0, 0, 0, 307, 307, 0.5f ); Streut( "  quer", ERA_UT, WP_ERA_FIVE, 1, 9, 0, 1229, 1229, 0.5f ); Streut( "UT Minigun", ERA_UT, WP_MACHINEGUN, 0, 0, 0, 82, 82, 0.5f ); Streut( "  zweites Feuer", ERA_UT, WP_MACHINEGUN, 1, 0, 0, 389, 389, 0.5f );
	Streut( "Unreal AutoMag", ERA_U1, WP_ERA_SIDEARM, 0, 9, 0, 0, 0, 0 ); Streut( "Unreal Minigun", ERA_U1, WP_MACHINEGUN, 0, 0, 0, 41, 41, 0.5f ); Streut( "  zweites Feuer", ERA_U1, WP_MACHINEGUN, 1, 0, 0, 328, 328, 0.5f );
	Streut( "UT Gewehr", ERA_UT, WP_RAILGUN, 0, 0, 0, 0, 0, 0 ); Streut( "HL Armbrust", ERA_HL, WP_RAILGUN, 0, 0, 0, 0, 0, 0 );
	Streut( "UT2004 Assault Rifle", ERA_U4, WP_ERA_SIDEARM, 0, 0, 0, 164, 164, 0 ); Streut( "  sechster", ERA_U4, WP_ERA_SIDEARM, 0, 20, 0, 984, 984, 0 ); Streut( "UT2004 Minigun", ERA_U4, WP_MACHINEGUN, 0, 0, 0, 655, 655, 0 ); Streut( "  zweites Feuer", ERA_U4, WP_MACHINEGUN, 1, 0, 0, 246, 246, 0 );
	Streut( "Duke", ERA_DUKE, WP_MACHINEGUN, 0, 0, 0, 402, 256, 0.5f ); Streut( "Duke Pistole", ERA_DUKE, WP_ERA_SIDEARM, 0, 0, 0, 402, 256, 0.5f ); Streut( "Blood", ERA_BLOOD, WP_MACHINEGUN, 0, 0, 0, 600, 200, 0.33f );
	Streut( "HL MP5", ERA_HL, WP_MACHINEGUN, 0, 0, 0, 429, 429, 0.33f ); Streut( "HL Glock", ERA_HL, WP_ERA_SIDEARM, 0, 0, 0, 82, 82, 0.33f ); Streut( "HL .357", ERA_HL, WP_ERA_EXTRA, 0, 0, 0, 72, 72, 0.33f );
	Streut( "ET MP40 ruhig", ERA_ET, WP_MACHINEGUN, 0, 0, 0, 60, 60, 0.5f ); Streut( "  unruhig", ERA_ET, WP_MACHINEGUN, 0, 0, 255, 400, 400, 0.5f ); Streut( "ET Garand", ERA_ET, WP_SHOTGUN, 0, 0, 0, 250, 250, 0.5f ); Streut( "ET MG42", ERA_ET, WP_ERA_EXTRA, 0, 0, 255, 2500, 2500, 0.5f );
	clients[0].ps.groundEntityNum = ENTITYNUM_NONE; Streut( "ET MP40 im Sprung", ERA_ET, WP_MACHINEGUN, 0, 0, 0, 800, 800, 0.5f ); clients[0].ps.groundEntityNum = ENTITYNUM_WORLD;
	Streut( "EF2 Burst Rifle", ERA_EF, WP_MACHINEGUN, 0, 0, 0, 0, 426, 0.5f ); Streut( "EF2 Tetryon", ERA_EF, WP_ERA_SIDEARM, 0, 0, 0, 164, 164, 0.5f ); Streut( "EF2 Disruptor", ERA_EF, WP_ERA_FOUR, 0, 0, 0, 108, 108, 0.5f );
	Streut( "Quake 3 unveraendert", ERA_Q3, WP_MACHINEGUN, 0, 0, 0, 200, 200, 0 ); Streut( "Turok 2 wie Quake 3", ERA_TUROK, WP_MACHINEGUN, 0, 0, 0, 200, 200, 0 );

	// Salven: halten zählt weiter, loslassen und Waffenwechsel beginnen neu, UT2004 nach einer halben Sekunde
	clients[0].burst = 0; cmd->buttons = BUTTON_ATTACK; for ( int i = 0; i < 4; i++ ) { Schuss( ERA_DOOM, WP_MACHINEGUN, 0 ); Era_Aim( ich, vorher, 50 ); } Pruefe( "Halten zaehlt", clients[0].burst, 4, 0 );
	Schuss( ERA_DOOM, WP_ERA_SIDEARM, 0 ); Pruefe( "Waffenwechsel: genau", seite, 0, 0.01f ); cmd->buttons = 0; Era_Aim( ich, vorher, 50 ); Pruefe( "Loslassen", clients[0].burst, 0, 0 );
	Schuss( ERA_U4, WP_ERA_SIDEARM, 0 ); Era_Aim( ich, vorher, 50 ); Pruefe( "UT2004 loslassen reicht nicht", clients[0].burst, 1, 0 ); level.time += 501; Schuss( ERA_U4, WP_ERA_SIDEARM, 0 ); Pruefe( "  Pause", clients[0].burst, 1, 0 );

	// Enemy Territory: frisch gezogen unruhig, Stillhalten beruhigt, Drehen und Schießen nicht
	clients[0].ps.generic1 = ERA_ET; clients[0].ps.weapon = WP_MACHINEGUN; clients[0].aimWeapon = 0; Era_Aim( ich, vorher, 1 ); Pruefe( "ET frisch gezogen", clients[0].aimSpread, 255, 1 );
	for ( int i = 0; i < 40; i++ ) Era_Aim( ich, vorher, 10 ); Pruefe( "  nach 0,4 s", clients[0].aimSpread, 255 - 0.401f * 200 / 0.6f, 1 ); for ( int i = 0; i < 100; i++ ) Era_Aim( ich, vorher, 10 ); Pruefe( "  ganz ruhig", clients[0].aimSpread, 0, 0 );
	Schuss( ERA_ET, WP_ERA_SIDEARM, 0 ); Pruefe( "  ein Schuss Pistole", clients[0].aimSpread, 60, 0 ); clients[0].ps.weapon = WP_MACHINEGUN; clients[0].aimSpread = 0; vorher[YAW] = 5; for ( int i = 0; i < 20; i++ ) Era_Aim( ich, vorher, 10 ); Pruefe( "  schnell gedreht", clients[0].aimSpread, 0.2f * ( 800 - 200 / 0.6f ), 1 );

	// Ausgewogen: alles wie bisher
	bg_arsenal = 1; Streut( "Ausgewogen Doom", ERA_DOOM, WP_MACHINEGUN, 0, 0, 0, 200, 200, 0 ); Streut( "Ausgewogen HL", ERA_HL, WP_MACHINEGUN, 0, 0, 0, 200, 200, 0 );
	if ( !fehler ) puts( "ok    Streuung je Aera, Salven, Unruhe, Ausgewogen wie bisher" );
	return fehler != 0;
}
