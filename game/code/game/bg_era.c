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
	},
	{	// Echte Ära
		{ 583, 467, 0, 0, 1225, 334, 24, 17, 0 },
		{ 320, 320, 4, 10, 800, 270, 18, 22, 0 },
		{ 300, 300, 6, 10, 800, 270, 18, 22, 0 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 0 },
		{ 320, 320, 8, 10, 760, 260, 20, 28, 0 },	// Unreal mal 0,8 wie die Maps
		{ 294, 294, 0, 0, 900, 339, 20, 14, 0 },
		{ 317, 317, 8, 10, 684, 245, 24, 30, 0 },	// UT2004 mal 0,72
	},
};

const char *const eraName[ERA_COUNT] = { "DOOM", "QUAKE", "QUAKE II", "QUAKE III", "UNREAL", "DUKE NUKEM", "UT2004" };

int BG_Era( int era ) {
	return era < 0 || era >= ERA_COUNT ? ERA_Q3 : era;
}

const eraPhysics_t *BG_EraPhysics( int era, int real ) {
	return &bg_eraPhysics[real ? 1 : 0][BG_Era( era )];
}

// Abstand der Schüsse in Millisekunden
int BG_EraFireTime( int weapon, int era, int ssg ) {
	switch ( weapon ) {
	case WP_GAUNTLET:			return era == ERA_Q2 ? 500 : 400;
	case WP_SHOTGUN:			return era == ERA_DOOM && ssg ? 1600 : 1000;
	case WP_ROCKET_LAUNCHER:
	case WP_GRENADE_LAUNCHER:	return 800;
	case WP_RAILGUN:			return era == ERA_UT ? 660 : 1500;
	case WP_BFG:				return era == ERA_Q3 || era == ERA_DUKE ? 200 : 1200;	// Dukes Devastator feuert Salven
	case WP_ERA_SHOTGUN:		return era == ERA_UT ? 400 : 700;
	case WP_ERA_SIDEARM:		return era == ERA_DOOM ? 350 : era == ERA_UT ? 380 : era == ERA_DUKE ? 230 : era == ERA_U4 ? 160 : 60;
	case WP_ERA_EXTRA:			return era == ERA_DOOM ? 110 : UNREAL( era ) ? 700 : 900;
	default:					return 100;
	}
}

// Nur mit allen Waffen (g_arsenal). NULL: Die Waffe hat keines. Der Schaden je Sekunde steht in g_weapon.c und bleibt bei dem des ersten Feuers.
const eraAlt_t *BG_EraAlt( int weapon, int era ) {
	static const eraAlt_t	alt[2][WP_NUM_WEAPONS] = {
		{	// Unreal Tournament
			[WP_GAUNTLET] = { 250 }, [WP_ERA_SIDEARM] = { 250, 1 }, [WP_MACHINEGUN] = { 60, 1 }, [WP_SHOTGUN] = { 1000, 1 }, [WP_PLASMAGUN] = { 100, 1 },
			[WP_GRENADE_LAUNCHER] = { 800, 1, 5, 300 }, [WP_ROCKET_LAUNCHER] = { 500, 1, 6, 700 }, [WP_ERA_SHOTGUN] = { 900, 1 }, [WP_ERA_EXTRA] = { 800, 1 },
			[WP_RAILGUN] = { 0 }, [WP_BFG] = { 1200, 1 }
		}, {	// UT2004
			[WP_GAUNTLET] = { 0 }, [WP_ERA_SIDEARM] = { 1000, 5 }, [WP_MACHINEGUN] = { 200, 1 }, [WP_SHOTGUN] = { 1000, 1 }, [WP_PLASMAGUN] = { 100, 1 },
			[WP_GRENADE_LAUNCHER] = { 800, 1, 5, 300 }, [WP_ROCKET_LAUNCHER] = { 500, 1, 3, 700 }, [WP_ERA_EXTRA] = { 800, 1 },
			[WP_RAILGUN] = { 0 }, [WP_BFG] = { 1200, 1 }
		}
	};
	era = BG_Era( era );
	return UNREAL( era ) && ( BG_EraWeapons( era ) & bg_arsenal << weapon ) ? &alt[era == ERA_U4][weapon] : NULL;
}

// Waffe wegstecken und ziehen. Quake 1 wechselt sofort, Doom schiebt sie mit 6 Punkten je Tic aus dem Bild.
void BG_EraSwitchTime( int era, int real, int *drop, int *raise ) {
	static const short	time[ERA_COUNT][2] = { { 457, 457 }, { 0, 0 }, { 400, 500 }, { 200, 250 }, { 200, 250 }, { 350, 350 }, { 330, 330 } };
	era = real ? BG_Era( era ) : ERA_Q3;
	*drop = time[era][0];
	*raise = time[era][1];
}

