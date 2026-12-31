/*
Rückstoß bei der Regel „Original“ (g_eraKnockback): Jeder Treffer schiebt wie im Spiel des Schützen.
Die Zahlen der drei Unreals stehen in Botpack, UnrealShare, UnrealI und XWeapons, die von Hexen II in progs.dat. Die von Blood II sind geschätzt. Längen im Maßstab der Maps wie bei eraOrig_t.
Quake 3, Turok 2, Enemy Territory und Elite Force II schieben wie bei „Balanced“: das Vorbild tut es oder ist nicht bekannt.
*/
#include "g_local.h"

#define HAS( mask, weapon )	( ( mask ) & 1 << ( weapon ) )
#define EXPLOSIVE	( 1 << WP_ROCKET_LAUNCHER | 1 << WP_GRENADE_LAUNCHER )

// Quake 2: Stoß eines Treffers ohne Explosion, bei Schrot der ganzen Ladung. Raketen und BFG stoßen nur mit der Explosion
static float Quake2Kick( int weapon, int mod ) {
	static const short	kick[WP_NUM_WEAPONS] = { [WP_GAUNTLET] = 1, [WP_MACHINEGUN] = 2, [WP_ERA_SIDEARM] = 2, [WP_PLASMAGUN] = 1, [WP_SHOTGUN] = 240, [WP_ERA_SHOTGUN] = 96, [WP_RAILGUN] = 200 };

	return mod == MOD_BFG_SPLASH ? 1 : kick[weapon];
}

// Unreal, UT und UT2004: Impuls in Tausendern, fast immer unabhängig vom Schaden. m: das Geschoss, NULL bei Kugeln und Strahlen
static float UnrealKick( int era, int weapon, const gentity_t *m, int damage, int mod ) {
	static const float	kick[3][WP_NUM_WEAPONS] = {
		{ [WP_GAUNTLET] = 66, [WP_ERA_SIDEARM] = 3, [WP_SHOTGUN] = 8 * 10, [WP_PLASMAGUN] = 10, [WP_GRENADE_LAUNCHER] = 20, [WP_ROCKET_LAUNCHER] = 80, [WP_ERA_SHOTGUN] = 15, [WP_ERA_EXTRA] = 60, [WP_RAILGUN] = 30, [WP_BFG] = 100, [WP_ERA_FOUR] = 15, [WP_ERA_FIVE] = 3 },
		// Geschätzt: Der Schild lädt hier nicht auf, 76 passt zu seinem Schaden von 75 (65 bis 100)
		{ [WP_GAUNTLET] = 76, [WP_SHOTGUN] = 9 * 10, [WP_GRENADE_LAUNCHER] = 40, [WP_ROCKET_LAUNCHER] = 50, [WP_ERA_EXTRA] = 60, [WP_BFG] = 200, [WP_ERA_FIVE] = 150 },
		{ [WP_ERA_SIDEARM] = 3, [WP_SHOTGUN] = 8 * 10, [WP_PLASMAGUN] = 4, [WP_GRENADE_LAUNCHER] = 20, [WP_ROCKET_LAUNCHER] = 80, [WP_ERA_SHOTGUN] = 15, [WP_ERA_EXTRA] = 50, [WP_RAILGUN] = 30 },
	};

	if ( m && m->s.frame == ERA_SHELL ) {	// Granaten springen, Flak-Schalen nicht
		return ( m->s.eFlags & EF_BOUNCE_HALF ) && era != ERA_U4 ? 50 : 75;
	}
	switch ( weapon ) {
	case WP_GAUNTLET:
		if ( era == ERA_U1 ) {	// Dispersion Pistol, auch geladen
			return m ? 0.4f * m->damage : 0;
		}
		if ( era == ERA_UT && damage < 40 ) {	// Zweitfeuer des Impact Hammer
			return 30;
		}
		break;
	case WP_MACHINEGUN:		// in Unreal stößt jede fünfte Kugel doppelt
		return era == ERA_UT ? 0.5f * damage : era == ERA_U1 ? 0.6f * damage : 0;
	case WP_PLASMAGUN:
		if ( mod == MOD_LIGHTNING ) {	// der Strahl, je Zehntelsekunde
			return era == ERA_U4 ? 2 : 0.85f;
		}
		break;
	case WP_GRENADE_LAUNCHER:
		if ( m && m->s.frame ) {	// geladener Klumpen
			return era == ERA_U4 ? 40 * ( 1 + m->s.frame ) : 0.4f * m->damage;
		}
		break;
	case WP_RAILGUN:
		if ( level.headShot && era != ERA_U4 ) {
			return 35;
		}
		break;
	case WP_ERA_SHOTGUN:
		if ( m && m->splashDamage ) {	// Zweitfeuer des Ripper
			return 87;
		}
		break;
	case WP_ERA_FOUR:
		if ( damage > 60 ) {	// der Hieb mit der Kettensäge
			return 10;
		}
		break;
	case WP_ERA_EXTRA:
		if ( m ) {	// Shock-Kugel und Combo
			return !m->count ? 70 : era == ERA_U4 ? 150 : 140;
		}
		break;
	}
	return kick[era == ERA_UT ? 0 : era == ERA_U4 ? 1 : 2][weapon];
}

