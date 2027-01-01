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
		{ 320, 320, 6, 10, 800, 270, 18, 26, 450 },
		{ 320, 320, 4, 10, 800, 270, 18, 26, 450 },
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
		{ 366, 366, 0, 0, 800, 350, 20, 24, 0 },	// Blood: Schub 0x4000 je Tic gegen 0x2a00 Bremse, Sprung 0xbaaaa, Schwerkraft 58254, durch 16 wie die Maps. Geschätzt: Stufe und Augen
		{ 270, 270, 4, 10, 800, 268, 18, 30, 459 },	// Half-Life: sv_maxspeed im Mehrspieler, Sprung 45 hoch, beim Absprung höchstens das 1,7-Fache. Augen im Original 40, unsere Köpfe stoßen früher an
		{ 320, 320, 8, 10, 760, 260, 20, 28, 0 },	// Unreal mal 0,8: läuft und springt wie UT
		{ 300, 300, 6, 10, 800, 270, 18, 27, 0 },	// Blood II mal 0,7 wie die Maps. Alles geschätzt, die Werte stehen nicht in den Dateien
		{ 500, 500, 6, 10, 781, 281, 18, 30, 0 },	// Aliens versus Predator: 25,4 mm je Einheit, der Predator. Geschätzt: Reibung und Augen, im Original ist er größer als unsere Türen
		{ 234, 234, 6, 10, 700, 250, 18, 26, 0 },	// SiN läuft mit der Engine von Quake 2, mal 0,78 wie die Maps. Geschätzt: der Sprung, er reicht wie in Quake 3 auf Kisten
		{ 205, 205, 6, 10, 608, 240, 18, 27, 0 },	// Deus Ex mal 0,64 wie die Maps: Lauftempo und Schwerkraft aus DeusEx.u. Geschätzt: der Sprung, er reicht wie in Quake 3 auf Kisten
	},
};

const char *const eraName[ERA_COUNT] = { "DOOM", "QUAKE", "QUAKE II", "QUAKE III", "UT99", "DUKE NUKEM", "UT2004", "TUROK 2", "HEXEN II", "ENEMY TERRITORY", "ELITE FORCE II", "BLOOD", "HALF-LIFE", "UNREAL", "BLOOD II", "ALIENS VS. PREDATOR", "SIN", "DEUS EX" };

int BG_Era( int era ) {
	era = IS_MARINE( era ) ? ERA_AVP : era;
	return era < 0 || era >= ERA_COUNT ? ERA_Q3 : era;
}

int BG_EraArms( int era ) {
	return IS_MARINE( era ) ? ERA_COUNT : BG_Era( era );
}

// Capture the Flag: Wer warf im Original eine Scheibe und sprang ihr nach? Elite Force II bekommt sie als Transporter, alle anderen, auch das erste Unreal, haben den Haken
qboolean BG_EraPorter( int era ) {
	era = BG_Era( era );
	return era == ERA_UT || era == ERA_U4 || era == ERA_EF;
}

const eraPhysics_t *BG_EraPhysics( int era, int real ) {
	return &bg_eraPhysics[real ? 1 : 0][BG_Era( era )];
}

bomb_t BG_EraBomb( int weapon, int era ) {
	switch ( BG_Era( era ) ) {
	case ERA_DUKE:	return weapon == WP_ERA_EXTRA ? BOMB_WIRE : BOMB_NONE;
	case ERA_BLOOD:
	case ERA_B2:	return weapon == WP_ERA_FOUR ? BOMB_PROX : weapon == WP_ERA_FIVE ? BOMB_REMOTE : BOMB_NONE;
	case ERA_HL:	return weapon == WP_ERA_FOUR ? BOMB_REMOTE : weapon == WP_ERA_FIVE ? BOMB_WIRE : weapon == WP_ERA_SHOTGUN ? BOMB_SNARK : BOMB_NONE;
	case ERA_SIN:	return weapon == WP_ERA_FOUR ? BOMB_REMOTE : BOMB_NONE;
	case ERA_DX:	return weapon == WP_ERA_FOUR ? BOMB_PROX : BOMB_NONE;	// LAM
	case ERA_TUROK:	return weapon == WP_ERA_SHOTGUN ? BOMB_PROX : BOMB_NONE;
	}
	return BOMB_NONE;
}