float BG_EraMissileSpeed( int weapon, int era, int real ) {
	static const float rocket[2][ERA_COUNT] = { { 850, 950, 850, 900, 850, 900, 850 }, { 700, 1000, 650, 900, 720, 1046, 972 } };
	static const float grenade[ERA_COUNT] = { 700, 600, 600, 700, 670, 600, 670 }, bfg[ERA_COUNT] = { 875, 875, 500, 2000, 480, 1046, 720 };
	static const float energy[2][ERA_COUNT] = { { 1500, 1500, 1500, 1500, 1500, 1500, 1500 }, { 875, 1000, 1000, 2000, 1160, 1248, 1800 } };
	era = BG_Era( era );
	real = real ? 1 : 0;
	switch ( weapon ) {
	case WP_ROCKET_LAUNCHER:	return rocket[real][era];
	case WP_PLASMAGUN:			return energy[real][era];
	case WP_GRENADE_LAUNCHER:	return grenade[era];
	case WP_BFG:				return bfg[era];
	default:					return 1000;	// Q1-Nagel, Q2-Blaster, Ripper
	}
}

// Halbe Streubreite, gleiche Einheit wie DEFAULT_SHOTGUN_SPREAD
void BG_EraShotgunSpread( int weapon, int era, int real, float *r, float *u ) {
	static const float spread[ERA_COUNT][2] = { { 1622, 1019 }, { 1147, 655 }, { 1400, 500 }, { 700, 700 }, { 1000, 1000 }, { 900, 700 }, { 1000, 1000 } };
	static const float single[ERA_COUNT][2] = { { 811, 0 }, { 328, 328 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 }, { 500, 500 } };
	const float	*s;

	era = real ? BG_Era( era ) : ERA_Q3;
	s = weapon == WP_ERA_SHOTGUN ? single[era] : spread[era];
	*r = s[0];
	*u = s[1];
}

int BG_EraPellets( int weapon ) {
	return weapon == WP_ERA_SHOTGUN ? 7 : DEFAULT_SHOTGUN_COUNT;
}

/*
Alle Waffen der Welt (g_arsenal). Die Waffen teilen sich die Munition wie im Original: Dooms BFG und Plasmagewehr
schießen aus demselben Vorrat. ps.ammo[Vorrat] zählt, der Vorrat heißt wie seine Hauptwaffe.
*/
int bg_arsenal;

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
	};
	return bg_arsenal ? all[BG_Era( era )] : FAIR;
}

// Vorrat einer Waffe und was ein Schuss daraus kostet
int BG_EraPool( int weapon, int era, int *cost ) {
	*cost = 1;
	era = BG_Era( era );
	if ( !bg_arsenal || era == ERA_Q3 ) {
		return weapon;
	}
	if ( UNREAL( era ) || era == ERA_DUKE ) {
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
	int	cost, ammo = ps->ammo[BG_EraPool( weapon, ps->generic1, &cost )];
	return ammo < 0 ? -1 : ammo / cost;
}

// Welche eigene Waffe steht für ein Fundstück aus Quake 3? Danach richten sich Aussehen und Munition.
int BG_EraItemWeapon( int weapon, int era ) {
	era = BG_Era( era );
	if ( bg_arsenal && !( BG_EraWeapons( era ) & ( 1 << weapon ) ) ) {
		switch ( weapon ) {
		case WP_GRENADE_LAUNCHER:	return WP_ERA_SHOTGUN;
		case WP_LIGHTNING:			return era == ERA_DOOM || era == ERA_DUKE ? WP_PLASMAGUN : UNREAL( era ) ? WP_ERA_EXTRA : WP_ERA_SIDEARM;
		case WP_RAILGUN:
		case WP_BFG:				return era == ERA_DOOM || era == ERA_DUKE ? WP_BFG : WP_LIGHTNING;
		}
	}
	return weapon;
}

int BG_EraMaxAmmo( int pool ) {
	return bg_arsenal && ( pool == WP_ROCKET_LAUNCHER || pool == WP_GRENADE_LAUNCHER || pool == WP_RAILGUN ) ? 50 : 200;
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

// Waagerechte Achse für das Schrotmuster. Server und Client rechnen damit identisch.
void BG_ShotgunAxis( const vec3_t forward, vec3_t right, vec3_t up ) {
	VectorSet( right, forward[1], -forward[0], 0 );
	if ( VectorNormalize( right ) < 0.01 ) {
		PerpendicularVector( right, forward );
	}
	CrossProduct( right, forward, up );
}

/*
Multiverse: Die Map ist in so viele Zonen geteilt, wie Ären mitspielen. Der Server teilt sie ein, beide Seiten lesen dieselbe Zeile.
*/
eraZone_t	bg_zones[ERA_COUNT];
int			bg_numZones;

void BG_ZonesParse( const char *s ) {
	eraZone_t	*z;
	int			used;

	for ( bg_numZones = 0 ; bg_numZones < ERA_COUNT ; bg_numZones++, s += used ) {
		z = &bg_zones[bg_numZones];
		if ( sscanf( s, "%i %f %f %f %f%n", &z->era, &z->box[0], &z->box[1], &z->box[2], &z->box[3], &used ) != 5 ) {
			break;
		}
		z->era = BG_Era( z->era );
	}
}

// Ära der Zone an diesem Ort, -1 näher als „inset“ am Rand. So flackert die Ära nicht, wenn jemand auf der Grenze steht.
int BG_ZoneEra( const vec3_t at, float inset ) {
	int	i;

	for ( i = 0 ; i < bg_numZones ; i++ ) {
		const float	*b = bg_zones[i].box;
		if ( at[0] >= b[0] + inset && at[1] >= b[1] + inset && at[0] < b[2] - inset && at[1] < b[3] - inset ) {
			return bg_zones[i].era;
		}
	}
	return -1;
}
