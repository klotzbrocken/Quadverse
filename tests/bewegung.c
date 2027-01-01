// Prüft die Bewegungsarten aller Ären gegen die Spezifikation. Boden ist die Ebene z = steigung * x, hinter kante waagerecht.
#include "../game/code/qcommon/q_shared.h"
#include "../game/code/game/bg_public.h"
#include <assert.h>
#include <stdarg.h>

void QDECL Com_Error( int l, const char *f, ... ) { abort(); }
void QDECL Com_Printf( const char *f, ... ) {}
void trap_SnapVector( float *v ) { for ( int i = 0; i < 3; i++ ) v[i] = rint( v[i] ); }
static float steigung, kante = 1e9, leicht = 1;
static void Boden( trace_t *t, const vec3_t a, const vec3_t mi, const vec3_t ma, const vec3_t b, int p, int m ) {
	float s = b[0] > kante ? 0 : steigung, h = b[0] > kante ? steigung * kante : 0, n = 1 / sqrt( 1 + s * s ), ha = ( a[2] + mi[2] - h - s * a[0] ) * n, hb = ( b[2] + mi[2] - h - s * b[0] ) * n;
	memset( t, 0, sizeof( *t ) ); t->fraction = 1; t->entityNum = ENTITYNUM_NONE; VectorCopy( b, t->endpos );
	if ( hb < 0 ) { t->fraction = ha > hb ? Com_Clamp( 0, 1, ( ha - 0.125 ) / ( ha - hb ) ) : 0; for ( int i = 0; i < 3; i++ ) t->endpos[i] = a[i] + t->fraction * ( b[i] - a[i] ); t->plane.normal[0] = -s * n; t->plane.normal[2] = n; t->entityNum = ENTITYNUM_WORLD; }
}
// Ebene z = 0 und ab x = 100 eine Stufe, 20 hoch, deren Kante oben 10 tief steil angefast ist
static int leiter;	// die Stufe ist dann 160 hoch und ihre Vorderseite eine Leiter
static void Fase( trace_t *t, const vec3_t a, const vec3_t mi, const vec3_t ma, const vec3_t b, int p, int m ) {
	static float E[2][3][3] = { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } }, { { -1, 0, -100 }, { 0, 1, 20 }, { -0.928f, 0.371f, -0.928f * 100 + 0.371f * 10 } } };	// Normale x, z, Abstand
	E[1][1][2] = leiter ? 160 : 20; E[1][2][2] = -0.928f * 100 + 0.371f * ( leiter ? 160 : 10 );
	memset( t, 0, sizeof( *t ) ); t->fraction = 1; t->entityNum = ENTITYNUM_NONE;
	for ( int k = 0; k < 2; k++ ) {
		float rein = -1, raus = 1; int wo = 0, start = 1, ende = 1;
		for ( int i = 0; i < 3; i++ ) {
			const float *e = E[k][i]; float d = e[2] - e[0] * ( e[0] < 0 ? ma[0] : mi[0] ) - e[1] * mi[2], da = e[0] * a[0] + e[1] * a[2] - d, db = e[0] * b[0] + e[1] * b[2] - d;
			if ( da > 0 ) start = 0; if ( db > 0 ) ende = 0; if ( da > 0 && ( db >= 0.125f || db >= da ) ) { raus = -2; break; } if ( da <= 0 && db <= 0 ) continue;
			if ( da > db ) { float f = ( da - 0.125f ) / ( da - db ); if ( f < 0 ) f = 0; if ( f > rein ) { rein = f; wo = i; } } else { float f = ( da + 0.125f ) / ( da - db ); if ( f < raus ) raus = f; }
		}
		if ( raus == -2 ) continue; if ( start ) { t->startsolid = 1; if ( ende ) { t->allsolid = 1; t->fraction = 0; } continue; }
		if ( rein > -1 && rein < raus && rein < t->fraction ) { t->fraction = rein; t->plane.normal[0] = E[k][wo][0]; t->plane.normal[2] = E[k][wo][1]; t->entityNum = ENTITYNUM_WORLD; t->surfaceFlags = leiter && k && !wo ? SURF_LADDER : 0; }
	}
	for ( int i = 0; i < 3; i++ ) t->endpos[i] = a[i] + t->fraction * ( b[i] - a[i] );
}
static int stufe;	// größer 0: Welt mit der Stufe
static int Leer( const vec3_t p, int e ) { return 0; }
static playerState_t ps; static float weg;
static int knopf, nimm = WP_MACHINEGUN;
static int Schuss( void ) { int p = -1; for ( int i = 0; i < MAX_PS_EVENTS; i++ ) if ( ps.events[i] == EV_FIRE_WEAPON && ps.eventParms[i] > p ) p = ps.eventParms[i]; return p; }	// -1: keiner
static int Ware( const char *n ) { int i = 1; while ( strcmp( bg_itemlist[i].classname, n ) ) i++; return i; }
static void Neu( int era ) { memset( &ps, 0, sizeof( ps ) ); ps.generic1 = era; ps.stats[STAT_HEALTH] = 100; ps.origin[2] = 24.125; ps.weapon = WP_MACHINEGUN; ps.commandTime = 1; weg = 0; }
static void Lauf( int real, int ms, int schritt, int vor, int rechts, int hoch ) {
	int ende = ps.commandTime + ms;
	while ( ps.commandTime < ende ) {
		pmove_t pm; memset( &pm, 0, sizeof( pm ) ); vec3_t alt; VectorCopy( ps.origin, alt );
		const eraPhysics_t *e = BG_EraPhysics( ps.generic1, real ); ps.speed = e->speed; ps.gravity = e->gravity * leicht;
		pm.ps = &ps; pm.cmd.serverTime = ps.commandTime + schritt; pm.cmd.forwardmove = vor; pm.cmd.rightmove = rechts; pm.cmd.upmove = hoch; pm.cmd.weapon = nimm; pm.cmd.buttons = knopf;
		pm.trace = stufe ? Fase : Boden; pm.eraStep = stufe; pm.pointcontents = Leer; pm.tracemask = 1; pm.eraReal = real; pm.pmove_fixed = 1; pm.pmove_msec = schritt; Pmove( &pm );
		weg += hypot( ps.origin[0] - alt[0], ps.origin[1] - alt[1] );
	}
}
static float Tempo( void ) { return hypot( ps.velocity[0], ps.velocity[1] ); }
#define PRUEFE( name, ist, soll, tol ) do { float i_ = ist; int ok = fabs( i_ - ( soll ) ) <= ( tol ); printf( "%s %-34s %8.2f (soll %.2f +- %.2f)\n", ok ? "ok  " : "FEHL", name, i_, (float)( soll ), (float)( tol ) ); fehler += !ok; } while ( 0 )
int main( void ) {
	static const char *N[] = { "Doom", "Q1", "Q2", "Q3", "UT", "Duke", "UT2004", "Turok 2", "Hexen II", "ET", "Elite Force II", "Blood", "Half-Life", "Unreal", "Blood II", "AvP", "SiN", "Deus Ex" }; static const float T[2][ERA_COUNT] = { { 380, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320 }, { 583, 320, 300, 320, 320, 294, 317, 300, 384, 256, 195, 366, 270, 320, 300, 500, 234, 205 } }; int fehler = 0;
	for ( int real = 0; real < 2; real++ ) for ( int e = 0; e < ERA_COUNT; e++ ) {
		char b[64]; Neu( e ); Lauf( real, 2400, 8, 127, 0, 0 );
		Com_sprintf( b, sizeof( b ), "%s %s Lauftempo", N[e], real ? "echt" : "ausgewogen" ); PRUEFE( b, Tempo(), T[real][e], 2 );
		weg = 0; Lauf( real, 3000, 8, 0, 0, 0 ); Com_sprintf( b, sizeof( b ), "%s Ausrollweg", N[e] );
		if ( real ) PRUEFE( b, weg, ( (float[]){ 170, 68, 42, 45, 20, 43, 20, 40, 56, 32, 32, 66, 53, 20, 40, 71, 31, 31 } )[e], 8 );
		Neu( e ); float hoch = 0; for ( int i = 0; i < 100; i++ ) { Lauf( real, 8, 8, 0, 0, 127 ); if ( ps.origin[2] > hoch ) hoch = ps.origin[2]; }
		Com_sprintf( b, sizeof( b ), "%s Sprunghoehe", N[e] ); PRUEFE( b, hoch - 24.125, ( !real ? 45.6 : ( (float[]){ 45.6, 45.6, 45.6, 45.6, 44.5, 63.8, 43.9, 57.2, 45.6, 45.6, 42.8, 76.6, 44.9, 44.5, 45.6, 50.6, 44.6, 47.4 } )[e] ), 0.6 );
	}
	// ausgewogen: ein kleiner Sturz kostet die 10 aus Quake 3 (Wert 0), der vom Turm auf Facing Worlds das meiste
	for ( int f = 0; f < 2; f++ ) { int h = -1; Neu( ERA_Q3 ); ps.origin[2] += f ? 1250 : 480; ps.groundEntityNum = ENTITYNUM_NONE; Lauf( 0, 2500, 8, 0, 0, 0 ); for ( int i = 0; i < MAX_PS_EVENTS; i++ ) if ( ps.events[i] == EV_FALL_FAR ) h = ps.eventParms[i]; PRUEFE( f ? "Sturz vom Turm" : "kleiner Sturz", h, f ? 111 : 0, 2 ); }
	// aus dem Stand vor der Stufe, ohne Springen hinauf
	stufe = 26; for ( int real = 0; real < 2; real++ ) for ( int e = 0; e < ERA_COUNT; e++ ) { char b[64]; Neu( e ); ps.origin[0] = 84.5; Lauf( real, 800, 8, 127, 0, 0 ); Com_sprintf( b, sizeof( b ), "%s Stufe mit Fase", N[e] ); PRUEFE( b, ps.origin[2], 44.125, 0.5 ); }
	// Leiter: jede Ära klettert hinauf und steht oben, hält sich ohne Taste fest und klettert mit Blick nach unten wieder hinab
	leiter = 1; for ( int real = 0; real < 2; real++ ) for ( int e = 0; e < ERA_COUNT; e++ ) { char b[64]; Neu( e ); ps.origin[0] = 60; Lauf( real, 600, 8, 127, 0, 0 ); float z = ps.origin[2]; Lauf( real, 400, 8, 0, 0, 0 );
		Com_sprintf( b, sizeof( b ), "%s Leiter: festhalten", N[e] ); PRUEFE( b, z > 60 ? ps.origin[2] - z : -999, 0, 0.5 );
		ps.delta_angles[PITCH] = ANGLE2SHORT( 60 ); Lauf( real, 160, 8, 127, 0, 0 ); Com_sprintf( b, sizeof( b ), "%s Leiter: hinab", N[e] ); PRUEFE( b, ps.origin[2] - z, -29.3, 0.5 );
		ps.delta_angles[PITCH] = 0; Lauf( real, 1400, 8, 127, 0, 0 ); Com_sprintf( b, sizeof( b ), "%s Leiter: oben %s", N[e], real ? "echt" : "ausgewogen" ); PRUEFE( b, ps.groundEntityNum != ENTITYNUM_NONE ? ps.origin[2] : 0, 184.125, 0.25 ); }
	leiter = stufe = 0;
	Neu( 0 ); Lauf( 1, 3000, 8, 127, 127, 0 ); PRUEFE( "Doom Schraeglauf echt", Tempo(), 747, 2 );
	Neu( 0 ); Lauf( 0, 3000, 8, 127, 127, 0 ); PRUEFE( "Doom Schraeglauf ausgewogen", Tempo(), 380, 2 );
	float v[3]; int S[] = { 4, 8, 16 };
	for ( int i = 0; i < 3; i++ ) { Neu( 0 ); Lauf( 1, 1008, S[i], 127, 0, 0 ); Lauf( 1, 304, S[i], 0, 0, 0 ); v[i] = Tempo(); }
	PRUEFE( "Doom 4 gegen 8 ms", v[0] - v[1], 0, 1 ); PRUEFE( "Doom 16 gegen 8 ms", v[2] - v[1], 0, 1 );
	for ( int e = 1; e < 4; e++ ) {	// 0,3 bergauf bei rund 307: 92 Schwung nach oben
		char b[64]; Neu( e ); steigung = 0.3f; Lauf( 1, 1200, 8, 127, 0, 0 ); float vz = ps.velocity[2]; Lauf( 1, 8, 8, 127, 0, 127 ); steigung = 0;
		Com_sprintf( b, sizeof( b ), "%s Rampensprung echt", N[e] ); PRUEFE( b, ps.velocity[2], e == 3 ? 264 : 264 + vz, 3 ); PRUEFE( "  Schwung vorher", vz, 90, 8 );
	}
	// Aufprall nach dem Fall: Ereignis und Schaden wie im Original
	static const struct { int era, hoehe, schaden; } F[] = { { 0, 900, 0 }, { 1, 200, 0 }, { 1, 300, 5 }, { 2, 100, 0 }, { 2, 300, 9 }, { 4, 300, 0 }, { 4, 600, 25 }, { 5, 90, 0 }, { 5, 200, 10 }, { 6, 500, 0 }, { 6, 800, 21 }, { ERA_HEXEN, 800, 0 }, { ERA_ET, 220, 0 }, { ERA_ET, 270, 10 }, { ERA_ET, 400, 25 }, { ERA_ET, 440, 50 }, { ERA_EF, 230, 0 }, { ERA_EF, 270, 5 }, { ERA_EF, 420, 20 }, { ERA_EF, 600, 250 } };
	for ( int i = 0; i < ARRAY_LEN( F ); i++ ) { Neu( F[i].era ); ps.origin[2] += F[i].hoehe; ps.groundEntityNum = ENTITYNUM_NONE; Lauf( 1, 2500, 8, 0, 0, 0 );
		int d = 0; for ( int k = 0; k < MAX_PS_EVENTS; k++ ) if ( ps.events[k] == EV_FALL_MEDIUM || ps.events[k] == EV_FALL_FAR ) d = ps.eventParms[k];
		char b[64]; Com_sprintf( b, sizeof( b ), "%s Fallschaden aus %i", N[F[i].era], F[i].hoehe ); PRUEFE( b, d, F[i].schaden, 1 ); }
	bg_pureDoom = 2; Neu( 0 ); ps.delta_angles[PITCH] = 9000; Lauf( 1, 200, 8, 0, 0, 127 ); PRUEFE( "Strenges Doom ohne Sprung", ps.origin[2], 24.125, 0.2 ); PRUEFE( "Strenges Doom blickt geradeaus", ps.viewangles[PITCH], 0, 0 ); bg_pureDoom = 0;
	// Chaingun aus Quake 2 mit Originalwaffen: 4 Bilder zu 1, 5 zu 2, dann 3 Schuss. Angetippt läuft sie neun Bilder, danach steht sie. Voll gelaufen läuft sie aus
	bg_arsenal = 2; nimm = WP_ERA_SIDEARM; for ( int f = 0; f < 3; f++ ) { int cost, pool = BG_EraPool( nimm, ERA_Q2, &cost ); Neu( ERA_Q2 ); ps.weapon = nimm; ps.stats[STAT_WEAPONS] = 1 << nimm; ps.ammo[pool] = 200; knopf = BUTTON_ATTACK; Lauf( 1, f == 0 ? 1500 : f == 1 ? 50 : 2500, 2, 0, 0, 0 ); knopf = 0;
		if ( f ) Lauf( 1, 3000, 2, 0, 0, 0 ); PRUEFE( f == 0 ? "Q2 Chaingun laeuft an" : f == 1 ? "Q2 Chaingun angetippt" : "Q2 Chaingun laeuft aus", 200 - ps.ammo[pool], f == 0 ? 32 : f == 1 ? 9 : 80, 2 ); PRUEFE( "  steht danach", ps.stats[STAT_SPIN] > 0, f == 0, 0 ); }
	// Panzerfaust aus Enemy Territory: erst das Aufladen, der Schuss kommt vom Server
	nimm = WP_ROCKET_LAUNCHER; Neu( ERA_ET ); ps.weapon = nimm; ps.stats[STAT_WEAPONS] = 1 << nimm; ps.ammo[nimm] = 4; knopf = BUTTON_ATTACK; Lauf( 1, 100, 8, 0, 0, 0 ); PRUEFE( "Panzerfaust laedt erst auf", Schuss(), -1, 0 ); PRUEFE( "  und braucht 2,75 s", ps.weaponTime, 2650, 20 );
	knopf = 0; nimm = WP_MACHINEGUN; bg_arsenal = 0;
	// Quake 2: Nach der Landung 144 ms kein Sprung. Quake 3 darf sofort.
	for ( int e = 2; e < 4; e++ ) { Neu( e ); Lauf( 1, 8, 8, 0, 0, 127 ); while ( ps.groundEntityNum == ENTITYNUM_NONE ) Lauf( 1, 8, 8, 0, 0, 0 ); Lauf( 1, 48, 8, 0, 0, 127 );
		PRUEFE( e == 2 ? "Q2 Sprung direkt nach Landung" : "Q3 Sprung direkt nach Landung", ps.groundEntityNum == ENTITYNUM_NONE, e == 3, 0 ); }
	// Senkrecht aufkommen darf niemanden hochwerfen (hüpfte beim Start)
	for ( int e = 0; e < ERA_COUNT; e++ ) { float hoch = 0; for ( int h = 1; h < 24; h++ ) { Neu( e ); ps.origin[2] += h; ps.groundEntityNum = ENTITYNUM_NONE; for ( int i = 0; i < 60; i++ ) { Lauf( 1, 8, 8, 0, 0, 0 ); if ( ps.velocity[2] > hoch ) hoch = ps.velocity[2]; } }
		char b[64]; Com_sprintf( b, sizeof( b ), "%s kein Abprallen beim Spawn", N[e] ); PRUEFE( b, hoch, 0, 1 ); }
	// Unreal: zweimal tippen springt zur Seite, 1,5-faches Tempo; Landung bremst auf ein Zehntel
	Neu( 4 ); Lauf( 1, 48, 8, 0, 127, 0 ); Lauf( 1, 48, 8, 0, 0, 0 ); Lauf( 1, 48, 8, 0, 127, 0 ); PRUEFE( "UT Ausweichsprung Tempo", Tempo(), 480, 3 ); PRUEFE( "UT Ausweichsprung in der Luft", ps.groundEntityNum == ENTITYNUM_NONE, 1, 0 );
	while ( ps.groundEntityNum == ENTITYNUM_NONE ) Lauf( 1, 8, 8, 0, 0, 0 ); PRUEFE( "UT nach Ausweichsprung", Tempo(), 48, 10 );
	Neu( 4 ); Lauf( 1, 400, 8, 127, 0, 0 ); Lauf( 1, 48, 8, 127, 127, 0 ); Lauf( 1, 48, 8, 127, 0, 0 ); Lauf( 1, 48, 8, 127, 127, 0 ); PRUEFE( "UT Ausweichsprung im Lauf ist schneller", Tempo() > 520, 1, 0 );
	Neu( 4 ); Lauf( 1, 48, 8, 0, 127, 0 ); Lauf( 1, 400, 8, 0, 0, 0 ); Lauf( 1, 48, 8, 0, 127, 0 ); PRUEFE( "UT zu langsam getippt", ps.groundEntityNum != ENTITYNUM_NONE, 1, 0 );
	// UT2004: zweiter Sprung am Scheitel, aber nur einer; ein Ausweichsprung bremst auch hier
	{ float hoch = 0; int spruenge = 0, alt = 0; Neu( ERA_U4 ); for ( int i = 0; i < 200; i++ ) { Lauf( 1, 8, 8, 0, 0, i % 4 ? 127 : 0 ); if ( ps.origin[2] > hoch ) hoch = ps.origin[2]; if ( ps.velocity[2] > 100 && ps.velocity[2] > alt + 100 ) spruenge++; alt = ps.velocity[2]; if ( i > 5 && ps.groundEntityNum != ENTITYNUM_NONE ) break; }
		PRUEFE( "UT2004 Doppelsprung Hoehe", hoch - 24.125, 91, 5 ); PRUEFE( "UT2004 Spruenge bis zur Landung", spruenge, 2, 0 ); }
	Neu( ERA_U4 ); Lauf( 1, 48, 8, 0, 127, 0 ); Lauf( 1, 48, 8, 0, 0, 0 ); Lauf( 1, 48, 8, 0, 127, 0 ); PRUEFE( "UT2004 Ausweichsprung Tempo", Tempo(), 476, 3 );
	while ( ps.groundEntityNum == ENTITYNUM_NONE ) Lauf( 1, 8, 8, 0, 127, 0 ); PRUEFE( "UT2004 nach Ausweichsprung", Tempo(), 48, 12 );
	// Duke lenkt in der Luft wie am Boden
	Neu( ERA_DUKE ); Lauf( 1, 8, 8, 0, 0, 127 ); Lauf( 1, 480, 8, 127, 0, 0 ); PRUEFE( "Duke Lenken in der Luft", Tempo() * ( ps.groundEntityNum == ENTITYNUM_NONE ), 283, 8 );
	// Turok 2: seitlich schneller, schräg gedeckelt, volle Lenkung in der Luft, kurzer Tipp springt niedrig, Schwung vom Sprungfeld bleibt, kein Fallschaden
	Neu( ERA_TUROK ); Lauf( 1, 1500, 8, 0, 127, 0 ); PRUEFE( "Turok seitlich", Tempo(), 349, 2 ); Lauf( 1, 1500, 8, 127, 127, 0 ); PRUEFE( "Turok schraeg", Tempo(), 349, 2 );
	Neu( ERA_TUROK ); Lauf( 1, 200, 8, 127, 0, 0 ); PRUEFE( "Turok zieht an", Tempo(), 150, 8 ); Neu( ERA_TUROK ); Lauf( 1, 8, 8, 0, 0, 127 ); Lauf( 1, 480, 8, 127, 0, 127 ); PRUEFE( "Turok Lenken in der Luft", Tempo() * ( ps.groundEntityNum == ENTITYNUM_NONE ), 300, 3 );
	{ float hoch = 0; Neu( ERA_TUROK ); Lauf( 1, 8, 8, 0, 0, 127 ); for ( int i = 0; i < 60; i++ ) { Lauf( 1, 8, 8, 0, 0, 0 ); if ( ps.origin[2] > hoch ) hoch = ps.origin[2]; } PRUEFE( "Turok Tipp springt niedrig", hoch - 24.125, 18, 1.5 ); }
	Neu( ERA_TUROK ); ps.origin[2] += 400; ps.groundEntityNum = ENTITYNUM_NONE; ps.velocity[0] = 700; Lauf( 1, 200, 8, 0, 0, 0 ); Lauf( 1, 200, 8, 127, 0, 0 ); PRUEFE( "Turok behaelt fremden Schwung", Tempo(), 700, 2 );
	Lauf( 1, 2000, 8, 0, 0, 0 ); int sturz = 0; for ( int k = 0; k < MAX_PS_EVENTS; k++ ) sturz += ps.events[k] == EV_FALL_MEDIUM || ps.events[k] == EV_FALL_FAR; PRUEFE( "Turok kein Fallschaden", sturz, 0, 0 );
	// Enemy Territory: Die Lauftaste sprintet vier Sekunden, danach Lauftempo; zwischen zwei Sprüngen liegen 850 ms
	Neu( ERA_ET ); knopf = BUTTON_WALKING; Lauf( 1, 1500, 8, 64, 0, 0 ); PRUEFE( "ET Sprint", Tempo(), 352, 2 ); Lauf( 1, 4000, 8, 64, 0, 0 ); PRUEFE( "ET ausser Atem", Tempo(), 256, 2 );
	knopf = 0; Lauf( 1, 25000, 8, 127, 0, 0 ); knopf = BUTTON_WALKING; Lauf( 1, 1500, 8, 64, 0, 0 ); PRUEFE( "ET ausgeruht", Tempo(), 352, 2 ); Neu( ERA_ET ); Lauf( 0, 1500, 8, 64, 0, 0 ); PRUEFE( "ET ausgewogen: Taste geht", Tempo(), 161, 3 ); knopf = 0;
	{ int spruenge = 0, unten = 1; Neu( ERA_ET ); for ( int i = 0; i < 500; i++ ) { Lauf( 1, 8, 8, 0, 0, i % 2 ? 127 : 0 ); spruenge += unten && ps.groundEntityNum == ENTITYNUM_NONE; unten = ps.groundEntityNum != ENTITYNUM_NONE; } PRUEFE( "ET Spruenge in 4 s", spruenge, 5, 0 ); }
	// Niedrige Schwerkraft: Wer eine Rampe hinaufläuft und oben ankommt, bleibt am Boden. Springen geht weiterhin.
	leicht = 0.21f; steigung = 0.5f; kante = 200; Neu( 4 ); Lauf( 0, 1200, 8, 127, 0, 0 ); PRUEFE( "Leicht: Rampe hebt nicht ab", ps.origin[2], 124.125, 0.5 );
	Lauf( 0, 200, 8, 127, 0, 127 ); PRUEFE( "Leicht: Springen", ps.origin[2] > 160, 1, 0 ); leicht = 1; steigung = 0; kante = 1e9;
	// Haken: zieht jede Ära gleich schnell (bis auf ihre Lenkung in der Luft, Duke verliert 4 %), mit der Flagge halb so schnell, und das Feld für Sprint und Sprungpause bleibt dabei unberührt
	for ( int e = 0; e < ERA_COUNT; e++ ) for ( int f = 0; f < 2; f++ ) { char b[64]; Neu( e ); ps.origin[2] += 400; ps.groundEntityNum = ENTITYNUM_NONE; ps.pm_flags |= PMF_GRAPPLE_PULL; ps.powerups[PW_REDFLAG] = f; VectorSet( ps.grapplePoint, 2000, 0, 900 ); knopf = BUTTON_WALKING;
		Lauf( 1, 400, 8, 127, 0, 127 ); knopf = 0; Com_sprintf( b, sizeof( b ), "%s Haken%s", N[e], f ? " mit Flagge" : "" ); PRUEFE( b, VectorLength( ps.velocity ), f ? 400 : 800, 35 ); if ( e == ERA_ET ) PRUEFE( "  Ort des Hakens bleibt", ps.grapplePoint[0], 2000, 0 ); }
	{ int n = 0; for ( int e = 0; e < ERA_COUNT; e++ ) n += BG_EraPorter( e ); PRUEFE( "Aeren mit Translocator", n, 3, 0 ); }
	// Elite Force II: Der Phaser lädt sich nach, solange er nicht schießt
	bg_arsenal = 1; Neu( ERA_EF ); ps.weapon = nimm = WP_LIGHTNING; ps.stats[STAT_WEAPONS] = -1; ps.ammo[WP_LIGHTNING] = 20; Lauf( 1, 1000, 8, 0, 0, 0 ); PRUEFE( "EF Phaser laedt nach", ps.ammo[WP_LIGHTNING], 80, 3 ); Lauf( 1, 4000, 8, 0, 0, 0 ); PRUEFE( "EF Phaser voll", ps.ammo[WP_LIGHTNING], 200, 0 ); nimm = WP_MACHINEGUN;
	// Alle Waffen der Welt: Jede hat einen Vorrat, jedes Fundstück füllt etwas, das die Welt auch verschießen kann
	int waffen[ERA_COUNT] = { 9, 8, 11, 9, 13, 11, 12, 13, 14, 12, 14, 12, 14, 10, 14, 6, 12, 13 }, cost, luecken = 0;
	for ( int e = 0; e < ERA_COUNT; e++ ) {
		bg_arsenal = 0; int rail = e != ERA_DOOM && e != ERA_Q1 && e != ERA_DUKE && e != ERA_AVP; luecken += BG_EraWeapons( e ) != ( 0x12e | rail << WP_RAILGUN );
		luecken += BG_EraItemWeapon( WP_RAILGUN, e ) != ( rail ? WP_RAILGUN : WP_ROCKET_LAUNCHER ) || BG_EraItemGun( IT_WEAPON, WP_RAILGUN, e, 0 ) != BG_EraItemWeapon( WP_RAILGUN, e ) || BG_EraItemWeapon( WP_SHOTGUN, e ) != WP_SHOTGUN;	// keine Railgun in Doom, Quake 1, Duke und AvP
		bg_arsenal = 1; int n = 0, topf = 0;
		for ( int w = 1; w < WP_NUM_WEAPONS; w++ ) if ( BG_EraWeapons( e ) & ( 1 << w ) ) { n++; topf |= 1 << BG_EraPool( w, e, &cost ); luecken += cost < 1; }
		for ( int w = 2; w <= WP_BFG; w++ ) { int i = BG_EraItemWeapon( w, e ); if ( !( BG_EraWeapons( e ) & ( 1 << i ) ) || !( topf & ( 1 << BG_EraPool( i, e, &cost ) ) ) ) luecken++; }
		char b[64]; Com_sprintf( b, sizeof( b ), "%s Zahl der Waffen", N[e] ); PRUEFE( b, n, waffen[e], 0 );
	}
	PRUEFE( "Fundstuecke ohne Waffe", luecken, 0, 0 );
	// Multiverse: nie mehr Streifen als eingestellt, zu Beginn alle da und etwa gleich gross, und jeder Ort ist nach ZONE_TIME genau einen weiter
	{ int zuviel = 0, sprung = 0, klein = 100; for ( int n = 2; n <= 4; n++ ) { int breit[4] = { 0 };
	for ( int t = 0; t < 900000; t += 1000 ) for ( int x = 0; x <= 100; x++ ) { int b = BG_ZoneBand( x / 100.0f, t, n ); zuviel += b - BG_ZoneBand( 0, t, n ) >= n; sprung += BG_ZoneBand( x / 100.0f, t + ZONE_TIME, n ) != b + 1; if ( !t ) breit[b]++; }
	for ( int b = 0; b < n; b++ ) klein = MIN( klein, breit[b] * n ); }
	PRUEFE( "Multiverse: zu viele Aeren", zuviel, 0, 0 ); PRUEFE( "  Ort nicht einen weiter", sprung, 0, 0 ); PRUEFE( "  kleinster Teil in % vom gerechten", klein, 100, 8 ); }
	// Weapon Stay: Eine Waffe der Map gibt es nur, wenn man sie noch nicht hat. Fallengelassene gibt es immer. In Doom ist die Railgun der Raketenwerfer
	{ entityState_t es; memset( &es, 0, sizeof( es ) ); bg_arsenal = 0; Neu( ERA_DOOM ); es.modelindex = BG_FindItemForWeapon( WP_RAILGUN ) - bg_itemlist; ps.stats[STAT_WEAPONS] = 1 << WP_MACHINEGUN; bg_weaponStay = 1;
	PRUEFE( "Weapon Stay: fehlt noch", BG_CanItemBeGrabbed( 0, &es, &ps ), 1, 0 ); ps.stats[STAT_WEAPONS] |= 1 << WP_ROCKET_LAUNCHER; PRUEFE( "  schon da", BG_CanItemBeGrabbed( 0, &es, &ps ), 0, 0 );
	es.modelindex2 = 1; PRUEFE( "  fallengelassen", BG_CanItemBeGrabbed( 0, &es, &ps ), 1, 0 ); es.modelindex2 = 0; bg_weaponStay = 0; PRUEFE( "  ausgeschaltet", BG_CanItemBeGrabbed( 0, &es, &ps ), 1, 0 ); bg_arsenal = 1; }
	Neu( 0 ); ps.weapon = WP_BFG; ps.ammo[WP_PLASMAGUN] = 85; PRUEFE( "Doom BFG aus 85 Zellen", BG_EraShots( &ps, WP_BFG ), 2, 0 );
	// Hexen II: Der Purifier braucht blaues und grünes Mana, das knappere zählt
	Neu( ERA_HEXEN ); ps.weapon = WP_MACHINEGUN; ps.ammo[WP_PLASMAGUN] = 50; ps.ammo[WP_SHOTGUN] = 7; PRUEFE( "Hexen II Purifier: knapperes Mana", BG_EraShots( &ps, WP_MACHINEGUN ), 7, 0 );
	// Regel "Original": Start wie im Spiel, jede Waffe ist zu finden, hat Schaden, Takt und einen Vorrat, der sich nachfuellen laesst
	bg_arsenal = ORIGINAL;
	{ int start[ERA_COUNT] = { 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM, 1 << WP_GAUNTLET | 1 << WP_ERA_SHOTGUN, 1 << WP_GAUNTLET, 1 << WP_GAUNTLET | 1 << WP_MACHINEGUN, 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM, 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM, 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM, 1 << WP_GAUNTLET, 1 << WP_GAUNTLET | 1 << WP_ERA_FIVE, 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM | 1 << WP_MACHINEGUN | 1 << WP_GRENADE_LAUNCHER, 1 << WP_GAUNTLET | 1 << WP_LIGHTNING, 1 << WP_GAUNTLET, 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM, 1 << WP_GAUNTLET, 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM, 1 << WP_GAUNTLET | 1 << WP_MACHINEGUN, 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM, 1 << WP_GAUNTLET | 1 << WP_ERA_SIDEARM };
	for ( int e = 0; e < ERA_COUNT; e++ ) {
		char b[64]; int da = BG_EraStart( e ), schlecht = 0;
		Com_sprintf( b, sizeof( b ), "%s Original: Start", N[e] ); PRUEFE( b, da, start[e], 0 );
		for ( int w = 1; w <= WP_BFG; w++ ) { int g = BG_EraItemGun( IT_WEAPON, w, e, 0 ), k = BG_EraItemGun( IT_AMMO, w, e, 0 ); da |= 1 << g; if ( k ) da |= 1 << k; schlecht += !( BG_EraWeapons( e ) & ( 1 << g ) ) || BG_EraItemGun( IT_AMMO, w, e, -1 ); }
		Com_sprintf( b, sizeof( b ), "%s Original: alles zu finden", N[e] ); PRUEFE( b, da & ~1, BG_EraWeapons( e ), 0 );
		for ( int w = 1; w < WP_NUM_WEAPONS; w++ ) if ( BG_EraWeapons( e ) & ( 1 << w ) ) { const eraOrig_t *o = BG_EraOrig( w, e ); int pool = BG_EraPool( w, e, &cost );
			schlecht += ( e != ERA_Q3 && !( e == ERA_DUKE && w == WP_ERA_FOUR ) && ( !o->min || o->step < 1 || o->max < o->min || ( o->max - o->min ) % o->step || !o->time || o->time != BG_EraFireTime( w, e, 0 ) ) ) || ( o->limit && ( BG_EraMaxAmmo( pool, e ) < cost || !( o->give | o->start ) ) ); }
		Com_sprintf( b, sizeof( b ), "%s Original: Luecken in der Tabelle", N[e] ); PRUEFE( b, schlecht, 0, 0 );
	} }
	bg_arsenal = 0; bg_eraHealth = 1;	// auch ohne Original-Waffen
	// Rüstung und Heilung: erst aufheben, dann ein Treffer. Zahlen aus den Quelltexten und Skripten der Spiele
	{ int art, shard = Ware( "item_armor_shard" ), mitte = Ware( "item_armor_combat" ), voll = Ware( "item_armor_body" ), heil = Ware( "item_health" ), gross = Ware( "item_health_mega" ), klein = Ware( "item_health_small" );
	#define NIMM( item, tier ) ( t = BG_EraPickArmor( &ps, item, tier, &art ), t < 0 ? -1 : ( ps.stats[STAT_ARMOR_KIND] = art, ps.stats[STAT_ARMOR] = t ) )
	#define FRISCH( e ) ( Neu( e ), ps.stats[STAT_MAX_HEALTH] = 100 )
	#define TREFFER( name, d, energie, ab, rest ) do { PRUEFE( name, BG_EraAbsorb( &ps, d, energie, 0 ), ab, 0 ); PRUEFE( "  Rest", ps.stats[STAT_ARMOR], rest, 0 ); } while ( 0 )
	int t;
	FRISCH( ERA_DOOM ); PRUEFE( "Doom gruene Ruestung", NIMM( mitte, 0 ), 100, 0 ); PRUEFE( "  zweite bleibt liegen", NIMM( mitte, 0 ), -1, 0 ); TREFFER( "  haelt ein Drittel", 60, 0, 20, 80 ); PRUEFE( "  Bonus", NIMM( shard, 0 ), 81, 0 ); PRUEFE( "  blaue", NIMM( voll, 0 ), 200, 0 ); TREFFER( "  haelt die Haelfte", 60, 0, 30, 170 );
	FRISCH( ERA_Q1 ); NIMM( mitte, TIER_LIGHT ); TREFFER( "Quake gruen 30 %", 50, 0, 15, 85 ); PRUEFE( "  gelb", NIMM( mitte, 0 ), 150, 0 ); PRUEFE( "  gruen danach nicht", NIMM( mitte, TIER_LIGHT ), -1, 0 ); PRUEFE( "  rot", NIMM( voll, 0 ), 200, 0 ); TREFFER( "  rot 80 %", 100, 0, 80, 120 ); ps.stats[STAT_ARMOR] = 10; TREFFER( "  der Rest reicht nicht", 100, 0, 10, 0 ); PRUEFE( "  weg", ps.stats[STAT_ARMOR_KIND], 0, 0 );
	FRISCH( ERA_Q2 ); NIMM( mitte, TIER_LIGHT ); PRUEFE( "Quake 2 Jacke, dann Combat", NIMM( mitte, 0 ), 62, 0 ); TREFFER( "  Kugeln 60 %", 50, 0, 30, 32 ); TREFFER( "  Strahlen 30 %", 50, 1, 15, 17 ); PRUEFE( "  Body", NIMM( voll, 0 ), 112, 0 ); PRUEFE( "  zweite Jacke zaehlt weniger", NIMM( mitte, TIER_LIGHT ), 121, 0 );
	FRISCH( ERA_UT ); NIMM( mitte, 0 ); PRUEFE( "UT Beinschutz und Panzer", NIMM( voll, 0 ), 150, 0 ); TREFFER( "  75 %, vom Rest die Haelfte", 100, 0, 87, 63 ); PRUEFE( "  Guertel", NIMM( voll, TIER_BELT ), 150, 0 ); TREFFER( "  haelt alles", 100, 0, 100, 50 );
	FRISCH( ERA_U4 ); NIMM( voll, 0 ); PRUEFE( "UT2004 100 und 50", NIMM( mitte, 0 ), 150, 0 ); TREFFER( "  ueber 100 haelt alles, dann 75 %", 90, 0, 80, 70 ); PRUEFE( "  50 zaehlt nur einmal", NIMM( mitte, 0 ), -1, 0 );
	FRISCH( ERA_HEXEN ); NIMM( shard, 0 ); NIMM( mitte, 0 ); PRUEFE( "Hexen II drei Teile", NIMM( voll, 0 ), 60, 0 ); PRUEFE( "  dasselbe Teil", NIMM( voll, 0 ), -1, 0 ); TREFFER( "  zusammen 50 %", 40, 0, 20, 40 );
	FRISCH( ERA_DUKE ); PRUEFE( "Duke Weste", NIMM( mitte, 0 ), 100, 0 ); TREFFER( "  mindestens 20 %", 50, 0, 10, 90 );
	FRISCH( ERA_EF ); PRUEFE( "Elite Force Schild", NIMM( voll, 0 ), 100, 0 ); TREFFER( "  ein Fuenftel, verliert alles", 50, 0, 10, 50 );
	FRISCH( ERA_DOOM ); PRUEFE( "Doom Stimpack", BG_EraHeal( &ps, klein, 0 ), 101, 0 ); PRUEFE( "  voll: normale Heilung nicht", BG_EraHeal( &ps, heil, 0 ), 100, 0 ); PRUEFE( "  Kugel", BG_EraHeal( &ps, gross, 0 ), 200, 0 ); PRUEFE( "  schwindet nicht", BG_EraFades( ERA_DOOM ), 0, 0 ); ps.stats[STAT_HEALTH] = 200; PRUEFE( "Quake Mega bis 250", ( ps.generic1 = ERA_Q1, BG_EraHeal( &ps, gross, 0 ) ), 250, 0 );
	{ int e, i, d, faul = 0; for ( e = 0; e < ERA_COUNT; e++ ) if ( BG_EraItems( e ) ) for ( i = 0; i < 40000; i++ ) { if ( i % 50 == 0 ) { FRISCH( e ); } if ( i % 3 == 0 ) { int was[3] = { shard, mitte, voll }; NIMM( was[rand() % 3], rand() % TIER_COUNT ); } else { int vor = ps.stats[STAT_ARMOR]; d = 1 + rand() % 150; t = BG_EraAbsorb( &ps, d, rand() & 1, rand() ); faul += t < 0 || t > d || ps.stats[STAT_ARMOR] > vor; } faul += ps.stats[STAT_ARMOR] < 0 || ps.stats[STAT_ARMOR] > 250 || ( !ps.stats[STAT_ARMOR] != !ps.stats[STAT_ARMOR_KIND] ); }
	PRUEFE( "Ruestung: 320000 Zufallsschritte ohne Unsinn", faul, 0, 0 ); }
	for ( bg_arsenal = 0; bg_arsenal < 3; bg_arsenal++ ) { bg_eraHealth = 0; PRUEFE( "Ausgewogen: Regeln von Quake 3", BG_EraItems( ERA_DOOM ), 0, 0 ); bg_eraHealth = 1; PRUEFE( "  Original mit jeder Waffenregel", BG_EraItems( ERA_DOOM ), 1, 0 ); } PRUEFE( "Original: Quake 3, Turok 2 und ET ohne eigene", BG_EraItems( ERA_Q3 ) || BG_EraItems( ERA_TUROK ) || BG_EraItems( ERA_ET ), 0, 0 ); }
	bg_arsenal = 1;
	// Zweitfeuer aus Unreal: nur mit allen Waffen, nur in den beiden Welten. Laden, loslassen, ein Schuss. Durchs Zielfernrohr fällt keiner.
	#define DRUECKE( ms, b ) do { knopf = b; Lauf( 1, ms, 8, 0, 0, 0 ); knopf = 0; } while ( 0 )
	#define WAFFE( e, w, t, n ) do { Neu( e ); ps.weapon = nimm = w; ps.stats[STAT_WEAPONS] = -1; ps.ammo[t] = n; } while ( 0 )
	WAFFE( ERA_UT, WP_ROCKET_LAUNCHER, WP_ROCKET_LAUNCHER, 10 ); DRUECKE( 1600, BUTTON_ALT ); PRUEFE( "UT Raketen geladen", ps.stats[STAT_LOAD], 3, 0 ); PRUEFE( "  noch nicht geschossen", Schuss(), -1, 0 );
	DRUECKE( 700, 0 ); PRUEFE( "  losgelassen: alle auf einmal", Schuss(), 4, 0 ); PRUEFE( "  einmal bezahlt", ps.ammo[WP_ROCKET_LAUNCHER], 7, 0 ); PRUEFE( "  leer", ps.stats[STAT_LOAD], 0, 0 );
	WAFFE( ERA_U4, WP_ROCKET_LAUNCHER, WP_ROCKET_LAUNCHER, 2 ); DRUECKE( 2200, BUTTON_ALT ); PRUEFE( "UT2004 laedt nur, was da ist", Schuss(), 3, 0 ); PRUEFE( "  Vorrat", ps.ammo[WP_ROCKET_LAUNCHER], 0, 0 );
	WAFFE( ERA_UT, WP_RAILGUN, WP_RAILGUN, 5 ); DRUECKE( 400, BUTTON_ALT ); PRUEFE( "Zielfernrohr schiesst nicht", Schuss(), -1, 0 ); PRUEFE( "  haelt", !!( ps.eFlags & EF_ALTFIRE ), 1, 0 );
	DRUECKE( 48, BUTTON_ALT | BUTTON_ATTACK ); PRUEFE( "  schiesst mit dem ersten Feuer", Schuss(), 0, 0 ); PRUEFE( "  haelt dabei", !!( ps.eFlags & EF_ALTFIRE ), 1, 0 );
	WAFFE( ERA_ET, WP_RAILGUN, WP_RAILGUN, 5 ); DRUECKE( 400, BUTTON_ALT ); PRUEFE( "ET Zielfernrohr", !!( ps.eFlags & EF_ALTFIRE ), 1, 0 );
	{ int anders = 0; for ( int e = 0; e < ERA_COUNT; e++ ) for ( int w = 1; w < WP_NUM_WEAPONS; w++ ) { bg_arsenal = 1; int voll = !!BG_EraAlt( w, e ); bg_arsenal = ORIGINAL; anders += voll != !!BG_EraAlt( w, e ) && !( e == ERA_HL && w == WP_PLASMAGUN ); } bg_arsenal = 1; PRUEFE( "Original: dasselbe Zweitfeuer wie mit allen Waffen", anders, 0, 0 ); }
	WAFFE( ERA_Q2, WP_ROCKET_LAUNCHER, WP_ROCKET_LAUNCHER, 5 ); DRUECKE( 900, BUTTON_ALT ); PRUEFE( "Quake 2 hat kein Zweitfeuer", Schuss(), -1, 0 );
	bg_arsenal = 0; WAFFE( ERA_UT, WP_SHOTGUN, WP_SHOTGUN, 5 ); DRUECKE( 900, BUTTON_ALT ); PRUEFE( "Fuenf Waffen: kein Zweitfeuer", Schuss(), -1, 0 );
	// Bomben: Der Stolperdraht braucht eine Wand, das Zünden keine Ladung. Geschrumpfte sind niedrig und schießen nicht
	bg_arsenal = 1;
	WAFFE( ERA_HL, WP_ERA_FIVE, WP_GRENADE_LAUNCHER, 5 ); DRUECKE( 200, BUTTON_ATTACK ); PRUEFE( "Tripmine ohne Wand", Schuss(), -1, 0 );
	leiter = 1; stufe = 26; WAFFE( ERA_HL, WP_ERA_FIVE, WP_GRENADE_LAUNCHER, 5 ); ps.origin[0] = 60; DRUECKE( 200, BUTTON_ATTACK ); PRUEFE( "  an der Wand", Schuss(), 0, 0 ); leiter = stufe = 0;
	for ( bg_arsenal = 1; bg_arsenal <= ORIGINAL; bg_arsenal++ ) {
		int kosten, vorrat = BG_EraPool( WP_ERA_FIVE, ERA_BLOOD, &kosten );
		WAFFE( ERA_BLOOD, WP_ERA_FIVE, vorrat, 0 ); DRUECKE( 200, BUTTON_ATTACK ); PRUEFE( "Remote TNT leer", Schuss(), -1, 0 );
		WAFFE( ERA_BLOOD, WP_ERA_FIVE, vorrat, 0 ); ps.stats[STAT_BOMB] = 2; DRUECKE( 200, BUTTON_ATTACK ); PRUEFE( "  zuendet auch ohne Vorrat", Schuss(), DETONATE, 0 ); PRUEFE( "  kostenlos", ps.ammo[vorrat], 0, 0 );
		WAFFE( ERA_BLOOD, WP_ERA_FIVE, vorrat, 3 ); ps.stats[STAT_BOMB] = 2; DRUECKE( 200, BUTTON_ALT ); PRUEFE( "  zweites Feuer wirft weiter", Schuss(), 1, 0 ); PRUEFE( "  und kostet", ps.ammo[vorrat], 2, 0 );
	}
	bg_arsenal = 1;
	WAFFE( ERA_DUKE, WP_SHOTGUN, WP_SHOTGUN, 5 ); ps.powerups[PW_SHRUNK] = 1 << 30; DRUECKE( 200, BUTTON_ATTACK ); PRUEFE( "Geschrumpft: kein Schuss", Schuss(), -1, 0 ); PRUEFE( "  Augenhoehe", ps.viewheight, -8, 0 );
	Lauf( 1, 2400, 8, 127, 0, 0 ); PRUEFE( "  laeuft (halb macht g_active.c)", Tempo(), BG_EraPhysics( ERA_DUKE, 1 )->speed, 2 );
	bg_arsenal = 0;
	// Greifweite: auf einer vergrößerten Map ("reach" 28) reicht sie nach oben 28 und zur Seite 14 weiter, sonst wie immer
	{
		entityState_t it; memset( &it, 0, sizeof( it ) );
		VectorSet( ps.origin, 0, 0, 0 );
		for ( int r = 0; r <= 28; r += 28 ) {
			it.origin2[2] = r;
			VectorSet( it.pos.trBase, 0, 0, 36 + r ); PRUEFE( r ? "Item oben, grosse Map" : "Item oben", BG_PlayerTouchesItem( &ps, &it, 0 ), 1, 0 );
			it.pos.trBase[2]++; PRUEFE( "  eins zu hoch", BG_PlayerTouchesItem( &ps, &it, 0 ), 0, 0 );
			VectorSet( it.pos.trBase, 0, 36 + r / 2, 0 ); PRUEFE( "  daneben", BG_PlayerTouchesItem( &ps, &it, 0 ), 1, 0 );
			it.pos.trBase[1]++; PRUEFE( "  eins zu weit", BG_PlayerTouchesItem( &ps, &it, 0 ), 0, 0 );
		}
	}
	// Waffenwechsel: ausgewogen 450 ms, echt je nach Spiel
	for ( int real = 0; real < 2; real++ ) for ( int e = 0; e < ERA_COUNT; e++ ) {
		WAFFE( e, WP_MACHINEGUN, WP_SHOTGUN, 5 ); nimm = WP_SHOTGUN; int t = 0; do { Lauf( real, 8, 8, 0, 0, 0 ); t += 8; } while ( t < 2000 && !( ps.weapon == WP_SHOTGUN && ps.weaponstate == WEAPON_READY ) );
		char b[64]; Com_sprintf( b, sizeof( b ), "%s Waffenwechsel %s", N[e], real ? "echt" : "ausgewogen" ); PRUEFE( b, t, real ? ( (float[]){ 914, 0, 900, 450, 450, 700, 660, 1000, 500, 500, 500, 450, 750, 500, 560, 500, 500, 500 } )[e] : 450, 30 );
	}
	return fehler;
}