// Abstand der Schüsse in Millisekunden
int BG_EraFireTime( int weapon, int era, int ssg ) {
	static const short	late[ARMS_COUNT][WP_NUM_WEAPONS] = {
		[ERA_DUKE] = { [WP_ERA_FOUR] = 500, [WP_ERA_FIVE] = 133, [WP_ERA_EXTRA] = 1000 }, [ERA_BLOOD] = { [WP_ERA_FOUR] = 900, [WP_ERA_FIVE] = 900 },
		[ERA_HL] = { [WP_ERA_FOUR] = 700, [WP_ERA_FIVE] = 1000, [WP_ERA_SHOTGUN] = 500 }, [ERA_HEXEN] = { [WP_ERA_FOUR] = 500, [WP_ERA_FIVE] = 600 },
		[ERA_UT] = { [WP_ERA_FOUR] = 150, [WP_ERA_FIVE] = 220 }, [ERA_U4] = { [WP_ERA_FOUR] = 90, [WP_ERA_SHOTGUN] = 900 },
		[ERA_TUROK] = { [WP_ERA_FOUR] = 1000, [WP_ERA_SHOTGUN] = 900 }, [ERA_EF] = { [WP_ERA_FOUR] = 330, [WP_ERA_FIVE] = 300 },
		[ERA_B2] = { [WP_ERA_SIDEARM] = 400, [WP_ERA_EXTRA] = 700, [WP_ERA_FOUR] = 900, [WP_ERA_FIVE] = 900 },
		[ERA_SIN] = { [WP_ERA_FOUR] = 700 }, [ERA_DX] = { [WP_ERA_FOUR] = 900 },
		[ERA_AVP] = { [WP_MACHINEGUN] = 200, [WP_SHOTGUN] = 500, [WP_ERA_FIVE] = 700 },	// einzelne Bolzen und Speere: seltener, dafür stärker
		[ERA_COUNT] = { [WP_SHOTGUN] = 500, [WP_ERA_SIDEARM] = 250, [WP_ERA_EXTRA] = 66 },	// der Marine: Pistole, zwei Pistolen, Minigun
	};
	const eraOrig_t	*o = BG_EraOrig( weapon, era );

	if ( o && o->time ) {
		return o->time;
	}
	if ( late[BG_EraArms( era )][weapon] ) {
		return late[BG_EraArms( era )][weapon];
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
	if ( era == ERA_HL && weapon == WP_BFG ) {	// die Tau Cannon trifft sofort
		return 700;
	}
	switch ( weapon ) {
	case WP_GAUNTLET:			return BLASTER( era ) ? 500 : 400;
	case WP_SHOTGUN:			return era == ERA_DOOM && ssg ? 1600 : 1000;
	case WP_ROCKET_LAUNCHER:
	case WP_GRENADE_LAUNCHER:	return 800;
	case WP_RAILGUN:			return SNIPER( era ) ? 660 : 1500;
	case WP_BFG:				return era == ERA_Q3 || era == ERA_DUKE ? 200 : 1200;	// Dukes Devastator feuert Salven
	case WP_ERA_SHOTGUN:		return era == ERA_UT || era == ERA_U1 ? 400 : 700;
	case WP_ERA_SIDEARM:		return era == ERA_DOOM ? 350 : era == ERA_UT ? 380 : era == ERA_DUKE ? 230 : era == ERA_U4 ? 160 : era == ERA_TUROK || era == ERA_BLOOD ? 600 : era == ERA_HL || era == ERA_U1 || era == ERA_SIN || era == ERA_DX ? 400 : 60;
	case WP_ERA_EXTRA:			return era == ERA_DOOM ? 110 : UNREAL( era ) || era == ERA_EF || era == ERA_HL || era == ERA_SIN || era == ERA_DX ? 700 : 900;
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
	static const eraAlt_t	alt[16][WP_NUM_WEAPONS] = {
		{	// Unreal Tournament
			[WP_GAUNTLET] = { 250 }, [WP_ERA_SIDEARM] = { 190, 1 }, [WP_MACHINEGUN] = { 60, 1 }, [WP_SHOTGUN] = { 1000, 1 }, [WP_PLASMAGUN] = { 100, 1 },
			[WP_GRENADE_LAUNCHER] = { 800, 1, 5, 300 }, [WP_ROCKET_LAUNCHER] = { 500, 1, 6, 700 }, [WP_ERA_SHOTGUN] = { 900, 1 }, [WP_ERA_EXTRA] = { 800, 1 },
			[WP_RAILGUN] = { 0 }, [WP_BFG] = { 1200, 1 }, [WP_ERA_FOUR] = { 700 }, [WP_ERA_FIVE] = { 110, 1 }
		}, {	// UT2004
			[WP_GAUNTLET] = { 0 }, [WP_ERA_SIDEARM] = { 1000, 5 }, [WP_MACHINEGUN] = { 200, 1 }, [WP_SHOTGUN] = { 1000, 1 }, [WP_PLASMAGUN] = { 100, 1 },
			[WP_GRENADE_LAUNCHER] = { 800, 1, 5, 300 }, [WP_ROCKET_LAUNCHER] = { 500, 1, 3, 700 }, [WP_ERA_EXTRA] = { 800, 1 },
			[WP_RAILGUN] = { 0 }, [WP_BFG] = { 1200, 1 }, [WP_ERA_FOUR] = { 1000, 5 }
		}, {	// Elite Force II, zuletzt mit den Kosten des Originals
			[WP_GAUNTLET] = { 950 }, [WP_ERA_SIDEARM] = { 330, 5 }, [WP_MACHINEGUN] = { 750, 6 }, [WP_SHOTGUN] = { 750, 7 }, [WP_PLASMAGUN] = { 550, 5 }, [WP_ROCKET_LAUNCHER] = { 1500, 1 },
			[WP_LIGHTNING] = { 50, 2 }, [WP_ERA_SHOTGUN] = { 1000, 20 }, [WP_ERA_EXTRA] = { 1000, 6 }, [WP_RAILGUN] = { 0 }, [WP_ERA_FOUR] = { 330, 5, 4, 400 }, [WP_ERA_FIVE] = { 700, 8 }
		}, {
			[WP_GAUNTLET] = { 950 }, [WP_ERA_SIDEARM] = { 330, 5 }, [WP_MACHINEGUN] = { 750, 6 }, [WP_SHOTGUN] = { 750, 7 }, [WP_PLASMAGUN] = { 550, 5 }, [WP_ROCKET_LAUNCHER] = { 1500, 20 },
			[WP_LIGHTNING] = { 50, 2 }, [WP_ERA_SHOTGUN] = { 1000, 20 }, [WP_ERA_EXTRA] = { 1000, 6 }, [WP_RAILGUN] = { 0 }, [WP_ERA_FOUR] = { 330, 12, 4, 625 }, [WP_ERA_FIVE] = { 250, 20 }
		}, {	// Half-Life: Glock schnell, Granate der MP5, beide Läufe, Zielfernrohr der Armbrust. shortcut: Die Granaten der MP5 kosten Patronen, einen eigenen Vorrat haben sie nicht
			[WP_ERA_SIDEARM] = { 200, 1 }, [WP_MACHINEGUN] = { 1000, 15 }, [WP_SHOTGUN] = { 1500, 2 }, [WP_ERA_FOUR] = { 700, 1 },	// noch ein Satchel, das erste Feuer zündet
			[WP_BFG] = { 500, 1, 5, 300 }	// shortcut: voll geladen schießt die Tau Cannon von selbst, im Original hielt man sie bis zu zehn Sekunden
		}, {	// Blood: beide Läufe, Balanced verdoppelt mit dem Schaden auch den Abstand. Tommy Gun im Schwenk, Starburst, hüpfendes Napalm, Kugelblitz, geworfene Dose, Puppe gegen alle in Sicht
			[WP_SHOTGUN] = { 2000, 2 }, [WP_ERA_FIVE] = { 900, 1 },	// noch ein Bündel, das erste Feuer zündet
			[WP_MACHINEGUN] = { 100, 1 }, [WP_ERA_SIDEARM] = { 1600, 3 }, [WP_ROCKET_LAUNCHER] = { 1600, 3 }, [WP_PLASMAGUN] = { 800, 8 }, [WP_LIGHTNING] = { 1000, 20 }, [WP_RAILGUN] = { 1500, 2 }
		}, {	// Unreal: Dispersion Pistol lädt auf, AutoMag quer gehalten, Stinger mit fünf Splittern, die Klinge des Razorjack folgt dem Blick
			[WP_GAUNTLET] = { 600, 0, 5, 350 }, [WP_ERA_SIDEARM] = { 200, 1 }, [WP_MACHINEGUN] = { 60, 1 }, [WP_SHOTGUN] = { 1000, 1 }, [WP_PLASMAGUN] = { 800, 5 },
			[WP_GRENADE_LAUNCHER] = { 800, 1, 5, 300 }, [WP_ROCKET_LAUNCHER] = { 500, 1, 6, 700 }, [WP_ERA_SHOTGUN] = { 700, 1 }, [WP_ERA_EXTRA] = { 700, 1 },
			[WP_RAILGUN] = { 0 }
		}, {	// Blood II: Beretta schnell, Granate des M16, beide Läufe, Leuchtkugeln im Fächer, Kugelblitz, vier Napalmkugeln, schwere Granate, brennendes Spray, noch ein Bündel. Zuletzt mit Takt und Kosten des Originals
			[WP_GAUNTLET] = { 950 }, [WP_ERA_SIDEARM] = { 200, 1 }, [WP_MACHINEGUN] = { 1000, 15 }, [WP_SHOTGUN] = { 2000, 2 }, [WP_ERA_SHOTGUN] = { 1500, 3 }, [WP_PLASMAGUN] = { 800, 8 },
			[WP_ROCKET_LAUNCHER] = { 1600, 2 }, [WP_GRENADE_LAUNCHER] = { 1000, 2 }, [WP_LIGHTNING] = { 700, 14 }, [WP_RAILGUN] = { 0 }, [WP_ERA_FIVE] = { 900, 1 }
		}, {
			[WP_GAUNTLET] = { 1066 }, [WP_ERA_SIDEARM] = { 500, 1 }, [WP_MACHINEGUN] = { 450, 5 }, [WP_SHOTGUN] = { 1000, 2 }, [WP_ERA_SHOTGUN] = { 1500, 8 }, [WP_PLASMAGUN] = { 1000, 25 },
			[WP_ROCKET_LAUNCHER] = { 1000, 10 }, [WP_GRENADE_LAUNCHER] = { 1000, 5 }, [WP_LIGHTNING] = { 1000, 1 }, [WP_RAILGUN] = { 0 }, [WP_ERA_FIVE] = { 900, 1 }
		}, {	// Aliens versus Predator: schwerer Hieb, geladener Schuss des Plasma Caster. Zuletzt mit den Kosten des Originals
			[WP_GAUNTLET] = { 950 }, [WP_PLASMAGUN] = { 1000, 8 }
		}, {
			[WP_GAUNTLET] = { 1200 }, [WP_PLASMAGUN] = { 1000, 25 }
		}, {	// SiN: Zielfernrohr, noch eine Spider Mine, das erste Feuer zündet. shortcut: Die Granaten des HV Gun sind eine eigene Waffe statt sein zweites Feuer
			[WP_RAILGUN] = { 0 }, [WP_ERA_FOUR] = { 700, 1 }
		}, {	// der Marine: Granate der Pulse Rifle. shortcut: Sie kostet Patronen wie bei der MP5, einen eigenen Vorrat hat sie nicht
			[WP_MACHINEGUN] = { 1000, 15 }
		}, {
			[WP_MACHINEGUN] = { 1000, 20 }
		}, {	// Half-Life mit Takt und Kosten des Originals, samt den schnellen Hornissen
			[WP_ERA_SIDEARM] = { 200, 1 }, [WP_MACHINEGUN] = { 1000, 15 }, [WP_SHOTGUN] = { 1500, 2 }, [WP_ERA_FOUR] = { 700, 1 }, [WP_PLASMAGUN] = { 100, 1 }, [WP_BFG] = { 500, 3, 5, 300 }
		}, {	// Blood ebenso. Die Schrotflinte: ein Schuss und das Nachladen. Die Puppe verbraucht alles, siehe FireAltBlood
			[WP_SHOTGUN] = { 916, 2 }, [WP_ERA_FIVE] = { 900, 1 },
			[WP_MACHINEGUN] = { 67, 1 }, [WP_ERA_SIDEARM] = { 533, 8 }, [WP_ROCKET_LAUNCHER] = { 1000, 12 }, [WP_PLASMAGUN] = { 800, 35 }, [WP_LIGHTNING] = { 1000, 80 }, [WP_RAILGUN] = { 1500, 1 }
		}
	};
	static const eraAlt_t	scope = { 0 };
	const int				row = IS_MARINE( era ) ? 12 : 9;

	era = BG_Era( era );
	if ( SCOPED( weapon, era ) && bg_arsenal && ( BG_EraWeapons( era ) & 1 << weapon ) ) {
		return &scope;
	}
	if ( era == ERA_EF ) {
		return bg_arsenal && ( alt[2][weapon].time || weapon == WP_RAILGUN ) ? &alt[bg_arsenal == ORIGINAL ? 3 : 2][weapon] : NULL;
	}
	if ( era == ERA_B2 ) {
		return bg_arsenal && ( alt[7][weapon].time || weapon == WP_RAILGUN ) ? &alt[bg_arsenal == ORIGINAL ? 8 : 7][weapon] : NULL;
	}
	if ( era == ERA_AVP ) {
		return bg_arsenal && alt[row][weapon].time ? &alt[row + ( bg_arsenal == ORIGINAL )][weapon] : NULL;
	}
	if ( era == ERA_DX ) {	// Zielfernrohr. shortcut: Die 20-mm-Granaten des Sturmgewehrs sind eine eigene Waffe statt sein zweites Feuer
		return bg_arsenal && weapon == WP_RAILGUN ? &alt[11][weapon] : NULL;
	}
	if ( era == ERA_SIN ) {
		return bg_arsenal && ( weapon == WP_RAILGUN || weapon == WP_ERA_FOUR ) ? &alt[11][weapon] : NULL;
	}
	if ( era == ERA_HL || era == ERA_BLOOD ) {
		const eraAlt_t	*a = &alt[( bg_arsenal == ORIGINAL ? 14 : 4 ) + ( era == ERA_BLOOD )][weapon];

		return bg_arsenal && a->time ? a : NULL;
	}
	return ( UNREAL( era ) || ( era == ERA_ET && weapon == WP_RAILGUN ) ) && bg_arsenal && ( BG_EraWeapons( era ) & 1 << weapon ) ? &alt[era == ERA_U1 ? 6 : era == ERA_U4][weapon] : NULL;
}

// Waffe wegstecken und ziehen. Quake 1 wechselt sofort, Doom schiebt sie mit 6 Punkten je Tic aus dem Bild.
void BG_EraSwitchTime( int era, int real, int *drop, int *raise ) {
	static const short	time[ERA_COUNT][2] = { { 457, 457 }, { 0, 0 }, { 400, 500 }, { 200, 250 }, { 200, 250 }, { 350, 350 }, { 330, 330 }, { 470, 530 }, { 250, 250 }, { 250, 250 }, { 250, 250 }, { 225, 225 }, { 250, 500 }, { 250, 250 }, { 250, 300 }, { 250, 250 }, { 250, 250 }, { 250, 250 } };
	era = real ? BG_Era( era ) : ERA_Q3;
	*drop = time[era][0];
	*raise = time[era][1];
}

float BG_EraMissileSpeed( int weapon, int era, int real ) {
	static const float rocket[2][ERA_COUNT] = { { 850, 950, 850, 900, 850, 900, 850, 850, 900, 900, 850, 850, 900, 850, 850, 850, 850, 850 }, { 700, 1000, 650, 900, 720, 1046, 972, 900, 1000, 2500, 715, 1000, 1200, 720, 875, 790, 507, 960 } };
	static const float grenade[ERA_COUNT] = { 700, 600, 600, 700, 670, 600, 670, 650, 540, 700, 900, 650, 700, 640, 700, 700, 600, 640 }, bfg[ERA_COUNT] = { 875, 875, 500, 2000, 480, 1046, 720, 600, 800, 1000, 500, 900, 2000, 500, 500, 500, 600, 700 };
	static const float energy[2][ERA_COUNT] = { { 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500 }, { 875, 1000, 1000, 2000, 1160, 1248, 1800, 1500, 1000, 1500, 877, 1800, 600, 1280, 700, 2580, 1100, 960 } };
	era = BG_Era( era );
	real = real || bg_arsenal == ORIGINAL;
	switch ( weapon ) {
	case WP_ROCKET_LAUNCHER:	return rocket[real][era];
	case WP_MACHINEGUN:			return era == ERA_AVP ? real ? 1290 : 2000 : 1000;	// Plasma Pistol, Q1-Nagel
	case WP_PLASMAGUN:			return energy[real][era];
	case WP_GRENADE_LAUNCHER:	return grenade[era];
	case WP_BFG:				return bfg[era];
	case WP_RAILGUN:			return real ? 240 : 400;	// Cerebral Bore sucht sich ihr Ziel, im Original ist sie langsamer als ein Läufer
	case WP_ERA_SHOTGUN:		return era == ERA_ET ? real ? 2000 : 1400 : era == ERA_B2 || era == ERA_SIN ? 1400 : 1000;	// Gewehrgranate, Leuchtkugel, Speer, sonst Klinge und Bolzen
	case WP_ERA_SIDEARM:		return era == ERA_HEXEN ? 1200 : 2500;	// Eiskeule, Plasma Rifle aus Turok 2
	case WP_ERA_EXTRA:			return era == ERA_HEXEN ? 900 : era == ERA_DX ? 1600 : 1000;	// Axt, Armbrust
	case WP_ERA_FOUR:			return era == ERA_EF ? 747 : 1248;	// geladener Disruptor, Schrumpfer
	case WP_ERA_FIVE:			return 780;		// Drull Staff
	default:					return 1000;	// Q1-Nagel, Q2-Blaster
	}
}

// Halbe Streubreite, gleiche Einheit wie DEFAULT_SHOTGUN_SPREAD
void BG_EraShotgunSpread( int weapon, int era, int real, float *r, float *u ) {
	static const float spread[ERA_COUNT][2] = { { 1622, 1019 }, { 1147, 655 }, { 1400, 500 }, { 700, 700 }, { 1000, 1000 }, { 900, 700 }, { 1000, 1000 }, { 1300, 330 }, { 819, 819 }, { 700, 700 }, { 520, 520 }, { 750, 250 }, { 700, 350 }, { 1000, 1000 }, { 900, 700 }, { 700, 700 }, { 700, 700 }, { 500, 500 } };
	static const float single[ERA_COUNT][2] = { { 811, 0 }, { 328, 328 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 } };
	const float	*s;

	era = real || bg_arsenal == ORIGINAL ? BG_Era( era ) : ERA_Q3;
	s = weapon == WP_ERA_SHOTGUN ? single[era] : spread[era];
	*r = s[0];
	*u = s[1];
}

// Bis zu dieser Health bleibt eine Leiche liegen, darunter ist sie in Stücken. Ob es dazu kommt, entscheidet Gibs() in g_combat.c
int BG_EraGibHealth( int era ) {
	static const short	health[ERA_COUNT] = {
		-101,	// Doom: unter -100, P_KillMobj
		-41,	// Quake: unter -40, PlayerDie
		-41,	// Quake 2: unter -40, player_die
		-40,
		-81,	// UT: unter -80 immer, darüber gewürfelt
		-40,	// Duke: nur Explosionen, die Zahl trennt bloß Client und Server
		-81,	// UT2004: Leichen unter -80
		-40,	// geschätzt
		-41,	// geschätzt, wie Quake
		-175,	// Enemy Territory: GIB_HEALTH
		-40,	// geschätzt, das Original löst nach der Waffe auf
		-40,	// Blood: nur Explosionen
		-31,	// Half-Life: unter -30, GIB_HEALTH_VALUE
		-81,	// Unreal wie UT
		-40,	// Blood II: geschätzt
		-40,	// Aliens versus Predator: geschätzt
		-40,		// SiN: geschätzt wie Quake 2
		-40		// Deus Ex: geschätzt
	};
	return health[BG_Era( era )];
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
int bg_eraHealth, bg_instagib, bg_pureDoom, bg_mapEra = -1, bg_mapGuns;

#define B( w )	( 1 << WP_##w )
#define FAIR	( B( GAUNTLET ) | B( MACHINEGUN ) | B( SHOTGUN ) | B( PLASMAGUN ) | B( ROCKET_LAUNCHER ) )

#define NEW		( B( ERA_FOUR ) | B( ERA_FIVE ) )

int BG_EraWeapons( int era ) {
	static const int all[ARMS_COUNT] = {
		FAIR | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( ERA_SHOTGUN ),
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ),
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | NEW,	// Kettensäge, zwei Enforcer
		FAIR | B( GRENADE_LAUNCHER ) | B( BFG ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | NEW,	// Laser Tripbomb, Shrinker, Expander
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | B( ERA_FOUR ),	// altes Scharfschützengewehr, zwei Assault Rifles
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | B( ERA_FOUR ),	// Flammenwerfer, PFM Layer, Shredder
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | NEW,	// Vorpal Sword, Kriegshammer
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | NEW,	// Romulan Disruptor, Drull Staff
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SIDEARM ) | NEW,	// Proximity und Remote TNT
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | NEW,	// Snark, Satchel, Tripmine
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | NEW,	// Proximity und Remote Bomb
		FAIR | B( ERA_FIVE ),	// Combistick
		FAIR | B( GRENADE_LAUNCHER ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | B( ERA_FOUR ),	// Spider Mine
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) | B( ERA_SHOTGUN ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ) | B( ERA_FOUR ),	// Deus Ex: LAM
		FAIR | B( GRENADE_LAUNCHER ) | B( LIGHTNING ) | B( BFG ) | B( ERA_SIDEARM ) | B( ERA_EXTRA ),	// der Marine: Flammenwerfer, Skeeter, zwei Pistolen, Minigun
	};
	return all[BG_EraArms( era )] & ( bg_arsenal ? -1 : FAIR | B( RAILGUN ) );	// die sechste Waffe liegt nur auf manchen Karten, siehe Era_FitRail
}

// Hexen II kennt nur zwei Vorräte: blaues Mana (WP_PLASMAGUN) und grünes (WP_SHOTGUN). Manche Waffen kosten beides gleich viel, das ist ihr zweiter Vorrat.
#define BOTH	( B( MACHINEGUN ) | B( LIGHTNING ) | B( RAILGUN ) | B( BFG ) )
int BG_EraPool2( int weapon, int era ) {
	return bg_arsenal && BG_Era( era ) == ERA_HEXEN && ( BOTH & 1 << weapon ) ? WP_SHOTGUN : 0;
}

// Vorrat einer Waffe und was ein Schuss daraus kostet
int BG_EraPool( int weapon, int era, int *cost ) {
	// Die zuletzt dazugekommenen Waffen: Vorrat und Kosten bei „Full arsenal“, dort füllen ihn die Fundstücke von Quake 3 auf. Bei „Original“ hat jede ihren eigenen
	static const struct { byte pool, cost; } late[ERA_COUNT][WP_NUM_WEAPONS] = {
		[ERA_DUKE] = { [WP_ERA_EXTRA] = { WP_GRENADE_LAUNCHER, 1 }, [WP_ERA_FOUR] = { WP_PLASMAGUN, 10 }, [WP_ERA_FIVE] = { WP_PLASMAGUN, 1 } },
		[ERA_B2] = { [WP_ERA_FOUR] = { WP_GRENADE_LAUNCHER, 1 }, [WP_ERA_FIVE] = { WP_GRENADE_LAUNCHER, 1 } },
		[ERA_BLOOD] = { [WP_ERA_FOUR] = { WP_GRENADE_LAUNCHER, 1 }, [WP_ERA_FIVE] = { WP_GRENADE_LAUNCHER, 1 } },
		[ERA_HL] = { [WP_ERA_SHOTGUN] = { WP_GRENADE_LAUNCHER, 1 }, [WP_ERA_FOUR] = { WP_GRENADE_LAUNCHER, 1 }, [WP_ERA_FIVE] = { WP_GRENADE_LAUNCHER, 1 } },
		[ERA_SIN] = { [WP_ERA_FOUR] = { WP_GRENADE_LAUNCHER, 1 } }, [ERA_DX] = { [WP_ERA_FOUR] = { WP_GRENADE_LAUNCHER, 1 }, [WP_ERA_EXTRA] = { WP_LIGHTNING, 4 } },
		[ERA_U4] = { [WP_ERA_SHOTGUN] = { WP_RAILGUN, 1 } },
		[ERA_TUROK] = { [WP_ERA_SHOTGUN] = { WP_GRENADE_LAUNCHER, 1 }, [WP_ERA_FOUR] = { WP_SHOTGUN, 1 } },
		[ERA_EF] = { [WP_ERA_FOUR] = { WP_MACHINEGUN, 2 }, [WP_ERA_FIVE] = { WP_ERA_SHOTGUN, 2 } },
	};

	const qboolean	marine = IS_MARINE( era );

	*cost = 1;
	era = BG_Era( era );
	if ( !bg_arsenal || era == ERA_Q3 || weapon == SLIP_GUN ) {
		return weapon;
	}
	if ( marine ) {	// beide Pistolen aus einem Vorrat. Die Minigun hatte im Original eigene Patronen
		return weapon == WP_ERA_SIDEARM ? WP_SHOTGUN : weapon == WP_ERA_EXTRA && bg_arsenal != ORIGINAL ? WP_MACHINEGUN : weapon;
	}
	if ( era == ERA_HEXEN ? weapon >= WP_ERA_FOUR : era == ERA_AVP ? weapon == WP_ERA_FIVE : era == ERA_UT && weapon == WP_ERA_FOUR ) {	// Nahkampf
		return WP_GAUNTLET;
	}
	if ( weapon >= WP_ERA_FOUR && ( era == ERA_U4 ? weapon == WP_ERA_FOUR : era == ERA_UT ) ) {	// zwei in den Händen: Patronen der einzelnen
		return BG_EraPool( WP_ERA_SIDEARM, era, cost );
	}
	if ( late[era][weapon].pool ) {
		if ( bg_arsenal == ORIGINAL ) {
			*cost = era == ERA_EF ? weapon == WP_ERA_FOUR ? 3 : 5 : 1;
			return era == ERA_EF && weapon == WP_ERA_FIVE ? WP_ERA_SHOTGUN : weapon;	// Idryll
		}
		*cost = late[era][weapon].cost;
		return late[era][weapon].pool;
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
	if ( era == ERA_HL ) {	// Uran (WP_LIGHTNING) für Gluon Gun und Tau Cannon, 9 mm (WP_MACHINEGUN) für Glock und MP5
		if ( weapon == WP_BFG ) {
			*cost = bg_arsenal == ORIGINAL ? 2 : 10;
			return WP_LIGHTNING;
		}
		return weapon == WP_ERA_SIDEARM || ( weapon == WP_ERA_EXTRA && bg_arsenal != ORIGINAL ) ? WP_MACHINEGUN : weapon;
	}
	if ( era == ERA_B2 && ( weapon == WP_PLASMAGUN || weapon == WP_ERA_EXTRA || weapon == WP_BFG ) ) {	// Batterien für Tesla Cannon, Death-Ray und Singularity Cannon
		*cost = weapon == WP_BFG ? 50 : weapon == WP_PLASMAGUN ? bg_arsenal : bg_arsenal == ORIGINAL ? 1 : 5;
		return WP_PLASMAGUN;
	}
	if ( bg_arsenal == ORIGINAL && ( era == ERA_SIN ? weapon != WP_GAUNTLET : era == ERA_U4 || era == ERA_DX || BUILD( era ) ? weapon == WP_ERA_SIDEARM : ( era == ERA_UT || era == ERA_U1 || era == ERA_B2 ) && weapon == WP_ERA_SHOTGUN ) ) {
		return weapon;		// eigene Munition: Assault Rifle, Pistolen von Duke und Deus Ex, Leuchtpistolen, Ripper, Razorjack, alles in SiN
	}
	if ( bg_arsenal == ORIGINAL && era == ERA_AVP && ( weapon == WP_MACHINEGUN || weapon == WP_PLASMAGUN ) ) {	// die Energie des Predators
		*cost = weapon == WP_PLASMAGUN ? 10 : 2;
		return WP_PLASMAGUN;
	}
	if ( bg_arsenal == ORIGINAL && era == ERA_U4 && weapon == WP_PLASMAGUN ) {
		*cost = 2;
	}
	if ( MESH( era ) || BUILD( era ) ) {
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
	if ( ammo == 0 && ps->stats[STAT_BOMB] > 0 && BG_EraBomb( weapon, ps->generic1 ) == BOMB_REMOTE ) {
		return 1;	// zünden geht noch
	}
	return ammo < 0 ? -1 : ammo / cost;
}

// Welche eigene Waffe steht für ein Fundstück aus Quake 3? Danach richten sich Aussehen und Munition.
int BG_EraItemWeapon( int weapon, int era ) {
	const qboolean	marine = IS_MARINE( era );

	era = BG_Era( era );
	if ( !bg_arsenal ) {	// Doom, Quake 1 und Duke kennen nichts wie die Railgun: Dort liegt ihr Raketenwerfer
		return weapon == WP_RAILGUN && !( BG_EraWeapons( era ) & B( RAILGUN ) ) ? WP_ROCKET_LAUNCHER : weapon;
	}
	if ( marine ) {
		return weapon == WP_RAILGUN ? WP_ERA_EXTRA : weapon;
	}
	if ( era == ERA_AVP ) {	// dort gibt es keine Flächenwaffe außer dem Disc und keine Schiene außer dem Speer
		return weapon == WP_GRENADE_LAUNCHER || weapon == WP_BFG ? WP_ROCKET_LAUNCHER : weapon == WP_LIGHTNING ? WP_PLASMAGUN : weapon == WP_RAILGUN ? WP_SHOTGUN : weapon;
	}
	if ( !( BG_EraWeapons( era ) & ( 1 << weapon ) ) ) {
		switch ( weapon ) {
		case WP_GRENADE_LAUNCHER:	return WP_ERA_SHOTGUN;
		case WP_LIGHTNING:			return era == ERA_DOOM || era == ERA_DUKE ? WP_PLASMAGUN : MESH( era ) ? WP_ERA_EXTRA : WP_ERA_SIDEARM;
		case WP_RAILGUN:
		case WP_BFG:				return era == ERA_U1 ? WP_ROCKET_LAUNCHER : era == ERA_DOOM || era == ERA_DUKE ? WP_BFG : WP_LIGHTNING;
		}
	}
	return era == ERA_EF && weapon == WP_LIGHTNING ? WP_ERA_SHOTGUN : weapon;	// der Phaser braucht kein Fundstück
}

// Aufheben, Gutschreiben und die Vorhersage des Clients müssen sich einig sein
int BG_EraAmmoPools( int tag, int era ) {
	int	cost, main = BG_EraItemWeapon( tag, era ), pools = 1 << BG_EraPool( main, era, &cost ), gun;

	if ( BG_EraPool2( main, era ) ) {
		pools |= 1 << BG_EraPool2( main, era );
	}
	if ( bg_arsenal == ORIGINAL ) {	// auch für Waffen mit eigenem Vorrat, für die es keine Packung gibt: Ripper, Dukes Pistole, Assault Rifle
		gun = BG_EraItemGun( IT_AMMO, tag, era, 0 );
		if ( gun ) {
			pools |= 1 << BG_EraPool( gun, era, &cost );
			if ( BG_EraPool2( gun, era ) ) {
				pools |= 1 << BG_EraPool2( gun, era );
			}
		}
		if ( tag == WP_MACHINEGUN && ( BUILD( era ) || era == ERA_U4 || era == ERA_ET ) ) {
			pools |= 1 << BG_EraPool( WP_ERA_SIDEARM, era, &cost );
		}
	}
	return pools;
}

// Wie die "null" in worldSounds (cg_era.c) und CG_EraCustomSound: Was kein Spieler hört, hört auch kein Bot
qboolean BG_EraSilent( int event, int era ) {
	era = BG_Era( era );
	switch ( event ) {
	case EV_FOOTSTEP:
	case EV_FOOTSTEP_METAL:	return era == ERA_DOOM || era == ERA_Q1 || era == ERA_DUKE || era == ERA_HEXEN || era == ERA_BLOOD;
	case EV_FOOTSPLASH:
	case EV_FOOTWADE:
	case EV_SWIM:			return era == ERA_DOOM;
	case EV_JUMP:			return era == ERA_DOOM || era == ERA_DUKE || era == ERA_ET;
	}
	return qfalse;
}

// Doom zieht zwei Zufallszahlen voneinander ab, die Mitte trifft also öfter als der Rand
float BG_EraScatter( int era, int *seed ) {
	float	r = Q_crandom( seed );

	return bg_arsenal == ORIGINAL && BG_Era( era ) == ERA_DOOM ? ( r + Q_crandom( seed ) ) / 2 : r;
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

int BG_EraLimit( const playerState_t *ps, int pool ) {
	return BG_EraMaxAmmo( pool, ps->generic1 ) << ( bg_pureDoom && ps->stats[STAT_PACK] );
}

#define X( v )	( (v) * 3 / 2 )		// UT99 spielt Deathmatch ab Werk „Hardcore“: jeder Schaden mal 1,5

const eraOrig_t *BG_EraOrig( int weapon, int era ) {
	static const eraOrig_t	orig[ARMS_COUNT][WP_NUM_WEAPONS] = {
		[ERA_DOOM] = {	// linuxdoom 1.10, altdeath
			[WP_GAUNTLET] = { 2, 20, 2, 0, 0, 0, 486, .start = -1 }, [WP_ERA_EXTRA] = { 2, 20, 2, 0, 0, 0, 114 },
			[WP_ERA_SIDEARM] = { 5, 15, 5, 0, 0, 0, 400, .limit = 200, .start = 50 }, [WP_MACHINEGUN] = { 5, 15, 5, 0, 0, 0, 114, 0, 0, 20, 50, 200 },
			[WP_ERA_SHOTGUN] = { 5, 15, 5, 7, 0, 0, 1057, 0, 0, 8, 20, 50 }, [WP_SHOTGUN] = { 5, 15, 5, 20, 0, 0, 1457, 0, 0, 8, 20, 50 },	// 51 Tics: Beim Schließen (48) schießt A_ReFire neu, dann noch 3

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
			[WP_ERA_SHOTGUN] = { X( 30 ), X( 30 ), 1, 0, 0, 0, 409, 0, 0, 15, 25, 75 }, [WP_ERA_EXTRA] = { X( 40 ), X( 40 ), 1, 0, 0, 0, 764, 0, 0, 20, 10, 50 },
			[WP_ERA_FOUR] = { X( 20 ), X( 20 ), 1, 0, 0, 0, 300 }, [WP_ERA_FIVE] = { X( 17 ), X( 17 ), 1, 0, 0, 0, 195, .give = 30, .limit = 199 } },
		[ERA_DUKE] = {	// USER.CON und PLAYER.C, Atomic
			[WP_GAUNTLET] = { 10, 17, 1, 0, 0, 0, 383, .start = -1 }, [WP_ERA_SIDEARM] = { 6, 11, 1, 0, 0, 0, 167, 12, 900, 0, 12, 200, 48 }, [WP_MACHINEGUN] = { 9, 14, 1, 0, 0, 0, 100, 0, 0, 50, 50, 200 },
			[WP_SHOTGUN] = { 10, 15, 1, 7, 0, 0, 933, 0, 0, 10, 10, 50 }, [WP_PLASMAGUN] = { 20, 27, 1, 0, 0, 0, 133, 0, 0, 25, 25, 99 }, [WP_ROCKET_LAUNCHER] = { 105, 147, 1, 0, 140, 111, 667, 0, 0, 5, 5, 50 },
			[WP_GRENADE_LAUNCHER] = { 105, 140, 1, 0, 140, 156, 900, 0, 0, 5, 5, 50 }, [WP_BFG] = { 27, 39, 1, 0, 36, 56, 100, 0, 0, 15, 15, 99 },
			[WP_ERA_EXTRA] = { 100, 100, 1, 0, 100, 242, 615, 0, 0, 1, 1, 10 }, [WP_ERA_FOUR] = { .time = 423, .give = 10, .box = 5, .limit = 50 }, [WP_ERA_FIVE] = { 15, 15, 1, 0, 0, 0, 133, 0, 0, 20, 20, 50 } },
		[ERA_U4] = {	// XWeapons, Version 128
			[WP_GAUNTLET] = { 75, 75, 1, 0, 0, 0, 600, .start = -1 }, [WP_ERA_SIDEARM] = { 7, 7, 1, 0, 0, 0, 160, 0, 0, 0, 50, 200, 100 }, [WP_MACHINEGUN] = { 7, 8, 1, 0, 0, 0, 67, 0, 0, 150, 50, 300 },
			[WP_SHOTGUN] = { 13, 13, 1, 9, 0, 0, 895, 0, 0, 15, 10, 35 }, [WP_PLASMAGUN] = { 30, 30, 1, 0, 0, 0, 200, 0, 0, 70, 50, 220 }, [WP_ROCKET_LAUNCHER] = { 90, 90, 1, 0, 90, 158, 900, 0, 0, 12, 9, 30 },
			[WP_GRENADE_LAUNCHER] = { 39, 39, 1, 0, 39, 86, 330, 0, 0, 20, 20, 50 }, [WP_RAILGUN] = { 70, 70, 1, 0, 0, 0, 1600, 0, 0, 15, 10, 40 }, [WP_BFG] = { 1000, 1000, 1, 0, 1000, 1100, 1000, 0, 0, 1, 1, 1 },
			[WP_ERA_EXTRA] = { 45, 45, 1, 0, 0, 0, 700, 0, 0, 20, 10, 50 }, [WP_ERA_SHOTGUN] = { 60, 60, 1, 0, 0, 0, 1330, 0, 0, 15, 10, 35 },
			[WP_ERA_FOUR] = { 7, 7, 1, 0, 0, 0, 80, .give = 50, .limit = 200 } },
		[ERA_TUROK] = {	// Shredder, Flammenwerfer und PFM Layer sind geschätzt. Alles andere: Mehrspielerprogramm der CD. Mag 60 und Scorpion feuern Stöße zu dreien. War Blade: drei Treffer zu 30 je Hieb. Geschätzt: Klinge des Razor Wind. Takt des Firestorm aus dem Remaster
			[WP_GAUNTLET] = { 90, 90, 1, 0, 0, 0, 933, .start = -1 }, [WP_MACHINEGUN] = { 7, 7, 1, 0, 0, 0, 67, 3, 333, 50, 20, 300 }, [WP_SHOTGUN] = { 8, 8, 1, 13, 0, 0, 1267, 0, 0, 12, 12, 20 },
			[WP_PLASMAGUN] = { 20, 20, 1, 0, 0, 0, 125, 0, 0, 50, 50, 150 }, [WP_ERA_SIDEARM] = { 100, 100, 1, 0, 0, 0, 600, 0, 0, 50, 50, 150 }, [WP_ROCKET_LAUNCHER] = { 35, 35, 1, 0, 35, 100, 667, 3, 400, 6, 6, 12 },
			[WP_GRENADE_LAUNCHER] = { 100, 100, 1, 0, 100, 120, 1625, 0, 0, 5, 3, 10 }, [WP_RAILGUN] = { 70, 70, 1, 0, 0, 0, 867, 0, 0, 5, 3, 10 }, [WP_BFG] = { 200, 200, 1, 0, 200, 600, 1800, 0, 0, 1, 1, 5 },
			[WP_ERA_EXTRA] = { 70, 70, 1, 0, 0, 0, 1200, 0, 0, 10, 5, 20 }, [WP_ERA_FOUR] = { 10, 10, 1, 13, 0, 0, 1267, 0, 0, 12, 12, 20 },
			[WP_LIGHTNING] = { 5, 5, 1, 0, 0, 0, 50, 0, 0, 100, 50, 200 }, [WP_ERA_SHOTGUN] = { 150, 150, 1, 0, 150, 160, 1000, 0, 0, 3, 3, 10 } },
		// Hexen II: Programm und HexenC 1.11, Werte der Stufe 1. Mana 90 ist die Mitte der Klassen.
		// shortcut: Der Set Staff lädt nicht auf, sondern schießt immer halb geladen. Meteor und Knochen ohne Splitter.
		[ERA_HEXEN] = {
			[WP_GAUNTLET] = { 16, 28, 1, 0, 0, 0, 500, .start = -1 }, [WP_MACHINEGUN] = { 15, 25, 1, 0, 0, 0, 140, 0, 0, 25, 15, 90 }, [WP_SHOTGUN] = { 4, 5, 1, 5, 0, 0, 300, 0, 0, 25, 15, 90 },
			[WP_PLASMAGUN] = { 20, 25, 1, 0, 22, 62, 200, 0, 0, 25, 15, 90 }, [WP_ROCKET_LAUNCHER] = { 75, 75, 1, 0, 100, 140, 700, 0, 0, 25, 15, 90 }, [WP_GRENADE_LAUNCHER] = { 100, 100, 1, 0, 100, 140, 600, 0, 0, 25, 15, 90 },
			[WP_LIGHTNING] = { 14, 14, 1, 0, 0, 0, 100, 0, 0, 25, 15, 90 }, [WP_RAILGUN] = { 85, 85, 1, 0, 0, 0, 1000, 0, 0, 25, 15, 90 }, [WP_BFG] = { 30, 30, 1, 0, 0, 0, 500, 0, 0, 25, 15, 90 },
			[WP_ERA_SHOTGUN] = { 10, 10, 1, 0, 0, 0, 500, 0, 0, 25, 15, 90 }, [WP_ERA_SIDEARM] = { 10, 10, 1, 0, 0, 0, 150, 0, 0, 25, 15, 90 }, [WP_ERA_EXTRA] = { 30, 50, 1, 0, 0, 0, 350, 0, 0, 25, 15, 90 },
			[WP_ERA_FOUR] = { 20, 30, 1, 0, 0, 0, 500 }, [WP_ERA_FIVE] = { 15, 25, 1, 0, 0, 0, 500, .start = -1 } },	// Vorpal Sword: mit zwei blauem Mana zehn bis zwanzig mehr, siehe CheckGauntletAttack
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
			[WP_ERA_SHOTGUN] = { 15, 15, 1, 0, 0, 0, 150, 40, 700, 150, 50, 400 }, [WP_ERA_SIDEARM] = { 5, 6, 1, 0, 0, 0, 50, 90, 1000, 200, 50, 400 }, [WP_ERA_EXTRA] = { 30, 30, 1, 0, 0, 0, 500, 14, 550, 150, 50, 400 },
			[WP_ERA_FOUR] = { 20, 20, 1, 0, 0, 0, 330, .give = 200, .limit = 200 }, [WP_ERA_FIVE] = { 50, 50, 1, 0, 0, 0, 250, 8, 700, 100, 50, 400 } },	// Der Disruptor lädt sich selbst, siehe PM_Weapon
		// Blood: Der Takt steht in den Bildfolgen der Waffen (QAV), Schrot, Kugeln und Heugabel in den Tabellen des Spiels. Die Heugabel sticht mit vier Zinken zu je 17, die Schrotflinte lädt nach zwei Läufen.
		// Geschätzt: Napalm, TNT, Spraydose, Tesla, Life Leech, Leuchtkugel und die Packungen. shortcut: Die Voodoo-Puppe würfelt ihre vier Stiche, statt sie der Reihe nach zu setzen, und zielt nicht selbst.
		[ERA_BLOOD] = {
			[WP_GAUNTLET] = { 17, 68, 17, 0, 0, 0, 417, .start = -1 }, [WP_ERA_SIDEARM] = { 35, 35, 1, 0, 0, 0, 533, 0, 0, 12, 12, 100 }, [WP_MACHINEGUN] = { 12, 12, 1, 0, 0, 0, 67, 0, 0, 50, 100, 500 },
			[WP_SHOTGUN] = { 4, 4, 1, 16, 0, 0, 333, 2, 583, 8, 15, 100 }, [WP_PLASMAGUN] = { 15, 24, 1, 0, 0, 0, 100, 0, 0, 64, 32, 250 }, [WP_ROCKET_LAUNCHER] = { 50, 99, 1, 0, 70, 150, 525, 0, 0, 4, 6, 100 },
			[WP_GRENADE_LAUNCHER] = { 120, 120, 1, 0, 120, 180, 708, 0, 0, 5, 5, 50 }, [WP_LIGHTNING] = { 4, 4, 1, 0, 0, 0, 50, 0, 0, 80, 80, 480 }, [WP_BFG] = { 40, 40, 1, 0, 30, 60, 542, 0, 0, 35, 10, 100 },
			[WP_RAILGUN] = { 9, 34, 1, 0, 0, 0, 708, 0, 0, 100, 25, 100 }, [WP_ERA_FOUR] = { 120, 120, 1, 0, 120, 180, 708, 0, 0, 5, 5, 50 }, [WP_ERA_FIVE] = { 120, 120, 1, 0, 120, 180, 708, 0, 0, 5, 5, 50 } },
		// Half-Life: Werte des Mehrspielers aus dem SDK. Die Pause ist das Nachladen, es kommt von selbst, wenn das Magazin leer ist.
		// shortcut: keine halb leeren Magazine, die Schrotflinte lädt alle Patronen auf einmal. Die Armbrust schießt wie durch ihr Zielfernrohr. Geschätzt: Tempo der Rakete
		[ERA_HL] = {
			[WP_GAUNTLET] = { 25, 25, 1, 0, 0, 0, 500, .start = -1 }, [WP_ERA_SIDEARM] = { 12, 12, 1, 0, 0, 0, 300, 17, 1500, 17, 17, 250, 85 }, [WP_MACHINEGUN] = { 12, 12, 1, 0, 0, 0, 100, 50, 1500, 25, 50, 250 },
			[WP_SHOTGUN] = { 20, 20, 1, 4, 0, 0, 750, 8, 3000, 12, 12, 125 }, [WP_PLASMAGUN] = { 10, 10, 1, 0, 0, 0, 250, 0, 0, 8, 8, 8 }, [WP_ROCKET_LAUNCHER] = { 120, 120, 1, 0, 120, 300, 1500, 1, 2000, 2, 2, 5 },
			[WP_GRENADE_LAUNCHER] = { 100, 100, 1, 0, 100, 250, 1000, 0, 0, 5, 5, 10 }, [WP_LIGHTNING] = { 20, 20, 1, 0, 0, 0, 100, 0, 0, 20, 20, 100 }, [WP_BFG] = { 20, 20, 1, 0, 0, 0, 200, 0, 0, 20, 20, 100 },
			[WP_RAILGUN] = { 120, 120, 1, 0, 0, 0, 750, 5, 4500, 5, 5, 50 }, [WP_ERA_EXTRA] = { 40, 40, 1, 0, 0, 0, 750, 6, 2000, 6, 6, 36 },
			[WP_ERA_SHOTGUN] = { 10, 10, 1, 0, 0, 0, 300, 0, 0, 5, 5, 15 }, [WP_ERA_FOUR] = { 150, 150, 1, 0, 150, 375, 500, 0, 0, 1, 1, 5 }, [WP_ERA_FIVE] = { 150, 150, 1, 0, 150, 375, 300, 0, 0, 1, 1, 5 } },
		// Unreal: Werte aus UnrealShare und UnrealI (Fassung 227), Längen mal 0,8. Stinger und Minigun nennen ihren Takt selbst, bei allen anderen ist er
		// aus der Länge der Bildfolgen geschätzt, 30 Bilder je Sekunde. shortcut: Die Dispersion Pistol hat keinen eigenen Vorrat, die Rakete wird unterwegs nicht schneller.
		[ERA_U1] = {
			[WP_GAUNTLET] = { 15, 15, 1, 0, 0, 0, 300, .start = -1 }, [WP_ERA_SIDEARM] = { 17, 17, 1, 0, 0, 0, 430, 20, 1300, 20, 20, 200 }, [WP_MACHINEGUN] = { 8, 13, 1, 0, 0, 0, 130, 0, 0, 50, 50, 200 },
			[WP_SHOTGUN] = { 17, 17, 1, 8, 0, 0, 900, 0, 0, 10, 10, 50 }, [WP_PLASMAGUN] = { 14, 14, 1, 0, 0, 0, 200, 0, 0, 40, 40, 200 }, [WP_ROCKET_LAUNCHER] = { 85, 85, 1, 0, 85, 176, 1000, 0, 0, 6, 12, 48 },
			[WP_GRENADE_LAUNCHER] = { 40, 40, 1, 0, 40, 120, 270, 0, 0, 25, 25, 100 }, [WP_RAILGUN] = { 45, 45, 1, 0, 0, 0, 480, 0, 0, 8, 8, 50 },
			[WP_ERA_SHOTGUN] = { 30, 30, 1, 0, 0, 0, 480, 0, 0, 15, 25, 75 }, [WP_ERA_EXTRA] = { 35, 35, 1, 0, 0, 0, 600, 0, 0, 20, 10, 50 } },
		// Blood II: Schaden, Takt, Schrot, Radius und Kosten aus der Waffentabelle in CSHELL.DLL, Vorrat aus OBJECT.LTO (mittlere Stärke der Figuren), Längen mal 0,7.
		// Geschätzt: Packungen und Startvorrat, die Bomben, bei der Flare Gun das Nachbrennen und die Singularity Cannon, die im Original anzieht und dauernd wenig Schaden macht (5 bis 10).
		[ERA_B2] = {
			[WP_GAUNTLET] = { 15, 25, 1, 0, 0, 0, 566, .start = -1 }, [WP_ERA_SIDEARM] = { 8, 12, 1, 0, 0, 0, 330, 0, 0, 30, 30, 300, 60 }, [WP_MACHINEGUN] = { 10, 16, 1, 0, 0, 0, 100, 0, 0, 30, 30, 300 },
			[WP_SHOTGUN] = { 4, 6, 1, 16, 0, 0, 500, 0, 0, 10, 10, 100 }, [WP_ERA_SHOTGUN] = { 30, 45, 1, 0, 0, 0, 750, 0, 0, 12, 12, 60 }, [WP_PLASMAGUN] = { 30, 50, 1, 0, 40, 70, 175, 0, 0, 50, 50, 300 },
			[WP_ROCKET_LAUNCHER] = { 60, 80, 1, 0, 70, 210, 750, 0, 0, 15, 15, 75 }, [WP_GRENADE_LAUNCHER] = { 30, 50, 1, 0, 40, 105, 1000, 0, 0, 5, 5, 20 }, [WP_LIGHTNING] = { 40, 60, 1, 0, 0, 0, 250, 0, 0, 20, 20, 50 },
			[WP_RAILGUN] = { 100, 125, 1, 0, 0, 0, 1000, 0, 0, 10, 10, 60 }, [WP_ERA_EXTRA] = { 50, 60, 1, 0, 0, 0, 200, 0, 0, 50, 50, 300 }, [WP_BFG] = { 100, 100, 1, 0, 150, 350, 2000, 0, 0, 100, 50, 300 },
			[WP_ERA_FOUR] = { 120, 120, 1, 0, 120, 180, 900, 0, 0, 5, 5, 20 }, [WP_ERA_FIVE] = { 120, 120, 1, 0, 120, 180, 900, 0, 0, 5, 5, 20 } },
		// Aliens versus Predator: Schaden aus avp-Daten halbiert, weil der Predator dort 450 Leben hat und hier 100. Das Halbe ist gegriffen. Geschätzt: Handgelenkklingen, Energie je Schuss, Zahl der Discs.
		// Nur die Speargun ist genau umgerechnet: 240 (200 durchschlagend, ein Zehntel dazu, 20 elektrisch) bei 450 Leben des Predators sind 53 bei 100
		[ERA_AVP] = {
			[WP_GAUNTLET] = { 35, 45, 1, 0, 0, 0, 500, .start = -1 }, [WP_MACHINEGUN] = { 25, 25, 1, 0, 0, 0, 500, 0, 0, 50, 50, 200, 100 }, [WP_SHOTGUN] = { 53, 53, 1, 0, 0, 0, 500, 0, 0, 30, 30, 99 },
			[WP_PLASMAGUN] = { 60, 60, 1, 0, 0, 0, 500, 0, 0, 50, 50, 200 }, [WP_ROCKET_LAUNCHER] = { 150, 150, 1, 0, 60, 120, 500, 0, 0, 5, 5, 20 }, [WP_ERA_FIVE] = { 60, 60, 1, 0, 0, 0, 700 } },
		// SiN: alles geschätzt, die Werte stehen im Programm und nicht in den Dateien. Anhalt sind die Waffen von Quake 2, Längen mal 0,78
		[ERA_SIN] = {
			[WP_GAUNTLET] = { 15, 25, 1, 0, 0, 0, 500, .start = -1 }, [WP_ERA_SIDEARM] = { 20, 20, 1, 0, 0, 0, 400, 0, 0, 20, 20, 200, 50 }, [WP_MACHINEGUN] = { 10, 10, 1, 0, 0, 0, 100, 0, 0, 50, 50, 300 },
			[WP_SHOTGUN] = { 8, 8, 1, 10, 0, 0, 1000, 0, 0, 10, 10, 100 }, [WP_ERA_EXTRA] = { 40, 40, 1, 0, 0, 0, 500, 0, 0, 20, 20, 100 }, [WP_PLASMAGUN] = { 15, 15, 1, 0, 0, 0, 100, 0, 0, 50, 50, 300 },
			[WP_ROCKET_LAUNCHER] = { 100, 120, 1, 0, 120, 94, 900, 0, 0, 5, 5, 50 }, [WP_GRENADE_LAUNCHER] = { 100, 100, 1, 0, 100, 125, 1000, 0, 0, 5, 5, 50 }, [WP_RAILGUN] = { 100, 100, 1, 0, 0, 0, 1500, 0, 0, 5, 5, 50 },
			[WP_BFG] = { 200, 200, 1, 0, 200, 156, 2000, 0, 0, 5, 5, 20 }, [WP_ERA_SHOTGUN] = { 70, 70, 1, 0, 0, 0, 800, 0, 0, 10, 10, 50 }, [WP_ERA_FOUR] = { 120, 120, 1, 0, 120, 140, 700, 0, 0, 3, 3, 15 } },
		// Deus Ex: Schaden, Takt, Schrot und Magazine aus den Werten für den Mehrspieler in DeusEx.u, Längen mal 0,64. Die Pause ist das Nachladen.
		// Geschätzt: Takt von Schwert, Plasma Rifle, LAW und LAM, das Nachladen der beiden Schrotflinten und der Armbrust, Packungen und Startvorrat. shortcut: Ein Treffer zählt überall gleich, das Original rechnet Kopf, Rumpf, Arme und Beine einzeln
		[ERA_DX] = {
			[WP_GAUNTLET] = { 30, 30, 1, 0, 0, 0, 500, .start = -1 }, [WP_ERA_SIDEARM] = { 20, 20, 1, 0, 0, 0, 600, 9, 2000, 9, 6, 150, 54 }, [WP_MACHINEGUN] = { 9, 9, 1, 0, 0, 0, 100, 30, 500, 30, 30, 300 },
			[WP_SHOTGUN] = { 9, 9, 1, 5, 0, 0, 1360, 6, 1000, 6, 12, 96 }, [WP_ERA_SHOTGUN] = { 5, 5, 1, 5, 0, 0, 700, 12, 1000, 12, 12, 96 }, [WP_RAILGUN] = { 25, 25, 1, 0, 0, 0, 1500, 6, 2000, 6, 6, 96 },
			[WP_ERA_EXTRA] = { 30, 30, 1, 0, 0, 0, 800, 6, 1000, 6, 6, 60 }, [WP_PLASMAGUN] = { 40, 40, 1, 0, 40, 82, 300, 12, 2000, 12, 12, 84 }, [WP_LIGHTNING] = { 5, 5, 1, 0, 0, 0, 100, 0, 0, 100, 100, 400 },
			[WP_ROCKET_LAUNCHER] = { 300, 300, 1, 0, 300, 123, 2000, 1, 2000, 4, 4, 20 }, [WP_GRENADE_LAUNCHER] = { 150, 150, 1, 0, 150, 328, 1000, 0, 0, 4, 4, 32 }, [WP_BFG] = { 1000, 1000, 1, 0, 1000, 490, 2500, 0, 0, 1, 1, 3 },
			[WP_ERA_FOUR] = { 500, 500, 1, 0, 500, 246, 900, 0, 0, 1, 1, 10 } },
		// Der Marine, Schaden ebenso halbiert, Magazine und Nachladen aus equipmnt.c. Geschätzt: Takt der zwei Pistolen, Radius, Packungen, der Knüppel. shortcut: Smartgun (50 Schuss je Sekunde) und Minigun (100) schießen so oft, wie der Server es kann, mit entsprechend mehr und bei der Minigun insgesamt weniger Schaden
		[ERA_COUNT] = {
			[WP_GAUNTLET] = { 10, 10, 1, 0, 0, 0, 500, .start = -1 }, [WP_SHOTGUN] = { 10, 10, 1, 0, 0, 0, 200, 12, 1500, 12, 24, 99, 36 }, [WP_ERA_SIDEARM] = { 10, 10, 1, 0, 0, 0, 150, 24, 3000, 24, 24, 99 },
			[WP_MACHINEGUN] = { 5, 5, 1, 0, 0, 0, 60, 99, 1000, 99, 99, 495 }, [WP_PLASMAGUN] = { 10, 10, 1, 0, 0, 0, 40, 0, 0, 100, 100, 500 }, [WP_LIGHTNING] = { 12, 13, 1, 0, 0, 0, 67, 0, 0, 100, 50, 300 },
			[WP_ROCKET_LAUNCHER] = { 250, 250, 1, 0, 60, 200, 1667, 0, 0, 2, 2, 10 }, [WP_GRENADE_LAUNCHER] = { 58, 58, 1, 0, 58, 200, 1333, 6, 1333, 6, 6, 30 }, [WP_BFG] = { 250, 250, 1, 0, 100, 300, 3300, 0, 0, 1, 1, 5 },
			[WP_ERA_EXTRA] = { 14, 14, 1, 0, 0, 0, 50, 0, 0, 200, 100, 800 } },
	};
	return bg_arsenal == ORIGINAL && weapon > WP_NONE && weapon < WP_NUM_WEAPONS ? &orig[BG_EraArms( era )][weapon] : NULL;
}

/*
Rüstung bei der Regel „Health and armour: Original“: Punkte und Schutz in Prozent je Teil, TIER_SHARD bis TIER_BELT. Quellen: Quelltexte und Skripte der Spiele, bei Duke, Hexen II und Elite Force II die eigenen Dateien.
Turok 2 zeigte keine Rüstung, in Enemy Territory gab es keine: Dort gelten wie in Quake 3 die alten Regeln. Teile, die ein Spiel nicht kannte, zählen wie ihr nächstes Gegenstück.
*/
static const struct { short points, save; } armors[ERA_COUNT][TIER_COUNT] = {
	[ERA_DOOM]	= { { 0 }, { 1, 33 }, { 100, 33 }, { 100, 33 }, { 200, 50 }, { 200, 50 } },
	[ERA_Q1]	= { { 0 }, { 5, 30 }, { 100, 30 }, { 150, 60 }, { 200, 80 }, { 200, 80 } },
	[ERA_Q2]	= { { 0 }, { 2, 30 }, { 25, 30 }, { 50, 60 }, { 100, 80 }, { 100, 80 } },
	[ERA_UT]	= { { 0 }, { 5, 50 }, { 50, 50 }, { 50, 50 }, { 100, 75 }, { 150, 100 } },
	[ERA_U4]	= { { 0 }, { 5, 50 }, { 50, 50 }, { 50, 50 }, { 100, 75 }, { 100, 75 } },
	[ERA_DUKE]	= { { 0 }, { 5, 0 }, { 100, 0 }, { 100, 0 }, { 100, 0 }, { 100, 0 } },	// gewürfelt, 20 bis 49
	[ERA_HEXEN]	= { { 0 }, { 20, 10 }, { 20, 5 }, { 20, 15 }, { 20, 25 }, { 20, 25 } },	// Armschienen, Amulett, Helm, Brustpanzer. Schutz des Paladins
	[ERA_EF]	= { { 0 }, { 10, 20 }, { 50, 20 }, { 50, 20 }, { 100, 20 }, { 100, 20 } },
	[ERA_BLOOD]	= { { 0 }, { 5, 25 }, { 50, 25 }, { 50, 25 }, { 100, 25 }, { 200, 25 } },	// 25 Prozent und mehr, je voller, desto besser. shortcut: eine Rüstung statt drei gegen Kugeln, Feuer und Geister
	[ERA_U1]	= { { 0 }, { 5, 80 }, { 100, 80 }, { 100, 80 }, { 100, 90 }, { 100, 100 } },	// Kevlar Suit, Assault Vest, Shield Belt. Splitter gab es nicht
	[ERA_HL]	= { { 0 }, { 15, 80 }, { 15, 80 }, { 30, 80 }, { 75, 80 }, { 75, 80 } },	// Batterie und Ladestation. Ein Punkt hält zwei Punkte Schaden auf
	[ERA_B2]	= { { 0 }, { 5, 50 }, { 50, 50 }, { 50, 50 }, { 100, 50 }, { 200, 50 } },	// Ward und Necro-Ward. Geschätzt
	[ERA_AVP]	= { { 0 }, { 5, 50 }, { 50, 50 }, { 50, 50 }, { 100, 50 }, { 200, 50 } },	// geschätzt wie Blood II
	[ERA_SIN]	= { { 0 }, { 5, 50 }, { 25, 50 }, { 50, 50 }, { 100, 50 }, { 100, 50 } },	// shortcut: eine Rüstung statt eigener Werte für Kopf, Brust und Beine. Geschätzt
	[ERA_DX]	= { { 0 }, { 10, 35 }, { 50, 35 }, { 50, 35 }, { 100, 35 }, { 100, 50 } },	// Ballistic Armor. Geschätzt, dort läuft sie nach Zeit ab
};

qboolean BG_EraItems( int era ) {
	return bg_eraHealth && armors[BG_Era( era )][TIER_COMBAT].points;
}

static int Tier( int item, int tier ) {
	int	q = bg_itemlist[item].quantity;

	return tier > TIER_NONE && tier < TIER_COUNT ? tier : q >= 100 ? TIER_BODY : q >= 50 ? TIER_COMBAT : TIER_SHARD;
}

// Teile am Körper. Wer mit Rüstung aus einer Ära ohne Teile kommt, trägt das mittlere
static int Worn( const playerState_t *ps ) {
	int			kind = ps->stats[STAT_ARMOR] <= 0 ? 0 : ps->stats[STAT_ARMOR_KIND] ? ps->stats[STAT_ARMOR_KIND] : 1 << TIER_COMBAT;
	const int	small = 1 << TIER_SHARD | 1 << TIER_LIGHT;

	return UNREAL( BG_Era( ps->generic1 ) ) && kind & small ? ( kind & ~small ) | 1 << TIER_COMBAT : kind;
}

static int Best( int kind ) {
	int	t = TIER_BELT;

	while ( t > TIER_NONE && !( kind & 1 << t ) ) {
		t--;
	}
	return t;
}

// Punkte aller Teile, die unter diesem getragen werden. Getroffen wird zuerst das oberste
static int Below( int era, int kind, int tier ) {
	int	t, sum = 0;

	for ( t = TIER_SHARD ; t < tier ; t++ ) {
		sum += kind & 1 << t ? armors[era][t].points : 0;
	}
	return sum;
}

int BG_EraPickArmor( const playerState_t *ps, int item, int tier, int *kind ) {
	int	era = BG_Era( ps->generic1 ), have = MAX( 0, ps->stats[STAT_ARMOR] ), worn = Worn( ps ), best = Best( worn ), i, n, now, part;

	tier = Tier( item, tier );
	now = armors[era][tier].points;
	*kind = worn ? worn : 1 << ( tier == TIER_SHARD && era != ERA_HEXEN ? UNREAL( era ) ? TIER_COMBAT : TIER_LIGHT : tier );	// Splitter allein sind die leichteste Rüstung
	if ( era == ERA_HEXEN ) {	// vier Teile zu je 20, sie nutzen sich gleichmäßig ab
		for ( i = n = 0 ; i < TIER_COUNT ; i++ ) {
			n += ( worn >> i ) & 1;
		}
		part = worn & 1 << tier ? have / n : 0;
		*kind |= 1 << tier;
		return part >= now ? -1 : have + now - part;
	}
	if ( tier == TIER_SHARD && era != ERA_HL ) {
		n = era == ERA_Q2 ? 250 : era == ERA_DOOM || era == ERA_Q1 ? 200 : UNREAL( era ) ? 150 : 100;	// Quake 2 kannte keine Grenze
		return have >= n ? -1 : MIN( n, have + now );
	}
	if ( UNREAL( era ) ) {	// Teile zählen zusammen, höchstens 150. Der Schildgürtel ersetzt alle anderen
		if ( tier == TIER_LIGHT ) {
			tier = TIER_COMBAT;
		}
		if ( era == ERA_UT && tier == TIER_BELT ) {
			*kind = 1 << tier;
			return worn == *kind && have >= now ? -1 : now;
		}
		part = ( worn & 1 << tier ) && !( era == ERA_U4 && tier >= TIER_BODY ) ? Com_Clamp( 0, now, have - Below( era, worn, tier ) ) : 0;
		*kind |= 1 << tier;
		n = MIN( 150, have + now - part );
		return n <= have ? -1 : n;
	}
	*kind = 1 << tier;
	if ( era == ERA_HL || ( era == ERA_BLOOD && tier <= TIER_COMBAT ) ) {	// zählt zusammen
		return have >= 100 ? -1 : MIN( 100, have + now );
	}
	if ( era == ERA_Q1 ) {	// zählt, was mehr abfängt
		return armors[era][best].save * have >= armors[era][tier].save * now ? -1 : now;
	}
	if ( era == ERA_Q2 && worn ) {	// Der Rest der schwächeren Rüstung wird auf die stärkere umgerechnet, höchstens das Doppelte
		if ( armors[era][tier].save > armors[era][best].save ) {
			return MIN( 2 * now, now + have * armors[era][best].save / armors[era][tier].save );
		}
		*kind = worn;
		n = MIN( MAX( have, 2 * armors[era][best].points ), have + now * armors[era][tier].save / armors[era][best].save );
		return n <= have ? -1 : n;
	}
	return have >= now ? -1 : now;	// Doom, Duke, Elite Force II
}

int BG_EraAbsorb( playerState_t *ps, int damage, qboolean energy, int roll ) {
	int	era = BG_Era( ps->generic1 ), have = ps->stats[STAT_ARMOR], worn = Worn( ps ), t, part, take, rest = damage, save = 0;

	if ( !worn || damage <= 0 ) {
		return 0;
	}
	if ( era == ERA_HEXEN ) {
		for ( t = TIER_SHARD ; t < TIER_COUNT ; t++ ) {
			save += worn & 1 << t ? armors[era][t].save : 0;
		}
		save = damage * MIN( save, 100 ) / 100;
		have -= save;	// reicht sie nicht, ist sie weg, schützt aber noch einmal ganz
	} else if ( era == ERA_EF ) {	// Der Schild verliert den ganzen Schaden und fängt ein Fünftel ab. Zum Schluss hilft er nicht mehr
		save = have > damage ? damage * armors[era][TIER_BODY].save / 100 : 0;
		have -= damage;
	} else if ( era == ERA_HL ) {
		save = MIN( damage * armors[era][TIER_BODY].save / 100, have * 2 );
		have -= ( save + 1 ) / 2;
	} else if ( UNREAL( era ) ) {
		if ( era == ERA_U4 && have > 100 ) {	// alles über 100 hält den ganzen Schaden auf
			save = MIN( have - 100, rest );
			have -= save;
			rest -= save;
		}
		for ( t = TIER_BELT ; t > TIER_NONE && rest > 0 ; t-- ) {
			if ( worn & 1 << t ) {
				part = have - Below( era, worn, t );
				take = Com_Clamp( 0, MAX( 0, part ), rest * armors[era][t].save / 100 );
				have -= take;
				rest -= take;
				save += take;
				if ( take >= part ) {
					worn &= ~( 1 << t );
				}
				if ( era == ERA_U4 && take > 0 ) {
					break;
				}
			}
		}
	} else {
		t = armors[era][Best( worn )].save;
		if ( era == ERA_DUKE ) {
			t = 20 + ( roll & 0x7fff ) % 30;
		} else if ( era == ERA_BLOOD ) {
			t = 25 + have * 5 / 16;		// von einem Viertel bis sieben Achtel bei 200
		} else if ( era == ERA_Q2 && energy ) {	// Strahlenwaffen: 0, 30 und 60 Prozent
			t = Best( worn ) <= TIER_LIGHT ? 0 : t == 60 ? 30 : 60;
		}
		save = era == ERA_DOOM ? damage / ( t == 50 ? 2 : 3 ) : ( damage * t + ( QUAKE1( era ) || era == ERA_Q2 ? 99 : 0 ) ) / 100;
		save = MIN( save, have );
		have -= save;
	}
	ps->stats[STAT_ARMOR] = MAX( 0, have );
	ps->stats[STAT_ARMOR_KIND] = have > 0 ? worn : 0;
	return save;
}

// Heilung: kleine, normale, große, größte. Dazu die Grenze der größten in Prozent und ob auch die kleine über 100 geht. Hexen II und Quake 2 kannten keine Grenze
static const struct { short give[4], limit, small; } heals[ERA_COUNT] = {
	[ERA_DOOM] = { { 1, 10, 25, 100 }, 200, 1 }, [ERA_Q1] = { { 5, 15, 25, 100 }, 250, 0 }, [ERA_Q2] = { { 2, 10, 25, 100 }, 250, 1 }, [ERA_UT] = { { 5, 20, 20, 100 }, 199, 1 }, [ERA_U4] = { { 5, 25, 25, 100 }, 199, 1 },
	[ERA_DUKE] = { { 10, 30, 100, 50 }, 200, 0 }, [ERA_HEXEN] = { { 5, 10, 25, 100 }, 250, 0 }, [ERA_EF] = { { 5, 25, 50, 100 }, 200, 0 },
	[ERA_BLOOD] = { { 5, 20, 50, 100 }, 200, 0 }, [ERA_HL] = { { 5, 15, 50, 100 }, 100, 0 }, [ERA_U1] = { { 5, 20, 20, 100 }, 199, 0 }, [ERA_B2] = { { 5, 25, 50, 100 }, 200, 0 }, [ERA_AVP] = { { 5, 25, 50, 100 }, 200, 0 }, [ERA_SIN] = { { 5, 20, 50, 100 }, 200, 0 }, [ERA_DX] = { { 5, 30, 30, 100 }, 100, 0 },	// SiN nach seinen Päckchen, die Grenze geschätzt. Blood II und Aliens versus Predator geschätzt. Half-Life: Verbandskasten, Ladestation, nie über 100
};

static int HealKind( int item ) {
	int	q = bg_itemlist[item].quantity;

	return q >= 100 ? 3 : q >= 50 ? 2 : q >= 25 ? 1 : 0;
}

int BG_EraAmount( int era, int item ) {
	if ( !BG_EraItems( era ) ) {
		return bg_itemlist[item].quantity;
	}
	return bg_itemlist[item].giType == IT_ARMOR ? armors[BG_Era( era )][Tier( item, 0 )].points : heals[BG_Era( era )].give[HealKind( item )];
}

int BG_EraHeal( const playerState_t *ps, int item, int count ) {
	int	era = BG_Era( ps->generic1 ), kind = HealKind( item ), health = ps->stats[STAT_HEALTH], limit = ps->stats[STAT_MAX_HEALTH];

	if ( kind == 3 || ( kind == 0 && heals[era].small ) ) {
		limit = limit * heals[era].limit / 100;
	}
	return MAX( health, MIN( limit, health + ( count ? count : heals[era].give[kind] ) ) );
}

qboolean BG_EraFades( int era ) {
	era = BG_Era( era );
	return !BG_EraItems( era ) || QUAKE1( era ) || era == ERA_Q2 || era == ERA_HEXEN || era == ERA_EF;
}

// Regel „Original“: Tempo mal Schaden, die schwächste Ära zuerst. tests/werte.c rechnet die Reihenfolge nach.
const byte bg_eraWeakest[ERA_COUNT] = { ERA_DX, ERA_EF, ERA_HL, ERA_SIN, ERA_ET, ERA_TUROK, ERA_U1, ERA_Q2, ERA_U4, ERA_B2, ERA_DUKE, ERA_BLOOD, ERA_Q3, ERA_UT, ERA_HEXEN, ERA_Q1, ERA_AVP, ERA_DOOM };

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
	static const byte	guns[ARMS_COUNT][WP_BFG + 1] = {
		[ERA_DOOM] = { [WP_GRENADE_LAUNCHER] = WP_ERA_SHOTGUN, [WP_LIGHTNING] = WP_MACHINEGUN, [WP_RAILGUN] = WP_ERA_EXTRA },
		[ERA_Q1] = { [WP_RAILGUN] = WP_MACHINEGUN, [WP_BFG] = WP_LIGHTNING }, [ERA_Q2] = { [WP_LIGHTNING] = WP_ERA_SIDEARM }, [ERA_UT] = { [WP_LIGHTNING] = WP_ERA_EXTRA },
		[ERA_DUKE] = { [WP_LIGHTNING] = WP_PLASMAGUN, [WP_RAILGUN] = WP_BFG }, [ERA_U4] = { [WP_LIGHTNING] = WP_ERA_EXTRA }, [ERA_TUROK] = { [WP_LIGHTNING] = WP_ERA_SIDEARM },
		[ERA_ET] = { [WP_GRENADE_LAUNCHER] = WP_ERA_SHOTGUN }, [ERA_EF] = { [WP_LIGHTNING] = WP_ERA_SHOTGUN }, [ERA_U1] = { [WP_LIGHTNING] = WP_ERA_EXTRA, [WP_BFG] = WP_ROCKET_LAUNCHER },
		[ERA_SIN] = { [WP_LIGHTNING] = WP_ERA_EXTRA },
		[ERA_AVP] = { [WP_GRENADE_LAUNCHER] = WP_ERA_FIVE, [WP_LIGHTNING] = WP_PLASMAGUN, [WP_RAILGUN] = WP_SHOTGUN, [WP_BFG] = WP_ROCKET_LAUNCHER },
		[ERA_COUNT] = { [WP_RAILGUN] = WP_ERA_EXTRA },
	}, boxes[ARMS_COUNT][WP_BFG + 1] = {
		[ERA_DOOM] = { [WP_MACHINEGUN] = WP_MACHINEGUN }, [ERA_Q1] = { [WP_MACHINEGUN] = WP_MACHINEGUN }, [ERA_Q2] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SHOTGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_EXTRA },
		[ERA_UT] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_SHOTGUN, [WP_ROCKET_LAUNCHER] = WP_ERA_FOUR, [WP_PLASMAGUN] = WP_ERA_FIVE },
		[ERA_DUKE] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_ROCKET_LAUNCHER] = WP_ERA_EXTRA, [WP_PLASMAGUN] = WP_ERA_FOUR, [WP_LIGHTNING] = WP_ERA_FIVE },
		[ERA_U4] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_FOUR, [WP_LIGHTNING] = WP_ERA_SHOTGUN },
		[ERA_TUROK] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_LIGHTNING] = WP_ERA_EXTRA, [WP_SHOTGUN] = WP_ERA_FOUR, [WP_GRENADE_LAUNCHER] = WP_LIGHTNING, [WP_ROCKET_LAUNCHER] = WP_ERA_SHOTGUN },
		[ERA_HEXEN] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SHOTGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_EXTRA, [WP_LIGHTNING] = WP_ERA_SIDEARM, [WP_PLASMAGUN] = WP_ERA_SIDEARM, [WP_ROCKET_LAUNCHER] = WP_ERA_FOUR },
		[ERA_ET] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_LIGHTNING] = WP_ERA_EXTRA },
		[ERA_EF] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_EXTRA, [WP_PLASMAGUN] = WP_ERA_SIDEARM, [WP_LIGHTNING] = WP_ERA_SHOTGUN, [WP_ROCKET_LAUNCHER] = WP_ERA_FOUR, [WP_GRENADE_LAUNCHER] = WP_ERA_FIVE },
		[ERA_BLOOD] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SIDEARM, [WP_GRENADE_LAUNCHER] = WP_ERA_FOUR, [WP_ROCKET_LAUNCHER] = WP_ERA_FIVE },
		[ERA_HL] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_EXTRA, [WP_GRENADE_LAUNCHER] = WP_ERA_FOUR, [WP_ROCKET_LAUNCHER] = WP_ERA_FIVE, [WP_LIGHTNING] = WP_ERA_SHOTGUN },
		[ERA_U1] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SIDEARM, [WP_GRENADE_LAUNCHER] = WP_ERA_SHOTGUN },
		[ERA_B2] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SHOTGUN, [WP_PLASMAGUN] = WP_ERA_EXTRA, [WP_GRENADE_LAUNCHER] = WP_ERA_FOUR, [WP_ROCKET_LAUNCHER] = WP_ERA_FIVE },
		[ERA_SIN] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SHOTGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_FOUR },
		[ERA_DX] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SHOTGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_FOUR, [WP_LIGHTNING] = WP_ERA_EXTRA },
		[ERA_AVP] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_GRENADE_LAUNCHER] = WP_ERA_FIVE },
		[ERA_COUNT] = { [WP_MACHINEGUN] = WP_MACHINEGUN, [WP_SHOTGUN] = WP_ERA_SIDEARM },
	};
	const int	arms = BG_EraArms( era );
	int			w;

	if ( tag < WP_GAUNTLET || tag > WP_BFG || ( type != IT_WEAPON && ( type != IT_AMMO || bg_arsenal != ORIGINAL ) ) ) {
		return 0;
	}
	if ( type == IT_AMMO ) {
		if ( bg_pureDoom && arms == ERA_DOOM ) {
			return 0;	// dort liegen die Waffen selbst
		}
		w = boxes[arms][tag];
		return owned & ( 1 << w ) ? 0 : w;
	}
	return bg_arsenal == ORIGINAL ? guns[arms][tag] ? guns[arms][tag] : tag : BG_EraItemWeapon( tag, era );
}

