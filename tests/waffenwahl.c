// Prüft die Waffenwahl der Bots am echten Spielcode, nur die Engine ist nachgestellt: Der Abstand entscheidet, nicht die Uhr.
#include "../game/code/game/g_local.h"
#include "../game/code/botlib/botlib.h"
#include "../game/code/botlib/be_aas.h"
#include "../game/code/botlib/be_ea.h"
#include "../game/code/botlib/be_ai_char.h"
#include "../game/code/botlib/be_ai_chat.h"
#include "../game/code/botlib/be_ai_gen.h"
#include "../game/code/botlib/be_ai_goal.h"
#include "../game/code/botlib/be_ai_move.h"
#include "../game/code/botlib/be_ai_weap.h"
#include "../game/code/game/ai_main.h"
#include "../game/code/game/ai_dmq3.h"
#include "../game/code/game/inv.h"

void dllEntry( intptr_t (QDECL *)( intptr_t arg, ... ) );
extern float floattime;
static gclient_t clients[2];
static bot_state_t bs;
static playerState_t *ps = &bs.cur_ps;
static int fehler, wunsch, gang, abstand;
static bot_goal_t ziele[3], oben;
static int vorschlag, angebot, stapel, weg[4];
int BotGetItemLongTermGoal( bot_state_t *bs, int tfl, bot_goal_t *goal );
static intptr_t QDECL Engine( intptr_t was, ... ) {
	intptr_t a[7]; va_list l; va_start( l, was ); for ( int i = 0; i < 7; i++ ) a[i] = va_arg( l, intptr_t ); va_end( l );
	if ( was == G_ERROR ) { printf( "FEHL G_Error: %s\n", (char *)a[0] ); exit( 1 ); }
	if ( was == G_TRACE ) { trace_t *t = (trace_t *)a[0]; memset( t, 0, sizeof( *t ) ); t->fraction = gang ? 0.5f : 1; t->entityNum = ENTITYNUM_NONE; }
	if ( was == BOTLIB_AI_CHOOSE_BEST_FIGHT_WEAPON ) return wunsch;
	if ( was == BOTLIB_AAS_ENTITY_INFO ) { aas_entityinfo_t *e = (aas_entityinfo_t *)a[1]; memset( e, 0, sizeof( *e ) ); e->valid = qtrue; e->number = 1; e->origin[0] = abstand; }
	// Was die Botbibliothek vorschlägt, der Reihe nach, und was auf dem Stapel liegt
	if ( was == BOTLIB_AI_CHOOSE_LTG_ITEM ) { if ( vorschlag >= angebot ) return 0; oben = ziele[vorschlag++]; return stapel = 1; }
	if ( was == BOTLIB_AI_POP_GOAL ) stapel = 0;
	if ( was == BOTLIB_AI_PUSH_GOAL ) { oben = *(bot_goal_t *)a[1]; stapel = 1; }
	if ( was == BOTLIB_AI_GET_TOP_GOAL ) { if ( stapel ) *(bot_goal_t *)a[1] = oben; return stapel; }
	if ( was == BOTLIB_AAS_AREA_TRAVEL_TIME_TO_GOAL_AREA ) return a[2] && a[0] == 0 ? weg[a[2]] : 2000;
	return 0;
}
static void Pruefe( const char *name, int ist, int soll ) { if ( ist != soll ) { printf( "FEHL %-52s %d (soll %d)\n", name, ist, soll ); fehler++; } }
static void Neu( int era, int will ) { memset( &bs, 0, sizeof( bs ) ); bs.enemy = 1; ps->generic1 = era; ps->stats[STAT_WEAPONS] = BG_EraWeapons( era ); ps->stats[STAT_HEALTH] = 100; ps->ammo[WP_GAUNTLET] = -1; for ( int i = WP_MACHINEGUN; i < WP_NUM_WEAPONS; i++ ) ps->ammo[i] = 50; wunsch = will; }
static int Waehlt( int weit ) { abstand = weit; floattime += 0.625f; BotChooseWeapon( &bs ); ps->weapon = BotGun( &bs ); return ps->weapon; }
static int Spaeter( int weit ) { floattime += 6; bs.fight_time = floattime; return Waehlt( weit ); }	// der Kampf dauert schon eine Weile
static int Kampf( float ab, int folge[40] ) {	// ein Kampf von 24 Sekunden, der Gegner pendelt. Zählt die Wechsel
	int n = 0; srand( 7 ); floattime = ab; Neu( ERA_HL, WP_ROCKET_LAUNCHER );
	for ( int i = 0; i < 40; i++ ) { folge[i] = Waehlt( 500 + 450 * sin( i * 0.4 ) ) | ( clients[0].botAlt << 8 ); n += i && ( folge[i] & 255 ) != ( folge[i - 1] & 255 ); }
	return n;
}
static void Fund( int i, const char *name, int weit ) {
	gentity_t *e = &g_entities[100 + i]; int k = 1;
	while ( strcmp( bg_itemlist[k].classname, name ) ) k++;
	memset( e, 0, sizeof( *e ) ); e->inuse = qtrue; e->item = &bg_itemlist[k]; e->s.modelindex = k; weg[i + 1] = weit;
	memset( &ziele[i], 0, sizeof( ziele[i] ) ); ziele[i].entitynum = 100 + i; ziele[i].areanum = i + 1; ziele[i].number = i + 1; ziele[i].flags = GFL_ITEM;
}
static int Holt( int leben, int schuss, int waffen ) {
	bot_goal_t g; floattime += 100; Neu( ERA_Q3, WP_MACHINEGUN ); ps->stats[STAT_WEAPONS] = waffen & ( ( 1 << WP_GRAPPLING_HOOK ) - 1 ) & ~1; ps->stats[STAT_HEALTH] = bs.inventory[INVENTORY_HEALTH] = leben; ps->stats[STAT_MAX_HEALTH] = 100;
	for ( int i = WP_MACHINEGUN; i < WP_NUM_WEAPONS; i++ ) ps->ammo[i] = schuss; bs.enemy = -1; stapel = vorschlag = 0; angebot = 3;
	return BotGetItemLongTermGoal( &bs, TFL_DEFAULT, &g ) ? g.entitynum - 100 : -1;
}

