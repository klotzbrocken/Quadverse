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
	},
	{	// Echte Ära
		{ 583, 467, 0, 0, 1225, 334, 24, 17, 0 },
		{ 320, 320, 4, 10, 800, 270, 18, 22, 0 },
		{ 300, 300, 6, 10, 800, 270, 18, 22, 0 },
		{ 320, 320, 6, 10, 800, 270, 18, 26, 0 },
	},
};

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
	case WP_ROCKET_LAUNCHER:	return 800;
	default:					return 100;
	}
}

float BG_EraMissileSpeed( int weapon, int era, int real ) {
	static const float rocket[2][ERA_COUNT] = { { 850, 950, 850, 900 }, { 700, 1000, 650, 900 } };
	static const float energy[2][ERA_COUNT] = { { 1500, 1500, 1500, 1500 }, { 875, 1000, 1000, 2000 } };
	era = BG_Era( era );
	real = real ? 1 : 0;
	switch ( weapon ) {
	case WP_ROCKET_LAUNCHER:	return rocket[real][era];
	case WP_PLASMAGUN:			return energy[real][era];
	default:					return 1000;	// Q1-Nagel, Q2-Blaster
	}
}

// Halbe Streubreite, gleiche Einheit wie DEFAULT_SHOTGUN_SPREAD
void BG_EraShotgunSpread( int era, int real, float *r, float *u ) {
	static const float spread[ERA_COUNT][2] = { { 1622, 1019 }, { 1147, 655 }, { 1400, 500 }, { 700, 700 } };
	era = real ? BG_Era( era ) : ERA_Q3;
	*r = spread[era][0];
	*u = spread[era][1];
}

// v(t+dt) = ziel + (v - ziel) * e^(-3,445 dt), unabhängig von der Bildrate
void BG_DoomMove( vec3_t velocity, const vec3_t target, float dt ) {
	int		i;
	float	k = exp( -3.445 * dt );

	for ( i = 0 ; i < 3 ; i++ ) {
		velocity[i] = target[i] + ( velocity[i] - target[i] ) * k;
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