// damage: vor Rüstung und Halbierung. qfalse: Es gilt „Balanced“
qboolean Era_Push( gentity_t *targ, gentity_t *inflictor, gentity_t *attacker, const vec3_t dir, int damage, int mod, vec3_t push ) {
	const gentity_t	*blast = level.blast, *m = blast ? blast : inflictor != attacker ? inflictor : NULL;
	const qboolean	self = targ == attacker;
	int				era, weapon;
	float			speed, scale, load;
	vec3_t			away;

	if ( !g_eraKnockback.integer || !attacker->client || ( m && m->s.eType != ET_MISSILE && !blast && mod != MOD_BFG_SPLASH ) ) {
		return qfalse;
	}
	era = BG_Era( m ? m->s.generic1 : attacker->client->ps.generic1 );
	weapon = blast ? level.blastWeapon : m ? m->s.weapon : attacker->s.weapon;
	if ( weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS ) {
		return qfalse;
	}
	load = mod == MOD_SHOTGUN && !m ? 1.0f / BG_EraPellets( weapon, era ) : 1;	// Anteil eines Schrotkorns, eine volle Ladung stößt immer wie im Original
	VectorSubtract( targ->r.currentOrigin, m ? m->r.currentOrigin : attacker->r.currentOrigin, away );
	VectorCopy( blast ? away : dir, push );

	switch ( era ) {
	case ERA_DOOM:	// nur waagerecht, die Kettensäge schiebt nicht
		VectorCopy( away, push );
		push[2] = 0;
		speed = weapon == WP_ERA_EXTRA ? 0 : 4.375f * damage;
		break;
	case ERA_Q1:
	case ERA_HEXEN:
		VectorCopy( away, push );
		speed = 8 * damage;
		if ( era == ERA_HEXEN && blast && level.blastBody ) {	// Trifft das Geschoss eine Figur, stößt die Explosion alle anderen noch einmal
			speed += 10 * damage;
		}
		speed *= self ? 0.5f : 1;
		break;
	case ERA_Q2:
		if ( blast || ( m && HAS( 1 << WP_GRENADE_LAUNCHER | 1 << WP_ERA_EXTRA, weapon ) ) ) {
			speed = ( self ? 4 : 2.5f ) * damage;
		} else {
			speed = 2.5f * Quake2Kick( weapon, mod ) * load * ( !m && attacker->client->ps.powerups[PW_QUAD] ? g_quadfactor.value : 1 );
		}
		break;
	case ERA_DUKE:	// 26 Schritte je Sekunde, durch 16. Nur waagerecht
		push[2] = 0;
		speed = ( blast || ( m && HAS( EXPLOSIVE | 1 << WP_BFG, weapon ) ) ? 6.5f : 3.25f ) * damage;
		break;
	case ERA_BLOOD:	// Geschätzt: Umrechnung der Impulse und die Explosionen. 65536 sind 25,6, eine Zinke 68. Flammen, Leuchtkugel, Tesla, Life Leech und Voodoo stoßen nicht
		if ( blast || ( m && HAS( EXPLOSIVE, weapon ) ) ) {
			VectorCopy( dir, push );
			speed = 5 * damage;
		} else {
			speed = weapon == WP_GAUNTLET ? 4 * damage : weapon == WP_SHOTGUN ? 16 * 25.6f * load : weapon == WP_MACHINEGUN ? 25.6f : 0;
		}
		break;
	case ERA_HL:	// etwas nach oben
	case ERA_B2:	// geschätzt wie Half-Life
	case ERA_SIN:	// ebenso
	case ERA_DX:
		VectorCopy( away, push );
		push[2] += 10;
		speed = MIN( 1000, 5 * damage );
		break;
	case ERA_UT:
	case ERA_U4:
	case ERA_U1:
		if ( m && m->splashDamage ) {
			VectorCopy( away, push );
		}
		scale = era == ERA_U4 ? 0.72f : 0.8f;
		speed = 10 * scale * UnrealKick( era, weapon, m, damage, mod ) * load * ( self ? 0.6f : 1 );	// Masse 100
		if ( blast ) {		// mit dem Abstand sinkt auch der Impuls
			speed *= MIN( 1, (float)damage / blast->splashDamage );
		}
		VectorNormalize( push );
		VectorScale( push, speed, push );
		if ( targ->client->ps.groundEntityNum != ENTITYNUM_NONE ) {
			push[2] = MAX( push[2], 0.4f * speed );
			if ( speed > 0 ) {
				targ->client->ps.groundEntityNum = ENTITYNUM_NONE;	// Der nächste Splitter trifft ihn schon in der Luft
			}
		}
		if ( push[2] > 0 && targ->client->ps.velocity[2] > 380 * scale ) {
			push[2] *= 0.5f;
		}
		return qtrue;
	default:
		return qfalse;
	}
	VectorNormalize( push );
	VectorScale( push, speed, push );
	return qtrue;
}

// Trägt die eigene Rakete einen Bot so hoch, wie es seine Wege für Quake 3 annehmen? Sonst spränge er immer wieder gegen dieselbe Wand
qboolean Era_RocketJump( int era ) {
	era = BG_Era( era );
	return !g_eraKnockback.integer || !( era == ERA_DOOM || QUAKE1( era ) || era == ERA_Q2 || era == ERA_DUKE || UNREAL( era ) );
}
