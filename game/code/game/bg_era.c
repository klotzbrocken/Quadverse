// Quadverse: Werte je Ära, gemeinsam für Server und Client.
#include "../qcommon/q_shared.h"
#include "bg_public.h"

// tempo, seite, reibung, beschleunigung, schwerkraft, sprung, stufe, augen, sprungdeckel
static const eraPhysics_t bg_eraPhysics[2][ERA_COUNT] = {
	{	// Ausgewogen
		{ 380, 380, 0, 0, 800, 270, 18, 26, 380 },
		{ 320, 320, 4, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 8, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 8, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 450 },
	},
	{	// Echte Ära
		{ 583, 467, 0, 0, 1225, 334, 24, 17, 0 },
		{ 320, 320, 4, 10, 800, 270, 18, 22, 0 },
		{ 300, 300, 6, 10, 800, 270, 18, 22, 0 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 0 },
		{ 320, 320, 8, 10, 760, 260, 20, 28, 0 },	// Unreal mal 0,8 wie die Maps
		{ 294, 294, 0, 0, 900, 339, 20, 14, 0 },
		{ 317, 317, 8, 10, 684, 245, 24, 30, 0 },	// UT2004 mal 0,72
		{ 300, 349, 0, 0, 1150, 202, 18, 24, 0 },	// Turok 2 mal 0,52 wie die Maps, Lauftempo der Figur Turok (1,25), siehe BG_TurokMove. Stufe im Original 16, die Treppen aus Quake haben 18
		{ 384, 384, 6, 10, 800, 270, 18, 26, 0 },	// Paladin: 400 mal 0,96
		{ 256, 256, 6, 10, 800, 270, 18, 30, 0 },	// g_speed mal 0,8, dazu der Sprint, siehe PM_Sprint. Augen im Original 40, unsere Köpfe stoßen früher an
		{ 195, 195, 6, 10, 520, 211, 22, 30, 0 },	// Elite Force II mal 0,65 wie die Maps: 300, Sprung 325, Stufe 33. Augen im Original 34
	},
};

const char *const eraName[ERA_COUNT] = { "DOOM", "QUAKE", "QUAKE II", "QUAKE III", "UNREAL", "DUKE NUKEM", "UT2004", "TUROK 2", "HEXEN II", "ENEMY TERRITORY", "ELITE FORCE II" };

int BG_Era( int era ) {
	return era < 0 || era >= ERA_COUNT ? ERA_Q3 : era;
}

const eraPhysics_t *BG_EraPhysics( int era, int real ) {
	return &bg_eraPhysics[real ? 1 : 0][BG_Era( era )];
}

// Abstand der Schüsse in Millisekunden
int BG_EraFireTime( int weapon, int era, int ssg ) {
	const eraOrig_t	*o = BG_EraOrig( weapon, era );

	if ( o && o->time ) {
		return o->time;
	}
	if ( weapon == WP_MACHINEGUN && era == ERA_TUROK ) {
		return 50;	// Mag 60: drei Schuss kurz hintereinander, siehe BG_EraPause
	}
	if ( era == ERA_HEXEN && ( weapon == WP_ERA_SHOTGUN || weapon == WP_ERA_SIDEARM || weapon == WP_ERA_EXTRA ) ) {
		return weapon == WP_ERA_SIDEARM ? 150 : 500;	// Armbrust, Eiskeule, Axt
	}
	if ( era == ERA_ET ) {	// Karabiner und Scharfschützengewehr schießen eine Kugel statt Schrot und Schiene, dafür öfter
		switch ( weapon ) {
		case WP_SHOTGUN:		return 500;
		case WP_RAILGUN:		return 660;
		case WP_ERA_SHOTGUN:	return 1000;	// Gewehrgranate
		case WP_ERA_SIDEARM:	return 400;
		case WP_ERA_EXTRA:		return 66;		// MG 42
		}
	}
	if ( era == ERA_EF ) {		// Kompressionsgewehr, Arc Launcher und I-Mod sind Strahlen, die sofort treffen
		switch ( weapon ) {
		case WP_PLASMAGUN:		return 400;
		case WP_ERA_SHOTGUN:	return 150;
		}
	}
	switch ( weapon ) {
	case WP_GAUNTLET:			return era == ERA_Q2 ? 500 : 400;
	case WP_SHOTGUN:			return era == ERA_DOOM && ssg ? 1600 : 1000;
	case WP_ROCKET_LAUNCHER:
	case WP_GRENADE_LAUNCHER:	return 800;
	case WP_RAILGUN:			return era == ERA_UT || era == ERA_EF ? 660 : 1500;
	case WP_BFG:				return era == ERA_Q3 || era == ERA_DUKE ? 200 : 1200;	// Dukes Devastator feuert Salven
	case WP_ERA_SHOTGUN:		return era == ERA_UT ? 400 : 700;
	case WP_ERA_SIDEARM:		return era == ERA_DOOM ? 350 : era == ERA_UT ? 380 : era == ERA_DUKE ? 230 : era == ERA_U4 ? 160 : era == ERA_TUROK ? 600 : 60;
	case WP_ERA_EXTRA:			return era == ERA_DOOM ? 110 : UNREAL( era ) || era == ERA_EF ? 700 : 900;
	case WP_LIGHTNING:			return 50;
	default:					return 100;
	}
}

// Pause nach einem Schuss, wenn die Waffe in Stößen feuert oder nachlädt. „ammo“ ist der Vorrat danach, damit rechnen Server und Client dasselbe.
int BG_EraPause( int weapon, int era, int ammo ) {
	const eraOrig_t	*o = BG_EraOrig( weapon, era );
	int				cost, clip = o ? o->clip : weapon == WP_MACHINEGUN && era == ERA_TUROK ? 3 : 0;

	BG_EraPool( weapon, era, &cost );
	return clip && ammo / cost % clip == 0 ? o ? o->pause : 150 : 0;
}

