/*
Schreibt die Zahlen für den Info-Tab des Starters aus den Tabellen des Spiels: je Ära Lauftempo ausgewogen und echt und der Schaden je Sekunde der mittleren Waffe (Median) bei der Regel „Original“.
Schaden je Sekunde: mittlerer Schaden eines Schusses, alle Kugeln treffen, durch den Abstand der Schüsse samt Nachladen. Zweitfeuer zählt nicht.
*/
#include <stdio.h>
#include "../game/code/qcommon/q_shared.h"
#include "../game/code/game/bg_public.h"
void QDECL Com_Printf( const char *f, ... ) { (void)f; }
void QDECL Com_Error( int l, const char *f, ... ) { (void)l; (void)f; exit( 1 ); }

static float Dps( int w, int e ) {
	static const int	q3[WP_NUM_WEAPONS] = { [WP_GAUNTLET] = 50, [WP_MACHINEGUN] = 7, [WP_SHOTGUN] = 110, [WP_GRENADE_LAUNCHER] = 100, [WP_ROCKET_LAUNCHER] = 100, [WP_LIGHTNING] = 8, [WP_RAILGUN] = 100, [WP_PLASMAGUN] = 20, [WP_BFG] = 100 };	// g_weapon.c und g_missile.c, dort stehen sie als Zahlen im Text
	const eraOrig_t		*o = BG_EraOrig( w, e );
	float				hurt = o->min ? ( o->min + o->max ) / 2.0f * MAX( 1, o->pellets ) : q3[w];

	if ( e == ERA_HEXEN ) hurt *= w == WP_ERA_SHOTGUN ? 3 : w == WP_BFG ? 5 : 1;	// EraFan
	return hurt * 1000 / ( BG_EraFireTime( w, e, 1 ) + ( o->clip ? (float)o->pause / o->clip : 0 ) );
}
static int Zahl( const void *a, const void *b ) { return *(const float *)a > *(const float *)b ? 1 : -1; }

int main( void ) {
	float	kraft[ERA_COUNT];

	bg_arsenal = ORIGINAL;
	for ( int e = 0; e < ERA_COUNT; e++ ) {
		float d[WP_NUM_WEAPONS]; int n = 0, cost;
		for ( int w = WP_MACHINEGUN; w < WP_NUM_WEAPONS; w++ ) if ( ( BG_EraWeapons( e ) & 1 << w ) && BG_EraPool( w, e, &cost ) != WP_GAUNTLET && !BG_EraBomb( w, e ) && !( e == ERA_DUKE && w == WP_ERA_FOUR ) ) {	// ohne den Nahkampf
			d[n++] = Dps( w, e );
		}
		qsort( d, n, sizeof( *d ), Zahl );
		printf( "%d\t%.0f\t%.0f\t%.0f\n", e, BG_EraPhysics( e, 0 )->speed, BG_EraPhysics( e, 1 )->speed, ( d[( n - 1 ) / 2] + d[n / 2] ) / 2 );
		kraft[e] = BG_EraPhysics( e, 1 )->speed * ( d[( n - 1 ) / 2] + d[n / 2] ) / 2;
	}
	for ( bg_arsenal = 0; bg_arsenal <= ORIGINAL; bg_arsenal++ ) {	// der Marine: dieselbe Ära, aber eigene Waffen, und jede findet Munition
		const int	m = ERA_AVP | MARINE, all = BG_EraWeapons( m );
		int			found = 1 << WP_GAUNTLET | ( bg_arsenal == ORIGINAL ? BG_EraStart( m ) : 0 ), cost;

		if ( BG_Era( m ) != ERA_AVP || BG_Era( -1 ) != ERA_Q3 || BG_EraArms( ERA_AVP ) != ERA_AVP || ( bg_arsenal && all == BG_EraWeapons( ERA_AVP ) ) ) printf( "Der Marine ist nicht vom Predator zu unterscheiden\n" );
		for ( int i = 1; i < bg_numItems; i++ ) if ( bg_itemlist[i].giType == IT_WEAPON || bg_itemlist[i].giType == IT_AMMO ) {
			const int w = BG_EraItemGun( bg_itemlist[i].giType, bg_itemlist[i].giTag, m, 0 );
			found |= 1 << w;
			if ( bg_arsenal == ORIGINAL && w && bg_itemlist[i].giTag != WP_GRAPPLING_HOOK && !( all & 1 << w ) ) printf( "Marine: %s gibt Waffe %d, die er nicht hat\n", bg_itemlist[i].classname, w );
		}
		if ( bg_arsenal == ORIGINAL && ( all & ~found ) ) printf( "Marine: Waffen %x liegen nirgends\n", all & ~found );
		for ( int w = 1; w < WP_NUM_WEAPONS; w++ ) if ( all & 1 << w && ( !( all & 1 << BG_EraPool( w, m, &cost ) ) || BG_EraFireTime( w, m, 1 ) <= 0 ) ) printf( "Marine: Waffe %d ohne Munition oder Takt\n", w );
	}
	for ( int i = 1; i < ERA_COUNT; i++ ) if ( kraft[bg_eraWeakest[i]] < kraft[bg_eraWeakest[i - 1]] ) printf( "bg_eraWeakest stimmt nicht: Ära %d ist schwächer als %d\n", bg_eraWeakest[i], bg_eraWeakest[i - 1] );
	return 0;
}
