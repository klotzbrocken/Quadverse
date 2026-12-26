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
static void Fase( trace_t *t, const vec3_t a, const vec3_t mi, const vec3_t ma, const vec3_t b, int p, int m ) {
	static const float E[2][3][3] = { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } }, { { -1, 0, -100 }, { 0, 1, 20 }, { -0.928f, 0.371f, -0.928f * 100 + 0.371f * 10 } } };	// Normale x, z, Abstand
	memset( t, 0, sizeof( *t ) ); t->fraction = 1; t->entityNum = ENTITYNUM_NONE;
	for ( int k = 0; k < 2; k++ ) {
		float rein = -1, raus = 1; int wo = 0, start = 1, ende = 1;
		for ( int i = 0; i < 3; i++ ) {
			const float *e = E[k][i]; float d = e[2] - e[0] * ( e[0] < 0 ? ma[0] : mi[0] ) - e[1] * mi[2], da = e[0] * a[0] + e[1] * a[2] - d, db = e[0] * b[0] + e[1] * b[2] - d;
			if ( da > 0 ) start = 0; if ( db > 0 ) ende = 0; if ( da > 0 && ( db >= 0.125f || db >= da ) ) { raus = -2; break; } if ( da <= 0 && db <= 0 ) continue;
			if ( da > db ) { float f = ( da - 0.125f ) / ( da - db ); if ( f < 0 ) f = 0; if ( f > rein ) { rein = f; wo = i; } } else { float f = ( da + 0.125f ) / ( da - db ); if ( f < raus ) raus = f; }
		}
		if ( raus == -2 ) continue; if ( start ) { t->startsolid = 1; if ( ende ) { t->allsolid = 1; t->fraction = 0; } continue; }
		if ( rein > -1 && rein < raus && rein < t->fraction ) { t->fraction = rein; t->plane.normal[0] = E[k][wo][0]; t->plane.normal[2] = E[k][wo][1]; t->entityNum = ENTITYNUM_WORLD; }
	}
	for ( int i = 0; i < 3; i++ ) t->endpos[i] = a[i] + t->fraction * ( b[i] - a[i] );
}
static int stufe;	// größer 0: Welt mit der Stufe
static int Leer( const vec3_t p, int e ) { return 0; }
static playerState_t ps; static float weg;
static int knopf, nimm = WP_MACHINEGUN;
static int Schuss( void ) { int p = -1; for ( int i = 0; i < MAX_PS_EVENTS; i++ ) if ( ps.events[i] == EV_FIRE_WEAPON && ps.eventParms[i] > p ) p = ps.eventParms[i]; return p; }	// -1: keiner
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
	static const char *N[] = { "Doom", "Q1", "Q2", "Q3", "UT", "Duke", "UT2004" }; static const float T[2][ERA_COUNT] = { { 380, 320, 320, 320, 320, 320, 320 }, { 583, 320, 300, 320, 320, 294, 317 } }; int fehler = 0;
	for ( int real = 0; real < 2; real++ ) for ( int e = 0; e < ERA_COUNT; e++ ) {
		char b[64]; Neu( e ); Lauf( real, 2400, 8, 127, 0, 0 );
		Com_sprintf( b, sizeof( b ), "%s %s Lauftempo", N[e], real ? "echt" : "ausgewogen" ); PRUEFE( b, Tempo(), T[real][e], 2 );
		weg = 0; Lauf( real, 3000, 8, 0, 0, 0 ); Com_sprintf( b, sizeof( b ), "%s Ausrollweg", N[e] );
		if ( real ) PRUEFE( b, weg, ( (float[]){ 170, 68, 42, 45, 20, 43, 20 } )[e], 8 );
		Neu( e ); float hoch = 0; for ( int i = 0; i < 100; i++ ) { Lauf( real, 8, 8, 0, 0, 127 ); if ( ps.origin[2] > hoch ) hoch = ps.origin[2]; }
		Com_sprintf( b, sizeof( b ), "%s Sprunghoehe", N[e] ); PRUEFE( b, hoch - 24.125, ( !real ? 45.6 : ( (float[]){ 45.6, 45.6, 45.6, 45.6, 44.5, 63.8, 43.9 } )[e] ), 0.6 );
	}
	// aus dem Stand vor der Stufe, ohne Springen hinauf
	stufe = 26; for ( int real = 0; real < 2; real++ ) for ( int e = 0; e < ERA_COUNT; e++ ) { char b[64]; Neu( e ); ps.origin[0] = 84.5; Lauf( real, 800, 8, 127, 0, 0 ); Com_sprintf( b, sizeof( b ), "%s Stufe mit Fase", N[e] ); PRUEFE( b, ps.origin[2], 44.125, 0.5 ); }
	stufe = 0;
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
	static const struct { int era, hoehe, schaden; } F[] = { { 0, 900, 0 }, { 1, 200, 0 }, { 1, 300, 5 }, { 2, 100, 0 }, { 2, 300, 9 }, { 4, 300, 0 }, { 4, 600, 25 }, { 5, 90, 0 }, { 5, 200, 10 }, { 6, 500, 0 }, { 6, 800, 21 } };
	for ( int i = 0; i < ARRAY_LEN( F ); i++ ) { Neu( F[i].era ); ps.origin[2] += F[i].hoehe; ps.groundEntityNum = ENTITYNUM_NONE; Lauf( 1, 2500, 8, 0, 0, 0 );
		int d = 0; for ( int k = 0; k < MAX_PS_EVENTS; k++ ) if ( ps.events[k] == EV_FALL_MEDIUM || ps.events[k] == EV_FALL_FAR ) d = ps.eventParms[k];
		char b[64]; Com_sprintf( b, sizeof( b ), "%s Fallschaden aus %i", N[F[i].era], F[i].hoehe ); PRUEFE( b, d, F[i].schaden, 1 ); }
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
	// Niedrige Schwerkraft: Wer eine Rampe hinaufläuft und oben ankommt, bleibt am Boden. Springen geht weiterhin.
	leicht = 0.21f; steigung = 0.5f; kante = 200; Neu( 4 ); Lauf( 0, 1200, 8, 127, 0, 0 ); PRUEFE( "Leicht: Rampe hebt nicht ab", ps.origin[2], 124.125, 0.5 );
	Lauf( 0, 200, 8, 127, 0, 127 ); PRUEFE( "Leicht: Springen", ps.origin[2] > 160, 1, 0 ); leicht = 1; steigung = 0; kante = 1e9;
	// Alle Waffen der Welt: Jede hat einen Vorrat, jedes Fundstück füllt etwas, das die Welt auch verschießen kann
	int waffen[ERA_COUNT] = { 9, 8, 11, 9, 11, 8, 10 }, cost, luecken = 0;
	for ( int e = 0; e < ERA_COUNT; e++ ) {
		bg_arsenal = 0; if ( BG_EraWeapons( e ) != 0x12e && BG_EraWeapons( e ) != BG_EraWeapons( 0 ) ) luecken++;
		bg_arsenal = 1; int n = 0, topf = 0;
		for ( int w = 1; w < WP_NUM_WEAPONS; w++ ) if ( BG_EraWeapons( e ) & ( 1 << w ) ) { n++; topf |= 1 << BG_EraPool( w, e, &cost ); luecken += cost < 1; }
		for ( int w = 2; w <= WP_BFG; w++ ) { int i = BG_EraItemWeapon( w, e ); if ( !( BG_EraWeapons( e ) & ( 1 << i ) ) || !( topf & ( 1 << BG_EraPool( i, e, &cost ) ) ) ) luecken++; }
		char b[64]; Com_sprintf( b, sizeof( b ), "%s Zahl der Waffen", N[e] ); PRUEFE( b, n, waffen[e], 0 );
	}
	PRUEFE( "Fundstuecke ohne Waffe", luecken, 0, 0 );
	Neu( 0 ); ps.weapon = WP_BFG; ps.ammo[WP_PLASMAGUN] = 85; PRUEFE( "Doom BFG aus 85 Zellen", BG_EraShots( &ps, WP_BFG ), 2, 0 );
	// Zweitfeuer aus Unreal: nur mit allen Waffen, nur in den beiden Welten. Laden, loslassen, ein Schuss. Durchs Zielfernrohr fällt keiner.
	#define DRUECKE( ms, b ) do { knopf = b; Lauf( 1, ms, 8, 0, 0, 0 ); knopf = 0; } while ( 0 )
	#define WAFFE( e, w, t, n ) do { Neu( e ); ps.weapon = nimm = w; ps.stats[STAT_WEAPONS] = -1; ps.ammo[t] = n; } while ( 0 )
	WAFFE( ERA_UT, WP_ROCKET_LAUNCHER, WP_ROCKET_LAUNCHER, 10 ); DRUECKE( 1600, BUTTON_ALT ); PRUEFE( "UT Raketen geladen", ps.stats[STAT_LOAD], 3, 0 ); PRUEFE( "  noch nicht geschossen", Schuss(), -1, 0 );
	DRUECKE( 700, 0 ); PRUEFE( "  losgelassen: alle auf einmal", Schuss(), 4, 0 ); PRUEFE( "  einmal bezahlt", ps.ammo[WP_ROCKET_LAUNCHER], 7, 0 ); PRUEFE( "  leer", ps.stats[STAT_LOAD], 0, 0 );
	WAFFE( ERA_U4, WP_ROCKET_LAUNCHER, WP_ROCKET_LAUNCHER, 2 ); DRUECKE( 2200, BUTTON_ALT ); PRUEFE( "UT2004 laedt nur, was da ist", Schuss(), 3, 0 ); PRUEFE( "  Vorrat", ps.ammo[WP_ROCKET_LAUNCHER], 0, 0 );
	WAFFE( ERA_UT, WP_RAILGUN, WP_RAILGUN, 5 ); DRUECKE( 400, BUTTON_ALT ); PRUEFE( "Zielfernrohr schiesst nicht", Schuss(), -1, 0 ); PRUEFE( "  haelt", !!( ps.eFlags & EF_ALTFIRE ), 1, 0 );
	DRUECKE( 48, BUTTON_ALT | BUTTON_ATTACK ); PRUEFE( "  schiesst mit dem ersten Feuer", Schuss(), 0, 0 ); PRUEFE( "  haelt dabei", !!( ps.eFlags & EF_ALTFIRE ), 1, 0 );
	WAFFE( ERA_Q2, WP_ROCKET_LAUNCHER, WP_ROCKET_LAUNCHER, 5 ); DRUECKE( 900, BUTTON_ALT ); PRUEFE( "Quake 2 hat kein Zweitfeuer", Schuss(), -1, 0 );
	bg_arsenal = 0; WAFFE( ERA_UT, WP_SHOTGUN, WP_SHOTGUN, 5 ); DRUECKE( 900, BUTTON_ALT ); PRUEFE( "Fuenf Waffen: kein Zweitfeuer", Schuss(), -1, 0 );
	// Waffenwechsel: ausgewogen 450 ms, echt je nach Spiel
	for ( int real = 0; real < 2; real++ ) for ( int e = 0; e < ERA_COUNT; e++ ) {
		WAFFE( e, WP_MACHINEGUN, WP_SHOTGUN, 5 ); nimm = WP_SHOTGUN; int t = 0; do { Lauf( real, 8, 8, 0, 0, 0 ); t += 8; } while ( t < 2000 && !( ps.weapon == WP_SHOTGUN && ps.weaponstate == WEAPON_READY ) );
		char b[64]; Com_sprintf( b, sizeof( b ), "%s Waffenwechsel %s", N[e], real ? "echt" : "ausgewogen" ); PRUEFE( b, t, real ? ( (float[]){ 914, 0, 900, 450, 450, 700, 660 } )[e] : 450, 30 );
	}
	return fehler;
}