// Nur mit allen Waffen (g_arsenal). NULL: Die Waffe hat keines. Der Schaden je Sekunde steht in g_weapon.c und bleibt bei dem des ersten Feuers.
const eraAlt_t *BG_EraAlt( int weapon, int era ) {
	static const eraAlt_t	alt[4][WP_NUM_WEAPONS] = {
		{	// Unreal Tournament
			[WP_GAUNTLET] = { 250 }, [WP_ERA_SIDEARM] = { 250, 1 }, [WP_MACHINEGUN] = { 60, 1 }, [WP_SHOTGUN] = { 1000, 1 }, [WP_PLASMAGUN] = { 100, 1 },
			[WP_GRENADE_LAUNCHER] = { 800, 1, 5, 300 }, [WP_ROCKET_LAUNCHER] = { 500, 1, 6, 700 }, [WP_ERA_SHOTGUN] = { 900, 1 }, [WP_ERA_EXTRA] = { 800, 1 },
			[WP_RAILGUN] = { 0 }, [WP_BFG] = { 1200, 1 }
		}, {	// UT2004
			[WP_GAUNTLET] = { 0 }, [WP_ERA_SIDEARM] = { 1000, 5 }, [WP_MACHINEGUN] = { 200, 1 }, [WP_SHOTGUN] = { 1000, 1 }, [WP_PLASMAGUN] = { 100, 1 },
			[WP_GRENADE_LAUNCHER] = { 800, 1, 5, 300 }, [WP_ROCKET_LAUNCHER] = { 500, 1, 3, 700 }, [WP_ERA_EXTRA] = { 800, 1 },
			[WP_RAILGUN] = { 0 }, [WP_BFG] = { 1200, 1 }
		}, {	// Elite Force II, zuletzt mit den Kosten des Originals
			[WP_GAUNTLET] = { 950 }, [WP_ERA_SIDEARM] = { 330, 5 }, [WP_MACHINEGUN] = { 750, 6 }, [WP_SHOTGUN] = { 750, 7 }, [WP_PLASMAGUN] = { 550, 5 }, [WP_ROCKET_LAUNCHER] = { 1500, 1 },
			[WP_LIGHTNING] = { 50, 2 }, [WP_ERA_SHOTGUN] = { 1000, 20 }, [WP_ERA_EXTRA] = { 1000, 6 }, [WP_RAILGUN] = { 0 }
		}, {
			[WP_GAUNTLET] = { 950 }, [WP_ERA_SIDEARM] = { 330, 5 }, [WP_MACHINEGUN] = { 750, 6 }, [WP_SHOTGUN] = { 750, 7 }, [WP_PLASMAGUN] = { 550, 5 }, [WP_ROCKET_LAUNCHER] = { 1500, 20 },
			[WP_LIGHTNING] = { 50, 2 }, [WP_ERA_SHOTGUN] = { 1000, 20 }, [WP_ERA_EXTRA] = { 1000, 6 }, [WP_RAILGUN] = { 0 }
		}
	};
	era = BG_Era( era );
	if ( era == ERA_EF ) {
		return bg_arsenal && ( alt[2][weapon].time || weapon == WP_RAILGUN ) ? &alt[bg_arsenal == ORIGINAL ? 3 : 2][weapon] : NULL;
	}
	return ( UNREAL( era ) || ( era == ERA_ET && weapon == WP_RAILGUN ) ) && bg_arsenal && ( BG_EraWeapons( era ) & 1 << weapon ) ? &alt[era == ERA_U4][weapon] : NULL;
}

// Waffe wegstecken und ziehen. Quake 1 wechselt sofort, Doom schiebt sie mit 6 Punkten je Tic aus dem Bild.
void BG_EraSwitchTime( int era, int real, int *drop, int *raise ) {
	static const short	time[ERA_COUNT][2] = { { 457, 457 }, { 0, 0 }, { 400, 500 }, { 200, 250 }, { 200, 250 }, { 350, 350 }, { 330, 330 }, { 470, 530 }, { 250, 250 }, { 250, 250 }, { 250, 250 } };
	era = real ? BG_Era( era ) : ERA_Q3;
	*drop = time[era][0];
	*raise = time[era][1];
}

float BG_EraMissileSpeed( int weapon, int era, int real ) {
	static const float rocket[2][ERA_COUNT] = { { 850, 950, 850, 900, 850, 900, 850, 850, 900, 900, 850 }, { 700, 1000, 650, 900, 720, 1046, 972, 900, 1000, 2500, 715 } };
	static const float grenade[ERA_COUNT] = { 700, 600, 600, 700, 670, 600, 670, 650, 540, 700, 900 }, bfg[ERA_COUNT] = { 875, 875, 500, 2000, 480, 1046, 720, 600, 800, 1000, 500 };
	static const float energy[2][ERA_COUNT] = { { 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500 }, { 875, 1000, 1000, 2000, 1160, 1248, 1800, 1500, 1000, 1500, 877 } };
	era = BG_Era( era );
	real = real || bg_arsenal == ORIGINAL;
	switch ( weapon ) {
	case WP_ROCKET_LAUNCHER:	return rocket[real][era];
	case WP_PLASMAGUN:			return energy[real][era];
	case WP_GRENADE_LAUNCHER:	return grenade[era];
	case WP_BFG:				return bfg[era];
	case WP_RAILGUN:			return real ? 240 : 400;	// Cerebral Bore sucht sich ihr Ziel, im Original ist sie langsamer als ein Läufer
	case WP_ERA_SHOTGUN:		return era == ERA_ET ? real ? 2000 : 1400 : 1000;	// Gewehrgranate, sonst Klinge und Bolzen
	case WP_ERA_SIDEARM:		return era == ERA_HEXEN ? 1200 : 2500;	// Eiskeule, Plasma Rifle aus Turok 2
	case WP_ERA_EXTRA:			return era == ERA_HEXEN ? 900 : 1000;	// Axt
	default:					return 1000;	// Q1-Nagel, Q2-Blaster
	}
}