static int ExactGun( const entityState_t *es, int era ) {	// 0: Hier gilt die gemeinsame Übersetzung
	return bg_arsenal == ORIGINAL && BG_EraArms( era ) == bg_mapEra ? es->time2 & 31 : 0;
}

int BG_ItemGun( const entityState_t *es, int era, int owned ) {
	const gitem_t	*item = &bg_itemlist[es->modelindex];
	const int		exact = ExactGun( es, era );
	int				gun;

	if ( exact ) {
		return exact & 16 || ( item->giType == IT_AMMO && ( owned & 1 << exact ) ) ? 0 : exact;
	}
	gun = BG_EraItemGun( item->giType, item->giTag, era, owned );
	return item->giType == IT_AMMO && BG_EraArms( era ) == bg_mapEra && ( bg_mapGuns & 1 << gun ) ? 0 : gun;	// die Waffe liegt woanders
}

int BG_ItemWeapon( const entityState_t *es, int era ) {
	const int	exact = ExactGun( es, era );

	return exact ? exact & 15 : BG_EraItemWeapon( bg_itemlist[es->modelindex].giTag, era );
}

int BG_ItemPools( const entityState_t *es, int era ) {
	const gitem_t	*item = &bg_itemlist[es->modelindex];
	const int		exact = ExactGun( es, era ) & 15;
	int				cost, pools, pool, gun;

	if ( exact ) {
		return 1 << BG_EraPool( exact, era, &cost ) | ( BG_EraPool2( exact, era ) ? 1 << BG_EraPool2( exact, era ) : 0 );
	}
	pools = BG_EraAmmoPools( item->giTag, era );
	gun = bg_arsenal == ORIGINAL && BG_EraArms( era ) == bg_mapEra ? BG_EraItemGun( IT_AMMO, item->giTag, era, 0 ) : 0;
	pool = BG_EraPool( gun, era, &cost );
	if ( gun && ( bg_mapGuns & 1 << gun ) && pool != BG_EraPool( BG_EraItemWeapon( item->giTag, era ), era, &cost ) ) {
		pools &= ~( 1 << pool );	// die Waffe liegt selbst auf der Map und ihre Munition auch: Bio-Gel ist dort nichts für den Ripper
	}
	return pools;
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