int main( void ) {
	int	eins[40], zwei[40];

	dllEntry( Engine ); level.clients = clients; level.maxclients = 2; g_entities[0].client = &clients[0]; g_entities[1].client = &clients[1]; floattime = 100;
	bg_arsenal = 0;	// ohne die seltenen Waffen, damit nichts gewürfelt wird
	Neu( ERA_Q3, WP_ROCKET_LAUNCHER );
	Pruefe( "Rakete auf freier Flaeche", Waehlt( 500 ), WP_ROCKET_LAUNCHER ); Pruefe( "  ganz nah: Flinte", Waehlt( 100 ), WP_SHOTGUN ); Pruefe( "  gleich darauf weiter weg: noch die Flinte", Waehlt( 400 ), WP_SHOTGUN ); Pruefe( "  wieder weiter weg", Spaeter( 400 ), WP_ROCKET_LAUNCHER );
	Pruefe( "  ein Schritt zu nah aendert nichts", Waehlt( 170 ), WP_ROCKET_LAUNCHER );
	Neu( ERA_Q3, WP_SHOTGUN );
	Pruefe( "Flinte auf freier Flaeche", Waehlt( 500 ), WP_SHOTGUN ); Pruefe( "  zu weit", Waehlt( 1500 ) != WP_SHOTGUN, 1 ); Pruefe( "  wieder nah", Spaeter( 300 ), WP_SHOTGUN );
	gang = 1; Pruefe( "  im Gang: Rakete", Spaeter( 500 ), WP_ROCKET_LAUNCHER ); Pruefe( "  im Gang ganz nah: Flinte", Waehlt( 120 ), WP_SHOTGUN ); gang = 0;
	ps->ammo[WP_ROCKET_LAUNCHER] = 0; gang = 1; Pruefe( "  im Gang ohne Raketen", Spaeter( 500 ), WP_SHOTGUN ); gang = 0;
	Neu( ERA_Q3, WP_SHOTGUN ); Waehlt( 300 ); bs.weaponnum = WP_ROCKET_LAUNCHER; Pruefe( "Raketensprung geht vor", BotGun( &bs ), WP_ROCKET_LAUNCHER );

	bg_arsenal = 1;
	Neu( ERA_HL, WP_SHOTGUN ); ps->weapon = WP_SHOTGUN; Pruefe( "Half-Life: beide Laeufe nah", Era_BotAlt( ps, 150 ), 2 ); Pruefe( "  nicht weit", Era_BotAlt( ps, 600 ), 0 ); ps->ammo[WP_SHOTGUN] = 1; Pruefe( "  nicht mit einer Patrone", Era_BotAlt( ps, 150 ), 0 );
	ps->weapon = WP_MACHINEGUN; Pruefe( "  Granate der MP5 nicht vor die Fuesse", Era_BotAlt( ps, 100 ), 0 ); Pruefe( "  aber auf Abstand", Era_BotAlt( ps, 500 ), 1 );
	Neu( ERA_Q3, WP_SHOTGUN ); ps->weapon = WP_SHOTGUN; Pruefe( "Quake III hat kein zweites Feuer", Era_BotAlt( ps, 150 ), 0 );
	// Jede Waffe jeder Ära taugt irgendwo, und die Botbibliothek bekommt nur Nummern, die sie kennt
	for ( int e = 0; e < ERA_COUNT; e++ ) for ( int w = WP_GAUNTLET; w < WP_NUM_WEAPONS; w++ ) { int nah, weit; Neu( e, w ); Era_BotRange( ps, w, &nah, &weit ); if ( nah >= weit ) Pruefe( "Abstand", w, 0 ); if ( w != WP_GAUNTLET && Waehlt( 400 ) >= WP_NUM_WEAPONS ) Pruefe( "Waffe", w, 0 ); if ( bs.weaponnum > WP_BFG ) Pruefe( "Nummer fuer die Bibliothek", bs.weaponnum, w ); }
	// Derselbe Kampf, um je zwei Sekunden verschoben: dieselben Waffen
	Kampf( 100, eins ); for ( int i = 1; i <= 16; i++ ) { Kampf( 100 + 2 * i, zwei ); level.time = 2000 * i; if ( memcmp( eins, zwei, sizeof( eins ) ) ) Pruefe( "Kampf verschoben um Sekunden", 2 * i, 0 ); }
	if ( Kampf( 100, eins ) > 6 ) Pruefe( "Wechsel in einem Kampf", Kampf( 100, eins ), 6 );

	// Was der Bot holt: seine Lage entscheidet, nicht die Reihenfolge der Bibliothek
	bg_arsenal = ORIGINAL; bg_eraHealth = 1; Fund( 0, "weapon_railgun", 300 ); Fund( 1, "item_health", 300 ); Fund( 2, "ammo_bullets", 300 );
	Pruefe( "26 Leben, brauchbare Waffen: Medikit", Holt( 26, 40, -1 ), 1 ); Pruefe( "gesund, nur die Startwaffe: Waffe", Holt( 100, 40, 1 << WP_GAUNTLET | 1 << WP_MACHINEGUN ), 0 );
	Fund( 0, "item_armor_shard", 300 ); Pruefe( "gesund, fast leer: Munition", Holt( 100, 1, -1 ), 2 );
	weg[2] = 3000; Fund( 0, "item_health", 50 ); Pruefe( "nah und weit gleich gut: der nahe", Holt( 26, 40, -1 ), 0 );
	Fund( 1, "ammo_bullets", 300 ); Pruefe( "gesund: kein Medikit, auch wenn es vorgeschlagen wird", Holt( 100, 40, -1 ) != 0, 1 );
	gametype = GT_CTF; Pruefe( "CTF nimmt den Vorschlag der Bibliothek", Holt( 100, 40, -1 ), 0 ); gametype = GT_FFA;

	if ( fehler ) return 1;
	printf( "ok    Waffenwahl und Fundwahl der Bots\n" );
	return 0;
}