// Halbe Streubreite, gleiche Einheit wie DEFAULT_SHOTGUN_SPREAD
void BG_EraShotgunSpread( int weapon, int era, int real, float *r, float *u ) {
	static const float spread[ERA_COUNT][2] = { { 1622, 1019 }, { 1147, 655 }, { 1400, 500 }, { 700, 700 }, { 1000, 1000 }, { 900, 700 }, { 1000, 1000 }, { 1300, 330 }, { 819, 819 }, { 700, 700 }, { 520, 520 } };
	static const float single[ERA_COUNT][2] = { { 811, 0 }, { 328, 328 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 } };
	const float	*s;

	era = real || bg_arsenal == ORIGINAL ? BG_Era( era ) : ERA_Q3;
	s = weapon == WP_ERA_SHOTGUN ? single[era] : spread[era];
	*r = s[0];
	*u = s[1];
}

int BG_EraPellets( int weapon, int era ) {
	const eraOrig_t	*o = BG_EraOrig( weapon, era );

	return o && o->pellets ? o->pellets : weapon == WP_ERA_SHOTGUN ? 7 : DEFAULT_SHOTGUN_COUNT;
}

/*
Alle Waffen der Welt (g_arsenal). Die Waffen teilen sich die Munition wie im Original: Dooms BFG und Plasmagewehr
schießen aus demselben Vorrat. ps.ammo[Vorrat] zählt, der Vorrat heißt wie seine Hauptwaffe.
*/
int bg_arsenal, bg_weaponStay;

#define B( w )	( 1 << WP_##w )
#define FAIR	( B( GAUNTLET ) | B( MACHINEGUN ) | B( SHOTGUN ) | B( PLASMAGUN ) | B( ROCKET_LAUNCHER ) )

int BG_EraWeapons( int era ) {
	static const int all[ERA_COUNT] = {
		FAIR | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( ERA_SHOTGUN ),
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ),
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( BFG ) | B( ERA_SIDEARM ),
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( BFG ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( BFG ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
	};
	return all[BG_Era( era )] & ( bg_arsenal ? -1 : FAIR | B( RAILGUN ) );	// die sechste Waffe liegt nur auf manchen Karten, siehe Era_FitRail
}

// Hexen II kennt nur zwei Vorräte: blaues Mana (WP_PLASMAGUN) und grünes (WP_SHOTGUN). Manche Waffen kosten beides gleich viel, das ist ihr zweiter Vorrat.
#define BOTH	( B( MACHINEGUN ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) )
int BG_EraPool2( int weapon, int era ) {
	return bg_arsenal && BG_Era( era ) == ERA_HEXEN && ( BOTH & 1 << weapon ) ? WP_SHOTGUN : 0;
}

// Vorrat einer Waffe und was ein Schuss daraus kostet
int BG_EraPool( int weapon, int era, int *cost ) {
	*cost = 1;
	era = BG_Era( era );
	if ( !bg_arsenal || era == ERA_Q3 || weapon == SLIP_GUN ) {
		return weapon;
	}
	if ( era == ERA_HEXEN ) {
		static const byte	mana[WP_NUM_WEAPONS] = { [WP_PLASMAGUN] = 2, [WP_ROCKET_LAUNCHER] = 8, [WP_GRENADE_LAUNCHER] = 3, [WP_RAILGUN] = 5, [WP_BFG] = 8, [WP_ERA_SHOTGUN] = 3, [WP_ERA_EXTRA] = 2 };

		if ( mana[weapon] ) {
			*cost = weapon == WP_BFG && bg_arsenal != ORIGINAL ? 25 : mana[weapon];
		}
		return weapon == WP_GAUNTLET ? weapon : weapon == WP_PLASMAGUN || weapon == WP_ERA_SHOTGUN || weapon == WP_ERA_SIDEARM || ( BOTH & 1 << weapon ) ? WP_PLASMAGUN : WP_SHOTGUN;
	}
	if ( era == ERA_TUROK && weapon == WP_ERA_SIDEARM ) {	// shortcut: Plasma Rifle und Firestorm Cannon teilen sich die Zellen
		*cost = 5;
		return WP_PLASMAGUN;
	}
	if ( era == ERA_ET ) {	// Gewehrgranaten liegen bei den Handgranaten. Im Original hat jede andere Waffe eigene Patronen
		return weapon == WP_ERA_SHOTGUN ? WP_GRENADE_LAUNCHER : bg_arsenal != ORIGINAL && ( weapon == WP_ERA_SIDEARM || weapon == WP_ERA_EXTRA ) ? WP_MACHINEGUN : weapon;
	}
	if ( era == ERA_EF ) {	// Plasma (WP_MACHINEGUN), Energie der Föderation (WP_GRENADE_LAUNCHER), Idryll (WP_ERA_SHOTGUN), der Phaser lädt sich selbst, siehe PM_Weapon
		static const byte	energy[2][WP_NUM_WEAPONS] = {
			{ [WP_PLASMAGUN] = 2, [WP_SHOTGUN] = 5, [WP_ERA_EXTRA] = 3, [WP_BFG] = 50 },
			{ [WP_MACHINEGUN] = 2, [WP_SHOTGUN] = 7, [WP_PLASMAGUN] = 3, [WP_ERA_SHOTGUN] = 2, [WP_ERA_EXTRA] = 3, [WP_BFG] = 100, [WP_GRENADE_LAUNCHER] = 10, [WP_ROCKET_LAUNCHER] = 20, [WP_RAILGUN] = 30 } };

		if ( energy[bg_arsenal == ORIGINAL][weapon] ) {
			*cost = energy[bg_arsenal == ORIGINAL][weapon];
		}
		return weapon == WP_GAUNTLET || weapon == WP_LIGHTNING || weapon == WP_ERA_SHOTGUN ? weapon : weapon == WP_ROCKET_LAUNCHER || weapon == WP_RAILGUN || weapon == WP_GRENADE_LAUNCHER ? WP_GRENADE_LAUNCHER : WP_MACHINEGUN;
	}
	if ( bg_arsenal == ORIGINAL && ( era == ERA_U4 || era == ERA_DUKE ? weapon == WP_ERA_SIDEARM : era == ERA_UT && weapon == WP_ERA_SHOTGUN ) ) {
		return weapon;		// eigene Munition: Assault Rifle, Dukes Pistole, Ripper
	}
	if ( bg_arsenal == ORIGINAL && era == ERA_U4 && weapon == WP_PLASMAGUN ) {
		*cost = 2;
	}
	if ( MESH( era ) || era == ERA_DUKE ) {
		return weapon == WP_ERA_SHOTGUN ? WP_SHOTGUN : weapon == WP_ERA_SIDEARM ? WP_MACHINEGUN : weapon == WP_ERA_EXTRA ? WP_LIGHTNING : weapon;
	}
	switch ( weapon ) {
	case WP_SHOTGUN:			*cost = 2;	return WP_SHOTGUN;	// Super Shotgun
	case WP_ERA_SHOTGUN:		return WP_SHOTGUN;
	case WP_ERA_SIDEARM:		return WP_MACHINEGUN;
	case WP_ERA_EXTRA:			return era == ERA_DOOM ? WP_GAUNTLET : WP_GRENADE_LAUNCHER;
	case WP_BFG:				*cost = era == ERA_DOOM ? 40 : 50;	return WP_PLASMAGUN;
	case WP_GRENADE_LAUNCHER:	return era == ERA_Q1 ? WP_ROCKET_LAUNCHER : weapon;
	case WP_PLASMAGUN:
		if ( era == ERA_Q1 ) {	// Super Nailgun
			*cost = 2;
			return WP_MACHINEGUN;
		}
	}
	return weapon;
}

// Schüsse, die noch drin sind. -1: braucht keine Munition
int BG_EraShots( const playerState_t *ps, int weapon ) {
	int	cost, ammo = ps->ammo[BG_EraPool( weapon, ps->generic1, &cost )], second = BG_EraPool2( weapon, ps->generic1 );

	if ( second && ps->ammo[second] < ammo ) {
		ammo = ps->ammo[second];
	}
	return ammo < 0 ? -1 : ammo / cost;
}

// Welche eigene Waffe steht für ein Fundstück aus Quake 3? Danach richten sich Aussehen und Munition.
int BG_EraItemWeapon( int weapon, int era ) {
	era = BG_Era( era );
	if ( !bg_arsenal ) {	// Doom, Quake 1 und Duke kennen nichts wie die Railgun: Dort liegt ihr Raketenwerfer
		return weapon == WP_RAILGUN && !( BG_EraWeapons( era ) & B( RAILGUN ) ) ? WP_ROCKET_LAUNCHER : weapon;
	}
	if ( !( BG_EraWeapons( era ) & ( 1 << weapon ) ) ) {
		switch ( weapon ) {
		case WP_GRENADE_LAUNCHER:	return WP_ERA_SHOTGUN;
		case WP_LIGHTNING:			return era == ERA_DOOM || era == ERA_DUKE ? WP_PLASMAGUN : MESH( era ) ? WP_ERA_EXTRA : WP_ERA_SIDEARM;
		case WP_RAILGUN:
		case WP_BFG:				return era == ERA_DOOM || era == ERA_DUKE ? WP_BFG : WP_LIGHTNING;
		}
	}
	return era == ERA_EF && weapon == WP_LIGHTNING ? WP_ERA_SHOTGUN : weapon;	// der Phaser braucht kein Fundstück
}

int BG_EraMaxAmmo( int pool, int era ) {
	int	w, cost, limit = 0;

	if ( bg_arsenal == ORIGINAL ) {
		for ( w = WP_GAUNTLET ; w < WP_NUM_WEAPONS ; w++ ) {
			if ( ( BG_EraWeapons( era ) & ( 1 << w ) ) && BG_EraPool( w, era, &cost ) == pool ) {
				limit = MAX( limit, BG_EraOrig( w, era )->limit );
			}
		}
		return limit;
	}
	return bg_arsenal && ( pool == WP_ROCKET_LAUNCHER || pool == WP_GRENADE_LAUNCHER || pool == WP_RAILGUN ) ? 50 : 200;
}

#define X( v )	( (v) * 3 / 2 )		// UT99 spielt Deathmatch ab Werk „Hardcore“: jeder Schaden mal 1,5

const eraOrig_t *BG_EraOrig( int weapon, int era ) {
	static const eraOrig_t	orig[ERA_COUNT][WP_NUM_WEAPONS] = {
		[ERA_DOOM] = {	// linuxdoom 1.10, altdeath
			[WP_GAUNTLET] = { 2, 20, 2, 0, 0, 0, 486, .start = -1 }, [WP_ERA_EXTRA] = { 2, 20, 2, 0, 0, 0, 114 },
			[WP_ERA_SIDEARM] = { 5, 15, 5, 0, 0, 0, 400, .limit = 200, .start = 50 }, [WP_MACHINEGUN] = { 5, 15, 5, 0, 0, 0, 114, 0, 0, 20, 50, 200 },
			[WP_ERA_SHOTGUN] = { 5, 15, 5, 7, 0, 0, 1057, 0, 0, 8, 20, 50 }, [WP_SHOTGUN] = { 5, 15, 5, 20, 0, 0, 1629, 0, 0, 8, 20, 50 },
			[WP_ROCKET_LAUNCHER] = { 148, 288, 20, 0, 128, 128, 571, 0, 0, 2, 5, 50 },	// 20 bis 160, dazu trifft die Explosion auch das direkte Ziel
			[WP_PLASMAGUN] = { 5, 40, 5, 0, 0, 0, 86, 0, 0, 40, 20, 300 }, [WP_BFG] = { 100, 800, 100, 0, 0, 0, 1143, 0, 0, 40, 20, 300 } },
		[ERA_Q1] = {	// QuakeC 1.01
			[WP_GAUNTLET] = { 20, 20, 1, 0, 0, 0, 500, .start = -1 }, [WP_ERA_SHOTGUN] = { 4, 4, 1, 6, 0, 0, 500, 0, 0, 0, 20, 100, 25 },
			[WP_SHOTGUN] = { 4, 4, 1, 14, 0, 0, 700, 0, 0, 5, 20, 100 }, [WP_MACHINEGUN] = { 9, 9, 1, 0, 0, 0, 100, 0, 0, 30, 50, 200 }, [WP_PLASMAGUN] = { 18, 18, 1, 0, 0, 0, 100, 0, 0, 30, 50, 200 },
			[WP_GRENADE_LAUNCHER] = { 120, 120, 1, 0, 120, 160, 600, 0, 0, 5, 5, 100 }, [WP_ROCKET_LAUNCHER] = { 100, 120, 1, 0, 120, 160, 800, 0, 0, 5, 5, 100 }, [WP_LIGHTNING] = { 30, 30, 1, 0, 0, 0, 100, 0, 0, 15, 12, 100 } },
		[ERA_Q2] = {	// p_weapon.c, Werte für Deathmatch
			[WP_GAUNTLET] = { 15, 15, 1, 0, 0, 0, 500, .start = -1 }, [WP_ERA_SHOTGUN] = { 4, 4, 1, 12, 0, 0, 1200, 0, 0, 10, 10, 100 }, [WP_SHOTGUN] = { 6, 6, 1, 20, 0, 0, 1200, 0, 0, 10, 10, 100 },
			[WP_MACHINEGUN] = { 8, 8, 1, 0, 0, 0, 100, 0, 0, 50, 50, 200 }, [WP_ERA_SIDEARM] = { 6, 6, 1, 0, 0, 0, 33, 0, 0, 50, 50, 200 }, [WP_PLASMAGUN] = { 15, 15, 1, 0, 0, 0, 100, 0, 0, 50, 50, 200 },
			[WP_ERA_EXTRA] = { 125, 125, 1, 0, 125, 165, 2300, 0, 0, 5, 5, 50 }, [WP_GRENADE_LAUNCHER] = { 120, 120, 1, 0, 120, 160, 1200, 0, 0, 5, 5, 50 }, [WP_ROCKET_LAUNCHER] = { 100, 119, 1, 0, 120, 120, 900, 0, 0, 5, 5, 50 },
			[WP_RAILGUN] = { 100, 100, 1, 0, 0, 0, 1600, 0, 0, 10, 10, 50 }, [WP_BFG] = { 200, 200, 1, 0, 200, 100, 2500, 0, 0, 50, 50, 200 } },
		[ERA_Q3] = {	// schießt schon mit den eigenen Werten, hier nur die Munition
			[WP_GAUNTLET] = { .start = -1 }, [WP_MACHINEGUN] = { .give = 40, .box = 50, .limit = 200, .start = 100 }, [WP_SHOTGUN] = { .give = 10, .box = 10, .limit = 200 }, [WP_GRENADE_LAUNCHER] = { .give = 10, .box = 5, .limit = 200 },
			[WP_ROCKET_LAUNCHER] = { .give = 10, .box = 5, .limit = 200 }, [WP_LIGHTNING] = { .give = 100, .box = 60, .limit = 200 }, [WP_RAILGUN] = { .give = 10, .box = 10, .limit = 200 }, [WP_PLASMAGUN] = { .give = 50, .box = 30, .limit = 200 }, [WP_BFG] = { .give = 20, .box = 15, .limit = 200 } },
		[ERA_UT] = {	// Botpack 469e
			[WP_GAUNTLET] = { X( 90 ), X( 90 ), 1, 0, 0, 0, 770, .start = -1 }, [WP_ERA_SIDEARM] = { X( 17 ), X( 17 ), 1, 0, 0, 0, 390, .limit = 199, .start = 30 }, [WP_MACHINEGUN] = { X( 9 ), X( 14 ), 1, 0, 0, 0, 130, 0, 0, 50, 50, 199 },
			[WP_SHOTGUN] = { X( 16 ), X( 16 ), 1, 8, 0, 0, 770, 0, 0, 10, 10, 50 }, [WP_PLASMAGUN] = { X( 20 ), X( 20 ), 1, 0, 0, 0, 180, 0, 0, 60, 25, 199 }, [WP_ROCKET_LAUNCHER] = { X( 75 ), X( 75 ), 1, 0, X( 75 ), 176, 890, 0, 0, 6, 12, 48 },
			[WP_GRENADE_LAUNCHER] = { X( 40 ), X( 40 ), 1, 0, X( 40 ), 120, 304, 0, 0, 25, 25, 100 }, [WP_RAILGUN] = { X( 45 ), X( 45 ), 1, 0, 0, 0, 650, 0, 0, 8, 10, 50 }, [WP_BFG] = { X( 1000 ), X( 1000 ), 1, 0, X( 1000 ), 800, 670, 0, 0, 1, 1, 2 },
			[WP_ERA_SHOTGUN] = { X( 30 ), X( 30 ), 1, 0, 0, 0, 409, 0, 0, 15, 25, 75 }, [WP_ERA_EXTRA] = { X( 40 ), X( 40 ), 1, 0, 0, 0, 764, 0, 0, 20, 10, 50 } },
		[ERA_DUKE] = {	// USER.CON und PLAYER.C, Atomic
			[WP_GAUNTLET] = { 10, 17, 1, 0, 0, 0, 383, .start = -1 }, [WP_ERA_SIDEARM] = { 6, 11, 1, 0, 0, 0, 167, 12, 900, 0, 12, 200, 48 }, [WP_MACHINEGUN] = { 9, 14, 1, 0, 0, 0, 100, 0, 0, 50, 50, 200 },
			[WP_SHOTGUN] = { 10, 15, 1, 7, 0, 0, 933, 0, 0, 10, 10, 50 }, [WP_PLASMAGUN] = { 20, 27, 1, 0, 0, 0, 133, 0, 0, 25, 25, 99 }, [WP_ROCKET_LAUNCHER] = { 105, 147, 1, 0, 140, 111, 667, 0, 0, 5, 5, 50 },
			[WP_GRENADE_LAUNCHER] = { 105, 140, 1, 0, 140, 156, 900, 0, 0, 5, 5, 50 }, [WP_BFG] = { 27, 39, 1, 0, 36, 56, 100, 0, 0, 15, 15, 99 } },
		[ERA_U4] = {	// XWeapons, Version 128
			[WP_GAUNTLET] = { 75, 75, 1, 0, 0, 0, 600, .start = -1 }, [WP_ERA_SIDEARM] = { 7, 7, 1, 0, 0, 0, 160, 0, 0, 0, 50, 200, 100 }, [WP_MACHINEGUN] = { 7, 8, 1, 0, 0, 0, 67, 0, 0, 150, 50, 300 },
			[WP_SHOTGUN] = { 13, 13, 1, 9, 0, 0, 895, 0, 0, 15, 10, 35 }, [WP_PLASMAGUN] = { 30, 30, 1, 0, 0, 0, 200, 0, 0, 70, 50, 220 }, [WP_ROCKET_LAUNCHER] = { 90, 90, 1, 0, 90, 158, 900, 0, 0, 12, 9, 30 },
			[WP_GRENADE_LAUNCHER] = { 39, 39, 1, 0, 39, 86, 330, 0, 0, 20, 20, 50 }, [WP_RAILGUN] = { 70, 70, 1, 0, 0, 0, 1600, 0, 0, 15, 10, 40 }, [WP_BFG] = { 1000, 1000, 1, 0, 1000, 1100, 1000, 0, 0, 1, 1, 1 },
			[WP_ERA_EXTRA] = { 45, 45, 1, 0, 0, 0, 700, 0, 0, 20, 10, 50 } },
		[ERA_TUROK] = {	// Mehrspielerprogramm der CD. Mag 60 und Scorpion feuern Stöße zu dreien. War Blade: drei Treffer zu 30 je Hieb. Geschätzt: Klinge des Razor Wind. Takt des Firestorm aus dem Remaster
			[WP_GAUNTLET] = { 90, 90, 1, 0, 0, 0, 933, .start = -1 }, [WP_MACHINEGUN] = { 7, 7, 1, 0, 0, 0, 67, 3, 333, 50, 20, 300 }, [WP_SHOTGUN] = { 8, 8, 1, 13, 0, 0, 1267, 0, 0, 12, 12, 20 },
			[WP_PLASMAGUN] = { 20, 20, 1, 0, 0, 0, 125, 0, 0, 50, 50, 150 }, [WP_ERA_SIDEARM] = { 100, 100, 1, 0, 0, 0, 600, 0, 0, 50, 50, 150 }, [WP_ROCKET_LAUNCHER] = { 35, 35, 1, 0, 35, 100, 667, 3, 400, 6, 6, 12 },
			[WP_GRENADE_LAUNCHER] = { 100, 100, 1, 0, 100, 120, 1625, 0, 0, 5, 3, 10 }, [WP_RAILGUN] = { 70, 70, 1, 0, 0, 0, 867, 0, 0, 5, 3, 10 }, [WP_BFG] = { 200, 200, 1, 0, 200, 600, 1800, 0, 0, 1, 1, 5 },
			[WP_ERA_EXTRA] = { 70, 70, 1, 0, 0, 0, 1200, 0, 0, 10, 5, 20 } },
		// Hexen II: Programm und HexenC 1.11, Werte der Stufe 1. Mana 90 ist die Mitte der Klassen.
		// shortcut: Der Set Staff lädt nicht auf, sondern schießt immer halb geladen. Meteor und Knochen ohne Splitter.
		[ERA_HEXEN] = {
			[WP_GAUNTLET] = { 16, 28, 1, 0, 0, 0, 500, .start = -1 }, [WP_MACHINEGUN] = { 15, 25, 1, 0, 0, 0, 140, 0, 0, 25, 15, 90 }, [WP_SHOTGUN] = { 4, 5, 1, 5, 0, 0, 300, 0, 0, 25, 15, 90 },
			[WP_PLASMAGUN] = { 20, 25, 1, 0, 22, 62, 200, 0, 0, 25, 15, 90 }, [WP_ROCKET_LAUNCHER] = { 75, 75, 1, 0, 100, 140, 700, 0, 0, 25, 15, 90 }, [WP_GRENADE_LAUNCHER] = { 100, 100, 1, 0, 100, 140, 600, 0, 0, 25, 15, 90 },
			[WP_LIGHTNING] = { 14, 14, 1, 0, 0, 0, 100, 0, 0, 25, 15, 90 }, [WP_RAILGUN] = { 85, 85, 1, 0, 0, 0, 1000, 0, 0, 25, 15, 90 }, [WP_BFG] = { 30, 30, 1, 0, 0, 0, 500, 0, 0, 25, 15, 90 },
			[WP_ERA_SHOTGUN] = { 10, 10, 1, 0, 0, 0, 500, 0, 0, 25, 15, 90 }, [WP_ERA_SIDEARM] = { 10, 10, 1, 0, 0, 0, 150, 0, 0, 25, 15, 90 }, [WP_ERA_EXTRA] = { 30, 50, 1, 0, 0, 0, 350, 0, 0, 25, 15, 90 } },
		// Enemy Territory 2.60: bg_misc.c, g_weapon.c. Die Pause ist die Zeit zum Nachladen, sie kommt von selbst, wenn das Magazin leer ist.
		// shortcut: keine halb leeren Magazine, keine Aufladezeit vor Panzerfaust und Mörser, MG 42 überhitzt nicht. K43 rechnet mit dem Magazin des Garand.
		[ERA_ET] = {
			[WP_GAUNTLET] = { 10, 14, 1, 0, 0, 0, 200, .start = -1 }, [WP_ERA_SIDEARM] = { 18, 18, 1, 0, 0, 0, 400, 8, 1100, 0, 16, 32, 32 }, [WP_MACHINEGUN] = { 18, 18, 1, 0, 0, 0, 150, 30, 2250, 30, 30, 120, 60 },
			[WP_SHOTGUN] = { 34, 34, 1, 0, 0, 0, 400, 8, 1100, 24, 8, 32 }, [WP_PLASMAGUN] = { 15, 15, 1, 0, 0, 0, 100, 20, 1900, 60, 20, 80 }, [WP_ROCKET_LAUNCHER] = { 400, 400, 1, 0, 400, 300, 2000, 0, 0, 4, 1, 4 },
			[WP_GRENADE_LAUNCHER] = { 250, 250, 1, 0, 250, 250, 1600, 0, 0, 0, 2, 5, 4 }, [WP_ERA_SHOTGUN] = { 250, 250, 1, 0, 250, 250, 3000, 0, 0, 5, 2, 5 }, [WP_LIGHTNING] = { 5, 5, 1, 0, 0, 0, 50, 0, 0, 200, 60, 200 },
			[WP_RAILGUN] = { 50, 50, 1, 0, 0, 0, 400, 8, 1100, 24, 8, 32 }, [WP_BFG] = { 400, 400, 1, 0, 400, 400, 1400, 0, 0, 4, 2, 15 }, [WP_ERA_EXTRA] = { 18, 18, 1, 0, 0, 0, 66, 150, 2934, 150, 50, 600 } },
		// Elite Force II: Skripte der Waffen von der CD, Werte für den Holomatch, Längen mal 0,65. Die Pause ist das Nachladen, beim Enhanced Compression Rifle die zwischen zwei Stößen.
		// shortcut: keine halb leeren Magazine. Der Radiation Disruptor schießt nur seine große Kugel, nicht die Wolke. Geschätzt: Takt des Arc Launcher, Nachladen der Tetryon Gatling.
		[ERA_EF] = {
			[WP_GAUNTLET] = { 45, 45, 1, 0, 0, 0, 650, .start = -1 }, [WP_LIGHTNING] = { 2, 2, 1, 0, 0, 0, 50, .limit = 200, .start = 200 }, [WP_MACHINEGUN] = { 15, 15, 1, 0, 0, 0, 150, 8, 500, 100, 50, 400 },
			[WP_SHOTGUN] = { 9, 9, 1, 9, 0, 0, 800, 9, 650, 200, 50, 400 }, [WP_PLASMAGUN] = { 40, 40, 1, 0, 0, 0, 400, 15, 550, 150, 50, 400 }, [WP_ROCKET_LAUNCHER] = { 120, 120, 1, 0, 120, 179, 1500, 3, 1000, 200, 50, 400 },
			[WP_GRENADE_LAUNCHER] = { 100, 100, 1, 0, 80, 195, 1500, 5, 1050, 100, 50, 400 }, [WP_RAILGUN] = { 125, 125, 1, 0, 0, 0, 2500, 0, 0, 150, 50, 400 }, [WP_BFG] = { 200, 200, 1, 0, 200, 487, 2000, 0, 0, 200, 50, 400 },
			[WP_ERA_SHOTGUN] = { 15, 15, 1, 0, 0, 0, 150, 40, 700, 150, 50, 400 }, [WP_ERA_SIDEARM] = { 5, 6, 1, 0, 0, 0, 50, 90, 1000, 200, 50, 400 }, [WP_ERA_EXTRA] = { 30, 30, 1, 0, 0, 0, 500, 14, 550, 150, 50, 400 } },
	};
	return bg_arsenal == ORIGINAL && weapon > WP_NONE && weapon < WP_NUM_WEAPONS ? &orig[BG_Era( era )][weapon] : NULL;
}

// Regel „Original“: Tempo mal Schaden, die schwächste Ära zuerst. tests/werte.c rechnet die Reihenfolge nach.
const byte bg_eraWeakest[ERA_COUNT] = { ERA_EF, ERA_ET, ERA_TUROK, ERA_Q2, ERA_U4, ERA_Q3, ERA_DUKE, ERA_UT, ERA_HEXEN, ERA_Q1, ERA_DOOM };

int BG_EraStart( int era ) {
	int	w, start = 0;

	for ( w = WP_GAUNTLET ; w < WP_NUM_WEAPONS ; w++ ) {
		start |= ( BG_EraOrig( w, era )->start != 0 ) << w;
	}
	return start;
}

/*
Welche Waffe bekommt, wer diesen Gegenstand aufhebt? 0: keine, nur Munition. Waffen, für die Quake 3 kein Fundstück hat,
liegen in der Regel „Original“ dort, wo die passende Munition liegt: Eine Kiste Patronen ist Dooms Chaingun, bis man sie hat.
*/
int BG_EraItemGun( int type, int tag, int era, int owned ) {
	static const byte	guns[ERA_COUNT][WP_BFG + 1] = {
		[ERA_DOOM] = { [WP_GRENADE_LAUNCHER] = WP_ERA_SHOTGUN, [WP_LIGHTNING] = WP_MACHINEGUN, [WP_RAILGUN] = WP_ERA_EXTRA },
		[ERA_Q1] = { [WP_RAILGUN] = WP_MACHINEGUN, [WP_BFG] = WP_LIGHTNING }, [ERA_Q2] = { [WP_LIGHTNING] = WP_ERA_SIDEARM }, [ERA_UT] = { [WP_LIGHTNING] = WP_ERA_EXTRA },
		[ERA_DUKE] = { [WP_LIGHTNING] = WP_PLASMAGUN, [WP_RAILGUN] = WP_BFG }, [ERA_U4] = { [WP_LIGHTNING] = WP_ERA_EXTRA }, [ERA_TUROK] = { [WP_LIGHTNING] = WP_ERA_SIDEARM },
		[ERA_ET] = { [WP_GRENADE_LAUNCHER] = WP_ERA_SHOTGUN }, [ERA_EF] = { [WP_LIGHTNING] = WP_ERA_SHOTGUN },
	}, boxes[ERA_COUNT][WP_BFG + 1] = {
		[ERA_DOOM] = { [WP_MACHINEGUN] = WP_MACHINEGUN }, [ERA_Q1] = { [WP_MACHINEGUN] = WP_MACHINEGUN }, [ERA_Q2] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SHOTGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_EXTRA },
		[ERA_UT] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_SHOTGUN }, [ERA_DUKE] = { [WP_MACHINEGUN] = WP_MACHINEGUN }, [ERA_U4] = { [WP_MACHINEGUN] = WP_MACHINEGUN }, [ERA_TUROK] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_LIGHTNING] = WP_ERA_EXTRA },
		[ERA_HEXEN] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SHOTGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_EXTRA, [WP_LIGHTNING] = WP_ERA_SIDEARM, [WP_PLASMAGUN] = WP_ERA_SIDEARM },
		[ERA_ET] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_LIGHTNING] = WP_ERA_EXTRA },
		[ERA_EF] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_EXTRA, [WP_PLASMAGUN] = WP_ERA_SIDEARM, [WP_LIGHTNING] = WP_ERA_SHOTGUN },
	};
	int	w;

	era = BG_Era( era );
	if ( tag < WP_GAUNTLET || tag > WP_BFG || ( type != IT_WEAPON && ( type != IT_AMMO || bg_arsenal != ORIGINAL ) ) ) {
		return 0;
	}
	if ( type == IT_AMMO ) {
		w = boxes[era][tag];
		return owned & ( 1 << w ) ? 0 : w;
	}
	return bg_arsenal == ORIGINAL ? guns[era][tag] ? guns[era][tag] : tag : BG_EraItemWeapon( tag, era );
}

// v(t+dt) = ziel + (v - ziel) * e^(-reibung dt), unabhängig von der Bildrate. Doom: 3,445
void BG_DoomMove( vec3_t velocity, const vec3_t target, float friction, float dt ) {
	int		i;
	float	k = exp( -friction * dt );

	for ( i = 0 ; i < 3 ; i++ ) {
		velocity[i] = target[i] + ( velocity[i] - target[i] ) * k;
	}
}

// Unreal am Boden: feste Beschleunigung bis zum Höchsttempo, Reibung dreht nur die Richtung. Ohne Taste bremst sie doppelt.
void BG_UnrealMove( vec3_t velocity, const vec3_t dir, float maxSpeed, float accel, float friction, float dt ) {
	float	speed = VectorLength( velocity ), k = exp( -friction * dt );
	int		i;

	if ( maxSpeed < 1 ) {
		VectorScale( velocity, k * k, velocity );
		return;
	}
	for ( i = 0 ; i < 3 ; i++ ) {
		velocity[i] = dir[i] * ( speed + accel * dt ) + ( velocity[i] - dir[i] * speed ) * k;
	}
	speed = VectorLength( velocity );
	if ( speed > maxSpeed ) {
		VectorScale( velocity, maxSpeed / speed, velocity );
	}
}

// Turok 2 zieht das Tempo auf jeder Achse des Blicks einzeln an und bremst schneller, als es beschleunigt. Seitlich läuft man
// schneller, schräg höchstens so schnell wie seitlich. In der Luft gilt dasselbe, nur ohne Taste fliegt man hier weiter
// (im Original steht fremder Schwung in einem eigenen Feld), sonst trüge kein Sprungfeld.
void BG_TurokMove( vec3_t velocity, const vec3_t forward, const vec3_t right, float fmove, float smove, float scale, qboolean air, float dt ) {
	const eraPhysics_t	*e = &bg_eraPhysics[1][ERA_TUROK];
	const float			*axis[2] = { forward, right }, key[2] = { fmove / 127, smove / 127 }, max[2] = { e->speed, e->side };
	float				before = VectorLength( velocity ), after, v, want, step;
	int					i;

	if ( air && !fmove && !smove ) {
		return;
	}
	for ( i = 0 ; i < 2 ; i++ ) {
		v = DotProduct( velocity, axis[i] );
		want = key[i] * max[i] * scale;
		if ( air && v * want > 0 && fabs( v ) > fabs( want ) ) {
			continue;	// schneller als zu Fuß: vom Sprungfeld oder von einem Treffer
		}
		step = ( key[i] ? 749 : 1123 ) * dt;
		VectorMA( velocity, Com_Clamp( -step, step, want - v ), axis[i], velocity );
	}
	after = VectorLength( velocity );
	before = MAX( before, e->side * scale );
	if ( !air && after > before ) {
		VectorScale( velocity, before / after, velocity );
	}
}

// Waagerechte Achse für das Schrotmuster. Server und Client rechnen damit identisch.
void BG_ShotgunAxis( const vec3_t forward, vec3_t right, vec3_t up ) {
	VectorSet( right, forward[1], -forward[0], 0 );
	if ( VectorNormalize( right ) < 0.01 ) {
		PerpendicularVector( right, forward );
	}
	CrossProduct( right, forward, up );
}

/*
Multiverse: Quer zur längeren Seite der Map liegen Streifen, jeder gehört einer Ära. Sie wandern, sodass jeder Ort nach ZONE_TIME im nächsten liegt.
at: 0 bis 1 entlang der Seite. Zugleich liegen höchstens „zones“ Streifen auf der Map, zu Beginn gleich große.
Am Rand laufen die Grenzen schneller als in der Mitte, damit der Rest eines Streifens nicht lange in der Ecke steht.
*/
int BG_ZoneBand( float at, int msec, int zones ) {
	at = Com_Clamp( 0, 1, at );
	return (int)( at * at * ( 3 - 2 * at ) * ( zones - 1 ) + 0.5f + (float)msec / ZONE_TIME );
}
