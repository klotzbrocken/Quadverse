// Quadverse: alles, was der Client je Ära anders zeichnet oder abspielt.
// Quake 3 läuft über den Originalcode, hier stehen alle anderen.
#include "cg_local.h"

#define TIC				(1000 / 35.0f)
#define MAX_GENPICS		2600
#define MAX_FX			512
#define MAX_DOTS		3000
#define ARSENAL			WP_NUM_WEAPONS
#define FLAT( era )		( ( era ) == ERA_DOOM || ( era ) == ERA_DUKE )	// Figuren und Waffen sind Bilder

typedef struct {
	char		name[24];
	qhandle_t	shader;
	int			w, h, left, top;
	float		s, t;
	qboolean	flip;
} genPic_t;

typedef struct {
	int			start, frameTime, frames, hold;	// hold: letztes Bild so lange stehen lassen
	const char	*sprite;						// Doom-Folge wie "MISLBCD" oder "EXPLOD" für Quake 1
	qhandle_t	model, shaders[7];
	float		radius;
	int			light;
	vec3_t		color, origin, velocity, axis[3];
	int			baseFrame, era;
	qboolean	bounce, fade, chunk, blood, shell;
} fx_t;

typedef struct {
	vec3_t	origin, velocity;
	float	gravity, size;
	int		start, end;
	byte	rgb[3];
} dot_t;

typedef struct {
	int			model, frame, old, since, drawn;
} lerp_t;

typedef struct {
	lerp_t		lerp;
	int			deadTime;
	vec3_t		trail;
	int			trailTime;
	qboolean	spinning;
} entAnim_t;

typedef struct { int first, last; } range_t;

// Aussehen einer Waffe: Name, in der Hand, am Boden, Schussklang, in der Hand der Figur, Bilder in der Hand (Schuss, Ruhe) und der Figur
typedef struct {
	const char	*name, *view, *ground, *sound, *hold;
	range_t		fire, idle, attack;
	int			loop;		// so viele Bilder kreisen beim Dauerfeuer
} look_t;

static const look_t looks[ERA_COUNT][ARSENAL] = {
	{	// Doom: Bilder der Waffe siehe DoomWeapon
		[WP_GAUNTLET] = { "Fist", "PUNG" },
		[WP_MACHINEGUN] = { "Chaingun", "CHGG", "MGUNA", "d/snd/dspistol" },
		[WP_SHOTGUN] = { "Super Shotgun", "SHT2", "SGN2A", "d/snd/dsdshtgn" },
		[WP_PLASMAGUN] = { "Plasma Rifle", "PLSG", "PLASA", "d/snd/dsplasma" },
		[WP_ROCKET_LAUNCHER] = { "Rocket Launcher", "MISG", "LAUNA", "d/snd/dsrlaunc" },
		[WP_BFG] = { "BFG 9000", "BFGG", "BFUGA", "d/snd/dsbfg" },
		[WP_ERA_SHOTGUN] = { "Shotgun", "SHTG", "SHOTA", "d/snd/dsshotgn" },
		[WP_ERA_SIDEARM] = { "Pistol", "PISG", "CLIPA", "d/snd/dspistol" },
		[WP_ERA_EXTRA] = { "Chainsaw", "SAWG", "CSAWA", "d/snd/dssawful" },
	},
	{	// Quake 1
		[WP_GAUNTLET] = { "Axe", "v_axe", NULL, "q1/snd/weapons_ax1", NULL, { 1, 4 }, { 0, 0 }, { 119, 124 } },
		[WP_MACHINEGUN] = { "Nailgun", "v_nail", "g_nail", "q1/snd/weapons_rocket1i", NULL, { 1, 8 }, { 0, 0 }, { 103, 104 }, 8 },
		[WP_SHOTGUN] = { "Double-Barrelled Shotgun", "v_shot2", "g_shot", "q1/snd/weapons_shotgn2", NULL, { 1, 6 }, { 0, 0 }, { 113, 118 } },
		[WP_PLASMAGUN] = { "Super Nailgun", "v_nail2", "g_nail2", "q1/snd/weapons_spike2", NULL, { 1, 8 }, { 0, 0 }, { 103, 104 }, 8 },
		[WP_ROCKET_LAUNCHER] = { "Rocket Launcher", "v_rock2", "g_rock2", "q1/snd/weapons_sgun1", NULL, { 1, 6 }, { 0, 0 }, { 107, 112 } },
		[WP_GRENADE_LAUNCHER] = { "Grenade Launcher", "v_rock", "g_rock", "q1/snd/weapons_grenade", NULL, { 1, 6 }, { 0, 0 }, { 107, 112 } },
		[WP_LIGHTNING] = { "Thunderbolt", "v_light", "g_light", "q1/snd/weapons_lhit", NULL, { 1, 4 }, { 0, 0 }, { 105, 106 }, 4 },
		[WP_ERA_SHOTGUN] = { "Shotgun", "v_shot", "g_shot", "q1/snd/weapons_guncock", NULL, { 1, 6 }, { 0, 0 }, { 113, 118 } },
	},
	{	// Quake 2
		[WP_GAUNTLET] = { "Blaster", "v_blast", NULL, "q2/snd/weapons_blastf1a", "w_blaster", { 5, 8 }, { 9, 52 } },
		[WP_MACHINEGUN] = { "Machinegun", "v_machn", "g_machn", "q2/snd/weapons_machgf1b", "w_machinegun", { 4, 5 }, { 6, 45 }, { 0, 0 }, 2 },
		[WP_SHOTGUN] = { "Super Shotgun", "v_shotg2", "g_shotg2", "q2/snd/weapons_sshotf1b", "w_sshotgun", { 7, 17 }, { 18, 57 } },
		[WP_PLASMAGUN] = { "HyperBlaster", "v_hyperb", "g_hyperb", "q2/snd/weapons_hyprbf1a", "w_hyperblaster", { 6, 20 }, { 21, 49 }, { 0, 0 }, 6 },
		[WP_ROCKET_LAUNCHER] = { "Rocket Launcher", "v_rocket", "g_rocket", "q2/snd/weapons_rocklf1a", "w_rlauncher", { 5, 12 }, { 13, 50 } },
		[WP_GRENADE_LAUNCHER] = { "Grenade Launcher", "v_launch", "g_launch", "q2/snd/weapons_grenlf1a", "w_glauncher", { 6, 16 }, { 17, 59 } },
		[WP_RAILGUN] = { "Railgun", "v_rail", "g_rail", "q2/snd/weapons_railgf1a", "w_railgun", { 4, 18 }, { 19, 56 } },
		[WP_BFG] = { "BFG10K", "v_bfg", "g_bfg", "q2/snd/weapons_bfg__f1y", "w_bfg", { 9, 32 }, { 33, 55 } },
		[WP_ERA_SHOTGUN] = { "Shotgun", "v_shotg", "g_shotg", "q2/snd/weapons_shotgf1b", "w_shotgun", { 8, 18 }, { 19, 36 } },
		[WP_ERA_SIDEARM] = { "Chaingun", "v_chain", "g_chain", "q2/snd/weapons_machgf1b", "w_chaingun", { 15, 21 }, { 32, 61 }, { 0, 0 }, 7 },
		[WP_ERA_EXTRA] = { "Grenades", "v_handgr", NULL, "q2/snd/weapons_hgrent1a", NULL, { 12, 15 }, { 16, 48 } },
	},
	{ { 0 } },	// Quake 3
	{	// Unreal Tournament, die Bilder legt der Import genau so an (Importer.ut)
		[WP_GAUNTLET] = { "Impact Hammer", "v_hammer", NULL, "ut/snd/hammer", "w_hammer", { 0, 3 }, { 4, 4 } },
		[WP_MACHINEGUN] = { "Minigun", "v_mini", "g_mini", "ut/snd/mini", "w_mini", { 0, 7 }, { 8, 8 }, { 0, 0 }, 8 },
		[WP_SHOTGUN] = { "Flak Cannon", "v_flak", "g_flak", "ut/snd/flak", "w_flak", { 0, 9 }, { 10, 10 } },
		[WP_PLASMAGUN] = { "Pulse Gun", "v_pulse", "g_pulse", "ut/snd/pulse", "w_pulse", { 0, 7 }, { 8, 8 }, { 0, 0 }, 8 },
		[WP_ROCKET_LAUNCHER] = { "Rocket Launcher", "v_eight", "g_eight", "ut/snd/eight", "w_eight", { 0, 7 }, { 8, 8 } },
		[WP_GRENADE_LAUNCHER] = { "GES Bio Rifle", "v_bio", "g_bio", "ut/snd/bio", "w_bio", { 0, 6 }, { 7, 7 } },
		[WP_RAILGUN] = { "Sniper Rifle", "v_sniper", "g_sniper", "ut/snd/sniper", "w_sniper", { 0, 5 }, { 6, 6 } },
		[WP_BFG] = { "Redeemer", "v_war", "g_war", "ut/snd/war", "w_war", { 0, 7 }, { 8, 12 } },
		[WP_ERA_SHOTGUN] = { "Ripper", "v_ripper", "g_ripper", "ut/snd/ripper", "w_ripper", { 0, 3 }, { 4, 13 } },
		[WP_ERA_SIDEARM] = { "Enforcer", "v_enforcer", "g_enforcer", "ut/snd/enforcer", "w_enforcer", { 0, 3 }, { 4, 4 } },
		[WP_ERA_EXTRA] = { "Shock Rifle", "v_shock", "g_shock", "ut/snd/shock", "w_shock", { 0, 6 }, { 7, 7 } },
	},	{	// Duke Nukem 3D: Bilder der Waffe siehe DukeWeapon
		[WP_GAUNTLET] = { "Mighty Foot", NULL, NULL, "duke/snd/kickhit" },
		[WP_MACHINEGUN] = { "Chaingun Cannon", NULL, "s22", "duke/snd/chaingun" },
		[WP_SHOTGUN] = { "Shotgun", NULL, "s28", "duke/snd/shotgun" },
		[WP_PLASMAGUN] = { "Freezethrower", NULL, "s24", "duke/snd/freeze" },
		[WP_ROCKET_LAUNCHER] = { "RPG", NULL, "s23", "duke/snd/rpg" },
		[WP_GRENADE_LAUNCHER] = { "Pipe Bombs", NULL, "s26", "duke/snd/throw" },
		[WP_BFG] = { "Devastator", NULL, "s29", "duke/snd/rpg" },
		[WP_ERA_SIDEARM] = { "Pistol", NULL, "s21", "duke/snd/pistol" },
	},
	{	// Unreal Tournament 2004: gleiche Namen wie oben, Bilder 20 je Sekunde (Importer.ut2004): Schuss, Ruhe, 5 Ziehen, 5 Wegstecken
		[WP_GAUNTLET] = { "Shield Gun", "v_hammer", NULL, "u4/snd/hammer", "w_hammer", { 0, 9 }, { 10, 10 } },
		[WP_MACHINEGUN] = { "Minigun", "v_mini", "g_mini", "u4/snd/mini", "w_mini", { 0, 9 }, { 10, 10 }, { 0, 0 }, 10 },
		[WP_SHOTGUN] = { "Flak Cannon", "v_flak", "g_flak", "u4/snd/flak", "w_flak", { 0, 16 }, { 17, 17 } },
		[WP_PLASMAGUN] = { "Link Gun", "v_pulse", "g_pulse", "u4/snd/pulse", "w_pulse", { 0, 7 }, { 8, 8 }, { 0, 0 }, 8 },
		[WP_ROCKET_LAUNCHER] = { "Rocket Launcher", "v_eight", "g_eight", "u4/snd/eight", "w_eight", { 0, 12 }, { 13, 13 } },
		[WP_GRENADE_LAUNCHER] = { "Bio-Rifle", "v_bio", "g_bio", "u4/snd/bio", "w_bio", { 0, 6 }, { 7, 7 } },
		[WP_RAILGUN] = { "Lightning Gun", "v_sniper", "g_sniper", "u4/snd/sniper", "w_sniper", { 0, 39 }, { 40, 40 } },
		[WP_BFG] = { "Redeemer", "v_war", "g_war", "u4/snd/war", "w_war", { 0, 10 }, { 11, 11 } },
		[WP_ERA_SIDEARM] = { "Assault Rifle", "v_enforcer", "g_enforcer", "u4/snd/enforcer", "w_enforcer", { 0, 8 }, { 9, 9 } },
		[WP_ERA_EXTRA] = { "Shock Rifle", "v_shock", "g_shock", "u4/snd/shock", "w_shock", { 0, 8 }, { 9, 9 } },
	},
};

static genPic_t		pics[MAX_GENPICS];
static int			numPics;
static const genPic_t *glyphs[ERA_COUNT][128];	// Schrift jeder Ära, Bilder „f65“ für A
static fx_t			fx[MAX_FX];
static dot_t		dots[MAX_DOTS];
static int			nextFx, nextDot;
static entAnim_t	anims[MAX_GENTITIES];
static int			worldEra, lastEra, reloadStep;
static int			countEra[ERA_COUNT], fightEnd, roundNum, roundMax, roundWinner, chaosTime;
static roundPhase_t	phase;
static char			eraDigits[MAX_CLIENTS + 1];
static vmCvar_t		r_eraLook;
static qhandle_t	dotShader;
static int			gotWeapon[ARSENAL], newWeapon, dropTime;	// wann welche Waffe neu dazukam; wann der Betrachter starb
static int			fireStart;					// seit wann ohne Pause gefeuert wird
static struct { float alpha, depth; int time; } hitBar[4];	// UT2004: oben, unten, links, rechts
static float		hitFront, hitLeft;			// woher der letzte Treffer kam, Betrag 1

static const vec4_t eraColor[ERA_COUNT] = {	// wie im Starter
	{ 0.80f, 0.24f, 0.18f, 1 }, { 0.62f, 0.44f, 0.16f, 1 }, { 0.26f, 0.56f, 0.20f, 1 }, { 0.20f, 0.44f, 0.78f, 1 }, { 0.52f, 0.30f, 0.74f, 1 }, { 0.76f, 0.58f, 0.08f, 1 }, { 0.12f, 0.56f, 0.56f, 1 } };

int CG_ViewEra( void ) {
	return cg.snap ? BG_Era( cg.snap->ps.generic1 ) : ERA_Q3;
}

static int EntEra( int num ) {
	if ( cg.snap && num == cg.snap->ps.clientNum ) {
		return CG_ViewEra();
	}
	return num >= 0 && num < MAX_GENTITIES ? BG_Era( cg_entities[num].currentState.generic1 ) : ERA_Q3;
}

// Art des Schusses: 0 Nahkampf und Blaster, 1 Kugeln, 2 Schrot, 3 Energie, 4 Rakete, 5 Granate, 6 BFG, 7 Blitz, 8 Railgun
static int Slot( int weapon ) {
	switch ( weapon ) {
	case WP_GAUNTLET:
	case WP_ERA_EXTRA:			return 0;
	case WP_SHOTGUN:
	case WP_ERA_SHOTGUN:		return 2;
	case WP_PLASMAGUN:			return 3;
	case WP_ROCKET_LAUNCHER:	return 4;
	case WP_GRENADE_LAUNCHER:	return 5;
	case WP_BFG:				return 6;
	case WP_LIGHTNING:			return 7;
	case WP_RAILGUN:			return 8;
	}
	return 1;
}

static sfxHandle_t Snd( const char *name ) {
	return trap_S_RegisterSound( va( "gen/%s.wav", name ), qfalse );
}

static const char	*dirs[ERA_COUNT] = { "d", "q1", "q2", "q3", "ut", "duke", "u4" };

static qhandle_t Model( int era, const char *name ) {
	return trap_R_RegisterModel( va( "gen/%s/%s.md3", dirs[era], name ) );
}

// Zweite Figur einer Ära: eigene Dateien mit angehängter 2, sonst alles gleich. Wer sie nicht hat, sieht die erste
static qboolean Second( const entityState_t *es ) {
	return es->clientNum >= 0 && es->clientNum < MAX_CLIENTS && cgs.clientinfo[es->clientNum].figure;
}

static qhandle_t FigureModel( int era, const char *name, const entityState_t *es ) {
	static qboolean	there[ERA_COUNT];
	if ( Second( es ) ) {
		if ( !there[era] ) {
			there[era] = Model( era, "player2" ) ? 1 : 2;
		}
		if ( there[era] == 1 ) {
			return Model( era, name[1] == '_' ? va( "w2%s", name + 1 ) : "player2" );
		}
	}
	return Model( era, name );
}

static const genPic_t *Pic( const char *name ) {
	int	i;
	for ( i = 0 ; i < numPics ; i++ ) {
		if ( !strcmp( pics[i].name, name ) ) {
			return &pics[i];
		}
	}
	return NULL;
}

// Nur Quake 3 hat jeder. Fehlt ein anderes Spiel auf diesem Mac, fehlen auch seine Dateien
static qboolean HasEra( int era ) {
	static const char	*probe[ERA_COUNT] = { [ERA_DOOM] = "d/STBAR", [ERA_Q1] = "q1/SBAR", [ERA_Q2] = "q2/i_health", [ERA_UT] = "ut/hud", [ERA_DUKE] = "duke/BAR", [ERA_U4] = "u4/hud" };

	return !probe[era] || Pic( probe[era] ) != NULL;
}

/*
======================================================================
Laden
======================================================================
*/

static const char *allSounds =
	"d/snd/dsrlaunc d/snd/dsdshtgn d/snd/dspistol d/snd/dsplasma d/snd/dspunch d/snd/dsbarexp d/snd/dsfirxpl d/snd/dsdbopn d/snd/dsdbload "
	"d/snd/dsdbcls d/snd/dsplpain d/snd/dspldeth d/snd/dspdiehi d/snd/dsslop d/snd/dsitemup d/snd/dswpnup d/snd/dsgetpow d/snd/dstelept d/snd/dsoof "
	"q1/snd/weapons_sgun1 q1/snd/weapons_shotgn2 q1/snd/weapons_rocket1i q1/snd/weapons_spike2 q1/snd/weapons_ax1 q1/snd/weapons_r_exp3 "
	"q1/snd/weapons_tink1 q1/snd/weapons_ric1 q1/snd/weapons_pkup q1/snd/items_health1 q1/snd/items_r_item1 q1/snd/items_r_item2 q1/snd/items_armor1 "
	"q1/snd/items_damage q1/snd/weapons_lock4 q1/snd/player_plyrjmp8 q1/snd/player_pain1 q1/snd/player_pain2 q1/snd/player_pain3 q1/snd/player_pain4 "
	"q1/snd/player_pain5 q1/snd/player_pain6 q1/snd/player_death1 q1/snd/player_death2 q1/snd/player_death3 q1/snd/player_death4 q1/snd/player_death5 "
	"q1/snd/player_udeath q1/snd/player_land2 q1/snd/player_axhit1 q1/snd/player_axhit2 q1/snd/misc_r_tele1 "
	"q2/snd/weapons_rocklf1a q2/snd/weapons_sshotf1b q2/snd/weapons_machgf1b q2/snd/weapons_hyprbf1a q2/snd/weapons_blastf1a q2/snd/weapons_rocklx1a "
	"q2/snd/weapons_lashit q2/snd/world_ric1 q2/snd/misc_w_pkup q2/snd/misc_ar1_pkup q2/snd/misc_am_pkup q2/snd/items_s_health q2/snd/items_n_health "
	"q2/snd/items_l_health q2/snd/items_m_health q2/snd/items_damage q2/snd/misc_tele1 q2/snd/misc_udeath q2/snd/player_male_death1 q2/snd/player_male_death2 "
	"q2/snd/player_male_death3 q2/snd/player_male_death4 q2/snd/player_male_fall2 q2/snd/player_male_jump1 q2/snd/player_male_pain25_1 "
	"q2/snd/player_male_pain50_1 q2/snd/player_male_pain75_1 q2/snd/player_male_pain100_1 null "
	"d/snd/dsshotgn d/snd/dssawful d/snd/dssawhit d/snd/dsbfg d/snd/dsrxplod q1/snd/weapons_guncock q1/snd/weapons_grenade q1/snd/weapons_bounce "
	"q1/snd/weapons_lhit q1/snd/weapons_lstart q2/snd/weapons_grenlf1a q2/snd/weapons_grenlb1b q2/snd/weapons_grenlx1a q2/snd/weapons_railgf1a "
	"q2/snd/weapons_bfg__f1y q2/snd/weapons_bfg__x1b q2/snd/weapons_shotgf1b q2/snd/weapons_hgrent1a q1/snd/player_gasp2 q2/snd/player_gasp1 "
	"q2/snd/weapons_machgf2b q2/snd/weapons_machgf3b q2/snd/weapons_machgf4b q2/snd/weapons_machgf5b q2/snd/weapons_hyprbl1a q2/snd/weapons_hyprbd1a q2/snd/weapons_rockfly q2/snd/weapons_rg_hum",
*utSounds /* ohne Ordner */ =
	"hammer mini flak pulse eight bio sniper war ripper enforcer shock "
	"boom nuke plasmahit shockhit gelhit bladehit w_pkup am_pkup ar_pkup health "
	"bighealth amp tele gib jump land death1 death2 death3 death4 "
	"pain1 pain2 pain3 pain4 death1b death2b death3b death4b pain1b pain2b pain3b pain4b jumpb landb rocketfly",
*dukeSounds =
	"kickhit pistol chaingun shotgun shotcock rpg freeze boom bounce ricochet throw get drink weapon atomic tele gib land pain1 pain2 pain3 pain4 death pigpain pigdeath quip1 quip2 quip3 quip4 quip5";

// Klänge von Quake 3 und was die anderen Spiele an ihrer Stelle spielten: Doom, Quake 1, Quake 2, -, Unreal Tournament, Duke, UT2004.
// "null": dort war es still. NULL: Quake 3 bleibt. %i: Schritte 1 bis 4
static const struct { const char *q3, *to[ERA_COUNT]; } worldSounds[] = {
	{ "sound/movers/doors/dr1_strt.wav", { "dsdoropn", "doors_doormv1", "doors_dr1_strt", NULL, "door", "door", "door" } },
	{ "sound/movers/doors/dr1_end.wav", { "null", "doors_drclos4", "doors_dr1_end", NULL, "doorend", "null", "doorend" } },
	{ "sound/movers/plats/pt1_strt.wav", { "dspstart", "plats_medplat1", "plats_pt1_strt", NULL, "lift", "lift", "door" } },
	{ "sound/movers/plats/pt1_end.wav", { "dspstop", "plats_medplat2", "plats_pt1_end", NULL, "liftend", "liftend", "doorend" } },
	{ "sound/movers/switches/butn2.wav", { "dsswtchn", "buttons_airbut1", "switches_butn2", NULL, "button", "button", "button" } },
	{ "sound/world/fire1.wav", { "null", "amb_fire", "amb_fire", NULL, "amb_fire", "amb_fire", "amb_fire" } },	// Dauergeräusche der Maps von Quake 3
	{ "sound/world/firesoft.wav", { "null", "amb_fire", "amb_fire", NULL, "amb_fire", "amb_fire", "amb_fire" } },
	{ "sound/world/fireloud.wav", { "null", "amb_fire", "amb_fire", NULL, "amb_fire", "amb_fire", "amb_fire" } },
	{ "sound/world/lava_short.wav", { "null", "amb_fire", "amb_fire", NULL, "amb_fire", "amb_fire", "amb_fire" } },
	{ "sound/world/wind1.wav", { "null", "amb_wind", "amb_wind", NULL, "amb_wind", "amb_wind", "amb_wind" } },
	{ "sound/world/drone6.wav", { "null", "amb_hum", "amb_hum", NULL, "amb_hum", "amb_hum", "amb_hum" } },
	{ "sound/world/portal01.wav", { "null", "amb_machine", "amb_machine", NULL, "amb_machine", "amb_machine", "amb_machine" } },
	{ "sound/world/ambient/x_ominous.wav", { "null", "amb_wind", "amb_wind", NULL, "amb_wind", "amb_wind", "amb_wind" } },
	{ "sound/world/jumppad.wav", { "dsskeswg", "ambience_windfly", "misc_windfly", NULL, "pad", "pad", "pad" } },
	{ "sound/items/respawn1.wav", { "dsitmbk", "items_itembk2", "items_respawn1", NULL, "respawn", "tele", "tele" } },
	{ "sound/items/poweruprespawn.wav", { "dsitmbk", "items_itembk2", "items_respawn1", NULL, "respawn", "tele", "tele" } },
	{ "sound/items/damage3.wav", { "null", "items_damage3", "items_damage3", NULL, "quad", "null", "quad" } },
	{ "sound/items/wearoff.wav", { NULL, "items_damage2", "items_damage2", NULL, "ampout", NULL, NULL } },
	{ "sound/weapons/change.wav", { "null", "null", "null", NULL, "null", "weapon", "null" } },
	{ "sound/player/land1.wav", { "dsoof", "player_land", "player_land1", NULL, "land", "land", "land" } },
	{ "sound/player/watr_in.wav", { "null", "player_inh2o", "player_watr_in", NULL, "waterin", "waterin", "waterin" } },
	{ "sound/player/watr_out.wav", { "null", "misc_outwater", "player_watr_out", NULL, "waterout", "null", "waterout" } },
	{ "sound/player/watr_un.wav", { "null", "null", "player_watr_un", NULL, "null", "null", "null" } },
	{ "sound/player/footsteps/step%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i" } },
	{ "sound/player/footsteps/boot%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i" } },
	{ "sound/player/footsteps/flesh%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i" } },
	{ "sound/player/footsteps/mech%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i" } },
	{ "sound/player/footsteps/energy%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i" } },
	{ "sound/player/footsteps/clank%i.wav", { "null", "null", "player_step%i", NULL, "metal%i", "null", "metal%i" } },
	{ "sound/player/footsteps/splash%i.wav", { "null", "misc_water1", "player_wade1", NULL, "splash", "splash", "splash" } },
	// Der Ansager. Doom, Quake 1, Quake 2 und Duke hatten keinen; Lob gibt es bei Unreal für Serien, siehe Praise
	{ "sound/feedback/three.wav", { "null", "null", "null", NULL, "three", "null", "three" } },
	{ "sound/feedback/two.wav", { "null", "null", "null", NULL, "two", "null", "two" } },
	{ "sound/feedback/one.wav", { "null", "null", "null", NULL, "one", "null", "one" } },
	{ "sound/feedback/fight.wav", { "null", "null", "null", NULL, "null", "null", "play" } },
	{ "sound/feedback/prepare.wav", { "null", "null", "null", NULL, "prepare", "null", "prepare" } },
	{ "sound/feedback/takenlead.wav", { "null", "null", "null", NULL, "lead", "null", "lead" } },
	{ "sound/feedback/lostlead.wav", { "null", "null", "null", NULL, "lost", "null", "lost" } },
	{ "sound/feedback/tiedlead.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/1_minute.wav", { "null", "null", "null", NULL, "min1", "null", "min1" } },
	{ "sound/feedback/5_minute.wav", { "null", "null", "null", NULL, "min5", "null", "min5" } },
	{ "sound/feedback/sudden_death.wav", { "null", "null", "null", NULL, "null", "null", "overtime" } },
	{ "sound/feedback/1_frag.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/2_frags.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/3_frags.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/impressive.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/excellent.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/humiliation.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/denied.wav", { "null", "null", "null", NULL, "null", "null", "denied" } },
	{ "sound/feedback/voc_holyshit.wav", { "null", "null", "null", NULL, "null", "null", "multi7" } },
	{ "sound/feedback/vote_now.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/vote_passed.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
	{ "sound/feedback/vote_failed.wav", { "null", "null", "null", NULL, "null", "null", "null" } },
};
static struct { sfxHandle_t q3, to[ERA_COUNT]; } soundMap[ARRAY_LEN( worldSounds ) * 4];
static int	numMapped;

static const struct { int pause, multi, spree; const char *multiText[7], *spreeText[6]; } praise[ERA_COUNT] = {
	[ERA_UT] = { 3000, 4, 5, { "Double Kill!", "Multi Kill!", "Ultra Kill!!", "M O N S T E R  K I L L !!!" }, { "Killing Spree!", "Rampage!", "Dominating!", "Unstoppable!", "Godlike!" } },
	[ERA_U4] = { 4000, 7, 6, { "Double Kill!", "MultiKill!", "Mega Kill!", "ULTRA KILL!!", "M O N S T E R  K I L L !!!", "L U D I C R O U S  K I L L !!!", "H O L Y  S H I T !!!" },
		{ "Killing Spree!", "Rampage!", "Dominating!", "Unstoppable!", "Godlike!", "WICKED SICK!" } },
};

static const char *allModels[ERA_COUNT] = { "",
	"player player2 backpack armor quaddama missile s_spike gib1 gib2 gib3 h_player v_axe v_nail v_shot2 v_nail2 v_rock2 g_nail g_shot g_nail2 g_rock2 "
	"b_bh10 b_bh25 b_bh100 b_nail0 b_nail1 b_rock1 b_shell1 v_shot v_rock v_light g_rock g_light grenade bolt2 lavaball",
	"player player2 head2 w2_shotgun w2_chaingun w2_glauncher w2_railgun w2_bfg w2_blaster w2_machinegun w2_sshotgun w2_hyperblaster w2_rlauncher body bullets cells chest combat explode large laser medium mega quaddama r_explode rocket rockets shard shells sm_meat stimpack "
	"v_blast v_machn v_shotg2 v_hyperb v_rocket g_machn g_shotg2 g_hyperb g_rocket w_blaster w_machinegun w_sshotgun w_hyperblaster w_rlauncher "
	"v_shotg v_chain v_handgr v_launch v_rail v_bfg g_shotg g_chain g_launch g_rail g_bfg w_shotgun w_chaingun w_glauncher w_railgun w_bfg grenade grenades slugs", "",
	"player player2 shell w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sniper w2_war w2_ripper w2_enforcer w2_shock "
	"medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war rocket gel warhead chunk blade "
	"gib1 gib2 gib3 gib4 v_hammer v_mini v_flak v_pulse v_eight v_bio v_sniper v_war v_ripper v_enforcer v_shock g_mini g_flak g_pulse g_eight g_bio "
	"g_sniper g_war g_ripper g_enforcer g_shock w_hammer w_mini w_flak w_pulse w_eight w_bio w_sniper w_war w_ripper w_enforcer w_shock", "",
	"player player2 w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sniper w2_war w2_enforcer w2_shock "
	"medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war rocket gel warhead chunk link "
	"gib1 gib2 gib3 gib4 v_hammer v_mini v_flak v_pulse v_eight v_bio v_sniper v_war v_enforcer v_shock g_mini g_flak g_pulse g_eight g_bio "
	"g_sniper g_war g_enforcer g_shock w_hammer w_mini w_flak w_pulse w_eight w_bio w_sniper w_war w_enforcer w_shock"
};

static char *ReadText( const char *path, qboolean needed ) {
	static char	buffer[262144];
	fileHandle_t f;
	int			len = trap_FS_FOpenFile( path, &f, FS_READ );

	if ( len <= 0 || len >= sizeof( buffer ) ) {
		if ( needed ) {
			CG_Error( "%s is missing. Please check the game data in the launcher.", path );
		}
		if ( len >= 0 ) {
			trap_FS_FCloseFile( f );
		}
		len = 0;
	} else {
		trap_FS_Read( buffer, len, f );
		trap_FS_FCloseFile( f );
	}
	buffer[len] = 0;
	return buffer;
}

// Tauscht alle Wandtexturen. "-" in der Liste heißt: Diese Ära sieht das Original der Map.
static void SetWorld( int era ) {
	char	map[MAX_QPATH], name[MAX_QPATH], to[ERA_COUNT][MAX_QPATH], *p;
	int		i;

	COM_StripExtension( cgs.mapname, map, sizeof( map ) );	// maps/q3dm1.bsp
	p = ReadText( va( "gen/%s.txt", COM_SkipPath( map ) ), qtrue );
	while ( 1 ) {
		Q_strncpyz( name, COM_Parse( &p ), sizeof( name ) );
		if ( !name[0] ) {
			break;
		}
		for ( i = 0 ; i < ERA_COUNT ; i++ ) {
			Q_strncpyz( to[i], COM_Parse( &p ), sizeof( to[i] ) );
		}
		trap_R_RemapShader( name, bg_numZones || to[era][0] == '-' ? name : to[era], "0" );
		for ( i = 0 ; i < bg_numZones ; i++ ) {		// Multiverse: jede Zone in ihrer Ära, für alle gleich
			const eraZone_t	*z = &bg_zones[i];
			if ( to[z->era][0] != '-' ) {
				trap_R_RemapShader( name, to[z->era], va( "%.0f %.0f %.0f %.0f", z->box[0], z->box[1], z->box[2], z->box[3] ) );
			}
		}
	}
	worldEra = era;
}

static void LoadWorldSounds( void ) {
	int	i, k, era;

	memset( soundMap, 0, sizeof( soundMap ) );
	numMapped = 0;
	for ( i = 0 ; i < ARRAY_LEN( worldSounds ) ; i++ ) {
		for ( k = 1 ; k <= ( strchr( worldSounds[i].q3, '%' ) ? 4 : 1 ) ; k++, numMapped++ ) {
			soundMap[numMapped].q3 = trap_S_RegisterSound( va( (char *)worldSounds[i].q3, k ), qfalse );
			for ( era = 0 ; era < ERA_COUNT ; era++ ) {
				const char *to = worldSounds[i].to[era];
				if ( to && HasEra( era ) ) {
					soundMap[numMapped].to[era] = !strcmp( to, "null" ) ? Snd( "null" ) : Snd( va( "%s/snd/%s", dirs[era], va( (char *)to, k ) ) );
				}
			}
		}
	}
	for ( era = 0 ; era < ERA_COUNT ; era++ ) {
		if ( !HasEra( era ) || !praise[era].pause ) {
			continue;
		}
		Snd( va( "%s/snd/first", dirs[era] ) );
		Snd( va( "%s/snd/headshot", dirs[era] ) );
		for ( i = 1 ; i <= praise[era].multi ; i++ ) {
			Snd( va( "%s/snd/multi%i", dirs[era], i ) );
		}
		for ( i = 1 ; i <= praise[era].spree ; i++ ) {
			Snd( va( "%s/snd/spree%i", dirs[era], i ) );
		}
	}
}

/*
======================================================================
Musik und Umgebung
======================================================================
*/

#define MAX_AMBIENTS	512
#define NUM_KINDS		ARRAY_LEN( ambientKinds )
#define MAX_HUMS		24		// so viele verschiedene Geräusche zugleich

static const char	*ambientKinds[] = { "hum", "machine", "water", "wind", "fire", "drip" };
static const char	*q3Ambients[] = { "tim_comp_hum3", "machinerydrone01", "water1", "wind1", "firesoft", "water1" };
static struct { vec3_t origin; float volume, range; int kind; sfxHandle_t own; } ambients[MAX_AMBIENTS];
static int			numAmbients, ambientHome;
static sfxHandle_t	kindSounds[ERA_COUNT][ARRAY_LEN( ambientKinds )];
static char			songs[ERA_COUNT][2][MAX_QPATH], mapTitle[64];	// Vorspann und Schleife

// gen/<map>.amb: Heimat der Map, dann je Quelle Klang, Art, Ort, Lautstärke, Reichweite
static void LoadAmbients( void ) {
	char	*p = ReadText( va( "gen/%s.amb", Info_ValueForKey( CG_ConfigString( CS_SERVERINFO ), "mapname" ) ), qfalse ), *s;
	int		i, k;

	s = COM_Parse( &p );
	for ( ambientHome = ERA_COUNT - 1 ; ambientHome > 0 && strcmp( s, dirs[ambientHome] ) ; ambientHome-- );
	for ( numAmbients = 0 ; numAmbients < MAX_AMBIENTS && *( s = COM_Parse( &p ) ) ; numAmbients++ ) {
		ambients[numAmbients].own = Snd( va( "%s/snd/%s", dirs[ambientHome], s ) );
		s = COM_Parse( &p );
		for ( k = NUM_KINDS - 1 ; k > 0 && strcmp( s, ambientKinds[k] ) ; k-- );
		ambients[numAmbients].kind = k;
		for ( i = 0 ; i < 3 ; i++ ) {
			ambients[numAmbients].origin[i] = atof( COM_Parse( &p ) );
		}
		ambients[numAmbients].volume = atof( COM_Parse( &p ) );
		ambients[numAmbients].range = atof( COM_Parse( &p ) );
	}
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		for ( k = 0 ; k < NUM_KINDS ; k++ ) {	// Doom kannte keine Umgebungsgeräusche
			kindSounds[i][k] = i == ERA_DOOM || !HasEra( i ) ? 0 : i == ERA_Q3 ? trap_S_RegisterSound( va( "sound/world/%s.wav", q3Ambients[k] ), qfalse ) : Snd( va( "%s/snd/amb_%s", dirs[i], ambientKinds[k] ) );
		}
	}
}

// Von jedem Geräusch klingt nur die lauteste Quelle. Die Engine kennt eine einzige Reichweite, deshalb rückt die Quelle dorthin, wo sie so laut ist wie im Original
static void AddAmbients( void ) {
	struct { sfxHandle_t sfx; float volume; vec3_t dir; } best[MAX_HUMS];
	int		i, k, num = 0, era = CG_ViewEra();

	for ( i = 0 ; i < numAmbients ; i++ ) {
		sfxHandle_t	sfx = era == ambientHome ? ambients[i].own : kindSounds[era][ambients[i].kind];
		vec3_t		d;
		float		volume;

		VectorSubtract( ambients[i].origin, cg.refdef.vieworg, d );
		volume = ambients[i].volume * ( 1 - VectorNormalize( d ) / ambients[i].range );
		if ( !sfx || volume <= 0.01f ) {
			continue;
		}
		for ( k = 0 ; k < num && best[k].sfx != sfx ; k++ );
		if ( k == num ) {
			if ( num == MAX_HUMS ) {
				continue;
			}
			best[num++].volume = 0;
		}
		if ( volume > best[k].volume ) {
			best[k].sfx = sfx;
			best[k].volume = volume > 1 ? 1 : volume;
			VectorCopy( d, best[k].dir );
		}
	}
	for ( k = 0 ; k < num ; k++ ) {
		vec3_t	at;
		VectorMA( cg.refdef.vieworg, 80 + ( 1 - best[k].volume ) / 0.0008f, best[k].dir, at );	// Umkehrung von S_SpatializeOrigin
		trap_S_AddLoopingSound( ENTITYNUM_MAX_NORMAL - 1 - k, at, vec3_origin, best[k].sfx );
	}
}

// gen/<map>.mus: eine Zeile je Ära, Vorspann und Schleife, "-" ist Stille. Dann der Name der Map
static void LoadMusic( void ) {
	char	*p = ReadText( va( "gen/%s.mus", Info_ValueForKey( CG_ConfigString( CS_SERVERINFO ), "mapname" ) ), qfalse );
	int		i;

	for ( i = 0 ; i < ERA_COUNT * 2 ; i++ ) {
		Q_strncpyz( songs[i / 2][i & 1], COM_Parse( &p ), sizeof( songs[0][0] ) );
	}
	Q_strncpyz( mapTitle, COM_Parse( &p ), sizeof( mapTitle ) );
}

// Jeder hört die Musik seiner Ära. qfalse: Für diese Map gibt es keine Liste, dann spielt ihr eigenes Stück
qboolean CG_EraMusic( void ) {
	const char	*intro, *loop;

	if ( !songs[0][0][0] ) {
		return qfalse;
	}
	if ( cg.snap ) {	// vorher ist die Ära nicht bekannt, CG_EraFrame holt es nach
		intro = songs[CG_ViewEra()][0];
		loop = songs[CG_ViewEra()][1];
		trap_S_StartBackgroundTrack( *intro == '-' ? "" : intro, *loop == '-' ? "" : loop );
	}
	return qtrue;
}

// Jeder Klang geht hier durch. Schritte klingen nach der Ära dessen, der geht, Türen und Ansager nach der des Zuhörers
sfxHandle_t CG_EraSound( sfxHandle_t sfx, int num ) {
	int	i, era = num >= 0 && num < MAX_CLIENTS ? EntEra( num ) : CG_ViewEra();

	if ( !sfx || era == ERA_Q3 ) {
		return sfx;
	}
	for ( i = 0 ; i < numMapped ; i++ ) {
		if ( soundMap[i].q3 == sfx ) {
			return soundMap[i].to[era] ? soundMap[i].to[era] : sfx;
		}
	}
	return sfx;
}

// Bilder und Schriften, zuerst von allem: Der Ladebildschirm braucht sie schon
void CG_EraPics( void ) {
	char	*p, *s;
	int		i;

	numPics = 0;
	p = ReadText( "gen/pics.txt", qtrue );
	while ( numPics < MAX_GENPICS ) {
		genPic_t *g = &pics[numPics];
		Q_strncpyz( g->name, COM_Parse( &p ), sizeof( g->name ) );
		if ( !g->name[0] ) {
			break;
		}
		s = COM_Parse( &p );
		g->shader = strstr( s, "/pic/" ) ? trap_R_RegisterShaderNoMip( s ) : trap_R_RegisterShader( s );
		g->w = atoi( COM_Parse( &p ) );
		g->h = atoi( COM_Parse( &p ) );
		g->left = atoi( COM_Parse( &p ) );
		g->top = atoi( COM_Parse( &p ) );
		g->s = atof( COM_Parse( &p ) );
		g->t = atof( COM_Parse( &p ) );
		g->flip = atoi( COM_Parse( &p ) );
		numPics++;
	}
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		int c;
		for ( c = 0 ; c < 128 ; c++ ) {
			glyphs[i][c] = Pic( va( "%s/f%i", dirs[i], c ) );
		}
	}
	LoadMusic();
}

void CG_EraInit( void ) {
	char	*p, *s;
	int		i;

	memset( fx, 0, sizeof( fx ) );
	memset( dots, 0, sizeof( dots ) );
	memset( anims, 0, sizeof( anims ) );
	nextFx = nextDot = reloadStep = 0;
	lastEra = -1;
	CG_EraRestart();
	trap_Cvar_Register( &r_eraLook, "r_eraLook", "0", 0 );

	if ( trap_Key_GetKey( "+button12" ) < 0 ) {	// Zweitfeuer: nur beim ersten Mal belegen, danach gilt die eigene Wahl
		trap_SendConsoleCommand( "bind MOUSE2 +button12\n" );
	}
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		p = HasEra( i ) ? (char *)allModels[i] : "";
		while ( *( s = COM_Parse( &p ) ) ) {
			Model( i, s );
			if ( ( i == ERA_Q2 || UNREAL( i ) ) && !Q_strncmp( s, "v_", 2 ) ) {
				Model( i, va( "%s_l", s ) );	// gespiegelt für die linke Hand
			}
		}
	}
	p = (char *)allSounds;
	while ( *( s = COM_Parse( &p ) ) ) {
		i = *s == 'd' ? ERA_DOOM : !Q_strncmp( s, "q1", 2 ) ? ERA_Q1 : !Q_strncmp( s, "q2", 2 ) ? ERA_Q2 : ERA_Q3;
		if ( HasEra( i ) ) {
			Snd( s );
		}
	}
	for ( i = ERA_UT ; i < ERA_COUNT ; i++ ) {
		p = !HasEra( i ) ? "" : i == ERA_DUKE ? (char *)dukeSounds : (char *)utSounds;
		while ( *( s = COM_Parse( &p ) ) ) {
			if ( i != ERA_U4 || Q_strncmp( s, "ripper", 7 ) ) {
				Snd( va( "%s/snd/%s", dirs[i], s ) );
			}
		}
	}
	LoadWorldSounds();
	LoadAmbients();
	dotShader = trap_R_RegisterShader( "gen/dot" );
	// Alle Texturen jetzt laden, damit die Übernahme im Spiel nicht hakt
	bg_numZones = 0;
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		SetWorld( i );
	}
	BG_ZonesParse( CG_ConfigString( CS_ZONES ) );
	if ( bg_numZones ) {
		SetWorld( ERA_Q3 );
	}
	CG_EraRound();
}

/*
======================================================================
Zeichnen in der Welt
======================================================================
*/

static void LightAt( const vec3_t origin, qboolean bright, byte rgba[4] ) {
	vec3_t	ambient, directed, dir, p;
	int		i;

	rgba[3] = 255;
	if ( bright ) {
		rgba[0] = rgba[1] = rgba[2] = 255;
		return;
	}
	VectorCopy( origin, p );
	trap_R_LightForPoint( p, ambient, directed, dir );
	for ( i = 0 ; i < 3 ; i++ ) {
		rgba[i] = Com_Clamp( 48, 255, ambient[i] + directed[i] * 0.6f );
	}
}

static void Quad( qhandle_t shader, const vec3_t origin, const vec3_t right, const vec3_t up,
				  float x0, float x1, float y0, float y1, float s0, float s1, float t1, const byte rgba[4] ) {
	polyVert_t	v[4];
	int			i;

	for ( i = 0 ; i < 4 ; i++ ) {
		float x = i == 0 || i == 3 ? x0 : x1, y = i < 2 ? y1 : y0;
		VectorMA( origin, x, right, v[i].xyz );
		VectorMA( v[i].xyz, y, up, v[i].xyz );
		v[i].st[0] = i == 0 || i == 3 ? s0 : s1;
		v[i].st[1] = i < 2 ? 0 : t1;
		memcpy( v[i].modulate, rgba, 4 );
	}
	trap_R_AddPolyToScene( shader, 4, v );
}

// Näher ans Auge bei gleicher Größe im Bild, sonst schneiden Wand und Boden die Explosion ab
static float Pull( vec3_t at, float dist ) {
	vec3_t	d;
	float	len;

	VectorSubtract( cg.refdef.vieworg, at, d );
	len = VectorNormalize( d );
	dist = Com_Clamp( 0, len * 0.5f, dist );
	VectorMA( at, dist, d, at );
	return len > 0 ? 1 - dist / len : 1;
}

// Doom-Sprite: steht senkrecht und dreht sich nur um die Hochachse zum Betrachter
static void Sprite( const char *name, const vec3_t origin, qboolean bright, const vec3_t tint, float pull ) {
	const genPic_t	*g = Pic( name );
	vec3_t			right, up = { 0, 0, 1 }, at;
	float			k;
	byte			rgba[4];
	int				i;

	if ( !g ) {
		return;
	}
	VectorSet( right, -cg.refdef.viewaxis[1][0], -cg.refdef.viewaxis[1][1], 0 );
	VectorNormalize( right );
	VectorCopy( origin, at );
	at[2] += 16;
	LightAt( at, bright, rgba );
	if ( tint ) {
		for ( i = 0 ; i < 3 ; i++ ) {
			rgba[i] *= tint[i];
		}
	}
	VectorCopy( origin, at );
	k = Pull( at, pull );
	Quad( g->shader, at, right, up, -g->left * k, ( g->w - g->left ) * k, ( g->top - g->h ) * k, g->top * k,
		g->flip ? g->s : 0, g->flip ? 0 : g->s, g->t, rgba );
}

static float YawOf( const vec3_t d ) {
	return atan2( d[1], d[0] ) * 180 / M_PI;
}

static int Rotation( const vec3_t origin, float yaw ) {
	vec3_t	d;
	VectorSubtract( origin, cg.refdef.vieworg, d );
	return (int)( AngleNormalize360( YawOf( d ) - yaw + 180 + 22.5f ) / 45 ) % 8 + 1;
}

static fx_t *NewFx( const vec3_t origin, int frames, float frameTime ) {
	fx_t	*f = &fx[nextFx++ % MAX_FX];

	memset( f, 0, sizeof( *f ) );
	f->start = cg.time;
	f->frames = frames;
	f->frameTime = frameTime;
	VectorCopy( origin, f->origin );
	AxisClear( f->axis );
	return f;
}

static void RandomAxis( fx_t *f ) {
	vec3_t	angles;
	VectorSet( angles, rand() % 360, rand() % 360, 0 );
	AnglesToAxis( angles, f->axis );
}

static void SpriteFx( int era, const char *seq, const vec3_t origin, float tics, float rise ) {
	fx_t	*f = NewFx( origin, strlen( seq ) - 4, tics * TIC );
	f->sprite = seq;
	f->era = era;
	f->velocity[2] = rise;
}

static void Dots( const vec3_t origin, const vec3_t dir, int count, float spread, float speed, float gravity, float size, int life, int r, int g, int b ) {
	int	i, k;

	for ( i = 0 ; i < count ; i++ ) {
		dot_t	*d = &dots[nextDot++ % MAX_DOTS];
		float	shade = 0.6f + random() * 0.4f;

		for ( k = 0 ; k < 3 ; k++ ) {
			d->origin[k] = origin[k] + crandom() * spread * 0.1f;
			d->velocity[k] = ( dir ? dir[k] * speed : 0 ) + crandom() * spread;
		}
		d->gravity = gravity;
		d->size = size;
		d->start = cg.time;
		d->end = cg.time + life * ( 0.5f + random() * 0.5f );
		d->rgb[0] = r * shade;
		d->rgb[1] = g * shade;
		d->rgb[2] = b * shade;
	}
}

static void Beam( const vec3_t from, const vec3_t to, qhandle_t shader, float width, byte r, byte g, byte b );

void CG_EraAddEffects( void ) {
	int			i;
	float		t, age, px, size;
	qboolean	q2 = CG_ViewEra() >= ERA_Q2 && !FLAT( CG_ViewEra() );	// weiche Punkte

	AddAmbients();
	for ( i = 0 ; i < MAX_FX ; i++ ) {
		fx_t	*f = &fx[i];
		int		frame;
		vec3_t	at;

		if ( !f->frames || cg.time < f->start ) {
			continue;
		}
		frame = ( cg.time - f->start ) / f->frameTime;
		if ( cg.time - f->start >= f->frames * f->frameTime + f->hold ) {
			f->frames = 0;
			continue;
		}
		if ( frame >= f->frames ) {
			frame = f->frames - 1;
		}
		if ( f->bounce ) {	// Fleischstücke
			trace_t	tr;
			float	dt = cg.frametime * 0.001f;

			VectorMA( f->origin, dt, f->velocity, at );
			CG_Trace( &tr, f->origin, NULL, NULL, at, -1, CONTENTS_SOLID );
			VectorCopy( tr.endpos, f->origin );
			if ( tr.fraction < 1 ) {
				VectorMA( f->velocity, -1.4f * DotProduct( f->velocity, tr.plane.normal ), tr.plane.normal, f->velocity );
				VectorScale( f->velocity, 0.6f, f->velocity );
				if ( f->shell ) {
					f->shell = qfalse;
					trap_S_StartSound( tr.endpos, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "ut/snd/shell" ) );
				}
				if ( tr.plane.normal[2] > 0.7f && VectorLength( f->velocity ) < 60 ) {	// liegt
					f->bounce = qfalse;
					VectorClear( f->velocity );
				}
			}
			if ( f->bounce ) {
				f->velocity[2] -= 800 * dt;
				if ( f->blood ) {
					Dots( f->origin, NULL, 1, 8, 0, 40, 1.6f, 700, 130, 12, 0 );
				}
			}
			VectorCopy( f->origin, at );
		} else {
			VectorMA( f->origin, ( cg.time - f->start ) * 0.001f, f->velocity, at );
		}
		if ( f->light && frame < f->frames ) {
			trap_R_AddLightToScene( at, f->light * ( 1 - (float)frame / f->frames ), f->color[0], f->color[1], f->color[2] );
		}
		if ( f->sprite && strlen( f->sprite ) == 6 ) {	// Bilderfolge: "EXPLOD" Quake 1, "s_bfg3" Quake 2, "u....." Unreal
			const genPic_t	*g = Pic( f->sprite[0] == 'E' ? va( "q1/%s%i", f->sprite, frame ) : f->sprite[0] == 'u' ? va( "%s/%s%i", dirs[CG_ViewEra() == ERA_U4 ? ERA_U4 : ERA_UT], f->sprite, frame ) : va( "q2/%s_%i", f->sprite, frame ) );
			byte			white[4] = { 255, 255, 255, 255 };
			vec3_t			right;
			if ( g ) {
				t = Pull( at, 32 ) / 2;
				VectorNegate( cg.refdef.viewaxis[1], right );
				Quad( g->shader, at, right, cg.refdef.viewaxis[2], -g->w * t, g->w * t, -g->h * t, g->h * t, 0, g->s, g->t, white );
			}
		} else if ( f->sprite ) {
			char name[16];
			Com_sprintf( name, sizeof( name ), "%s/%.4s%c0", dirs[f->era], f->sprite, f->sprite[4 + frame] );
			Sprite( name, at, Q_strncmp( f->sprite, "BLUD", 4 ) && !f->hold && f->frames > 1, NULL, f->hold || f->frames == 1 ? 0 : 32 );
		} else {
			refEntity_t	re;

			memset( &re, 0, sizeof( re ) );
			re.hModel = f->model;
			re.frame = f->baseFrame + frame;
			re.oldframe = f->baseFrame + ( frame ? frame - 1 : 0 );
			re.backlerp = f->frames > 1 ? 1 - ( cg.time - f->start - frame * f->frameTime ) / (float)f->frameTime : 0;
			re.backlerp = Com_Clamp( 0, 1, re.backlerp );
			re.customShader = f->shaders[frame < 10 ? frame >> 1 : frame < 13 ? 5 : 6];
			VectorCopy( at, re.origin );
			VectorCopy( at, re.oldorigin );
			AxisCopy( f->axis, re.axis );
			memset( re.shaderRGBA, 255, 4 );
			if ( f->fade ) {
				re.shaderRGBA[3] = 255 * ( 1 - (float)( cg.time - f->start ) / ( f->frames * f->frameTime ) );
			}
			re.renderfx = RF_MINLIGHT;
			trap_R_AddRefEntityToScene( &re );
			if ( f->chunk ) {	// glühender Schweif wie im Original
				vec3_t	tail;
				VectorMA( at, -MIN( 0.012f, ( cg.time - f->start ) * 0.001f ), f->velocity, tail );
				Beam( tail, at, dotShader, 0.8f, 255, 190, 70 );
			}
		}
	}
	for ( i = 0 ; i < MAX_DOTS ; i++ ) {
		dot_t	*d = &dots[i];
		vec3_t	at, right;
		byte	rgba[4];

		if ( d->end <= cg.time ) {
			continue;
		}
		t = ( cg.time - d->start ) * 0.001f;
		age = (float)( cg.time - d->start ) / ( d->end - d->start );
		VectorMA( d->origin, t, d->velocity, at );
		at[2] -= 0.5f * d->gravity * t * t;
		// Wie im Original: nah höchstens 4, fern mindestens 1 von 320 Bildpunkten breit
		VectorSubtract( at, cg.refdef.vieworg, right );
		px = DotProduct( right, cg.refdef.viewaxis[0] ) * tan( cg.refdef.fov_x * M_PI / 360 ) / 160;
		if ( px <= 0 ) {
			continue;
		}
		size = Com_Clamp( px, 4 * px, d->size );
		VectorCopy( d->rgb, rgba );
		rgba[3] = 255;
		if ( q2 ) {		// Quake 2 blendet aus, Quake 1 verglüht
			rgba[3] = 255 * ( 1 - age );
			size *= 1.5f;
		} else {
			VectorScale( rgba, 1 - 0.7f * age, rgba );
		}
		VectorNegate( cg.refdef.viewaxis[1], right );
		Quad( q2 ? dotShader : cgs.media.whiteShader, at, right, cg.refdef.viewaxis[2], 0, size, 0, size, 0, 1, 1, rgba );
	}
}

/*
======================================================================
Spielerfiguren, immer in der Ära des Gegners
======================================================================
*/

static int Loop( range_t r, float fps ) {
	return r.first + (int)( cg.time * 0.001f * fps ) % ( r.last - r.first + 1 );
}

// Bild einer einmaligen Folge oder -1, wenn sie vorbei ist
static int Once( range_t r, int since, float fps ) {
	int	f = r.first + (int)( since * 0.001f * fps );
	return since >= 0 && f <= r.last ? f : -1;
}

// Blendet vom zuletzt gezeigten Bild ins neue, auch über den Wechsel der Folge hinweg (Laufen -> Sterben)
static void Lerp( lerp_t *l, refEntity_t *re, int model, int frame ) {
	if ( l->model != model || cg.time - l->drawn > 200 || cg.time < l->drawn ) {
		l->model = model;
		l->old = l->frame = frame;
	} else if ( l->frame != frame ) {
		l->old = l->frame;
		l->frame = frame;
		l->since = cg.time;
	}
	l->drawn = cg.time;
	re->frame = frame;
	re->oldframe = l->old;
	re->backlerp = Com_Clamp( 0, 1, 1 - ( cg.time - l->since ) * 0.01f );
}

// Schild der Shield Gun aus UT2004: eine leuchtende Scheibe vor dem Träger
static void Shield( const entityState_t *es, const vec3_t origin, const vec3_t angles, int alpha ) {
	vec3_t	at, forward, right, up;
	byte	gold[4] = { 255, 190, 60, alpha * ( 1 + 0.2f * sin( cg.time * 0.02f ) ) };

	if ( ( es->eFlags & EF_ALTFIRE ) && es->weapon == WP_GAUNTLET && BG_Era( es->generic1 ) == ERA_U4 ) {
		AngleVectors( angles, forward, right, up );
		VectorMA( origin, 30, forward, at );
		at[2] += es->number == cg.snap->ps.clientNum ? 0 : 8;
		Quad( dotShader, at, right, up, -36, 36, -36, 36, 0, 1, 1, gold );
	}
}

qboolean CG_EraPlayer( centity_t *cent ) {
	static const range_t	q1death[6] = { { 50, 60 }, { 61, 69 }, { 70, 84 }, { 85, 93 }, { 94, 102 }, { 94, 102 } };	// die letzte fiel im Original doppelt so oft
	static const range_t	q2death[3] = { { 178, 183 }, { 184, 189 }, { 190, 197 } };
	static const range_t	utdeath[3] = { { 24, 36 }, { 37, 48 }, { 49, 61 } };
	static const vec3_t		quadTint = { 0.5f, 0.6f, 1 };
	entityState_t	*es = &cent->currentState, look1;
	int				era = EntEra( es->number ), num = es->number, slot = Slot( es->weapon );
	int				legs = es->legsAnim & ~ANIM_TOGGLEBIT, sinceFire, sincePain, sinceDeath, frame = -1;
	int				fall = es->frame ? es->frame : 1 + es->clientNum + ( legs >> 1 );	// welche Art zu sterben, siehe player_die
	qboolean		dead = ( es->eFlags & EF_DEAD ) || legs <= BOTH_DEAD3, moving, air, quad = ( es->powerups & ( 1 << PW_QUAD ) ) != 0;
	const look_t	*look = &looks[era][es->weapon];
	refEntity_t		re;
	vec3_t			angles, feet;
	range_t			r;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	sinceFire = cent->muzzleFlashTime ? cg.time - cent->muzzleFlashTime : 99999;
	if ( !dead && sinceFire < 80 && slot ) {
		trap_R_AddLightToScene( cent->lerpOrigin, 200, 1, 0.8f, 0.4f );
	}
	if ( !dead && quad ) {	// den Träger soll jeder erkennen, gleich in welcher Ära er steckt
		trap_R_AddLightToScene( cent->lerpOrigin, 200 + ( rand() & 31 ), 0.2f, 0.2f, 1 );
	}
	if ( !dead && era == ERA_Q2 && es->weapon == WP_RAILGUN ) {
		trap_S_AddLoopingSound( num, cent->lerpOrigin, vec3_origin, Snd( "q2/snd/weapons_rg_hum" ) );
	} else if ( !dead && era == ERA_Q2 && es->weapon == WP_PLASMAGUN && sinceFire < 150 ) {
		trap_S_AddLoopingSound( num, cent->lerpOrigin, vec3_origin, Snd( "q2/snd/weapons_hyprbl1a" ) );
		anims[num].spinning = qtrue;
	} else if ( anims[num].spinning ) {	// der HyperBlaster läuft aus
		anims[num].spinning = qfalse;
		trap_S_StartSound( NULL, num, CHAN_AUTO, Snd( "q2/snd/weapons_hyprbd1a" ) );
	}
	if ( num == cg.snap->ps.clientNum && !cg.renderingThirdPerson && FLAT( era ) ) {
		return qtrue;	// Sprites kennen kein "nur im Spiegel"
	}
	if ( !dead ) {
		anims[num].deadTime = 0;
	} else if ( !anims[num].deadTime ) {
		// Leichen wandern beim Respawn in eine eigene Entity, die liegt dann schon
		anims[num].deadTime = num >= MAX_CLIENTS ? cg.time - 5000 : cg.time;
	}
	sinceDeath = cg.time - anims[num].deadTime;
	sincePain = cent->pe.painTime ? cg.time - cent->pe.painTime : 99999;
	moving = es->pos.trDelta[0] * es->pos.trDelta[0] + es->pos.trDelta[1] * es->pos.trDelta[1] > 40 * 40;
	air = es->groundEntityNum == ENTITYNUM_NONE;

	if ( era == ERA_DOOM ) {
		char	name[16];

		VectorCopy( cent->lerpOrigin, feet );
		feet[2] += MINS_Z;
		if ( dead ) {
			frame = sinceDeath / ( 10 * TIC );
			Com_sprintf( name, sizeof( name ), "d/%s%c0", Second( es ) ? "PLY2" : "PLAY", 'H' + ( frame > 6 ? 6 : frame ) );
		} else {
			int c = moving ? 'A' + (int)( cg.time / ( 4 * TIC ) ) % 4 : 'A';
			if ( sincePain < 8 * TIC ) {
				c = 'G';
			} else if ( sinceFire < 6 * TIC ) {
				c = 'F';
			} else if ( sinceFire < 12 * TIC ) {
				c = 'E';
			}
			Com_sprintf( name, sizeof( name ), "d/%s%c%i", Second( es ) ? "PLY2" : "PLAY", c, Rotation( cent->lerpOrigin, cent->lerpAngles[YAW] ) );
		}
		Sprite( name, feet, !dead && sinceFire < 6 * TIC, quad ? quadTint : NULL, 0 );
	} else if ( era == ERA_DUKE ) {	// Aktionen des Spielers aus GAME.CON
		char	name[16];

		VectorCopy( cent->lerpOrigin, feet );
		feet[2] += MINS_Z;
		if ( dead || sincePain < 380 ) {
			frame = dead ? sinceDeath / 170 : 0;
			Com_sprintf( name, sizeof( name ), "duke/%s%c0", Second( es ) ? "PIGD" : "DEAD", 'A' + ( frame > 5 ? 5 : frame ) );
		} else {
			int c = air ? ( es->pos.trDelta[2] > 0 ? 'G' : 'H' ) : !slot && sinceFire < 300 ? 'F' : moving ? 'B' + ( cg.time / 115 ) % 4 : 'A';
			Com_sprintf( name, sizeof( name ), "duke/%s%c%i", Second( es ) ? "PIGS" : "PLAY", c, Rotation( cent->lerpOrigin, cent->lerpAngles[YAW] ) );
		}
		Sprite( name, feet, !dead && sinceFire < 100, quad ? quadTint : NULL, 0 );
	} else {
		memset( &re, 0, sizeof( re ) );
		if ( era == ERA_Q1 ) {
			if ( dead ) {
				r = fall == 100 ? (range_t){ 41, 49 } : q1death[fall % 6];
				frame = Once( r, sinceDeath, 10 );
				frame = frame < 0 ? r.last : frame;
			} else {
				if ( sincePain < 600 ) {
					r.first = slot ? 35 : 29; r.last = r.first + 5;
					frame = Once( r, sincePain, 10 );
				}
				if ( frame < 0 && look->loop && sinceFire < 150 ) {
					frame = Loop( look->attack, 10 );
				}
				if ( frame < 0 ) {
					frame = Once( look->attack, sinceFire, 10 );
				}
				if ( frame < 0 ) {
					r = moving ? ( slot ? (range_t){ 6, 11 } : (range_t){ 0, 5 } ) : ( slot ? (range_t){ 12, 16 } : (range_t){ 17, 28 } );
					frame = Loop( r, 10 );
				}
			}
		} else if ( UNREAL( era ) ) {
			if ( dead ) {
				r = utdeath[( es->clientNum + ( legs >> 1 ) ) % 3];
				frame = Once( r, sinceDeath, 10 );
				frame = frame < 0 ? r.last : frame;
			} else if ( sincePain < 150 ) {
				frame = 23;
			} else if ( air ) {
				frame = 22;
			} else {
				r = moving ? ( sinceFire < 400 ? (range_t){ 13, 18 } : (range_t){ 7, 12 } ) : sinceFire < 300 ? (range_t){ 19, 21 } : (range_t){ 0, 6 };
				frame = Loop( r, moving ? 17 : sinceFire < 300 ? 15 : 6 );
			}
		} else {
			if ( dead ) {
				r = fall == 100 ? (range_t){ 173, 177 } : q2death[fall % 3];
				frame = Once( r, sinceDeath, 10 );
				frame = frame < 0 ? r.last : frame;
			} else {
				if ( sincePain < 400 ) {
					r.first = 54 + ( cent->pe.painDirection & 1 ) * 4; r.last = r.first + 3;
					frame = Once( r, sincePain, 10 );
				}
				if ( frame < 0 && !moving ) {
					r.first = 46; r.last = 53;
					frame = Once( r, sinceFire, 10 );
				}
				if ( frame < 0 ) {
					r = air ? (range_t){ 66, 69 } : moving ? (range_t){ 40, 45 } : (range_t){ 0, 39 };
					frame = Loop( r, 10 );
				}
			}
		}
		Lerp( &anims[num].lerp, &re, era, frame );
		VectorSet( angles, 0, cent->lerpAngles[YAW], 0 );
		AnglesToAxis( angles, re.axis );
		VectorCopy( cent->lerpOrigin, re.origin );
		VectorCopy( cent->lerpOrigin, re.oldorigin );
		VectorCopy( cent->lerpOrigin, re.lightingOrigin );
		re.renderfx = RF_LIGHTING_ORIGIN | RF_MINLIGHT;
		if ( num == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
			re.renderfx |= RF_THIRD_PERSON;
		}
		re.hModel = FigureModel( era, "player", es );
		if ( era == ERA_Q1 ) {	// dort leuchtete der Träger, eine Hülle hatte er nicht
			look1 = *es;
			look1.powerups &= ~( 1 << PW_QUAD );
			es = &look1;
		}
		CG_AddRefEntityWithPowerups( &re, es, TEAM_FREE );
		if ( !dead && look->hold ) {
			re.hModel = FigureModel( era, look->hold, es );
			CG_AddRefEntityWithPowerups( &re, es, TEAM_FREE );
		}
	}
	if ( !dead && ( num != cg.snap->ps.clientNum || cg.renderingThirdPerson ) ) {
		Shield( es, cent->lerpOrigin, cent->lerpAngles, 100 );
	}
	if ( !dead && ( es->eFlags & ( EF_FIRING | EF_ALTFIRE ) ) && num != cg.snap->ps.clientNum ) {
		VectorMA( cent->lerpOrigin, 14, cg.refdef.viewaxis[2], feet );
		CG_LightningBolt( cent, feet );
	}
	return qtrue;
}

/*
======================================================================
Items und Projektile, immer in der Ära des Betrachters
======================================================================
*/

static const struct {
	const char	*classname, *doom, *q1;
	int			skin;
	float		scale;
	const char	*q2, *ut, *duke;
} items[] = {
	{ "item_armor_shard", "BON2ABCDCB", "armor", 0, 0.5f, "shard", "shard", "s54k" },
	{ "item_armor_combat", "ARM1AB", "armor", 1, 1, "combat", "thigh", "s54" },
	{ "item_armor_body", "ARM2AB", "armor", 2, 1, "body", "armor", "s54" },
	{ "item_health_small", "BON1ABCDCB", "b_bh10", 0, 0.5f, "stimpack", "vial", "s51" },
	{ "item_health", "STIMA", "b_bh10", 0, 1, "medium", "medbox", "s52" },
	{ "item_health_large", "MEDIA", "b_bh25", 0, 1, "large", "medbox_l", "s53" },
	{ "item_health_mega", "SOULABCDCB", "b_bh100", 0, 1, "mega", "keg", "s100" },
	{ "item_quad", "PSTRA", "quaddama", 0, 1, "quaddama", "udamage", "s55" },
	{ "ammo_bullets", "AMMOA", "b_nail1", 0, 1, "bullets", "a_mini", "s41" },
	{ "ammo_shells", "SBOXA", "b_shell1", 0, 1, "shells", "a_flak", "s49" },
	{ "ammo_cells", "CELPA", "b_nail0", 0, 1, "cells", "a_pulse", "s37" },
	{ "ammo_rockets", "BROKA", "b_rock1", 0, 1, "rockets", "a_rocket", "s44" },
	{ "ammo_grenades", "BROKA", "b_rock1", 0, 1, "grenades", "a_bio", "s47" },
	{ "ammo_slugs", "CELPA", "b_nail0", 0, 1, "slugs", "a_sniper", "s42" },
	{ "ammo_lightning", "CELPA", "b_nail0", 0, 1, "cells", "a_shock", "s37" },
	{ "ammo_bfg", "CELPA", "b_nail0", 0, 1, "cells", "a_war", "s42" },
};

// Grad je Sekunde. Quake 1: EF_ROTATE steckt im Modell, Quake 2: in g_items.c, Unreal: RotationRate
static float ItemSpin( int era, itemType_t type ) {
	static const float	spin[ERA_COUNT][4] = {	// Waffe, Rüstung, Gesundheit, Verstärker. Munition lag überall still
		[ERA_Q1] = { 100, 100, 0, 100 }, [ERA_Q2] = { 100, 100, 0, 100 }, [ERA_UT] = { 27.5f, 0, 0, 27.5f }, [ERA_U4] = { 180, 132, 132, 132 } };

	return type == IT_WEAPON ? spin[era][0] : type == IT_ARMOR ? spin[era][1] : type == IT_HEALTH ? spin[era][2] : type == IT_AMMO ? 0 : spin[era][3];
}

qboolean CG_EraItem( centity_t *cent ) {
	int			i, era = bg_numZones ? BG_ZoneEra( cent->lerpOrigin, 0 ) : CG_ViewEra();
	const gitem_t *item = &bg_itemlist[cent->currentState.modelindex];
	const char	*classname = item->classname, *art;
	refEntity_t	re;
	vec3_t		mins, maxs, feet;
	float		scale, spin = ItemSpin( era, item->giType );

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( item->giType == IT_WEAPON ) {
		i = -1;
		art = looks[era][BG_EraItemWeapon( item->giTag, era )].ground;
		if ( !art ) {
			return qfalse;
		}
		if ( era == ERA_Q1 && cent->currentState.modelindex2 == 1 && Model( era, "backpack" ) ) {
			art = "backpack";	// wer starb, ließ in Quake 1 einen Rucksack fallen
		}
	} else {
		if ( item->giType == IT_AMMO ) {	// Munition, die es in dieser Welt nicht gibt, sieht aus wie die, die man dafür bekommt
			int	cost;
			switch ( BG_EraPool( BG_EraItemWeapon( item->giTag, era ), era, &cost ) ) {
			case WP_MACHINEGUN:			classname = "ammo_bullets"; break;
			case WP_SHOTGUN:			classname = "ammo_shells"; break;
			case WP_ROCKET_LAUNCHER:	classname = "ammo_rockets"; break;
			case WP_GRENADE_LAUNCHER:	classname = "ammo_grenades"; break;
			case WP_RAILGUN:			classname = "ammo_slugs"; break;
			case WP_LIGHTNING:			classname = "ammo_lightning"; break;
			case WP_BFG:				classname = "ammo_bfg"; break;
			default:					classname = "ammo_cells"; break;
			}
		}
		for ( i = 0 ; i < ARRAY_LEN( items ) && strcmp( items[i].classname, classname ) ; i++ ) {
		}
		if ( i == ARRAY_LEN( items ) ) {
			return qfalse;
		}
		art = era == ERA_DOOM ? items[i].doom : era == ERA_Q1 ? items[i].q1 : UNREAL( era ) ? items[i].ut : era == ERA_DUKE ? items[i].duke : items[i].q2;
	}
	VectorCopy( cent->lerpOrigin, feet );
	feet[2] -= ITEM_RADIUS;
	if ( era == ERA_DUKE ) {
		Sprite( va( "duke/%s", art ), feet, qfalse, NULL, 0 );
		return qtrue;
	}
	if ( era == ERA_DOOM ) {
		const char	*seq = art;
		char		name[16];
		Com_sprintf( name, sizeof( name ), "d/%.4s%c0", seq, seq[4 + (int)( cg.time / ( 6 * TIC ) ) % ( strlen( seq ) - 4 )] );
		Sprite( name, feet, seq[0] == 'S' && seq[1] == 'O', NULL, 0 );
		return qtrue;
	}
	memset( &re, 0, sizeof( re ) );
	re.hModel = Model( era, art );
	scale = era == ERA_Q1 && i >= 0 ? items[i].scale : 1;
	VectorSet( mins, 0, AngleNormalize360( ( cg.time & 0xfffff ) * 0.001f * spin ), 0 );
	AnglesToAxis( mins, re.axis );
	trap_R_ModelBounds( re.hModel, mins, maxs );
	feet[2] += -mins[2] * scale + ( spin ? 6 : 0 );
	VectorCopy( feet, re.origin );
	VectorCopy( feet, re.oldorigin );
	VectorCopy( cent->lerpOrigin, re.lightingOrigin );
	re.renderfx = RF_MINLIGHT | RF_LIGHTING_ORIGIN;
	if ( scale != 1 ) {
		VectorScale( re.axis[0], scale, re.axis[0] );
		VectorScale( re.axis[1], scale, re.axis[1] );
		VectorScale( re.axis[2], scale, re.axis[2] );
		re.nonNormalizedAxes = qtrue;
	}
	if ( era == ERA_Q1 && i >= 0 && items[i].skin ) {
		re.customShader = trap_R_RegisterShader( va( "gen/q1/%s%i", items[i].q1, items[i].skin ) );
	}
	trap_R_AddRefEntityToScene( &re );
	return qtrue;
}

static void Trail( centity_t *cent, const vec3_t pos, int era, qboolean bolt ) {
	entAnim_t	*a = &anims[cent->currentState.number];
	vec3_t		d, at;
	float		len;

	if ( cg.time - a->trailTime > 200 ) {
		VectorCopy( pos, a->trail );
	}
	a->trailTime = cg.time;
	VectorSubtract( pos, a->trail, d );
	len = VectorNormalize( d );
	for ( ; len >= 6 ; len -= 6 ) {
		VectorMA( a->trail, 6, d, a->trail );
		VectorCopy( a->trail, at );
		if ( bolt ) {
			Dots( at, NULL, 1, 5, 0, 0, 1.2f, 400, 255, 190, 50 );
		} else if ( era == ERA_Q1 ) {
			Dots( at, NULL, 2, 12, 0, -40, 2, 700, 130, 110, 90 );
			Dots( at, NULL, 1, 8, 0, 0, 2, 200, 255, 150, 40 );
		} else {
			Dots( at, NULL, 2, 10, 0, -20, 1.5f, 600, 170, 170, 170 );
		}
	}
}

// Quake 2: grüne Kugel, die auf alle Gegner in der Nähe Strahlen schickt
static void Beam( const vec3_t from, const vec3_t to, qhandle_t shader, float width, byte r, byte g, byte b ) {
	vec3_t	d, side, up = { 0, 0, 0 }, eye;
	byte	rgba[4] = { r, g, b, 200 };
	float	len;

	VectorSubtract( to, from, d );
	len = VectorNormalize( d );
	VectorSubtract( cg.refdef.vieworg, from, eye );
	CrossProduct( d, eye, side );
	if ( len > 1 && VectorNormalize( side ) > 0.01f ) {
		VectorCopy( side, up );
		Quad( shader, from, d, up, 0, len, -width, width, 0, 1, 1, rgba );
	}
}

static void BfgBall( const vec3_t at ) {
	const genPic_t	*g = Pic( ( cg.time / 100 ) & 1 ? "q2/s_bfg1_1" : "q2/s_bfg1_0" );
	byte			white[4] = { 255, 255, 255, 255 };
	vec3_t			right;
	trace_t			tr;
	int				i;

	VectorNegate( cg.refdef.viewaxis[1], right );
	if ( g ) {
		Quad( g->shader, at, right, cg.refdef.viewaxis[2], -g->w / 2, g->w / 2, -g->h / 2, g->h / 2, 0, g->s, g->t, white );
	}
	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		centity_t	*p = &cg_entities[i];
		if ( p->currentValid && !( p->currentState.eFlags & EF_DEAD ) && Distance( at, p->lerpOrigin ) < 256 ) {
			CG_Trace( &tr, at, NULL, NULL, p->lerpOrigin, -1, CONTENTS_SOLID );
			if ( tr.fraction == 1 ) {
				Beam( at, p->lerpOrigin, dotShader, 3, 90, 255, 90 );
			}
		}
	}
}

qboolean CG_EraMissile( centity_t *cent ) {
	entityState_t	*es = &cent->currentState;
	int				era = CG_ViewEra(), slot = Slot( es->weapon );
	refEntity_t		re;
	const char		*model;
	vec3_t			at, dir, right, up = { 0, 0, 1 };
	float			side, size = 1;
	int				i;

	if ( era == ERA_Q3 && slot > 2 ) {
		return qfalse;
	}
	// Das Geschoss fliegt genau auf der Blickachse, von hinten sieht man es dort nicht. Gezeigt wird es wie im Original
	// ab der Mündung (Quake 2: rechts unten) und läuft in 0,6 s auf die echte Bahn.
	VectorCopy( cent->lerpOrigin, at );
	side = Com_Clamp( 0, 1, 1 - ( cg.time - es->pos.trTime ) / 600.0f );
	if ( era != ERA_Q3 && side > 0 ) {
		VectorNormalize2( es->pos.trDelta, dir );
		CrossProduct( dir, up, right );
		VectorNormalize( right );
		CrossProduct( right, dir, up );
		VectorMA( at, side * ( FLAT( era ) ? 0 : era >= ERA_Q2 ? 8 : era == ERA_Q1 && slot == 1 ? ( es->number & 1 ? 4 : -4 ) : 0 ), right, at );
		VectorMA( at, side * ( FLAT( era ) ? -9 : era == ERA_Q1 ? -6 : -8 ), up, at );
	}
	if ( slot == 4 && ( era == ERA_Q2 || UNREAL( era ) ) ) {	// Doom, Quake 1 und Duke schossen stumme Raketen
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( era == ERA_Q2 ? "q2/snd/weapons_rockfly" : va( "%s/snd/rocketfly", dirs[era] ) ) );
	}
	if ( slot == 4 ) {
		trap_R_AddLightToScene( at, 200, 1, 0.75f, 0.3f );
	} else if ( slot == 6 ) {
		trap_R_AddLightToScene( at, 260, era == ERA_Q1 ? 1 : 0.3f, era == ERA_Q1 ? 0.6f : 1, 0.2f );
	} else if ( slot == 5 ) {	// Granaten leuchten nicht
	} else if ( UNREAL( era ) && es->weapon == WP_ERA_EXTRA ) {
		trap_R_AddLightToScene( at, 110, 0.6f, 0.4f, 1 );
	} else if ( UNREAL( era ) ) {
		trap_R_AddLightToScene( at, 110, 0.3f, 1, 0.3f );
	} else if ( slot != 1 && era != ERA_Q1 ) {
		trap_R_AddLightToScene( at, era == ERA_Q2 ? 200 : 110, era == ERA_Q2 ? 1 : 0.3f, era == ERA_Q2 ? 1 : 0.5f, era == ERA_Q2 ? 0 : 1 );
	}
	if ( era == ERA_DOOM ) {
		vec3_t	angles;
		if ( slot == 4 ) {
			vectoangles( es->pos.trDelta, angles );
			Sprite( va( "d/MISLA%i", Rotation( at, angles[YAW] ) ), at, qtrue, NULL, 0 );
		} else if ( slot == 1 ) {
			Sprite( "d/PUFFA0", at, qtrue, NULL, 0 );
		} else if ( slot == 5 ) {	// Granaten kennt Doom nicht, der Feuerball des Imp kommt ihnen am nächsten
			Sprite( (int)( cg.time / ( 4 * TIC ) ) & 1 ? "d/BAL1B0" : "d/BAL1A0", at, qtrue, NULL, 0 );
		} else if ( slot == 6 ) {
			Sprite( (int)( cg.time / ( 4 * TIC ) ) & 1 ? "d/BFS1B0" : "d/BFS1A0", at, qtrue, NULL, 0 );
		} else {
			Sprite( (int)( cg.time / ( 6 * TIC ) ) & 1 ? "d/PLSSB0" : "d/PLSSA0", at, qtrue, NULL, 0 );
		}
		return qtrue;
	}
	if ( era == ERA_DUKE ) {
		vec3_t	angles;
		if ( slot == 4 || slot == 6 ) {
			vectoangles( es->pos.trDelta, angles );
			Sprite( va( "duke/MISLA%i", Rotation( at, angles[YAW] ) ), at, qtrue, NULL, 0 );
		} else if ( slot == 5 ) {
			Sprite( "duke/s26", at, qfalse, NULL, 0 );
		} else {
			Sprite( slot == 1 ? "duke/HITSA0" : va( "duke/FREZ%c0", 'A' + ( cg.time / 80 ) % 3 ), at, qtrue, NULL, 0 );
		}
		return qtrue;
	}
	memset( &re, 0, sizeof( re ) );
	memset( re.shaderRGBA, 255, 4 );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	if ( era == ERA_Q3 ) {	// Blaster, Nägel und Sägeblätter fremder Ären: kleine Plasmakugel
		re.reType = RT_SPRITE;
		re.radius = slot ? 4 : 9;
		re.customShader = cgs.media.plasmaBallShader;
		trap_R_AddRefEntityToScene( &re );
		return qtrue;
	}
	if ( slot == 6 && era == ERA_Q2 ) {
		BfgBall( at );
		return qtrue;
	}
	if ( UNREAL( era ) && es->weapon == WP_ERA_EXTRA && UNREAL( es->generic1 ) ) {	// Shock-Kugel
		const genPic_t	*g = Pic( va( "%s/ushock%i", dirs[era], 3 + ( cg.time / 60 ) % 3 ) );
		byte			white[4] = { 255, 255, 255, 255 };
		if ( g ) {
			VectorNegate( cg.refdef.viewaxis[1], right );
			Quad( g->shader, at, right, cg.refdef.viewaxis[2], -20, 20, -20, 20, 0, g->s, g->t, white );
		}
		return qtrue;
	}
	if ( era == ERA_UT && slot < 4 && slot != 2 ) {	// Pulse Gun
		const genPic_t	*g = Pic( va( "%s/uplasm0", dirs[era] ) );
		byte			white[4] = { 255, 255, 255, 255 };
		if ( g ) {
			VectorNegate( cg.refdef.viewaxis[1], right );
			Quad( g->shader, at, right, cg.refdef.viewaxis[2], -g->w * 0.4f, g->w * 0.4f, -g->h * 0.4f, g->h * 0.4f, 0, g->s, g->t, white );
		}
		return qtrue;
	}
	if ( UNREAL( era ) ) {
		if ( slot == 4 || slot == 6 ) {
			Trail( cent, at, era, qfalse );
		}
		if ( slot == 5 ) {
			size = es->frame == ERA_SHELL ? 2 : 1 + es->frame * 0.25f;	// geladenes Gel wächst
		}
		model = slot == 5 ? es->frame == ERA_SHELL ? "chunk" : "gel" : slot == 6 ? "warhead" : slot == 4 ? "rocket" : era == ERA_U4 ? "link" : "blade";
	} else if ( slot >= 4 ) {
		Trail( cent, at, era, qfalse );
		model = slot == 5 ? "grenade" : slot == 6 ? "lavaball" : era == ERA_Q1 ? "missile" : "rocket";
	} else {
		model = era == ERA_Q1 ? "s_spike" : "laser";
		if ( era == ERA_Q2 && slot == 0 ) {
			Trail( cent, at, era, qtrue );
		}
	}
	re.hModel = Model( era, model );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	if ( VectorNormalize2( es->pos.trDelta, re.axis[0] ) == 0 ) {
		re.axis[0][2] = 1;
	}
	RotateAroundDirection( re.axis, slot > 4 && !UNREAL( era ) ? cg.time / 4 : 0 );
	if ( era == ERA_UT && slot == 2 ) {	// das Sägeblatt liegt flach und kreist um seine Achse
		VectorSet( dir, 0, ( cg.time * 2 ) % 360, 0 );
		AnglesToAxis( dir, re.axis );
	}
	if ( slot < 4 && !UNREAL( era ) ) {	// die Originale sind nur 1,5 Einheiten dick und bei 1500 Einheiten/s kaum zu sehen
		size = 1.6f;
	}
	if ( size != 1 ) {
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorScale( re.axis[i], size, re.axis[i] );
		}
		re.nonNormalizedAxes = qtrue;
	}
	trap_R_AddRefEntityToScene( &re );
	if ( slot < 4 && era == ERA_Q2 ) {
		static const byte	glow[4] = { 255, 130, 20, 170 };
		re.reType = RT_SPRITE;
		re.radius = 6;
		re.customShader = dotShader;
		memcpy( re.shaderRGBA, glow, 4 );
		trap_R_AddRefEntityToScene( &re );
	}
	return qtrue;
}

// Splitter der Flak Cannon. Der Treffer zählt sofort, die Splitter fliegen nur fürs Auge hinterher und prallen einmal ab.
// shortcut: schneller als im Original, damit Bild und Treffer zusammenpassen. Echte Geschosse nehmen, falls Flak langsam fliegen soll.
void CG_EraChunk( const vec3_t start, const trace_t *hit ) {
	int		era = CG_ViewEra();
	vec3_t	d, right, up, from;
	float	len;
	fx_t	*f;

	if ( !UNREAL( era ) ) {
		return;
	}
	VectorSubtract( hit->endpos, start, d );
	VectorNormalize( d );
	BG_ShotgunAxis( d, right, up );
	VectorMA( start, 8, right, from );
	VectorMA( from, -8, up, from );
	VectorMA( from, 30, d, from );
	VectorSubtract( hit->endpos, from, d );
	len = VectorNormalize( d );
	if ( len < 8 ) {
		return;
	}
	f = NewFx( from, 1, len / 3 );
	f->model = Model( era, "chunk" );
	f->chunk = qtrue;
	VectorScale( d, 3000, f->velocity );
	RandomAxis( f );
	if ( hit->fraction == 1 || ( hit->surfaceFlags & SURF_NOIMPACT ) || hit->entityNum < MAX_CLIENTS ) {
		return;
	}
	f = NewFx( hit->endpos, 1, 600 );
	f->start += len / 3;
	f->model = Model( era, "chunk" );
	f->chunk = f->bounce = qtrue;
	VectorMA( d, -2 * DotProduct( d, hit->plane.normal ), hit->plane.normal, d );
	VectorMA( hit->endpos, 2, hit->plane.normal, f->origin );
	VectorScale( d, 350 + rand() % 200, f->velocity );
	RandomAxis( f );
}

/*
======================================================================
Einschläge, Blut, Fleisch, Teleport
======================================================================
*/

// Faust, Axt und Hammer treffen eine Figur: Klang in der Ära des Angreifers
void CG_EraMeleeHit( vec3_t origin, int era ) {
	if ( era == ERA_DUKE ) {
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "duke/snd/kickhit" ) );
	} else if ( era == ERA_DOOM || era == ERA_Q1 ) {
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( era ? "q1/snd/player_axhit1" : "d/snd/dspunch" ) );
	}
}

// Spuren an der Wand. Doom und die ersten beiden Quakes hatten keine
static void Mark( int era, const char *name, const vec3_t at, const vec3_t dir, float radius ) {
	CG_ImpactMark( trap_R_RegisterShader( va( "gen/%s/mark/%s", dirs[era], name ) ), at, dir, random() * 360, 1, 1, 1, 1, qtrue, radius, qfalse );
}

qboolean CG_EraHitWall( int weapon, vec3_t origin, vec3_t dir ) {
	int		era = CG_ViewEra(), slot = Slot( weapon ), i;
	vec3_t	at;
	fx_t	*f;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( weapon == WP_NONE && era == ERA_Q1 ) {	// Nahkampf gegen die Wand
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "q1/snd/player_axhit2" ) );
	}
	VectorMA( origin, slot >= 4 && slot <= 6 ? 12 : 3, dir, at );
	if ( era == ERA_DUKE ) {
		if ( slot >= 4 && slot <= 6 ) {
			SpriteFx( era, "BOOMABCDEFGHIJKLMNOPQRSTU", at, 1.35f, 0 );
			fx[( nextFx - 1 ) % MAX_FX].light = 300;
			VectorSet( fx[( nextFx - 1 ) % MAX_FX].color, 1, 0.7f, 0.3f );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "duke/snd/boom" ) );
		} else if ( weapon == WP_NONE ) {
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "duke/snd/kickhit" ) );
		} else if ( slot == 3 || slot == 0 ) {
			SpriteFx( era, "FREZABC", at, 3, 0 );
		} else {
			SpriteFx( era, "HITSABCD", at, 2, 0 );
			Mark( era, "bullet", origin, dir, 3 );
			if ( slot == 1 && rand() % 4 == 0 ) {
				trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "duke/snd/ricochet" ) );
			}
		}
		return qtrue;
	}
	if ( UNREAL( era ) ) {
		static const char	*snd[9] = { "plasmahit", NULL, NULL, "plasmahit", "boom", "gelhit", "nuke", "shockhit", "shockhit" };

		if ( slot != 5 && slot != 7 && weapon ) {
			Mark( era, slot == 1 || slot == 2 ? "bullet" : slot == 4 || slot == 6 ? "burn" : era == ERA_UT ? "shock" : "burn", origin, dir, slot == 6 ? 90 : slot == 4 ? 30 : slot == 1 || slot == 2 ? 2 : weapon == WP_ERA_EXTRA ? 14 : 7 );
		}
		if ( slot == 4 || slot == 6 ) {
			f = NewFx( at, 8, slot == 6 ? 110 : 65 );
			f->sprite = slot == 6 ? "unukex" : rand() & 1 ? "uboomA" : "uboomB";
			f->light = slot == 6 ? 700 : 300;
			VectorSet( f->color, 1, 0.75f, 0.4f );
			Dots( at, NULL, slot == 6 ? 200 : 40, slot == 6 ? 420 : 200, 0, 300, 2, 700, 255, 200, 110 );
		} else if ( slot == 5 ) {
			Dots( at, dir, 60, 110, 80, 500, 3, 700, 70, 230, 40 );
		} else if ( slot == 1 || slot == 2 ) {
			Dots( at, dir, 8, 40, 50, 300, 1.3f, 450, 255, 215, 140 );
		} else {
			f = NewFx( at, slot >= 7 ? 12 : 5, slot >= 7 ? 40 : 60 );
			f->sprite = slot >= 7 ? "ushock" : "uplasm";
			f->light = 160;
			VectorSet( f->color, slot >= 7 ? 0.6f : 0.3f, slot >= 7 ? 0.4f : 1, slot >= 7 ? 1 : 0.3f );
		}
		if ( snd[slot] ) {
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "%s/snd/%s", dirs[era], snd[slot] ) ) );
		}
		return qtrue;
	}
	if ( slot == 6 ) {
		static const char *snd[3] = { "d/snd/dsrxplod", "q1/snd/weapons_r_exp3", "q2/snd/weapons_bfg__x1b" };

		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( snd[era] ) );
		if ( era == ERA_DOOM ) {
			SpriteFx( era, "BFE1ABCDEF", at, 8, 0 );
		} else {
			f = NewFx( at, era == ERA_Q1 ? 6 : 4, 100 );
			f->sprite = era == ERA_Q1 ? "EXPLOD" : "s_bfg3";
			Dots( at, NULL, 200, 300, 0, 100, 2.5f, 900, era == ERA_Q1 ? 255 : 90, era == ERA_Q1 ? 160 : 255, 60 );
		}
		f = &fx[( nextFx - 1 ) % MAX_FX];
		f->light = 400;
		VectorSet( f->color, era == ERA_Q1 ? 1 : 0.3f, era == ERA_Q1 ? 0.6f : 1, 0.2f );
		return qtrue;
	}
	if ( slot == 4 || slot == 5 ) {
		static const char *snd[3] = { "d/snd/dsbarexp", "q1/snd/weapons_r_exp3", "q2/snd/weapons_rocklx1a" };

		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( slot == 5 && era == ERA_Q2 ? "q2/snd/weapons_grenlx1a" : snd[era] ) );
		if ( era == ERA_DOOM ) {
			SpriteFx( era, "MISLBCD", at, 6, 0 );
		} else if ( era == ERA_Q1 ) {
			f = NewFx( at, 6, 100 );
			f->sprite = "EXPLOD";
			Dots( at, NULL, 400, 256, 0, 40, 2.5f, 800, 255, 160, 50 );
		} else {
			f = NewFx( at, 15, 100 );
			f->model = Model( 2, "r_explode" );
			f->baseFrame = rand() & 1 ? 15 : 0;
			f->fade = qtrue;
			for ( i = 0 ; i < 7 ; i++ ) {
				f->shaders[i] = trap_R_RegisterShader( i ? va( "gen/q2/r_explode%i", i ) : "gen/q2/r_explode" );
			}
			{
				vec3_t	angles = { 0, rand() % 360, 0 };
				AnglesToAxis( angles, f->axis );
			}
			Dots( at, NULL, 200, 190, 0, 40, 2, 900, 255, 190, 80 );
		}
		f = &fx[( nextFx - 1 ) % MAX_FX];
		f->light = era == ERA_Q2 ? 350 : 300;
		VectorSet( f->color, 1, era == ERA_Q2 ? 0.5f : 0.7f, era == ERA_Q2 ? 0.5f : 0.3f );
		return qtrue;
	}
	if ( slot == 3 || slot == 0 ) {
		if ( era == ERA_DOOM ) {
			SpriteFx( era, "PLSEABCDE", at, 4, 0 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "d/snd/dsfirxpl" ) );
		} else if ( era == ERA_Q1 ) {
			Dots( at, dir, 14, 45, 30, 40, 1.5f, 400, 150, 130, 100 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( rand() % 5 ? "q1/snd/weapons_tink1" : "q1/snd/weapons_ric1" ) );
		} else {
			f = NewFx( at, 3, 100 );
			f->fade = qtrue;
			f->model = Model( 2, "explode" );
			f->light = 150;
			VectorSet( f->color, 1, 1, 0 );
			VectorCopy( dir, f->axis[2] );
			PerpendicularVector( f->axis[0], dir );
			CrossProduct( f->axis[2], f->axis[0], f->axis[1] );
			Dots( at, dir, 40, 40, 40, 40, 1.2f, 600, 255, 220, 60 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "q2/snd/weapons_lashit" ) );
		}
		return qtrue;
	}
	if ( slot >= 7 ) {	// Blitz und Railgun
		Dots( at, dir, slot == 7 ? 4 : 20, 40, 40, 200, 1.5f, 400, 120, 170, 255 );
	} else if ( era == ERA_DOOM ) {
		SpriteFx( era, "PUFFABCD", at, 4, 35 );
	} else {
		Dots( at, dir, era == ERA_Q1 ? 10 : 8, 30, era == ERA_Q1 ? 15 : 40, 40, 1.3f, 450,
			era == ERA_Q1 ? 120 : 200, era == ERA_Q1 ? 110 : 180, era == ERA_Q1 ? 100 : 120 );
		if ( slot == 1 && weapon && rand() % 4 == 0 ) {
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( era == ERA_Q1 ? "q1/snd/weapons_ric1" : "q2/snd/world_ric1" ) );
		}
	}
	return qtrue;
}

qboolean CG_EraBleed( vec3_t origin, int entityNum ) {
	int	era = CG_ViewEra();

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( entityNum == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		return qtrue;	// eigenes Blut nicht vor die Kamera
	}
	if ( ( UNREAL( era ) || era == ERA_DUKE ) && rand() & 1 ) {	// spritzt an die nächste Wand
		trace_t	tr;
		vec3_t	end;

		VectorSet( end, origin[0] + crandom() * 140, origin[1] + crandom() * 140, origin[2] - random() * 60 );
		CG_Trace( &tr, origin, NULL, NULL, end, entityNum, CONTENTS_SOLID );
		if ( tr.fraction < 1 && !( tr.surfaceFlags & SURF_NOMARKS ) ) {
			Mark( era, "blood", tr.endpos, tr.plane.normal, 8 + rand() % 7 );
		}
	}
	if ( era == ERA_DOOM ) {
		SpriteFx( era, "BLUDCBA", origin, 8, -20 );
	} else if ( era == ERA_DUKE ) {
		SpriteFx( era, "BLUDABCD", origin, 5, -20 );
	} else {
		// dunkles Blutrot wie in der Palette von Quake 2, helles Rot würde beim Ausblenden rosa
		Dots( origin, NULL, 14, 45, 0, UNREAL( era ) ? 350 : 40, 1.6f, 600, 135, era == ERA_Q2 ? 22 : 8, 0 );
	}
	return qtrue;
}

qboolean CG_EraGib( centity_t *cent ) {
	static const char	*parts[ERA_COUNT][4] = { { NULL }, { "h_player", "gib1", "gib2", "gib3" }, { "head2", "sm_meat", "sm_meat", "sm_meat" }, { NULL }, { "gib1", "gib2", "gib3", "gib4" }, { "JIBSA", "JIBSB", "JIBSC", "JIBSD" }, { "gib1", "gib2", "gib3", "gib4" } };
	static const char	*snd[ERA_COUNT] = { "d/snd/dsslop", "q1/snd/player_udeath", "q2/snd/misc_udeath", NULL, "ut/snd/gib", "duke/snd/gib", "u4/snd/gib" };
	int					i, era = EntEra( cent->currentState.number );
	fx_t				*f;
	vec3_t				at;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	trap_S_StartSound( NULL, cent->currentState.number, CHAN_BODY, Snd( snd[era] ) );
	VectorCopy( cent->lerpOrigin, at );
	if ( era == ERA_DOOM ) {
		at[2] += MINS_Z;
		SpriteFx( era, Second( &cent->currentState ) ? "PLY2OPQRSTUVW" : "PLAYOPQRSTUVW", at, 5, 0 );
		fx[( nextFx - 1 ) % MAX_FX].hold = 6000;
		return qtrue;
	}
	for ( i = 0 ; i < 8 ; i++ ) {
		const char	*part = parts[era][i ? 1 + i % 3 : 0];	// nur einen Kopf

		f = NewFx( at, 1, era == ERA_Q1 || era == ERA_Q2 ? 10000 + rand() % 10000 : 3000 + rand() % 2000 );
		if ( era == ERA_DUKE ) {
			f->sprite = part;
			f->era = era;
		} else {
			f->model = Model( era, part );
			if ( !f->model ) {
				f->model = Model( era, "chest" );
			}
			f->blood = era == ERA_Q1 || era == ERA_Q2;
		}
		f->bounce = qtrue;
		VectorSet( f->velocity, crandom() * 250, crandom() * 250, 250 + crandom() * 120 );
		RandomAxis( f );
	}
	Dots( at, NULL, 60, 120, 0, 400, 2, 900, 130, 12, 0 );
	return qtrue;
}

// Leere Hülsen, für Duke und UT99. Quake 3 wirft seine eigenen, die anderen warfen keine
void CG_EraBrass( centity_t *cent ) {
	int			era = EntEra( cent->currentState.number ), weapon = cent->currentState.weapon;
	qboolean	mine = cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson;
	vec3_t		axis[3], at;
	fx_t		*f;

	if ( !( era == ERA_DUKE || era == ERA_UT ) || !( weapon == WP_ERA_SIDEARM || weapon == WP_MACHINEGUN || weapon == ( era == ERA_DUKE ? WP_SHOTGUN : WP_RAILGUN ) ) || cg_brassTime.integer <= 0 ) {
		return;
	}
	AnglesToAxis( cent->lerpAngles, axis );
	VectorCopy( mine ? cg.refdef.vieworg : cent->lerpOrigin, at );
	VectorMA( at, 18, axis[0], at );
	VectorMA( at, -7, axis[1], at );
	VectorMA( at, mine ? -7 : 12, axis[2], at );
	f = NewFx( at, 1, 2500 );
	if ( era == ERA_DUKE ) {
		f->sprite = weapon == WP_SHOTGUN ? "SHLBA" : "SHLAA";
		f->era = era;
		f->start += weapon == WP_SHOTGUN ? 350 : 0;		// erst beim Durchladen
	} else {
		f->model = Model( era, "shell" );
		f->shell = qtrue;
		RandomAxis( f );
	}
	f->bounce = qtrue;
	VectorScale( axis[1], -90 - rand() % 50, f->velocity );
	f->velocity[2] += 110 + rand() % 50;
}

// Eine Ware ist wieder da
void CG_EraItemFog( const centity_t *cent ) {
	int		era = CG_ViewEra();
	vec3_t	at;

	VectorCopy( cent->lerpOrigin, at );
	if ( FLAT( era ) ) {
		at[2] -= ITEM_RADIUS;
		SpriteFx( era, era == ERA_DOOM ? "IFOGABABCDE" : "STARABCDEFFEDCBA", at, era == ERA_DOOM ? 6 : 2.3f, 0 );
	} else if ( era == ERA_Q2 ) {
		Dots( at, NULL, 64, 60, 0, 40, 1.6f, 800, 60, 230, 60 );
	} else if ( UNREAL( era ) ) {
		Dots( at, NULL, 40, 70, 0, 0, 2, 700, era == ERA_U4 ? 255 : 170, era == ERA_U4 ? 220 : 200, era == ERA_U4 ? 90 : 255 );
	}
}

qboolean CG_EraTeleport( vec3_t origin ) {
	static const char	*snd[ERA_COUNT] = { "d/snd/dstelept", "q1/snd/misc_r_tele1", "q2/snd/misc_tele1", NULL, "ut/snd/tele", "duke/snd/tele", "u4/snd/tele" };
	int					era = CG_ViewEra();
	vec3_t				at;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	VectorCopy( origin, at );
	if ( era == ERA_DOOM ) {
		at[2] += MINS_Z;
		if ( Distance( origin, cg.snap->ps.origin ) < 40 ) {	// P_Teleport: 20 Einheiten vor dem Ankommenden, so sieht er den Nebel selbst
			at[0] += 20 * cos( cg.snap->ps.viewangles[YAW] * M_PI / 180 );
			at[1] += 20 * sin( cg.snap->ps.viewangles[YAW] * M_PI / 180 );
		}
		SpriteFx( era, "TFOGABABCDEFGHIJ", at, 6, 0 );
	} else if ( era == ERA_DUKE ) {
		SpriteFx( era, "STARABCDEF", at, 3, 0 );
	} else {
		vec3_t	d, p;	// R_TeleportSplash: ein Gitter in Körpergröße, das auseinanderfliegt

		for ( d[0] = -16 ; d[0] < 16 ; d[0] += 5 ) {
			for ( d[1] = -16 ; d[1] < 16 ; d[1] += 5 ) {
				for ( d[2] = -24 ; d[2] < 32 ; d[2] += 5 ) {
					VectorAdd( at, d, p );
					VectorNormalize( d );
					Dots( p, d, 1, 0, 50 + rand() % 64, 40, 2, 400, 200, 200, 200 );
					VectorSubtract( p, at, d );
				}
			}
		}
	}
	trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( snd[era] ) );
	return qtrue;
}

/*
======================================================================
Klänge
======================================================================
*/

qboolean CG_EraFireSound( centity_t *cent ) {
	static int	humTime[MAX_GENTITIES];
	int			num = cent->currentState.number, era = EntEra( num ), weapon = cent->currentState.weapon;
	const char	*snd = looks[era][weapon].sound;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( era == ERA_Q2 && ( weapon == WP_MACHINEGUN || weapon == WP_ERA_SIDEARM ) ) {
		snd = va( "q2/snd/weapons_machgf%ib", 1 + rand() % 5 );
	}
	if ( weapon == WP_LIGHTNING ) {	// der Donner aus Quake 1 dauert länger als ein Schuss
		if ( cg.time - humTime[num] >= 0 && cg.time - humTime[num] < 600 ) {
			return qtrue;
		}
		humTime[num] = cg.time;
	}
	if ( snd ) {
		trap_S_StartSound( NULL, num, CHAN_WEAPON, Snd( snd ) );
	}
	return qtrue;
}

// Schmerz, Tod, Sprung und Sturz in der Ära der Figur. 0 = Quake 3 ist zuständig.
sfxHandle_t CG_EraCustomSound( int num, const char *name ) {
	int			era = EntEra( num );
	qboolean	second = num >= 0 && num < MAX_GENTITIES && Second( &cg_entities[num].currentState );
	const char	*n = name + 1, *b = second ? "b" : "", *sex;

	if ( era == ERA_Q3 || name[0] != '*' ) {
		return 0;
	}
	if ( !strncmp( n, "gasp", 4 ) && era != ERA_U4 ) {
		return Snd( era == ERA_DOOM ? "null" : era == ERA_Q1 ? "q1/snd/player_gasp2" : era == ERA_Q2 ? "q2/snd/player_gasp1" : va( "%s/snd/gasp", dirs[era] ) );
	}
	sex = second && Model( ERA_Q2, "player2" ) ? "female" : "male";
	if ( UNREAL( era ) || era == ERA_DUKE ) {
		if ( era == ERA_DUKE && second && ( !strncmp( n, "death", 5 ) || !strncmp( n, "pain", 4 ) ) ) {
			return Snd( *n == 'd' ? "duke/snd/pigdeath" : "duke/snd/pigpain" );
		}
		b = era == ERA_DUKE ? "" : b;
		return !strncmp( n, "death", 5 ) ? Snd( era == ERA_DUKE ? "duke/snd/death" : va( "%s/snd/death%i%s", dirs[era], 1 + rand() % 4, b ) )
			: !strncmp( n, "pain", 4 ) ? Snd( va( "%s/snd/pain%i%s", dirs[era], 1 + rand() % 4, b ) )
			: !strncmp( n, "jump", 4 ) ? Snd( era == ERA_DUKE ? "null" : va( "%s/snd/jump%s", dirs[era], b ) ) : !strncmp( n, "fall1", 5 ) ? Snd( va( "%s/snd/land%s", dirs[era], b ) )
			: !strncmp( n, "taunt", 5 ) || !strncmp( n, "falling", 7 ) ? Snd( "null" ) : 0;
	}
	if ( !strncmp( n, "death", 5 ) ) {
		return Snd( era == ERA_DOOM ? "d/snd/dspldeth" : era == ERA_Q1 ? va( "q1/snd/player_death%i", 1 + rand() % 5 ) : va( "q2/snd/player_%s_death%i", sex, 1 + rand() % 4 ) );
	}
	if ( !strncmp( n, "pain", 4 ) ) {
		int	level = atoi( n + 4 );
		return Snd( era == ERA_DOOM ? "d/snd/dsplpain" : era == ERA_Q1 ? va( "q1/snd/player_pain%i", 1 + rand() % 6 ) : va( "q2/snd/player_%s_pain%i_1", sex, level ? level : 100 ) );
	}
	if ( !strncmp( n, "jump", 4 ) ) {
		return Snd( era == ERA_DOOM ? "null" : era == ERA_Q1 ? "q1/snd/player_plyrjmp8" : va( "q2/snd/player_%s_jump1", sex ) );
	}
	if ( !strncmp( n, "fall1", 5 ) ) {
		return Snd( era == ERA_DOOM ? "d/snd/dsoof" : era == ERA_Q1 ? "q1/snd/player_land2" : va( "q2/snd/player_%s_fall2", sex ) );
	}
	if ( !strncmp( n, "taunt", 5 ) || !strncmp( n, "falling", 7 ) ) {
		return Snd( "null" );
	}
	return 0;	// Ertrinken: Quake 3
}

sfxHandle_t CG_EraPickupSound( const gitem_t *item, qboolean mine ) {
	static int	quipTime;
	int			era = CG_ViewEra(), r;

	if ( era == ERA_Q3 ) {
		return 0;
	}
	if ( era == ERA_DUKE && item->giType == IT_WEAPON && mine && ( cg.time < quipTime || cg.time - quipTime > 4000 ) ) {	// randgetweapsnds
		quipTime = cg.time;
		r = rand() % 100;
		return Snd( va( "duke/snd/quip%i", r < 25 ? 1 : r < 53 ? 2 : r < 76 ? 3 : r < 89 ? 4 : 5 ) );
	}
	if ( era == ERA_DUKE ) {
		return Snd( item->giType == IT_WEAPON ? "duke/snd/weapon" : item->giType != IT_HEALTH ? "duke/snd/get" : item->quantity == 100 ? "duke/snd/atomic" : item->quantity == 5 ? "duke/snd/drink" : "duke/snd/get" );
	}
	if ( UNREAL( era ) ) {
		switch ( item->giType ) {
		case IT_WEAPON:		return Snd( va( "%s/snd/w_pkup", dirs[era] ) );
		case IT_AMMO:		return Snd( va( "%s/snd/am_pkup", dirs[era] ) );
		case IT_ARMOR:		return Snd( va( "%s/snd/ar_pkup", dirs[era] ) );
		case IT_HEALTH:		return Snd( va( "%s/snd/%s", dirs[era], item->quantity == 100 ? "bighealth" : "health" ) );
		case IT_POWERUP:	return Snd( va( "%s/snd/amp", dirs[era] ) );
		default:			return 0;
		}
	}
	switch ( item->giType ) {
	case IT_WEAPON:
		return Snd( era == ERA_DOOM ? "d/snd/dswpnup" : era == ERA_Q1 ? "q1/snd/weapons_pkup" : "q2/snd/misc_w_pkup" );
	case IT_AMMO:
		return Snd( era == ERA_DOOM ? "d/snd/dsitemup" : era == ERA_Q1 ? "q1/snd/weapons_lock4" : "q2/snd/misc_am_pkup" );
	case IT_ARMOR:
		return Snd( era == ERA_DOOM ? "d/snd/dsitemup" : era == ERA_Q1 ? "q1/snd/items_armor1" : "q2/snd/misc_ar1_pkup" );
	case IT_HEALTH:
		if ( era == ERA_DOOM ) {
			return Snd( item->quantity == 100 ? "d/snd/dsgetpow" : "d/snd/dsitemup" );
		}
		if ( era == ERA_Q1 ) {
			return Snd( item->quantity == 100 ? "q1/snd/items_r_item2" : item->quantity == 5 ? "q1/snd/items_r_item1" : "q1/snd/items_health1" );
		}
		return Snd( item->quantity == 100 ? "q2/snd/items_m_health" : item->quantity == 5 ? "q2/snd/items_s_health" : item->quantity == 50 ? "q2/snd/items_l_health" : "q2/snd/items_n_health" );
	case IT_POWERUP:
		return Snd( era == ERA_DOOM ? "d/snd/dsgetpow" : era == ERA_Q1 ? "q1/snd/items_damage" : "q2/snd/items_damage" );
	default:
		return 0;
	}
}

/*
======================================================================
Eigene Waffe
======================================================================
*/

// 0 = oben, 1 = ganz unten
static float WeaponDrop( const playerState_t *ps ) {
	int		drop, raise;

	BG_EraSwitchTime( ps->generic1, cgs.eraReal, &drop, &raise );
	if ( ps->weaponstate == WEAPON_DROPPING && drop ) {
		return Com_Clamp( 0, 1, 1 - ps->weaponTime / (float)drop );
	}
	if ( ps->weaponstate == WEAPON_RAISING && raise ) {
		return Com_Clamp( 0, 1, ps->weaponTime / (float)raise );
	}
	return 0;
}

// Waffe aus Unreal Tournament 2004: Schuss, Ziehen und Wegstecken, fließend zwischen den Bildern
static void U4Frame( refEntity_t *re, const look_t *look, const playerState_t *ps, int since ) {
	int		first = look->fire.first, last = look->fire.last, rest = look->idle.first;
	float	at = since * 0.02f, drop = WeaponDrop( ps );

	if ( drop > 0 ) {
		first = rest + ( ps->weaponstate == WEAPON_RAISING ? 1 : 6 );
		last = first + 4;
		at = 4.99f * ( ps->weaponstate == WEAPON_RAISING ? 1 - drop : drop );
	} else if ( look->loop ) {	// der Lauf der Minigun dreht sich dreimal je Sekunde
		at = since < 150 ? fmod( cg.time * ( ps->weapon == WP_MACHINEGUN ? 0.03 : 0.02 ), look->loop ) : 1000;
	}
	re->oldframe = first + (int)at;
	re->backlerp = 1 - ( at - (int)at );
	re->frame = re->oldframe + 1;
	if ( re->oldframe > last ) {
		re->oldframe = re->frame = rest;
	} else if ( re->frame > last ) {
		re->frame = drop > 0 && ps->weaponstate == WEAPON_DROPPING ? last : look->loop && drop <= 0 ? first : rest;
	}
}

qboolean CG_EraViewWeapon( playerState_t *ps ) {
	static lerp_t	lerp;
	// So weit sitzt die Waffe in Unreal rechts, siehe die Lage in Importer.swift
	static const float	utSide[ARSENAL] = { [WP_GAUNTLET] = 12.8f, [WP_MACHINEGUN] = 2.8f, [WP_SHOTGUN] = 8, [WP_PLASMAGUN] = 0, [WP_ROCKET_LAUNCHER] = 8, [WP_GRENADE_LAUNCHER] = 6.8f,
		[WP_RAILGUN] = 12.8f, [WP_BFG] = 8, [WP_ERA_EXTRA] = 12.8f, [WP_ERA_SIDEARM] = 16, [WP_ERA_SHOTGUN] = 13.6f };
	static const float	u4Side[ARSENAL] = { [WP_GAUNTLET] = 96, [WP_MACHINEGUN] = 55, [WP_SHOTGUN] = 140, [WP_PLASMAGUN] = 39, [WP_ROCKET_LAUNCHER] = 148, [WP_GRENADE_LAUNCHER] = 133,
		[WP_RAILGUN] = 49, [WP_BFG] = 125, [WP_ERA_EXTRA] = 96, [WP_ERA_SIDEARM] = 94, [WP_ERA_SHOTGUN] = 58 };	// SmallViewOffset gegen CenteredOffsetY
	int			era = CG_ViewEra(), slot = Slot( ps->weapon ), since, frame = 0;
	int			hand = era == ERA_Q2 || UNREAL( era ) ? cg_eraHand.integer : HAND_RIGHT;	// nur dort gab es die Wahl
	const look_t *look = &looks[era][ps->weapon];
	refEntity_t	re;
	vec3_t		angles;
	float		up;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	Shield( &cg.predictedPlayerEntity.currentState, cg.refdef.vieworg, cg.refdefViewAngles, 25 );
	if ( ps->eFlags & ( EF_FIRING | EF_ALTFIRE ) ) {
		VectorMA( cg.refdef.vieworg, 16, cg.refdef.viewaxis[0], angles );
		VectorMA( angles, -8, cg.refdef.viewaxis[2], angles );
		if ( era == ERA_Q1 ) {	// der Donnerkeil kommt aus der Körpermitte, vom Auge aus sähe man nur einen Strich
			VectorCopy( cg.refdef.vieworg, angles );
			angles[2] -= 22;
		}
		if ( ps->weapon == WP_PLASMAGUN && hand != HAND_CENTER ) {	// der Strahl beginnt an der Mündung
			VectorMA( angles, 14, cg.refdef.viewaxis[0], angles );
			VectorMA( angles, hand == HAND_LEFT ? 8 : -8, cg.refdef.viewaxis[1], angles );
		}
		CG_LightningBolt( &cg.predictedPlayerEntity, angles );
	}
	if ( cg.zoomed && UNREAL( era ) ) {
		return qtrue;	// Blick durchs Zielfernrohr
	}
	if ( era == ERA_DOOM || !look->view ) {
		return qtrue;	// Doom zeichnet die Waffe als Bild im HUD
	}
	if ( era == ERA_Q2 && hand == HAND_CENTER ) {
		return qtrue;	// „center“ blendet die Waffe in Quake 2 aus
	}
	since = cg.predictedPlayerEntity.muzzleFlashTime ? cg.time - cg.predictedPlayerEntity.muzzleFlashTime : 99999;
	if ( look->loop ) {		// Dauerfeuer kreist, solange geschossen wird
		frame = since < 150 ? look->fire.first + ( cg.time / 100 ) % look->loop : -1;
	} else {
		frame = Once( look->fire, since, 10 );
	}
	if ( frame < 0 ) {
		frame = Loop( look->idle, 10 );
	}
	memset( &re, 0, sizeof( re ) );
	CG_CalculateWeaponPosition( re.origin, angles );
	up = era == ERA_U4 ? 0 : -24 * WeaponDrop( ps );
	if ( era == ERA_Q1 ) {
		up += 2;	// wie im Original bei voller Statusleiste, sonst verschwinden die Schrotflinten dahinter
	} else if ( cg_fov.integer > 90 ) {
		up -= 0.1f * ( cg_fov.integer - 90 );
	}
	VectorMA( re.origin, up, cg.refdef.viewaxis[2], re.origin );
	if ( hand == HAND_CENTER ) {
		VectorMA( re.origin, ( era == ERA_U4 ? u4Side : utSide )[ps->weapon], cg.refdef.viewaxis[1], re.origin );
	}
	VectorCopy( re.origin, re.oldorigin );
	AnglesToAxis( angles, re.axis );
	re.hModel = Model( era, hand == HAND_LEFT ? va( "%s_l", look->view ) : look->view );
	if ( era == ERA_U4 ) {
		U4Frame( &re, look, ps, since );
	} else {
		Lerp( &lerp, &re, era * ARSENAL + ps->weapon, frame );
		if ( since < 100 ) {
			re.backlerp = 0;	// der Schuss ist sofort zu sehen
		}
	}
	re.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON | RF_MINLIGHT;
	CG_AddRefEntityWithPowerups( &re, &cg.predictedPlayerEntity.currentState, TEAM_FREE );
	if ( since < 80 && slot ) {
		trap_R_AddLightToScene( cg.refdef.vieworg, 250, 1, 0.8f, 0.4f );
	}
	return qtrue;
}

/*
======================================================================
HUD
======================================================================
*/

static float	ox, sx, sy;		// 320 Einheiten breite Fläche, mittig, mit Doom-Bildpunkten im Verhältnis 1:1,2

static void Canvas( float height ) {
	sy = cgs.glconfig.vidHeight / height;
	sx = height == 200 ? sy / 1.2f : sy;
	ox = ( cgs.glconfig.vidWidth - 320 * sx ) / 2;
}

static void PutPic( const char *name, float x, float y ) {
	const genPic_t	*g = Pic( name );
	if ( g ) {
		trap_R_DrawStretchPic( ox + ( x - g->left ) * sx, ( y - g->top ) * sy, g->w * sx, g->h * sy, 0, 0, g->s, g->t, g->shader );
	}
}

// rechtsbündige Zahl
static void PutNum( const char *prefix, int value, float right, float y, float width, int maxDigits ) {
	char	s[12];
	int		i, len;

	Com_sprintf( s, sizeof( s ), "%i", value < 0 ? 0 : value );
	len = strlen( s );
	if ( len > maxDigits ) {
		Com_sprintf( s, sizeof( s ), "%.*s", maxDigits, "999999" );
		len = maxDigits;
	}
	for ( i = 0 ; i < len ; i++ ) {
		PutPic( va( "%s%c", prefix, s[i] ), right - ( len - i ) * width, y );
	}
}

static void DoomWeapon( playerState_t *ps ) {
	static const struct { char pic; int tics; } ssg[] = { { 'A', 7 }, { 'B', 7 }, { 'C', 7 }, { 'D', 7 }, { 'E', 7 }, { 'F', 7 }, { 'G', 6 }, { 'H', 6 }, { 'A', 3 } };
	static const struct { char pic; int tics; } fist[] = { { 'B', 4 }, { 'C', 4 }, { 'D', 5 }, { 'C', 4 }, { 'B', 5 } };
	static int	lastTic;
	int			since, i;
	float		tic, x, y, bob;
	char		base = 'A', flash[16] = "";
	const char	*art = looks[ERA_DOOM][ps->weapon].view;
	byte		rgba[4];
	vec4_t		color;

	if ( !art || ps->stats[STAT_HEALTH] <= 0 || !cg_drawGun.integer || cg.renderingThirdPerson ) {
		return;
	}
	since = cg.predictedPlayerEntity.muzzleFlashTime ? cg.time - cg.predictedPlayerEntity.muzzleFlashTime : 99999;
	tic = since / TIC;
	switch ( ps->weapon ) {
	case WP_ERA_SHOTGUN:
		tic *= 1.35f;	// 34 Tics auf 0,7 s gestaucht
		if ( tic < 7 ) {
			Com_sprintf( flash, sizeof( flash ), "d/SHTF%c0", tic < 4 ? 'A' : 'B' );
		} else if ( tic < 31 ) {
			base = "ABCDCB"[(int)( tic - 7 ) / 4 % 6];
		}
		break;
	case WP_ERA_SIDEARM:
		if ( tic < 6 ) {
			base = 'B';
			Q_strncpyz( flash, "d/PISFA0", sizeof( flash ) );
		} else if ( tic < 10 ) {
			base = 'C';
		}
		break;
	case WP_ERA_EXTRA:
		base = ( since < 150 ? 'A' : 'C' ) + (int)( cg.time / ( 4 * TIC ) ) % 2;
		break;
	case WP_BFG:	// shortcut: schießt sofort statt nach 30 Tics Aufladen; ändern, falls das jemand vermisst
		if ( tic < 20 ) {
			base = 'B';
		}
		if ( tic < 17 ) {
			Com_sprintf( flash, sizeof( flash ), "d/BFGF%c0", tic < 11 ? 'A' : 'B' );
		}
		break;
	case WP_GAUNTLET:
		tic *= 22.0f / 14;	// Schlagfolge auf 0,4 s gestaucht
		for ( i = 0 ; i < ARRAY_LEN( fist ) && tic >= 0 ; i++ ) {
			if ( tic < fist[i].tics ) {
				base = fist[i].pic;
				break;
			}
			tic -= fist[i].tics;
		}
		break;
	case WP_MACHINEGUN:
		if ( since < 130 ) {
			base = 'A' + (int)( cg.time / ( 4 * TIC ) ) % 2;
			Com_sprintf( flash, sizeof( flash ), "d/CHGF%c0", base );
		}
		break;
	case WP_SHOTGUN:
		if ( !cgs.eraSSG ) {
			tic *= 1.6f;
		}
		if ( tic < 7 ) {
			Com_sprintf( flash, sizeof( flash ), "d/SHT2%c0", tic < 4 ? 'I' : 'J' );
		}
		if ( tic < 60 ) {
			if ( lastTic < 21 && tic >= 21 ) trap_S_StartLocalSound( Snd( "d/snd/dsdbopn" ), CHAN_AUTO );
			if ( lastTic < 35 && tic >= 35 ) trap_S_StartLocalSound( Snd( "d/snd/dsdbload" ), CHAN_AUTO );
			if ( lastTic < 48 && tic >= 48 ) trap_S_StartLocalSound( Snd( "d/snd/dsdbcls" ), CHAN_AUTO );
		}
		lastTic = tic;
		for ( i = 0 ; i < ARRAY_LEN( ssg ) ; i++ ) {
			if ( tic < ssg[i].tics ) {
				base = ssg[i].pic;
				break;
			}
			tic -= ssg[i].tics;
		}
		break;
	case WP_PLASMAGUN:
		if ( since < 110 ) {
			Com_sprintf( flash, sizeof( flash ), "d/PLSF%c0", 'A' + ( cg.time / 60 ) % 2 );
		} else if ( tic < 23 ) {
			base = 'B';
		}
		break;
	case WP_ROCKET_LAUNCHER:
		if ( tic < 20 ) {
			base = 'B';
		}
		if ( tic < 15 ) {
			Com_sprintf( flash, sizeof( flash ), "d/MISF%c0", tic < 3 ? 'A' : tic < 7 ? 'B' : tic < 11 ? 'C' : 'D' );
		}
		break;
	}
	if ( ps->weapon != WP_SHOTGUN ) {
		lastTic = 99;
	}
	// Dooms Waffenpendeln: 16 Einheiten bei vollem Lauf, Pause beim Schießen
	bob = since < 300 || !cg_eraBob.integer ? 0 : Com_Clamp( 0, 16, cg.xyspeed / 24 );
	x = bob * cos( cg.time * 0.001f * 35 / 64 * 2 * M_PI );
	y = 16 + bob * fabs( sin( cg.time * 0.001f * 35 / 64 * 2 * M_PI ) ) + 100 * WeaponDrop( ps );
	LightAt( cg.refdef.vieworg, since < 110, rgba );
	color[0] = rgba[0] / 255.0f; color[1] = rgba[1] / 255.0f; color[2] = rgba[2] / 255.0f; color[3] = 1;
	trap_R_SetColor( color );
	PutPic( va( "d/%s%c0", art, base ), x, y );
	trap_R_SetColor( NULL );
	if ( flash[0] ) {
		PutPic( flash, x, y );
	}
}

// Waffen des Originals an ihren Plätzen (displayweapon), 30 Schritte je Sekunde, Mitte des Bildes als Bezugspunkt
static void DukeWeapon( playerState_t *ps ) {
	static const int	pistol[5] = { 0, 1, 2, 0, 0 };
	static int	lastTick;
	static float sway;
	static int	lastTime;
	int			since, tick;
	float		x, y, frame = Com_Clamp( 0, 0.1f, ( cg.time - lastTime ) * 0.001f );
	byte		rgba[4];
	vec4_t		color;

	lastTime = cg.time;
	if ( ps->stats[STAT_HEALTH] <= 0 || !cg_drawGun.integer || cg.renderingThirdPerson ) {
		return;
	}
	since = cg.predictedPlayerEntity.muzzleFlashTime ? cg.time - cg.predictedPlayerEntity.muzzleFlashTime : 99999;
	tick = since * 0.03f;
	if ( cg_eraBob.integer && ps->groundEntityNum != ENTITYNUM_NONE ) {
		sway += frame * 4 * Com_Clamp( 0, 1, cg.xyspeed / 294 );
	}
	x = 12 - 10.7f * cos( sway );
	y = -80 + 16 * fabs( sin( sway ) ) + 100 * WeaponDrop( ps );
	LightAt( cg.refdef.vieworg, since < 110, rgba );
	color[0] = rgba[0] / 255.0f; color[1] = rgba[1] / 255.0f; color[2] = rgba[2] / 255.0f; color[3] = 1;
	trap_R_SetColor( color );
	switch ( ps->weapon ) {
	case WP_GAUNTLET:	// der Stiefel ist nur beim Tritt zu sehen
		if ( tick < 11 ) {
			if ( tick < 4 || tick > 8 ) {
				PutPic( "duke/v2521", x + 220, y + 250 );
			} else {
				PutPic( "duke/v2522", x + 160, y + 214 );
			}
		}
		break;
	case WP_ERA_SIDEARM:
		PutPic( va( "duke/v%i", 2524 + ( tick < 5 ? pistol[tick] : 0 ) ), x + 183 - ( tick == 2 ? 3 : 0 ), y + 244 );
		break;
	case WP_SHOTGUN:
		if ( tick < 3 ) {
			PutPic( tick < 1 ? "duke/v2614" : "duke/v2615", x + ( tick < 1 ? 170 : 160 ), y + ( tick < 1 ? 194 : 201 ) );
		}
		if ( tick >= 7 && tick < 23 ) {	// durchladen
			static const int	pump[8] = { 2616, 2617, 2618, 2619, 2619, 2618, 2617, 2616 };
			PutPic( va( "duke/v%i", pump[( tick - 7 ) / 2] ), x + 150, y + 220 );
			if ( lastTick < 7 ) {
				trap_S_StartLocalSound( Snd( "duke/snd/shotcock" ), CHAN_AUTO );
			}
		} else {
			PutPic( "duke/v2613", x + 138, y + 202 );
		}
		lastTick = tick;
		break;
	case WP_MACHINEGUN:
		PutPic( "duke/v2536", x + 168, y + 260 );
		if ( since < 130 ) {
			PutPic( va( "duke/v%i", 2541 + ( cg.time / 50 ) % 3 ), x + 162 + ( cg.time / 50 ) % 7, y + 208 );
		}
		PutPic( va( "duke/v%i", since < 130 ? 2537 + ( cg.time / 60 ) % 4 : 2537 ), x + 178, y + 233 );
		break;
	case WP_ROCKET_LAUNCHER:
		if ( tick >= 2 && tick < 6 ) {
			PutPic( tick < 4 ? "duke/v2545" : "duke/v2546", x + 164, y + 176 );
		}
		PutPic( "duke/v2544", x + 164, y + 176 );
		break;
	case WP_GRENADE_LAUNCHER:
		PutPic( tick < 6 ? "duke/v2574" : "duke/v2573", x + 180, y + ( tick < 14 && tick >= 6 ? 250 + ( 14 - tick ) * 8 : 250 ) );
		break;
	case WP_PLASMAGUN:
		if ( since < 130 ) {
			PutPic( "duke/v2550", x + 210, y + 261 );
			PutPic( va( "duke/v%i", 2551 + ( cg.time / 60 ) % 3 ), x + 210, y + 235 );
		} else {
			PutPic( "duke/v2548", x + 210, y + 261 );
		}
		break;
	case WP_BFG:	// zwei Rohre, die abwechselnd feuern
		{
			const genPic_t	*g = Pic( ( tick < 4 && ( cg.time / 200 ) & 1 ) ? "duke/v2511" : "duke/v2510" );
			if ( g ) {
				trap_R_DrawStretchPic( ox + ( x + 30 - ( g->w - g->left ) ) * sx, ( y + 240 - g->top ) * sy, g->w * sx, g->h * sy, g->s, 0, 0, g->t, g->shader );
			}
			PutPic( ( tick < 4 && !( ( cg.time / 200 ) & 1 ) ) ? "duke/v2511" : "duke/v2510", x + 268, y + 238 );
		}
		break;
	}
	trap_R_SetColor( NULL );
}

/*
======================================================================
Wackeln beim Laufen, wie im jeweiligen Original
======================================================================
*/

static float Quake1Bob( void ) {	// V_CalcBob
	float	cycle = fmod( cg.time * 0.001f, 0.6f ) / 0.6f * 2 * M_PI, bob = cg.xyspeed * 0.02f;

	return Com_Clamp( -7, 4, bob * 0.3f + bob * 0.7f * sin( cycle ) );
}

// Rückstoß im Blick, das Ziel bewegt er nicht. Doom, Duke und Quake 3 hatten keinen.
void CG_EraKick( vec3_t origin, vec3_t angles ) {
	static const signed char	q2[ARSENAL] = { [WP_GAUNTLET] = -1, [WP_SHOTGUN] = -2, [WP_ERA_SHOTGUN] = -2, [WP_PLASMAGUN] = -1, [WP_ROCKET_LAUNCHER] = -1, [WP_GRENADE_LAUNCHER] = -1, [WP_RAILGUN] = -3 };
	const centity_t	*me = &cg.predictedPlayerEntity;
	// ShakeView: { Rolle in Grad, Dauer in ms, nach unten } für UT99, { zurück, Dauer, nach oben } für UT2004, Längen in unseren Einheiten
	static const float	ut[ARSENAL][3] = { [WP_ERA_SIDEARM] = { 1.1f, 100, 1.2f }, [WP_MACHINEGUN] = { 0.75f, 100, 2 }, [WP_PLASMAGUN] = { 0.75f, 100, 2 }, [WP_SHOTGUN] = { 1.9f, 150, 2 },
		[WP_ROCKET_LAUNCHER] = { 1.9f, 200, 2 }, [WP_BFG] = { 1.9f, 200, 2 }, [WP_RAILGUN] = { 2.2f, 150, 2 }, [WP_ERA_SHOTGUN] = { 0.65f, 100, 1.2f }, [WP_ERA_EXTRA] = { 1.65f, 100, 1.2f }, [WP_GRENADE_LAUNCHER] = { 1.65f, 100, 1.2f } };
	static const float	u4[ARSENAL][3] = { [WP_SHOTGUN] = { 14, 200, 0 }, [WP_ROCKET_LAUNCHER] = { 14, 200, 0 }, [WP_ERA_EXTRA] = { 6, 150, 0 }, [WP_ERA_SHOTGUN] = { 6, 150, 0 }, [WP_RAILGUN] = { 11, 200, 7 }, [WP_BFG] = { 14, 200, 0 } };
	int				era = CG_ViewEra(), weapon = cg.predictedPlayerState.weapon, since = cg.time - me->muzzleFlashTime;
	float			k;

	if ( era == ERA_Q2 && cg_eraBob.integer && cg.landTime && cg.time - cg.landTime < 300 && cg.time >= cg.landTime ) {	// fall_value: die Landung nickt den Blick
		angles[PITCH] -= cg.landChange * 0.45f * ( 1 - ( cg.time - cg.landTime ) / 300.0f );
	}
	if ( !cg_eraBob.integer || !me->muzzleFlashTime || since < 0 || since > 500 || weapon <= WP_NONE || weapon >= ARSENAL ) {
		return;
	}
	switch ( era ) {
	case ERA_Q1:	// W_*: punchangle, V_DropPunchAngle nimmt 10 Grad je Sekunde weg
		k = weapon == WP_GAUNTLET ? 0 : weapon == WP_SHOTGUN ? 4 : 2;
		angles[PITCH] -= MAX( 0, k - since * 0.01f );
		break;
	case ERA_Q2:	// kick_angles gelten einen Serverschritt von 100 ms, davor und danach blendet der Client
		if ( weapon == WP_BFG ) {	// v_dmg_pitch
			angles[PITCH] -= 40 * ( 1 - since / 500.0f );
			break;
		}
		k = Com_Clamp( 0, 1, 1 - abs( since - 100 ) / 100.0f );
		angles[PITCH] += k * q2[weapon];
		if ( weapon == WP_MACHINEGUN || weapon == WP_ERA_SIDEARM ) {
			angles[YAW] += k * 0.7f * sin( me->muzzleFlashTime );
			angles[ROLL] += k * 0.7f * cos( me->muzzleFlashTime );
		}
		break;
	case ERA_UT:
		if ( since < ut[weapon][1] ) {
			k = 1 - since / ut[weapon][1];
			angles[ROLL] += k * ut[weapon][0] * ( me->muzzleFlashTime & 1 ? 1 : -1 );
			origin[2] -= k * ut[weapon][2];
		}
		break;
	case ERA_U4:
		if ( weapon == WP_MACHINEGUN || weapon == WP_ERA_SIDEARM ) {
			if ( since < 100 ) {
				angles[PITCH] += 0.27f * crandom();
				angles[YAW] += 0.27f * crandom();
			}
		} else if ( since < u4[weapon][1] ) {	// bleibt im Körper des Spielers, also nie hinter einer Wand
			k = 1 - since / u4[weapon][1];
			VectorMA( origin, -k * u4[weapon][0], cg.refdef.viewaxis[0], origin );
			origin[2] += k * u4[weapon][2];
		}
		break;
	}
}

// Quake 2: Die Waffe hängt der Drehung nach, ein Fünftel dessen, was der Blick in den letzten 100 ms zurücklegte
void CG_EraGunLag( vec3_t angles ) {
	static vec3_t	last;
	static float	lag[2];
	static int		lastTime;
	float			fade = 1 - Com_Clamp( 0, 1, ( cg.time - lastTime ) / 100.0f ), delta;
	int				i;

	for ( i = PITCH ; i <= YAW ; i++ ) {
		delta = AngleSubtract( last[i], cg.refdefViewAngles[i] );
		lag[i] = fabs( delta ) > 45 ? 0 : Com_Clamp( -9, 9, lag[i] * fade + 0.2f * delta );
	}
	VectorCopy( cg.refdefViewAngles, last );
	lastTime = cg.time;
	if ( CG_ViewEra() == ERA_Q2 && cg_eraBob.integer ) {
		angles[PITCH] += lag[PITCH];
		angles[YAW] += lag[YAW];
		angles[ROLL] += lag[YAW] * 0.5f;
	}
}

// Ein Schuss mehr geladen
void CG_EraLoad( int num ) {
	int		era = EntEra( num );

	trap_S_StartSound( NULL, num, CHAN_ITEM, UNREAL( era ) && HasEra( era ) ? Snd( va( "%s/snd/am_pkup", dirs[era] ) ) : cgs.media.noAmmoSound );
}

// qfalse: Quake 2 und 3 rechnen gleich, das macht cg_view.c
qboolean CG_EraViewBob( vec3_t origin, vec3_t angles ) {
	static float	bobTime;
	static int		lastTime;
	float			bob, side, frame = Com_Clamp( 0, 0.1f, ( cg.time - lastTime ) * 0.001f );
	trace_t			tr;
	vec3_t			from, to;

	lastTime = cg.time;
	if ( !cg_eraBob.integer ) {
		return qtrue;
	}
	switch ( CG_ViewEra() ) {
	case ERA_DOOM:	// P_CalcHeight
		if ( cg.predictedPlayerState.groundEntityNum != ENTITYNUM_NONE ) {
			bob = Com_Clamp( 0, 16, cg.xyspeed * cg.xyspeed / ( 35 * 35 * 4 ) ) * 0.5f * sin( cg.time * 0.001f * 35 / 20 * 2 * M_PI );
			if ( bob > 0 ) {	// nicht durch die Decke
				VectorCopy( origin, from );
				from[2] += cg.predictedPlayerState.viewheight;
				VectorCopy( from, to );
				to[2] += bob + 4;
				CG_Trace( &tr, from, NULL, NULL, to, cg.snap->ps.clientNum, MASK_SOLID );
				bob = tr.fraction * ( bob + 4 ) - 4;
				bob = bob < 0 ? 0 : bob;
			}
			origin[2] += bob;
		}
		return qtrue;
	case ERA_Q1:
		origin[2] += Quake1Bob();
		side = DotProduct( cg.predictedPlayerState.velocity, cg.refdef.viewaxis[1] );
		angles[ROLL] -= Com_Clamp( -2, 2, side / 100 );	// V_CalcRoll
		return qtrue;
	case ERA_DUKE:
		bobTime += frame * 4 * Com_Clamp( 0, 1, cg.xyspeed / 294 );
		if ( cg.predictedPlayerState.groundEntityNum != ENTITYNUM_NONE ) {
			origin[2] += 4 * Com_Clamp( 0, 1, cg.xyspeed / 294 ) * fabs( sin( bobTime ) );
		}
		return qtrue;
	case ERA_UT:
	case ERA_U4:	// Pawn.CheckBob, Längen mal 0,8
		bobTime += cg.xyspeed < 8 ? 0.2f * frame : frame * ( 0.3f + 0.7f * cg.xyspeed / 320 );
		if ( cg.predictedPlayerState.groundEntityNum != ENTITYNUM_NONE ) {
			VectorMA( origin, ( CG_ViewEra() == ERA_UT ? 0.0064f : 0.006f ) * cg.xyspeed * sin( 8 * bobTime ), cg.refdef.viewaxis[1], origin );
			origin[2] += ( CG_ViewEra() == ERA_UT ? 0.0048f : 0.0045f ) * cg.xyspeed * sin( 16 * bobTime );
		}
		return qtrue;
	}
	return qfalse;
}

// Lage der Waffe zum Auge. qfalse: wie in cg_weapons.c
qboolean CG_EraGunBob( vec3_t origin ) {
	if ( CG_ViewEra() == ERA_Q1 && cg_eraBob.integer ) {
		VectorMA( origin, Quake1Bob() * 0.4f, cg.refdef.viewaxis[0], origin );
	}
	return !cg_eraBob.integer || CG_ViewEra() == ERA_Q1 || UNREAL( CG_ViewEra() );
}

/*
======================================================================
Fadenkreuz und Punktetafel
======================================================================
*/

enum { LEFT, MIDDLE, RIGHT };

static char	deathText[128];	// wie der Betrachter zuletzt starb, im Wortlaut seiner Ära
static int	boardTime;		// die Punktetafel steht gerade

// Text in der Schrift einer Ära, Koordinaten in Bildpunkten des Bildschirms. kx, ky: Größe eines Bildpunkts der Schrift
static void Write( int era, const char *s, float x, float y, float kx, float ky, int align, const float *color ) {
	int		pass, i, c;
	float	w = 0;

	trap_R_SetColor( color );
	for ( pass = align == LEFT ; pass < 2 ; pass++ ) {	// erst messen, dann zeichnen
		for ( i = 0 ; s[i] ; i++ ) {
			const genPic_t	*g;
			if ( Q_IsColorString( s + i ) ) {
				i++;
				continue;
			}
			c = FLAT( era ) ? toupper( s[i] & 127 ) : s[i] & 127;
			g = glyphs[era][c];
			if ( g && pass ) {
				trap_R_DrawStretchPic( x, y, g->w * kx, g->h * ky, 0, 0, g->s, g->t, g->shader );
			}
			*( pass ? &x : &w ) += kx * ( era == ERA_Q1 || era == ERA_Q2 ? 8 : g ? g->w + ( era == ERA_DUKE ) : FLAT( era ) ? 4 : era == ERA_U4 ? 12 : 6 );
		}
		if ( !pass ) {
			x -= align == MIDDLE ? w / 2 : w;
		}
	}
	trap_R_SetColor( NULL );
}

// Bild im Format 4:3, mittig auf Schwarz
static void FullPic( const char *name ) {
	const genPic_t		*g = Pic( name );
	float				w = cgs.glconfig.vidWidth, h = cgs.glconfig.vidHeight, m = h * 4 / 3;

	trap_R_SetColor( colorBlack );
	trap_R_DrawStretchPic( 0, 0, w, h, 0, 0, 0, 0, cgs.media.whiteShader );
	trap_R_SetColor( NULL );
	if ( g ) {
		trap_R_DrawStretchPic( ( w - m ) / 2, 0, m, h, 0, 0, g->s, g->t, g->shader );
	}
}

static void Centered( const char *name, float y ) {
	const genPic_t	*g = Pic( name );
	if ( g ) {
		PutPic( name, 160 - g->w / 2, y );
	}
}

// Die große rote Schrift von Duke Nukem 3D kennt nur Großbuchstaben und Ziffern
static void DukeTitle( const char *s, float y ) {
	int		pass, i;
	float	x = 160;

	for ( pass = 0 ; pass < 2 ; pass++ ) {
		float	at = x;
		for ( i = 0 ; s[i] ; i++ ) {
			const genPic_t	*g = Pic( va( "duke/F%i", toupper( s[i] & 127 ) ) );
			if ( g && pass ) {
				PutPic( g->name, at, y );
			}
			at += g ? g->w : 5;
		}
		x -= ( at - x ) / 2;
	}
}

// Der Ladebildschirm der eigenen Ära, wie ihn das Original zeigte. qfalse: Quake 3 hat seinen eigenen
qboolean CG_EraLoading( void ) {
	char		value[8];
	const char	*map = Info_ValueForKey( CG_ConfigString( CS_SERVERINFO ), "mapname" ), *title = mapTitle[0] ? mapTitle : map;
	char		text[64], *p, *word;
	int			era, y = 94;
	float		k;

	trap_Cvar_VariableStringBuffer( "era", value, sizeof( value ) );	// die eigene Wahl, ein Zustand vom Server fehlt noch
	era = BG_Era( atoi( value ) );
	if ( era == ERA_Q3 || !HasEra( era ) ) {
		return qfalse;
	}
	Q_strncpyz( text, title, sizeof( text ) );
	k = cgs.glconfig.vidHeight / 480.0f;
	FullPic( era == ERA_U4 ? va( "u4/load%i", (int)( map[0] + strlen( map ) ) & 3 ) : va( "%s/load", dirs[era] ) );
	Canvas( 200 );
	switch ( era ) {
	case ERA_DOOM:
		Centered( "d/ENTER", 2 );
		if ( Pic( va( "d/n_%s", map ) ) ) {
			Centered( va( "d/n_%s", map ), 17 );
		} else {
			Write( era, title, cgs.glconfig.vidWidth / 2, 17 * sy, 1.5f * sx, 1.5f * sy, MIDDLE, colorWhite );
		}
		break;
	case ERA_Q1:
		Centered( "q1/loading", 64 );
		break;
	case ERA_Q2:
		Canvas( 240 );
		Centered( "q2/loading", 112 );
		break;
	case ERA_DUKE:
		DukeTitle( "Entering", 82 );
		DukeTitle( title, 106 );
		break;
	case ERA_UT:
		Write( era, "LOADING", cgs.glconfig.vidWidth / 2 - 280 * k, 60 * k, 1.2f * k, 1.2f * k, LEFT, colorWhite );	// links neben dem Zeichen
		for ( p = text ; *( word = COM_Parse( &p ) ) ; y += 22 ) {	// ein Wort je Zeile, daneben ist wenig Platz
			Write( era, word, cgs.glconfig.vidWidth / 2 - 280 * k, y * k, 0.8f * k, 0.8f * k, LEFT, colorWhite );
		}
		break;
	default:
		Write( era, va( "Loading %s", title ), cgs.glconfig.vidWidth / 2 + 300 * k, 420 * k, 0.8f * k, 0.8f * k, RIGHT, colorWhite );
	}
	return qtrue;
}

// qfalse: Quake 3 zeichnet sein eigenes Fadenkreuz
qboolean CG_EraCrosshair( void ) {
	static const vec4_t	green = { 0, 0.94f, 0, 1 };
	// Mitte des Sichtfelds: In Quake 1 und Duke endet es über der Statusleiste
	float				cx = cg.refdef.x + cg.refdef.width / 2.0f, cy = cg.refdef.y + cg.refdef.height / 2.0f, k = cgs.glconfig.vidHeight / 240.0f;
	const genPic_t		*g = NULL;

	if ( !cg_eraCross.integer ) {
		return qfalse;
	}
	switch ( CG_ViewEra() ) {
	case ERA_DOOM:	k = cgs.glconfig.vidHeight / 100.0f; Write( ERA_DOOM, "+", cx, cy - 2.5f * k, k / 1.2f, k, MIDDLE, NULL ); return qtrue;	// Doom hatte keins, das Plus stammt aus seiner Schrift, doppelt so groß
	case ERA_Q1:	Write( ERA_Q1, "+", cx, cy - 4 * k, k, k, MIDDLE, NULL ); return qtrue;
	case ERA_Q2:	g = Pic( "q2/ch1" ); break;
	case ERA_DUKE:	g = Pic( "duke/v2523" ); k = cgs.glconfig.vidHeight / 200.0f; break;
	case ERA_UT:
	case ERA_U4:	g = Pic( va( "%s/cross", dirs[CG_ViewEra()] ) ); k = cgs.glconfig.vidHeight / 900.0f; trap_R_SetColor( green ); break;
	}
	if ( UNREAL( CG_ViewEra() ) && cg.itemPickupBlendTime && cg.time - cg.itemPickupBlendTime < 400 ) {	// zuckt beim Aufsammeln
		k *= 1 + 0.005f * ( 200 - abs( cg.time - cg.itemPickupBlendTime - 200 ) );
	}
	if ( g ) {
		trap_R_DrawStretchPic( cx - g->w * k / 2, cy - g->h * k / 2, g->w * k, g->h * k, 0, 0, g->s, g->t, g->shader );
	}
	trap_R_SetColor( NULL );
	return g != NULL;
}

static int ClientEra( int num ) {	// auch für Spieler, die gerade nicht zu sehen sind
	return num >= 0 && num < strlen( eraDigits ) && eraDigits[num] >= '0' && eraDigits[num] < '0' + ERA_COUNT ? eraDigits[num] - '0' : EntEra( num );
}

// Gesicht des Spielers aus seiner Ära in einem Feld auf Quake 3s 640 x 480. qfalse: der Kopf aus Quake 3
qboolean CG_EraFace( float x, float y, float w, float h, int clientNum ) {
	static const char	*faces[ERA_COUNT] = { "d/STFST01", "q1/FACE1", "q2/face", NULL, "ut/face", "duke/FACE", "u4/face" };
	static const char	*faces2[ERA_COUNT] = { [ERA_Q2] = "q2/face2", [ERA_UT] = "ut/face2", [ERA_DUKE] = "duke/FACE2", [ERA_U4] = "u4/face2" };
	static const vec4_t	back = { 0, 0, 0, 0.6f }, shirt[2][2] = { { { 0.2f, 0.45f, 0.15f, 1 }, { 0.6f, 0.1f, 0.1f, 1 } }, { { 0, 0, 0, 0.6f }, { 0.1f, 0.1f, 0.75f, 1 } } };	// Doom und Quake 1 zeigen dasselbe Gesicht, dahinter die Farbe
	int					era = ClientEra( clientNum ), second = clientNum >= 0 && clientNum < MAX_CLIENTS && cgs.clientinfo[clientNum].figure;
	const genPic_t		*g = second && faces2[era] ? Pic( faces2[era] ) : NULL;
	float				k;

	if ( !g ) {
		g = faces[era] ? Pic( faces[era] ) : NULL;
	}
	if ( !g ) {
		return qfalse;
	}
	CG_FillRect( x, y, w, h, era <= ERA_Q1 ? shirt[era][second] : back );
	CG_AdjustFrom640( &x, &y, &w, &h );
	k = g->w * h > g->h * w ? w / g->w : h / g->h;
	trap_R_DrawStretchPic( x + ( w - g->w * k ) / 2, y + ( h - g->h * k ) / 2, g->w * k, g->h * k, 0, 0, g->s, g->t, g->shader );
	return qtrue;
}

static void ScoreFace( int num, float x, float y, float size ) {	// Bildschirmpunkte
	vec3_t	angles = { 0, 180, 0 };
	float	k = cgs.screenXScale, s = size / cgs.screenYScale, w = size / k;

	x = ( x - cgs.screenXBias ) / k;
	y /= cgs.screenYScale;
	CG_FillRect( x - w * 0.12f, y, w * 0.1f, s, eraColor[ClientEra( num )] );
	CG_DrawHead( x, y, w, s, num, angles );
}

static void Plate( float x, float y, float w, float h, float r, float g, float b, float a ) {	// Bildschirmpunkte
	vec4_t	c = { r, g, b, a };

	trap_R_SetColor( c );
	trap_R_DrawStretchPic( x, y, w, h, 0, 0, 0, 0, cgs.media.whiteShader );
	trap_R_SetColor( NULL );
}

// Punktetafel in der Gestalt der eigenen Ära. qfalse: Quake 3 zeichnet seine eigene
qboolean CG_EraScoreboard( void ) {
	static const vec4_t	gold = { 1, 0.84f, 0, 1 }, cyan = { 0.5f, 1, 1, 1 }, white = { 1, 1, 1, 1 }, green = { 0.5f, 1, 0.5f, 1 };
	int			era = CG_ViewEra(), i, n = cg.numScores > 12 ? 12 : cg.numScores;
	float		u = cgs.glconfig.vidHeight / 900.0f, mid = cgs.glconfig.vidWidth / 2.0f, x, y;
	float		t = era == ERA_U4 ? u / 2 : u;	// the UT2004 font comes at twice the size
	char		map[MAX_QPATH];
	const char	*killer = !cg.killerName[0] ? NULL : deathText[0] ? deathText : va( "Fragged by %s", cg.killerName );

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	boardTime = cg.time;
	Canvas( FLAT( era ) ? 200 : 240 );
	switch ( era ) {
	case ERA_DOOM:	// Bilder und Ziffern der Auswertung nach einem Level
		Plate( ox + 28 * sx, 14 * sy, 264 * sx, ( 24 + n * 16 ) * sy, 0, 0, 0, 0.55f );
		PutPic( "d/WIFRGS", 196, 18 );
		Write( era, "PING", ox + 284 * sx, 23 * sy, sx, sy, RIGHT, white );
		break;
	case ERA_Q1:
		Plate( ox + 28 * sx, 34 * sy, 264 * sx, ( 4 + n * 18 ) * sy, 0, 0, 0, 0.45f );
		PutPic( "q1/RANKING", 160 - ( Pic( "q1/RANKING" ) ? Pic( "q1/RANKING" )->w / 2 : 0 ), 8 );
		break;
	case ERA_Q2:
		Plate( ox - 6 * sx, 26 * sy, 332 * sx, ( n > 6 ? 6 : n ) * 32 * sy + 8 * sy, 0, 0, 0, 0.4f );
		break;
	case ERA_DUKE:
		Plate( ox + 28 * sx, 14 * sy, 264 * sx, ( 24 + n * 16 ) * sy, 0, 0, 0, 0.55f );
		Write( era, "MULTIPLAYER TOTALS", mid, 17 * sy, 1.4f * sx, 1.4f * sy, MIDDLE, white );
		Write( era, "KILLS", ox + 236 * sx, 26 * sy, sx, sy, RIGHT, white );
		Write( era, "PING", ox + 284 * sx, 26 * sy, sx, sy, RIGHT, white );
		break;
	case ERA_UT:
	case ERA_U4:
		Plate( mid - 440 * u, 120 * u, 880 * u, ( 74 + n * 58 ) * u, 0, 0, 0, 0.45f );
		COM_StripExtension( cgs.mapname + 5, map, sizeof( map ) );	// maps/name.bsp
		Write( era, map, mid, 128 * u, t, t, MIDDLE, white );
		Write( era, "Player", mid - 360 * u, 158 * u, t, t, LEFT, white );
		Write( era, "Frags", mid + 180 * u, 158 * u, t, t, RIGHT, white );
		Write( era, "Ping", mid + 300 * u, 158 * u, t, t, RIGHT, white );
		Write( era, "Time", mid + 420 * u, 158 * u, t, t, RIGHT, white );
		break;
	}
	if ( killer ) {
		switch ( era ) {
		case ERA_DUKE:
		case ERA_DOOM:	Write( era, killer, mid, 3 * sy, sx, sy, MIDDLE, white ); break;
		case ERA_U4:
		case ERA_UT:	Write( era, killer, mid, 86 * u, t, t, MIDDLE, white ); break;
		default:		Write( era, killer, mid, ( era == ERA_Q1 ? 226 : 14 ) * sy, sx, sy, MIDDLE, white ); break;
		}
	}
	for ( i = 0 ; i < n ; i++ ) {
		const score_t	*s = &cg.scores[i];
		const char		*name;
		qboolean		self = s->client == cg.snap->ps.clientNum;

		if ( s->client < 0 || s->client >= cgs.maxclients ) {
			continue;
		}
		name = cgs.clientinfo[s->client].name;
		switch ( era ) {
		case ERA_DOOM:
			y = 34 + i * 16;
			if ( self ) {
				Plate( ox + 28 * sx, ( y - 1 ) * sy, 264 * sx, 16 * sy, 0.7f, 0, 0, 0.35f );
			}
			ScoreFace( s->client, ox + 36 * sx, y * sy, 14 * sy );
			Write( era, name, ox + 62 * sx, ( y + 4 ) * sy, sx, sy, LEFT, white );
			PutNum( "d/STYSNUM", abs( s->score ), 236, y + 4, 5, 3 );
			if ( s->score < 0 ) {
				Write( era, "-", ox + 210 * sx, ( y + 4 ) * sy, sx, sy, LEFT, white );
			}
			Write( era, va( "%i", s->ping ), ox + 284 * sx, ( y + 4 ) * sy, sx, sy, RIGHT, white );
			break;
		case ERA_DUKE:
			y = 36 + i * 16;
			if ( self ) {
				Plate( ox + 28 * sx, ( y - 1 ) * sy, 264 * sx, 16 * sy, 0.8f, 0.55f, 0, 0.3f );
			}
			ScoreFace( s->client, ox + 36 * sx, y * sy, 14 * sy );
			Write( era, name, ox + 62 * sx, ( y + 5 ) * sy, sx, sy, LEFT, white );
			Write( era, va( "%i", s->score ), ox + 236 * sx, ( y + 5 ) * sy, sx, sy, RIGHT, gold );
			Write( era, va( "%i", s->ping ), ox + 284 * sx, ( y + 5 ) * sy, sx, sy, RIGHT, white );
			break;
		case ERA_Q1:	// Sbar_DeathmatchOverlay: Farbfeld mit Punkten, eigene Zeile zwischen Klammern
			y = 37 + i * 18;
			ScoreFace( s->client, ox + 36 * sx, y * sy, 16 * sy );
			Plate( ox + 64 * sx, ( y + 3 ) * sy, 40 * sx, 10 * sy, eraColor[ClientEra( s->client )][0], eraColor[ClientEra( s->client )][1], eraColor[ClientEra( s->client )][2], 1 );
			Write( era, va( self ? "[%3i]" : " %3i ", s->score ), ox + 64 * sx, ( y + 4 ) * sy, sx, sy, LEFT, white );
			Write( era, name, ox + 114 * sx, ( y + 4 ) * sy, sx, sy, LEFT, white );
			Write( era, va( "%i", s->ping ), ox + 286 * sx, ( y + 4 ) * sy, sx, sy, RIGHT, white );
			break;
		case ERA_Q2:	// DeathmatchScoreboardMessage: zwei Spalten zu sechs
			x = ox + ( i < 6 ? 0 : 164 ) * sx;
			y = ( 32 + 32 * ( i % 6 ) ) * sy;
			if ( self && Pic( "q2/tag1" ) ) {
				PutPic( "q2/tag1", ( i < 6 ? 0 : 164 ) + 32, 32 + 32 * ( i % 6 ) );
			}
			ScoreFace( s->client, x, y, 30 * sy );
			Write( era, name, x + 34 * sx, y, sx, sy, LEFT, white );
			Write( era, va( "Score: %i", s->score ), x + 34 * sx, y + 8 * sy, sx, sy, LEFT, green );
			Write( era, va( "Ping:  %i", s->ping ), x + 34 * sx, y + 16 * sy, sx, sy, LEFT, white );
			Write( era, va( "Time:  %i", s->time ), x + 34 * sx, y + 24 * sy, sx, sy, LEFT, white );
			break;
		case ERA_UT:
		case ERA_U4:
			y = ( 190 + i * 58 ) * u;
			ScoreFace( s->client, mid - 420 * u, y, 50 * u );
			Write( era, name, mid - 360 * u, y + 14 * u, t, t, LEFT, self ? gold : cyan );
			Write( era, va( "%i", s->score ), mid + 180 * u, y + 14 * u, t, t, RIGHT, self ? gold : cyan );
			Write( era, va( "%i", s->ping ), mid + 300 * u, y + 14 * u, t, t, RIGHT, white );
			Write( era, va( "%i", s->time ), mid + 420 * u, y + 14 * u, t, t, RIGHT, white );
			break;
		}
	}
	return qtrue;
}

// Hintergrund neben der Leiste, Kachel für Kachel, weil HUD-Bilder nicht wiederholt werden
static void Backdrop( const char *name, float y, float h ) {
	const genPic_t	*p = Pic( name );
	int				i;

	for ( i = 0 ; p && i * 64 * sx < cgs.glconfig.vidWidth ; i++ ) {
		trap_R_DrawStretchPic( i * 64 * sx, y * sy, 64 * sx, h * sy, 0, 0, p->s, h / 64 * p->t, p->shader );
	}
}

// Munition der Waffe in der Hand, -1 = braucht keine
static int PoolAmmo( const playerState_t *ps ) {
	int	cost;
	return ps->weapon ? ps->ammo[BG_EraPool( ps->weapon, ps->generic1, &cost )] : -1;
}

static void DoomHud( playerState_t *ps ) {
	int				health = ps->stats[STAT_HEALTH], level, i, look;
	char			face[16];
	static const int ammoWeapons[4] = { WP_MACHINEGUN, WP_SHOTGUN, WP_PLASMAGUN, WP_ROCKET_LAUNCHER };
	static const int ammoY[4] = { 173, 179, 191, 185 };

	Canvas( 200 );
	DoomWeapon( ps );
	Backdrop( "d/GRNROCK", 168, 32 );
	PutPic( "d/STBAR", 0, 168 );
	if ( PoolAmmo( ps ) >= 0 ) {
		PutNum( "d/STTNUM", PoolAmmo( ps ), 44, 171, 14, 3 );
	}
	PutNum( "d/STTNUM", health, 90, 171, 14, 3 );
	PutPic( "d/STTPRCNT", 90, 171 );
	PutNum( "d/STTNUM", ps->persistant[PERS_SCORE], 138, 171, 14, 2 );
	PutNum( "d/STTNUM", ps->stats[STAT_ARMOR], 221, 171, 14, 3 );
	PutPic( "d/STTPRCNT", 221, 171 );
	for ( i = 0 ; i < 4 ; i++ ) {
		PutNum( "d/STYSNUM", ps->ammo[ammoWeapons[i]], 288, ammoY[i], 4, 3 );
		PutNum( "d/STYSNUM", 200, 314, ammoY[i], 4, 3 );
	}
	level = Com_Clamp( 0, 4, ( 100 - health ) / 20 );
	look = ( cg.time / 500 * 7 ) % 3;
	if ( health <= 0 ) {
		Q_strncpyz( face, "d/STFDEAD0", sizeof( face ) );
	} else if ( ps->powerups[PW_QUAD] > cg.time ) {
		Q_strncpyz( face, "d/STFGOD0", sizeof( face ) );
	} else if ( newWeapon && cg.time - newWeapon < 2000 ) {	// ST_updateFaceWidget: Grinsen, dann Blick zum Angreifer, dann Dauerfeuer
		Com_sprintf( face, sizeof( face ), "d/STFEVL%i", level );
	} else if ( cg.time - cg.damageTime < 1000 && cg.damageTime ) {
		Com_sprintf( face, sizeof( face ), hitFront > 0.7f ? "d/STFKILL%i" : hitLeft > 0 ? "d/STFTL%i0" : "d/STFTR%i0", level );
	} else if ( fireStart && cg.time - fireStart > 2000 ) {
		Com_sprintf( face, sizeof( face ), "d/STFKILL%i", level );
	} else {
		Com_sprintf( face, sizeof( face ), "d/STFST%i%i", level, look );
	}
	PutPic( cgs.clientinfo[ps->clientNum].figure ? "d/STFB3" : "d/STFB0", 143, 169 );	// Farbe des Spielers, nur im Netzspiel
	PutPic( face, 143, 168 );
}

static void DukeNum( int value, float mid, float y ) {	// digitalnumber: mittig, jede Ziffer einen Punkt breiter
	char	s[12];
	float	x = 0;
	int		i, pass;

	Com_sprintf( s, sizeof( s ), "%i", value < -99 ? -99 : value );
	for ( pass = 0 ; pass < 2 ; pass++ ) {
		for ( i = 0 ; s[i] ; i++ ) {
			const genPic_t	*g = Pic( va( "duke/DIGI%c", s[i] ) );
			if ( !g ) {
				continue;	// das Minus fehlt auch im Original
			}
			if ( pass ) {
				PutPic( g->name, x, y );
			}
			x += g->w + 1;
		}
		x = mid - x / 2;
	}
}

// Ein Stück der Leiste in Originalgröße, from > to = gespiegelt
static void BarPiece( const genPic_t *g, float from, float to, float x ) {
	trap_R_DrawStretchPic( ox + x * sx, 166 * sy, fabs( to - from ) * sx, g->h * sy, from / g->w * g->s, 0, to / g->w * g->s, g->t, g->shader );
}

// Füllt eine Lücke mit demselben Stück, abwechselnd gespiegelt, damit keine Naht entsteht
static void BarFill( const genPic_t *g, float from, float to, float x, float width ) {
	int		i;
	float	w;

	for ( i = 0 ; width > 0 ; i++, x += w, width -= w ) {
		w = MIN( to - from, width );
		if ( i & 1 ) {
			BarPiece( g, from, from + w, x );
		} else {
			BarPiece( g, to, to - w, x );
		}
	}
}

static void DukeHud( playerState_t *ps ) {
	static const struct { int weapon, key; float x, y; } list[] = { { WP_ERA_SIDEARM, 2, 90, 178 }, { WP_SHOTGUN, 3, 90, 184 }, { WP_MACHINEGUN, 4, 90, 190 },
		{ WP_ROCKET_LAUNCHER, 5, 129, 178 }, { WP_GRENADE_LAUNCHER, 6, 129, 184 }, { WP_BFG, 8, 129, 190 }, { WP_PLASMAGUN, 0, 163, 178 } };
	const genPic_t	*bar = Pic( "duke/BAR" );
	float			side;	// so viel breiter als 4:3 ist das Bild auf jeder Seite
	int				i;

	Canvas( 200 );
	DukeWeapon( ps );
	side = MAX( 0, ox / sx );
	if ( bar ) {	// Das Waffenfenster wächst beiderseits seines Schildes, der Rest rückt an die Ränder
		BarPiece( bar, 0, 120, -side );
		BarFill( bar, 100, 120, 120 - side, side );
		BarPiece( bar, 120, 180, 120 );
		BarFill( bar, 156, 180, 180, side );
		BarPiece( bar, 180, 320, 180 + side );
	}
	DukeNum( ps->stats[STAT_HEALTH] < 0 ? 0 : ps->stats[STAT_HEALTH], 32 - side, 183 );
	DukeNum( ps->stats[STAT_ARMOR], 64 - side, 183 );
	if ( PoolAmmo( ps ) >= 0 ) {
		DukeNum( PoolAmmo( ps ), 208 + side, 183 );
	}
	for ( i = 0 ; i < ARRAY_LEN( list ) ; i++ ) {	// weaponamounts: Taste:Vorrat/Höchstmenge
		if ( ps->stats[STAT_WEAPONS] & ( 1 << list[i].weapon ) ) {
			const float	hell = ps->weapon == list[i].weapon ? 1 : 0.55f;
			vec4_t		c = { hell, hell, hell, 1 };
			int			cost, pool = BG_EraPool( list[i].weapon, ERA_DUKE, &cost ), breit = list[i].x == 129 ? 2 : 3;
			const float	x = list[i].x + ( list[i].x < 129 ? -1 : list[i].x > 129 ) * side * 2 / 3;

			trap_R_SetColor( c );
			PutPic( va( "duke/SMAL%i", list[i].key ), x, list[i].y );
			PutPic( "duke/SMAL10", x + 4, list[i].y );
			PutNum( "duke/SMAL", ps->ammo[pool], x + 8 + 4 * breit, list[i].y, 4, breit );
			PutPic( "duke/SMAL11", x + 8 + 4 * breit, list[i].y );
			PutNum( "duke/SMAL", BG_EraMaxAmmo( pool ), x + 12 + 8 * breit, list[i].y, 4, breit );
			trap_R_SetColor( NULL );
		}
	}
	PutPic( "duke/KILLS", 277 + side, 170 );
	DukeNum( ps->persistant[PERS_SCORE], 287 + side, 183 );
}

static void ConDigits( int value, float x, float y ) {	// goldene Ziffern aus Quakes Zeichensatz
	const genPic_t	*g = Pic( "q1/CONCHARS" );
	char			s[8];
	int				i;

	Com_sprintf( s, sizeof( s ), "%3i", value > 999 ? 999 : value );
	for ( i = 0 ; g && i < 3 ; i++ ) {
		int c = s[i] == ' ' ? -1 : 18 + s[i] - '0';
		if ( c >= 0 ) {
			trap_R_DrawStretchPic( ox + ( x + i * 8 ) * sx, y * sy, 8 * sx, 8 * sy, ( c & 15 ) / 16.0f * g->s, ( c >> 4 ) / 16.0f * g->t,
				( ( c & 15 ) + 1 ) / 16.0f * g->s, ( ( c >> 4 ) + 1 ) / 16.0f * g->t, g->shader );
		}
	}
}

static void Quake1Hud( playerState_t *ps ) {
	static const struct { const char *pic; int weapon, x; } inv[] = {
		{ "SHOTGUN", WP_ERA_SHOTGUN, 0 }, { "RLAUNCH", WP_GRENADE_LAUNCHER, 96 }, { "LIGHTNG", WP_LIGHTNING, 144 },
		{ "SSHOTGUN", WP_SHOTGUN, 24 }, { "NAILGUN", WP_MACHINEGUN, 48 }, { "SNAILGUN", WP_PLASMAGUN, 72 }, { "SRLAUNCH", WP_ROCKET_LAUNCHER, 120 } };
	const int	ammoWeapons[4] = { WP_SHOTGUN, WP_MACHINEGUN, WP_ROCKET_LAUNCHER, bg_arsenal ? WP_LIGHTNING : WP_PLASMAGUN };
	static const char *ammoPics[ARSENAL] = { [WP_MACHINEGUN] = "q1/SB_NAILS", [WP_SHOTGUN] = "q1/SB_SHELLS", [WP_PLASMAGUN] = "q1/SB_CELLS", [WP_LIGHTNING] = "q1/SB_CELLS", [WP_ROCKET_LAUNCHER] = "q1/SB_ROCKET" };
	int		i, health = ps->stats[STAT_HEALTH], armor = ps->stats[STAT_ARMOR], ammo = PoolAmmo( ps ), pool, cost;

	Canvas( 240 );
	Backdrop( "q1/BACKTILE", 192, 48 );
	PutPic( "q1/IBAR", 0, 192 );
	for ( i = 0 ; i < ARRAY_LEN( inv ) ; i++ ) {
		if ( ps->stats[STAT_WEAPONS] & ( 1 << inv[i].weapon ) ) {
			int	since = gotWeapon[inv[i].weapon] ? cg.time - gotWeapon[inv[i].weapon] : 9999;	// neu: blinkt eine Sekunde
			PutPic( since < 1000 ? va( "q1/INVA%i_%s", 1 + since / 100 % 5, inv[i].pic ) : va( "q1/INV%s_%s", ps->weapon == inv[i].weapon ? "2" : "", inv[i].pic ), inv[i].x, 200 );
		}
		if ( i < 4 ) {
			ConDigits( ps->ammo[ammoWeapons[i]], 6 * 8 * i + 6, 192 );
		}
	}
	if ( ps->powerups[PW_QUAD] > cg.time ) {
		PutPic( "q1/SB_QUAD", 272, 200 );
	}
	// Sbar_DrawFrags: die besten vier. shortcut: Stand der letzten Punkteliste, die nach jedem Abschuss neu geholt wird
	for ( i = 0 ; i < 4 && i < cg.numScores ; i++ ) {
		const float	*c = eraColor[ClientEra( cg.scores[i].client )];
		const float	x = 184 + 32 * i;

		Plate( ox + ( x + 10 ) * sx, 193 * sy, 28 * sx, 7 * sy, c[0], c[1], c[2], 1 );
		ConDigits( cg.scores[i].score, x + 12, 192 );
		if ( cg.scores[i].client == ps->clientNum ) {
			Write( ERA_Q1, "[", ox + ( x + 6 ) * sx, 192 * sy, sx, sy, LEFT, NULL );
			Write( ERA_Q1, "]", ox + ( x + 32 ) * sx, 192 * sy, sx, sy, LEFT, NULL );
		}
	}
	PutPic( "q1/SBAR", 0, 216 );
	if ( armor > 0 ) {
		PutPic( armor >= 150 ? "q1/SB_ARMOR3" : armor >= 100 ? "q1/SB_ARMOR2" : "q1/SB_ARMOR1", 0, 216 );
		PutNum( armor <= 25 ? "q1/ANUM_" : "q1/NUM_", armor, 96, 216, 24, 3 );
	}
	if ( ps->powerups[PW_QUAD] > cg.time ) {
		PutPic( "q1/FACE_QUAD", 112, 216 );
	} else {
		i = 5 - Com_Clamp( 0, 4, health / 20 );
		PutPic( va( "q1/FACE%s%i", cg.damageTime && cg.time - cg.damageTime < 200 ? "_P" : "", i ), 112, 216 );
	}
	PutNum( health <= 25 ? "q1/ANUM_" : "q1/NUM_", health, 208, 216, 24, 3 );
	pool = BG_EraPool( ps->weapon, ERA_Q1, &cost );
	if ( ammo >= 0 && ammoPics[pool] ) {
		PutPic( ammoPics[pool], 224, 216 );
		PutNum( ammo <= 10 ? "q1/ANUM_" : "q1/NUM_", ammo, 320, 216, 24, 3 );
	}
}

static void Quake2Hud( playerState_t *ps ) {
	static const char *ammoPics[ARSENAL] = { "q2/a_blaster", "q2/a_blaster", "q2/a_bullets", "q2/a_shells", "q2/a_grenades", "q2/a_rockets", "q2/a_cells", "q2/a_slugs", "q2/a_cells" };
	int		health = ps->stats[STAT_HEALTH], armor = ps->stats[STAT_ARMOR], cost, ammo = PoolAmmo( ps );

	Canvas( 240 );
	if ( health > 0 && cg.damageTime && cg.time - cg.damageTime < 300 ) {
		PutPic( "q2/field_3", 0, 216 );
	}
	PutNum( health <= 25 ? "q2/anum_" : "q2/num_", health, 48, 216, 16, 3 );
	PutNum( "q2/num_", ps->persistant[PERS_SCORE], 318 + ox / sx, 2, 16, 3 );
	if ( ps->powerups[PW_QUAD] > cg.time ) {
		PutNum( "q2/num_", ( ps->powerups[PW_QUAD] - cg.time ) / 1000, 294, 190, 16, 2 );
		PutPic( "q2/p_quad", 296, 190 );
	}
	PutPic( "q2/i_health", 50, 216 );
	if ( ammo >= 0 ) {
		PutNum( ammo <= 5 ? "q2/anum_" : "q2/num_", ammo, 148, 216, 16, 3 );
	}
	PutPic( ammoPics[BG_EraPool( ps->weapon, ERA_Q2, &cost )], 150, 216 );
	if ( armor > 0 ) {
		PutNum( "q2/num_", armor, 248, 216, 16, 3 );
		PutPic( armor >= 100 ? "q2/i_bodyarmor" : armor >= 50 ? "q2/i_combatarmor" : "q2/i_jacketarmor", 250, 216 );
	}
}

// Ausschnitt eines Bildes, Maße wie im Original bei 900 Zeilen
static void UtPart( const char *name, float x, float y, float w, float h, float s, float t, float sw, float sh, float r, float g, float b ) {
	const genPic_t	*p = Pic( name );
	float			k = cgs.glconfig.vidHeight / 900.0f;
	vec4_t			color = { r, g, b, 1 };

	if ( p ) {
		trap_R_SetColor( color );
		trap_R_DrawStretchPic( x * k, y * k, w * k, h * k, s / p->w * p->s, t / p->h * p->t, ( s + sw ) / p->w * p->s, ( t + sh ) / p->h * p->t, p->shader );
		trap_R_SetColor( NULL );
	}
}

// Kasten mit Symbol und Zahl
static void UtBox( float x, float y, float s, float t, int value, qboolean low ) {
	static const vec4_t	dunkel = { 0, 0, 0, 0.45f };	// sonst verschwinden die leuchtenden Ziffern vor hellen Wänden
	float	k = cgs.glconfig.vidHeight / 900.0f;
	char	buf[8];
	int		i, len;

	trap_R_SetColor( dunkel );
	trap_R_DrawStretchPic( x * k, y * k, 128 * k, 64 * k, 0, 0, 1, 1, cgs.media.whiteShader );
	UtPart( "ut/hud", x, y, 128, 64, s, t, 128, 64, 0.5f, 0.62f, 0.85f );
	Com_sprintf( buf, sizeof( buf ), "%i", (int)Com_Clamp( 0, 999, value ) );
	len = strlen( buf );
	for ( i = 0 ; i < len ; i++ ) {
		UtPart( "ut/hud", x + 4 + ( 3 - len + i ) * 25, y + 16, 25, 40, ( buf[i] - '0' ) * 25, 0, 25, 40, 1, low ? 0.25f : 1, low ? 0.2f : 1 );
	}
}

static const byte	utKeys[10][2] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_GRENADE_LAUNCHER }, { WP_ERA_EXTRA }, { WP_PLASMAGUN }, { WP_ERA_SHOTGUN }, { WP_MACHINEGUN }, { WP_SHOTGUN }, { WP_ROCKET_LAUNCHER }, { WP_RAILGUN, WP_BFG } };

static void UtHud( playerState_t *ps ) {
	static const byte	fair[5] = { WP_GAUNTLET, WP_MACHINEGUN, WP_SHOTGUN, WP_PLASMAGUN, WP_ROCKET_LAUNCHER };
	int		health = ps->stats[STAT_HEALTH], armor = ps->stats[STAT_ARMOR], ammo = PoolAmmo( ps ), i, n = bg_arsenal ? 10 : 5;
	float	right = 900.0f * cgs.glconfig.vidWidth / cgs.glconfig.vidHeight;

	UtPart( "ut/man", right - 128, 0, 128, 256, 0, 0, 128, 256, 0.5f, 0.62f, 0.85f );
	if ( armor > 0 ) {
		UtPart( "ut/man", right - 128, 0, 128, 256, 128, 0, 128, 256, 0.9f, 0.75f, 0.2f );
	}
	UtBox( right - 268, 0, 0, 192, armor, qfalse );
	UtBox( right - 268, 64, 128, 128, health, health <= 25 );
	UtBox( 0, 836, 0, 128, ps->persistant[PERS_SCORE], qfalse );
	if ( ammo >= 0 ) {
		UtBox( right - 128, 836, 128, 192, ammo, ammo <= 5 );
	}
	for ( i = 0 ; i < n ; i++ ) {
		int		w = bg_arsenal ? utKeys[i][ps->weapon == utKeys[i][1] || !( ps->stats[STAT_WEAPONS] & ( 1 << utKeys[i][0] ) )] : fair[i];
		float	hell = ps->weapon == w ? 1 : 0.35f;
		if ( w && ( ps->stats[STAT_WEAPONS] & ( 1 << w ) ) ) {
			UtPart( va( "ut/i_%i", w ), right / 2 - n * 42 + i * 84, 858, 80, 40, 0, 0, 128, 64, hell, hell, hell );
		}
	}
}

// Ausschnitt aus der Anzeige von Unreal Tournament 2004. Maße, Orte und Vergrößerungen stehen so in HudCDeathmatch, für 480 Zeilen.
static void U4Part( float x, float y, float scale, int s, int t, int s2, int t2, float r, float g, float b, float a ) {
	const genPic_t	*p = Pic( "u4/hud" );
	float			k = cgs.glconfig.vidHeight / 480.0f;
	vec4_t			color = { r, g, b, a };

	if ( p ) {
		trap_R_SetColor( color );
		trap_R_DrawStretchPic( x * k, y * k, ( s2 - s ) * scale * k, ( t2 - t ) * scale * k, (float)s / p->w * p->s, (float)t / p->h * p->t, (float)s2 / p->w * p->s, (float)t2 / p->h * p->t, p->shader );
		trap_R_SetColor( NULL );
	}
}

// x: linke oder rechte Kante, y: Mitte
static void U4Number( float x, float y, int value, qboolean right, qboolean low ) {
	char	buf[8];
	int		i, c, len;

	Com_sprintf( buf, sizeof( buf ), "%i", value );
	len = strlen( buf );
	for ( i = 0 ; i < len ; i++ ) {
		c = buf[i] == '-' ? 10 : buf[i] - '0';
		U4Part( x + ( right ? i - len : i ) * 39 * 0.49f, y - 19 * 0.49f, 0.49f, c * 39, 0, c * 39 + 38, 38, 1, low ? 0.2f : 1, low ? 0.1f : 1, 1 );
	}
}

// DisplayHit: rote Balken an dem Rand, von dem der Treffer kam
static void U4HitBars( void ) {
	const float	w = cgs.glconfig.vidWidth, h = cgs.glconfig.vidHeight;
	float		a, depth;
	int			i, k;

	for ( i = 0 ; i < 4 ; i++ ) {
		a = hitBar[i].alpha - 0.47f * ( cg.time - hitBar[i].time ) / 1000.0f;
		if ( a <= 0 || cg.time < hitBar[i].time ) {
			continue;
		}
		for ( k = 0 ; k < 8 ; k++ ) {	// nach innen blasser
			const float	c = a * ( 8 - k ) / 8;
			depth = hitBar[i].depth * ( i < 2 ? h : w ) / 8;
			if ( i < 2 ) {
				Plate( 0, i ? h - ( k + 1 ) * depth : k * depth, w, depth, 1, 0.05f, 0, c );
			} else {
				Plate( i == 3 ? w - ( k + 1 ) * depth : k * depth, 0, depth, h, 1, 0.05f, 0, c );
			}
		}
	}
}

static void U4Hud( playerState_t *ps ) {
	static const short	icon[10][4] = { { 169, 39, 241, 77 }, { 245, 39, 329, 79 }, { 179, 127, 241, 175 }, { 250, 110, 330, 145 }, { 169, 78, 244, 124 }, { 246, 80, 332, 106 }, { 169, 172, 245, 208 }, { 253, 146, 333, 181 }, { 246, 182, 331, 210 }, { 4, 350, 110, 395 } };
	static const short	ammoIcon[10][4] = { { 0 }, { 336, 82, 382, 125 }, { 383, 82, 412, 129 }, { 400, 130, 426, 179 }, { 413, 82, 457, 125 }, { 338, 40, 393, 79 }, { 394, 40, 457, 81 }, { 458, 34, 511, 78 }, { 458, 82, 491, 133 }, { 0 } };
	// Schieber im Original: 1 Schild, 2 Sturmgewehr, 3 Bio, 4 Shock, 5 Link, 6 Minigun, 7 Flak, 8 Raketen, 9 Blitz, 0 Redeemer
	static const byte	slots[10] = { WP_GAUNTLET, WP_ERA_SIDEARM, WP_GRENADE_LAUNCHER, WP_ERA_SHOTGUN, WP_PLASMAGUN, WP_MACHINEGUN, WP_SHOTGUN, WP_ROCKET_LAUNCHER, WP_RAILGUN, WP_BFG };
	int		health = ps->stats[STAT_HEALTH], ammo = PoolAmmo( ps ), i, n = 0, count = 0;
	float	right = 480.0f * cgs.glconfig.vidWidth / cgs.glconfig.vidHeight, x;

	U4HitBars();
	U4Part( 0, 34, 0.53f, 168, 211, 334, 255, 0.2f, 0.25f, 0.78f, 0.6f );
	U4Number( 24, 46, ps->persistant[PERS_SCORE], qfalse, qfalse );
	U4Part( 0, 423, 0.53f, 0, 110, 166, 163, 1, 1, 1, 0.78f );
	U4Part( 0, 420, 0.5f, 0, 248, 68, 310, 1, 1, 1, 0.78f );
	U4Number( 85, 439, ps->stats[STAT_ARMOR], qtrue, qfalse );
	U4Part( 0, 452, 0.53f, 0, 110, 166, 163, 1, 1, 1, 0.78f );
	U4Part( 3, 453, 0.53f, 74, 165, 123, 216, 1, 1, 1, 0.78f );
	U4Number( 85, 466, health > 0 ? health : 0, qtrue, health <= 25 );
	for ( i = 0 ; i < 10 ; i++ ) {
		count += ( ps->stats[STAT_WEAPONS] & ( 1 << slots[i] ) ) != 0;
	}
	for ( i = 0 ; i < 10 ; i++ ) {
		const short	*c = icon[i], *a = ammoIcon[i];
		qboolean	on = ps->weapon == slots[i];
		float		k = i == 9 ? 0.4f : 0.53f;

		if ( on && ammo >= 0 ) {
			U4Part( right - 88, 452, 0.53f, 0, 110, 166, 163, 1, 1, 1, 0.78f );
			U4Number( right - 85, 466, ammo, qfalse, ammo <= 5 );
			U4Part( right - 15 - ( a[2] - a[0] ) * 0.265f, 464 - ( a[3] - a[1] ) * 0.265f, 0.53f, a[0], a[1], a[2], a[3], 1, 1, 1, 1 );
		}
		if ( !( ps->stats[STAT_WEAPONS] & ( 1 << slots[i] ) ) ) {
			continue;
		}
		x = right / 2 + ( n++ - count * 0.5f ) * 50.4f;
		U4Part( x, on ? 446 : 451, 0.53f, 0, 39, 94, 93, 1, on ? 0.63f : 1, on ? 0 : 1, 0.78f );
		U4Part( x + 25 - ( c[2] - c[0] ) * k / 2, ( on ? 460 : 465 ) - ( c[3] - c[1] ) * k / 2, k, c[0], c[1], c[2], c[3], 1, 1, 1, 1 );
	}
}

// Statt Quake 3s Blutnebel in der Welt: das ganze Bild wird rot, wie früher über die Palette.
// Werte aus p_user.c, view.c, p_view.c und GAME.CON; Deckkraft gedeckelt, damit man noch etwas sieht
static const struct { float perDamage, min, max, fade; } painLook[ERA_COUNT] = {
	[ERA_DOOM] = { 1 / 72.0f, 0.11f, 0.6f, 0.49f }, [ERA_Q1] = { 1.5f / 255, 30 / 255.0f, 0.59f, 0.59f }, [ERA_Q2] = { 0.01f, 0.2f, 0.6f, 0.6f },
	[ERA_UT] = { 0.004f, 0.12f, 0.35f, 0.6f }, [ERA_DUKE] = { 0.01f, 0.22f, 0.6f, 0.47f } };
static float	pain;

// Treffer: wie stark rot, wohin kippt der Blick. Nach CG_DamageFeedback, das Richtung und Stärke schon ausgerechnet hat
void CG_EraDamage( int damage ) {
	const int	era = CG_ViewEra();
	float		k;
	int			i;

	if ( cg.damageValue ) {
		hitFront = -cg.v_dmg_pitch / cg.damageValue;
		hitLeft = cg.v_dmg_roll / cg.damageValue;
	}
	pain = Com_Clamp( painLook[era].min, painLook[era].max, pain + damage * painLook[era].perDamage );
	if ( era == ERA_U4 ) {
		const float	side[4] = { hitFront, -hitFront, hitLeft, -hitLeft };	// oben, unten, links, rechts

		for ( i = 0 ; i < 4 ; i++ ) {
			if ( side[i] > 0.5f ) {
				hitBar[i].time = cg.time;
				hitBar[i].alpha = 5 * Com_Clamp( 20, 30, damage ) / 255;
				hitBar[i].depth = side[i] > 0.95f ? 0.15f : i == 1 ? 0.1f : 0.05f;
			}
		}
	}
	if ( !cg_eraBob.integer ) {
		return;
	}
	if ( era == ERA_Q1 || era == ERA_Q2 ) {	// V_ParseDamage, P_DamageFeedback. Quake 1 nickt nach unten, bis 30 Grad: gedeckelt bei 15
		k = era == ERA_Q1 ? MIN( 15, 0.6f * MAX( 10, damage / 2 ) ) : 0.3f * Com_Clamp( damage * 0.5f, 50, damage * 100.0f / MAX( 1, cg.snap->ps.stats[STAT_HEALTH] ) );
		cg.v_dmg_pitch = era == ERA_Q1 ? k * hitFront : -k * hitFront;
		cg.v_dmg_roll = -k * hitLeft;
	} else if ( era == ERA_UT ) {	// PlayHit rollt nur
		cg.v_dmg_pitch = 0;
		cg.v_dmg_roll = Com_Clamp( 0, 8, 0.165f * damage ) * ( hitLeft > 0 ? 1 : -1 );
	}
}

// Farbe über dem ganzen Bild: Treffer, Fund, Flüssigkeit, Quad
static void Tints( void ) {
	static const vec4_t	liquid[2][3] = {	// Wasser, Schleim, Lava aus view.c und p_view.c
		{ { 0.51f, 0.31f, 0.2f, 0.5f }, { 0, 0.1f, 0.02f, 0.59f }, { 1, 0.31f, 0, 0.59f } },
		{ { 0.5f, 0.3f, 0.2f, 0.4f }, { 0, 0.1f, 0.05f, 0.6f }, { 1, 0.3f, 0, 0.6f } } };
	static const struct { float r, g, b, alpha; int time; } flash[ERA_COUNT] = {
		[ERA_DOOM] = { 0.84f, 0.73f, 0.27f, 0.25f, 170 }, [ERA_Q1] = { 0.84f, 0.73f, 0.27f, 0.2f, 500 },
		[ERA_Q2] = { 0.85f, 0.7f, 0.3f, 0.25f, 250 }, [ERA_DUKE] = { 0, 0.5f, 0, 0.18f, 533 } };
	static int	lastTime;
	const float	w = cgs.glconfig.vidWidth, h = cgs.glconfig.vidHeight;
	int			era = CG_ViewEra(), t = cg.time - cg.itemPickupBlendTime, contents, left;
	float		k = 1;

	if ( era == ERA_Q1 || era == ERA_Q2 ) {
		contents = CG_PointContents( cg.refdef.vieworg, -1 );
		if ( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
			const float	*c = liquid[era - ERA_Q1][contents & CONTENTS_LAVA ? 2 : contents & CONTENTS_SLIME ? 1 : 0];
			Plate( 0, 0, w, h, c[0], c[1], c[2], c[3] );
		}
		left = cg.predictedPlayerState.powerups[PW_QUAD] - cg.time;
		if ( left > 3000 || ( left > 0 && left & 512 ) ) {	// zum Ende blinkt es
			Plate( 0, 0, w, h, 0, 0, 1, era == ERA_Q1 ? 0.12f : 0.08f );
		}
	}
	pain -= painLook[era].fade * Com_Clamp( 0, 0.2f, ( cg.time - lastTime ) * 0.001f );
	lastTime = cg.time;
	if ( pain > 0 && cg_blood.integer ) {
		Plate( 0, 0, w, h, era == ERA_DUKE ? 0.75f : 1, 0, 0, pain );
	}
	if ( pain < 0 ) {
		pain = 0;
	}
	if ( era == ERA_DUKE && cg.itemPickup && bg_itemlist[cg.itemPickup].giType == IT_WEAPON ) {
		k = 2;	// Waffen leuchten doppelt so stark und so lange
	}
	if ( cg.itemPickupBlendTime && t >= 0 && t < flash[era].time * k ) {	// Doom schaltete die Palette um, die anderen blenden aus. Unreal kannte das nicht
		Plate( 0, 0, w, h, flash[era].r, flash[era].g, flash[era].b, flash[era].alpha * k * ( era == ERA_DOOM ? 1 : 1 - t / ( flash[era].time * k ) ) );
	}
}

/*
======================================================================
Meldungen in Schrift, Wortlaut und Platz der Ära des Betrachters
======================================================================
*/

#define NOTE_LINES	4
typedef struct { char text[128]; int time; } note_t;
static note_t	notes[NOTE_LINES], pickupNote, killNote, praiseNote;	// notes[0] ist die neueste
static qboolean	killedMe;		// killNote meldet den eigenen Tod
static char		pickupIcon[MAX_QPATH];
static int	frags, lastFrag, multiKill, deathsSeen;

static void Note( note_t *note, const char *text ) {
	Q_strncpyz( note->text, text, sizeof( note->text ) );
	note->time = cg.time;
}

// Alles, was Quake 3 oben links in seiner Schrift zeigen würde. qfalse: soll es selbst tun
qboolean CG_EraPrint( const char *text ) {
	char	line[128];
	int		i;

	if ( CG_ViewEra() == ERA_Q3 ) {
		return qfalse;
	}
	while ( *text ) {
		for ( i = 0 ; *text && *text != '\n' ; text++ ) {
			if ( i < sizeof( line ) - 1 ) {
				line[i++] = *text;
			}
		}
		line[i] = 0;
		text += *text == '\n';
		if ( i ) {
			memmove( notes + 1, notes, sizeof( notes ) - sizeof( notes[0] ) );
			Note( notes, line );
		}
	}
	return qtrue;
}

static void DrawNotes( void ) {
	static const vec4_t	white = { 1, 1, 1, 1 }, blue = { 0.4f, 0.75f, 1, 1 }, red = { 1, 0.15f, 0.1f, 1 };
	int		era = CG_ViewEra(), i, n = era == ERA_DOOM ? 1 : NOTE_LINES, y = 0;
	float	u = cgs.glconfig.vidHeight / 900.0f, t = era == ERA_U4 ? u / 2 : u, mid = cgs.glconfig.vidWidth / 2.0f, top = ( era == ERA_U4 ? 125 : 60 ) * u;	// unter der Rundenanzeige, bei UT2004 auch unter den Punkten

	if ( boardTime && cg.time >= boardTime && cg.time - boardTime < 100 ) {
		return;
	}
	Canvas( FLAT( era ) ? 200 : 240 );
	for ( i = n - 1 ; i >= 0 ; i-- ) {
		if ( !notes[i].time || cg.time - notes[i].time > ( era == ERA_DOOM ? 4000 : 3000 ) || notes[i].time > cg.time ) {
			continue;
		}
		if ( UNREAL( era ) ) {
			Write( era, notes[i].text, 12 * u, top + 26 * u * y++, t, t, LEFT, white );
		} else if ( era == ERA_DUKE ) {
			Write( era, notes[i].text, mid, top + 9 * sy * y++, sx, sy, MIDDLE, white );
		} else {
			Write( era, notes[i].text, 4 * sx, top + 8 * sy * y++, sx, sy, LEFT, white );
		}
	}
	if ( pickupNote.time && cg.time >= pickupNote.time && cg.time - pickupNote.time < 3000 ) {
		if ( UNREAL( era ) ) {
			Write( era, pickupNote.text, mid, 730 * u, t, t, MIDDLE, white );
		} else if ( era == ERA_Q2 ) {	// über der Statuszeile
			PutPic( pickupIcon, 0, 190 );
			Write( era, pickupNote.text, ox + 26 * sx, 198 * sy, sx, sy, LEFT, white );
		}
	}
	if ( era == ERA_DUKE && killNote.time && cg.time >= killNote.time && cg.time - killNote.time < 3300 ) {	// dicht über der Statusleiste
		Write( era, killNote.text, mid, 151 * sy, sx, sy, MIDDLE, white );
	}
	if ( UNREAL( era ) ) {
		if ( killNote.time && cg.time >= killNote.time && cg.time - killNote.time < ( killedMe && era == ERA_U4 ? 6000 : 3000 ) ) {
			Write( era, killNote.text, mid, 230 * u, t, t, MIDDLE, killedMe ? red : blue );
		}
		if ( praiseNote.time && cg.time >= praiseNote.time && cg.time - praiseNote.time < 3000 ) {
			Write( era, praiseNote.text, mid, 270 * u, 1.4f * t, 1.4f * t, MIDDLE, red );
		}
	}
}

void CG_EraPickup( const gitem_t *item ) {
	int			era = CG_ViewEra(), cost, w = 0, q = item->quantity;
	const char	*name = item->pickup_name, *s = NULL;

	if ( item->giType == IT_WEAPON || item->giType == IT_AMMO ) {
		w = BG_EraItemWeapon( item->giTag, era );
		name = looks[era][w].name ? looks[era][w].name : name;
	}
	switch ( era ) {
	case ERA_Q3:
		return;
	case ERA_DOOM:
		switch ( item->giType ) {
		case IT_WEAPON:		s = w == WP_BFG ? "You got the BFG9000!  Oh, yes." : va( "You got the %s!", name ); break;
		case IT_AMMO:
			switch ( BG_EraPool( w, era, &cost ) ) {
			case WP_MACHINEGUN:			s = "Picked up a box of bullets."; break;
			case WP_SHOTGUN:			s = "Picked up a box of shotgun shells."; break;
			case WP_ROCKET_LAUNCHER:
			case WP_GRENADE_LAUNCHER:	s = "Picked up a box of rockets."; break;
			default:					s = "Picked up an energy cell pack."; break;
			}
			break;
		case IT_ARMOR:		s = q >= 100 ? "Picked up the MegaArmor!" : q >= 50 ? "Picked up the armor." : "Picked up an armor bonus."; break;
		case IT_HEALTH:		s = q >= 100 ? "Supercharge!" : q >= 50 ? "Picked up a medikit." : q >= 25 ? "Picked up a stimpack." : "Picked up a health bonus."; break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Berserk!" : NULL; break;
		default:			break;
		}
		break;
	case ERA_Q1:
		switch ( item->giType ) {
		case IT_AMMO:
			switch ( BG_EraPool( w, era, &cost ) ) {
			case WP_SHOTGUN:			s = "You got the shells"; break;
			case WP_ROCKET_LAUNCHER:
			case WP_GRENADE_LAUNCHER:	s = "You got the rockets"; break;
			case WP_LIGHTNING:			s = "You got the cells"; break;
			default:					s = "You got the nails"; break;
			}
			break;
		case IT_ARMOR:		s = "You got armor"; break;
		case IT_HEALTH:		s = va( "You receive %i health", q ); break;
		default:			s = va( "You got the %s", name ); break;
		}
		break;
	case ERA_Q2:
		switch ( item->giType ) {
		case IT_AMMO:
			switch ( BG_EraPool( w, era, &cost ) ) {
			case WP_MACHINEGUN:			s = "Bullets"; break;
			case WP_SHOTGUN:			s = "Shells"; break;
			case WP_ROCKET_LAUNCHER:	s = "Rockets"; break;
			case WP_GRENADE_LAUNCHER:	s = "Grenades"; break;
			case WP_RAILGUN:			s = "Slugs"; break;
			default:					s = "Cells"; break;
			}
			break;
		case IT_ARMOR:		s = q >= 100 ? "Body Armor" : q >= 50 ? "Combat Armor" : "Armor Shard"; break;
		case IT_HEALTH:		s = "Health"; break;
		default:			s = name; break;
		}
		break;
	case ERA_DUKE:
		switch ( item->giType ) {
		case IT_WEAPON:		s = va( "%s!", name ); break;
		case IT_AMMO:		s = va( "Ammo for %s!", name ); break;
		case IT_ARMOR:		s = "Armor"; break;
		case IT_HEALTH:		s = q >= 100 ? "Atomic Health!" : q >= 25 ? va( "%s Medkit: +%i", q >= 50 ? "Large" : "Small", q ) : NULL; break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Steroids" : name; break;
		default:			break;
		}
		break;
	default:	// Unreal
		switch ( item->giType ) {
		case IT_WEAPON:		s = va( "You got the %s.", name ); break;
		case IT_AMMO:		s = va( "You picked up ammo for the %s.", name ); break;
		case IT_ARMOR:		s = era == ERA_U4 ? va( "You picked up a Shield Pack +%i.", q ) : q >= 100 ? "You got the Body Armor." : "You got the Thigh Pads."; break;
		case IT_HEALTH:		s = q >= 100 ? "You picked up the Big Keg O' Health." : va( "You picked up a Health %s +%i.", q >= 25 ? "Pack" : "Vial", q ); break;
		case IT_POWERUP:	s = item->giTag != PW_QUAD ? va( "You got the %s.", name ) : era == ERA_U4 ? "DOUBLE DAMAGE!" : "You got the Damage Amplifier!"; break;
		default:			break;
		}
		break;
	}
	if ( !s ) {
		return;
	}
	if ( era == ERA_Q2 ) {
		static const char	*ammo[ARSENAL] = { [WP_MACHINEGUN] = "a_bullets", [WP_SHOTGUN] = "a_shells", [WP_GRENADE_LAUNCHER] = "a_grenades", [WP_ROCKET_LAUNCHER] = "a_rockets", [WP_PLASMAGUN] = "a_cells", [WP_RAILGUN] = "a_slugs" };
		static const char	*guns[ARSENAL] = { [WP_GAUNTLET] = "w_blaster", [WP_ERA_SHOTGUN] = "w_shotgun", [WP_SHOTGUN] = "w_sshotgun", [WP_MACHINEGUN] = "w_machinegun", [WP_ERA_SIDEARM] = "w_chaingun", [WP_GRENADE_LAUNCHER] = "w_glauncher",
			[WP_ROCKET_LAUNCHER] = "w_rlauncher", [WP_PLASMAGUN] = "w_hyperblaster", [WP_RAILGUN] = "w_railgun", [WP_BFG] = "w_bfg", [WP_ERA_EXTRA] = "a_grenades" };
		const char			*icon = item->giType == IT_WEAPON ? guns[w] : item->giType == IT_AMMO ? ammo[BG_EraPool( w, era, &cost )] : item->giType == IT_HEALTH ? "i_health" :
			item->giType == IT_ARMOR ? q >= 100 ? "i_bodyarmor" : q >= 50 ? "i_combatarmor" : "i_jacketarmor" : item->giTag == PW_QUAD ? "p_quad" : NULL;
		Com_sprintf( pickupIcon, sizeof( pickupIcon ), "q2/%s", icon ? icon : "none" );
	}
	if ( era == ERA_Q2 || UNREAL( era ) ) {
		Note( &pickupNote, s );
	} else {
		CG_EraPrint( s );
	}
}

// Lob bei Unreal: mehrere Abschüsse kurz hintereinander und Serien ohne eigenen Tod. Zählt immer mit, zu hören ist es nur in diesen Ären
static void Praise( void ) {
	int			era = CG_ViewEra(), n;
	qboolean	first = deathsSeen == 1 && cgs.scores1 <= 1;

	multiKill = lastFrag && cg.time - lastFrag < ( era == ERA_U4 ? 4000 : 3000 ) ? multiKill + 1 : 0;
	lastFrag = cg.time;
	frags++;
	if ( !praise[era].pause ) {
		return;
	}
	if ( first ) {
		Note( &praiseNote, "First Blood!" );
		CG_AddBufferedSound( Snd( va( "%s/snd/first", dirs[era] ) ) );
	}
	if ( frags % 5 == 0 && frags / 5 <= praise[era].spree ) {
		Note( &praiseNote, praise[era].spreeText[frags / 5 - 1] );
		CG_AddBufferedSound( Snd( va( "%s/snd/spree%i", dirs[era], frags / 5 ) ) );
	}
	if ( multiKill ) {
		n = multiKill > praise[era].multi ? praise[era].multi : multiKill;
		Note( &praiseNote, praise[era].multiText[n - 1] );
		CG_AddBufferedSound( Snd( va( "%s/snd/multi%i", dirs[era], n ) ) );
	}
}

// Wer wen womit: qfalse, wenn Quake 3s Wortlaut passt (Quake 2 hatte bei Unfällen denselben)
static qboolean Obituary( int target, int attacker, int mod ) {
	int			era = CG_ViewEra(), me = cg.snap->ps.clientNum, w;
	const char	*victim = cgs.clientinfo[target].name, *killer, *s = NULL;
	qboolean	world = attacker < 0 || attacker >= MAX_CLIENTS || attacker == target;

	if ( target == me ) {
		frags = multiKill = lastFrag = 0;
	}
	if ( !world ) {
		deathsSeen++;
		if ( attacker == me ) {
			Praise();
		}
	}
	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( world ) {
		if ( FLAT( era ) ) {
			return qtrue;	// Doom und Duke meldeten Unfälle nicht
		}
		if ( era != ERA_Q1 ) {
			return qfalse;
		}
		switch ( mod ) {
		case MOD_WATER:				s = "sleeps with the fishes"; break;
		case MOD_SLIME:				s = "can't exist on slime alone"; break;
		case MOD_LAVA:				s = "visits the Volcano God"; break;
		case MOD_FALLING:			s = "fell to his death"; break;
		case MOD_CRUSH:				s = "was squished"; break;
		case MOD_ROCKET_SPLASH:		s = "becomes bored with life"; break;
		case MOD_GRENADE_SPLASH:	s = "tries to put the pin back in"; break;
		case MOD_SUICIDE:			s = "suicides"; break;
		default:					s = attacker == target ? "becomes bored with life" : "died"; break;
		}
		CG_Printf( "%s %s\n", victim, s );
		return qtrue;
	}
	killer = cgs.clientinfo[attacker].name;
	if ( target == me ) {
		Q_strncpyz( cg.killerName, killer, sizeof( cg.killerName ) );
	}
	// shortcut: Waffe, die der Schütze jetzt hält; stimmt nicht, wenn er zwischen Schuss und Treffer gewechselt hat. Sonst müsste sie im Ereignis stehen
	w = attacker == me ? cg.snap->ps.weapon : cg_entities[attacker].currentState.weapon;
	switch ( era ) {
	case ERA_DOOM:	// kannte keine Todesmeldungen, nur die Zahl in der Leiste
		return qtrue;
	case ERA_DUKE:	// nur, wen es angeht
		if ( target == me ) {
			Note( &killNote, va( "Killed by %s", killer ) );
		} else if ( attacker == me ) {
			Note( &killNote, va( "Killed %s", victim ) );
		}
		return qtrue;
	case ERA_Q1:
		switch ( mod ) {
		case MOD_GAUNTLET:			s = "%s was ax-murdered by %s\n"; break;
		case MOD_MACHINEGUN:		s = "%s was nailed by %s\n"; break;
		case MOD_PLASMA:
		case MOD_PLASMA_SPLASH:		s = "%s was punctured by %s\n"; break;
		case MOD_SHOTGUN:			s = w == WP_ERA_SHOTGUN ? "%s chewed on %s's boomstick\n" : "%s ate 2 loads of %s's buckshot\n"; break;
		case MOD_GRENADE:			s = "%s eats %s's pineapple\n"; break;
		case MOD_GRENADE_SPLASH:	s = "%s was gibbed by %s's grenade\n"; break;
		case MOD_ROCKET:
		case MOD_ROCKET_SPLASH:		s = "%s rides %s's rocket\n"; break;
		case MOD_LIGHTNING:			s = "%s accepts %s's shaft\n"; break;
		case MOD_TELEFRAG:			s = "%s was telefragged by %s\n"; break;
		default:					s = "%s was killed by %s\n"; break;
		}
		break;
	case ERA_Q2:
		switch ( mod ) {
		case MOD_GAUNTLET:			s = "%s was blasted by %s\n"; break;
		case MOD_MACHINEGUN:		s = w == WP_ERA_SIDEARM ? "%s was cut in half by %s's chaingun\n" : "%s was machinegunned by %s\n"; break;
		case MOD_PLASMA:
		case MOD_PLASMA_SPLASH:		s = w == WP_GAUNTLET ? "%s was blasted by %s\n" : "%s was melted by %s's hyperblaster\n"; break;
		case MOD_SHOTGUN:			s = w == WP_ERA_SHOTGUN ? "%s was gunned down by %s\n" : "%s was blown away by %s's super shotgun\n"; break;
		case MOD_GRENADE:			s = w == WP_ERA_EXTRA ? "%s caught %s's handgrenade\n" : "%s was popped by %s's grenade\n"; break;
		case MOD_GRENADE_SPLASH:	s = "%s was shredded by %s's shrapnel\n"; break;
		case MOD_ROCKET:			s = "%s ate %s's rocket\n"; break;
		case MOD_ROCKET_SPLASH:		s = "%s almost dodged %s's rocket\n"; break;
		case MOD_RAILGUN:			s = "%s was railed by %s\n"; break;
		case MOD_BFG:				s = "%s was disintegrated by %s's BFG blast\n"; break;
		case MOD_BFG_SPLASH:		s = "%s couldn't hide from %s's BFG\n"; break;
		case MOD_TELEFRAG:			s = "%s tried to invade %s's personal space\n"; break;
		default:					s = "%s was killed by %s\n"; break;
		}
		break;
	default: {	// Unreal nennt die Waffe beim Namen
		int				from = EntEra( attacker );
		const gitem_t	*item = w > WP_NONE && w <= WP_GRAPPLING_HOOK ? BG_FindItemForWeapon( w ) : NULL;
		const char		*name = w >= 0 && w < ARSENAL && looks[from][w].name ? looks[from][w].name : item ? item->pickup_name : NULL;

		if ( name && mod != MOD_TELEFRAG ) {
			CG_Printf( "%s was killed by %s's %s.\n", victim, killer, name );
		} else {
			CG_Printf( mod == MOD_TELEFRAG ? "%s was telefragged by %s.\n" : "%s was killed by %s.\n", victim, killer );
		}
		if ( attacker == me ) {
			Note( &killNote, va( "You killed %s", victim ) );
			killedMe = qfalse;
		} else if ( target == me ) {
			Note( &killNote, va( "You were killed by %s!", killer ) );
			killedMe = qtrue;
		}
		return qtrue;
	}
	}
	CG_Printf( s, victim, killer );
	return qtrue;
}

qboolean CG_EraObituary( int target, int attacker, int mod, qboolean headShot ) {
	qboolean	done = Obituary( target, attacker, mod );

	if ( headShot && attacker == cg.snap->ps.clientNum && CG_ViewEra() == ERA_UT ) {
		Note( &praiseNote, "Head Shot!!" );
		CG_AddBufferedSound( Snd( "ut/snd/headshot" ) );
	}
	if ( CG_ViewEra() == ERA_Q1 && cg.time - cg.scoresRequestTime > 2000 ) {	// für die besten vier in der Leiste
		cg.scoresRequestTime = cg.time;
		trap_SendClientCommand( "score" );
	}
	if ( target == cg.snap->ps.clientNum ) {
		Q_strncpyz( deathText, done && CG_ViewEra() != ERA_DOOM ? CG_ViewEra() == ERA_DUKE ? killNote.text : notes[0].text : "", sizeof( deathText ) );
	}
	return done;
}

// Neues Spiel auf derselben Karte
void CG_EraRestart( void ) {
	memset( notes, 0, sizeof( notes ) );
	pickupNote.time = killNote.time = praiseNote.time = 0;
	frags = lastFrag = multiKill = deathsSeen = boardTime = newWeapon = dropTime = fireStart = 0;
	pain = 0;
	memset( gotWeapon, 0, sizeof( gotWeapon ) );
	memset( hitBar, 0, sizeof( hitBar ) );
	deathText[0] = 0;
}

// qfalse: Quake 3 zeichnet sein eigenes HUD
qboolean CG_EraHud( void ) {
	if ( CG_ViewEra() == ERA_Q2 || UNREAL( CG_ViewEra() ) ) {
		Tints();
	}
	if ( CG_ViewEra() != ERA_Q3 ) {
		DrawNotes();
	}
	switch ( CG_ViewEra() ) {	// die Palette färbte in Doom, Quake 1 und Duke auch Waffe und Leiste
	case ERA_DOOM:	DoomHud( &cg.predictedPlayerState );	Tints();	return qtrue;
	case ERA_Q1:	Quake1Hud( &cg.predictedPlayerState );	Tints();	return qtrue;
	case ERA_Q2:	Quake2Hud( &cg.predictedPlayerState );	return qtrue;
	case ERA_DUKE:	DukeHud( &cg.predictedPlayerState );	Tints();	return qtrue;
	case ERA_UT:	UtHud( &cg.predictedPlayerState );		return qtrue;
	case ERA_U4:	U4Hud( &cg.predictedPlayerState );		return qtrue;
	}
	return qfalse;
}

/*
======================================================================
Rundenanzeige, für alle gleich
======================================================================
*/

void CG_EraRound( void ) {
	const char	*s = CG_ConfigString( CS_ERA );
	int			i, p = 0;

	eraDigits[0] = 0;
	roundWinner = -1;
	fightEnd = roundNum = roundMax = chaosTime = 0;
	sscanf( s, "%i %i %i %i %i %64s %i", &p, &fightEnd, &roundNum, &roundMax, &roundWinner, eraDigits, &chaosTime );
	phase = p;
	memset( countEra, 0, sizeof( countEra ) );
	for ( i = 0 ; eraDigits[i] ; i++ ) {
		if ( eraDigits[i] >= '0' && eraDigits[i] < '0' + ERA_COUNT ) {
			countEra[eraDigits[i] - '0']++;
		}
	}
}

void CG_EraDrawRound( void ) {
	int			i, total = 0, left;
	float		x = 170, w;
	char		buf[64];

	left = cg.predictedPlayerState.stats[STAT_LOAD];	// geladene Schüsse unter dem Fadenkreuz
	for ( i = 0 ; i < left ; i++ ) {
		CG_FillRect( 320 - left * 5 + i * 10 + 1, 262, 8, 5, eraColor[CG_ViewEra()] );
	}
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		total += countEra[i];
	}
	if ( !total || !roundNum ) {
		return;
	}
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		vec4_t	c;
		if ( !countEra[i] ) {
			continue;
		}
		w = 300.0f * countEra[i] / total;
		Vector4Copy( eraColor[i], c );
		c[3] = 0.85f;
		CG_FillRect( x, 4, w - 1, 14, c );
		if ( i == CG_ViewEra() ) {
			CG_DrawRect( x, 4, w - 1, 14, 1, colorWhite );
		}
		Com_sprintf( buf, sizeof( buf ), "%i", countEra[i] );
		CG_DrawStringExt( x + w / 2 - strlen( buf ) * 4, 6, buf, colorWhite, qtrue, qtrue, 8, 10, 0 );
		x += w;
	}
	left = fightEnd - cg.time;
	if ( cgs.eraMode ) {	// Deathmatch: Restzeit und Punkte statt Runden
		buf[0] = 0;
		if ( phase == ROUND_FIGHT && fightEnd ) {
			left = left < 0 ? 0 : left / 1000;
			Com_sprintf( buf, sizeof( buf ), "%i:%02i  ", left / 60, left % 60 );
		}
		Q_strcat( buf, sizeof( buf ), va( "You %i  Best %i", cg.snap->ps.persistant[PERS_SCORE], cgs.scores1 == SCORE_NOT_PRESENT ? 0 : cgs.scores1 ) );
	} else if ( phase == ROUND_FIGHT && fightEnd ) {
		left = left < 0 ? 0 : left / 1000;
		Com_sprintf( buf, sizeof( buf ), "Round %i/%i  %i:%02i", roundNum, roundMax, left / 60, left % 60 );
	} else {
		Com_sprintf( buf, sizeof( buf ), "Round %i/%i", roundNum, roundMax );
	}
	CG_DrawStringExt( 320 - strlen( buf ) * 4, 21, buf, colorWhite, qtrue, qtrue, 8, 10, 0 );

	if ( phase == ROUND_FIGHT && chaosTime > cg.time ) {
		Com_sprintf( buf, sizeof( buf ), "Chaos in %i", ( chaosTime - cg.time ) / 1000 + 1 );
		CG_DrawStringExt( 320 - strlen( buf ) * 6, 36, buf, colorYellow, qtrue, qtrue, 12, 16, 0 );
	}
	if ( phase == ROUND_COUNTDOWN && fightEnd > cg.time ) {
		Com_sprintf( buf, sizeof( buf ), "%i", ( fightEnd - cg.time ) / 1000 + 1 );
		CG_DrawStringExt( 320 - strlen( buf ) * 16, 130, buf, colorWhite, qtrue, qtrue, 32, 40, 0 );
		Com_sprintf( buf, sizeof( buf ), "You are %s", eraName[CG_ViewEra()] );
		CG_DrawStringExt( 320 - strlen( buf ) * 6, 108, buf, eraColor[CG_ViewEra()], qtrue, qtrue, 12, 16, 0 );
		if ( cgs.eraMode == 2 ) {
			CG_DrawStringExt( 320 - 24 * 4, 176, "Q and E change your era", colorWhite, qtrue, qtrue, 8, 10, 0 );
		} else if ( cgs.eraMode == 3 ) {
			CG_DrawStringExt( 320 - 37 * 4, 176, "Expect to swap era and gear mid-fight", colorWhite, qtrue, qtrue, 8, 10, 0 );
		} else if ( cgs.eraMode == 4 ) {
			CG_DrawStringExt( 320 - 32 * 4, 176, "Every zone of the map has its era", colorWhite, qtrue, qtrue, 8, 10, 0 );
		}
	} else if ( phase == ROUND_RESULT && roundWinner >= 0 && roundWinner < ERA_COUNT ) {
		Com_sprintf( buf, sizeof( buf ), "%s wins the round", eraName[roundWinner] );
		CG_DrawStringExt( 320 - strlen( buf ) * 7, 130, buf, eraColor[roundWinner], qtrue, qtrue, 14, 20, 0 );
	}
}

/*
======================================================================
Je Bild
======================================================================
*/

// Was seit dem letzten Bild geschah: neue Waffen, Dauerfeuer, Tod
static void Watch( const playerState_t *ps ) {
	static int	weapons, life = -1, who = -1;
	int			i, now = ps->persistant[PERS_SPAWN_COUNT], fresh = ps->stats[STAT_WEAPONS] & ~weapons;

	if ( now == life && who == ps->clientNum && ps->stats[STAT_HEALTH] > 0 ) {	// was man beim Einstieg schon trägt, ist nicht neu
		for ( i = 1 ; fresh && i < ARSENAL ; i++ ) {
			if ( fresh & ( 1 << i ) ) {
				gotWeapon[i] = newWeapon = cg.time;
			}
		}
	}
	weapons = ps->stats[STAT_WEAPONS];
	life = now;
	who = ps->clientNum;
	fireStart = !( ps->eFlags & EF_FIRING ) ? 0 : fireStart ? fireStart : cg.time;
	dropTime = ps->stats[STAT_HEALTH] > 0 ? 0 : dropTime ? dropTime : cg.time;
}

// Unreal ließ einen erst zusehen, wie man fällt
qboolean CG_EraBoardWaits( void ) {
	return UNREAL( CG_ViewEra() ) && cg.time - dropTime < ( CG_ViewEra() == ERA_U4 ? 4000 : 1000 );
}

// Blick des Toten. qfalse: macht cg_view.c
qboolean CG_EraDeathView( vec3_t origin, vec3_t angles ) {
	const float	t = dropTime ? ( cg.time - dropTime ) * 0.001f : 0;
	const int	era = CG_ViewEra();

	if ( !FLAT( era ) ) {
		return qfalse;
	}
	angles[PITCH] = angles[ROLL] = 0;
	if ( era == ERA_DOOM ) {	// P_DeathThink: sinkt zu Boden und dreht sich mit 5 Grad je Tic zum Täter
		const float	turn = AngleSubtract( cg.snap->ps.stats[STAT_DEAD_YAW], angles[YAW] );
		angles[YAW] += Com_Clamp( -175 * t, 175 * t, turn );
		origin[2] += MAX( -18, 17 - 35 * t );
	} else {	// Duke kippt irgendwohin und bleibt auf halber Höhe
		angles[ROLL] = ( 40 + dropTime % 280 ) * MIN( 1, t * 2.5f );
		origin[2] += 14;
	}
	return qtrue;
}

void CG_EraFrame( void ) {
	static qboolean	scope;
	int				era = CG_ViewEra();
	const playerState_t	*ps = &cg.predictedPlayerState;
	qboolean		want = ( ps->eFlags & EF_ALTFIRE ) && ps->weapon == WP_RAILGUN && ps->stats[STAT_HEALTH] > 0;	// Zielfernrohr aus Unreal

	Watch( ps );
	if ( want != scope ) {
		scope = want;
		if ( cg.zoomed != want ) {
			cg.zoomed = want;
			cg.zoomTime = cg.time;
		}
	}

	// shortcut: Wechsel in einem einzigen Bild; aufteilen, falls 86 Remaps messbar haken
	if ( era != worldEra && !bg_numZones ) {
		SetWorld( era );
	}
	if ( era == ERA_Q1 ) {
		cg.landChange = 0;	// Quake 1 federt bei der Landung nicht
	}
	if ( era != lastEra ) {
		if ( lastEra >= 0 && phase == ROUND_FIGHT && cgs.eraMode != 3 && !( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
			CG_CenterPrint( va( cgs.eraMode ? "%s" : "Taken over: you are now %s", eraName[era] ), 120, 12 );
		}
		// Slipstream: diese Waffe gibt es hier nicht. Absolute Chaos: es gilt die Waffe des anderen
		if ( cgs.eraMode == 3 || !( cg.snap->ps.stats[STAT_WEAPONS] & ( 1 << cg.weaponSelect ) ) ) {
			cg.weaponSelect = cg.snap->ps.weapon;
		}
		trap_Cvar_Set( "r_eraLook", era == ERA_DOOM ? "1" : era == ERA_Q1 ? "2" : era == ERA_DUKE ? "3" : "0" );
		lastEra = era;
		CG_StartMusic();
	}
}

/*
======================================================================
Waffenwahl, Blitz und Railgun
======================================================================
*/

// Welche Waffe liegt auf der Zifferntaste? Reihenfolge wie im jeweiligen Original, zweites Drücken wechselt zur zweiten.
int CG_EraWeaponKey( int key ) {
	static const byte	keys[ERA_COUNT][10][2] = {
		{ { WP_GAUNTLET, WP_ERA_EXTRA }, { WP_ERA_SIDEARM }, { WP_SHOTGUN, WP_ERA_SHOTGUN }, { WP_MACHINEGUN }, { WP_ROCKET_LAUNCHER }, { WP_PLASMAGUN }, { WP_BFG } },
		{ { WP_GAUNTLET }, { WP_ERA_SHOTGUN }, { WP_SHOTGUN }, { WP_MACHINEGUN }, { WP_PLASMAGUN }, { WP_GRENADE_LAUNCHER }, { WP_ROCKET_LAUNCHER }, { WP_LIGHTNING } },
		{ { WP_GAUNTLET }, { WP_ERA_SHOTGUN }, { WP_SHOTGUN }, { WP_MACHINEGUN }, { WP_ERA_SIDEARM }, { WP_GRENADE_LAUNCHER, WP_ERA_EXTRA }, { WP_ROCKET_LAUNCHER }, { WP_PLASMAGUN }, { WP_RAILGUN }, { WP_BFG } },
		[ERA_DUKE] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_SHOTGUN }, { WP_MACHINEGUN }, { WP_ROCKET_LAUNCHER }, { WP_GRENADE_LAUNCHER }, { 0 }, { WP_BFG }, { 0 }, { WP_PLASMAGUN } },
	};
	const byte	*k;

	if ( !bg_arsenal ) {
		return key == 4 ? WP_PLASMAGUN : key;	// fünf Waffen auf 1 bis 5
	}
	if ( key < 1 || key > 10 || CG_ViewEra() == ERA_Q3 ) {
		return key;
	}
	k = UNREAL( CG_ViewEra() ) ? utKeys[key - 1] : keys[CG_ViewEra()][key - 1];
	return k[1] && cg.weaponSelect == k[0] ? k[1] : k[0];
}

// Quake 3 zeigt Bilder seiner Waffen, die alten Welten nennen den Namen.
qboolean CG_EraWeaponSelect( const float *color ) {
	const char	*name = looks[CG_ViewEra()][cg.weaponSelect].name;

	if ( CG_ViewEra() == ERA_Q3 ) {
		return qfalse;
	}
	if ( name ) {
		CG_DrawStringExt( 320 - strlen( name ) * 6, 360, name, color, qfalse, qtrue, 12, 16, 0 );
	}
	return qtrue;
}

// Blitz aus Quake 1: ein Modell von 30 Einheiten Länge, immer wieder aneinandergesetzt und zufällig gedreht
qboolean CG_EraIsBeam( const entityState_t *es ) {	// Donnerkeil oder das Zweitfeuer von Pulse und Link Gun
	return es->weapon == WP_LIGHTNING || ( es->weapon == WP_PLASMAGUN && ( es->eFlags & EF_ALTFIRE ) );
}

qboolean CG_EraBolt( const vec3_t from, const vec3_t to, int weapon ) {
	refEntity_t	re;
	vec3_t		d;
	float		len;
	int			seed = cg.time / 40;	// öfter gedreht verschwimmen die Zacken zu einem geraden Strahl

	if ( UNREAL( CG_ViewEra() ) && weapon == WP_PLASMAGUN ) {
		Beam( from, to, dotShader, 6 + sin( cg.time * 0.03f ), 40, 200, 40 );
		Beam( from, to, dotShader, 2.5f, 220, 255, 200 );
		trap_R_AddLightToScene( to, 120, 0.3f, 1, 0.3f );
		return qtrue;
	}
	if ( CG_ViewEra() != ERA_Q1 ) {
		return qfalse;
	}
	memset( &re, 0, sizeof( re ) );
	re.hModel = Model( 1, "bolt2" );
	re.renderfx = RF_MINLIGHT | RF_NOSHADOW;
	VectorSubtract( to, from, d );
	len = VectorNormalize( d );
	VectorCopy( from, re.origin );
	for ( ; len > 0 ; len -= 30 ) {
		VectorCopy( d, re.axis[0] );
		RotateAroundDirection( re.axis, 360 * Q_random( &seed ) );
		VectorCopy( re.origin, re.oldorigin );
		trap_R_AddRefEntityToScene( &re );
		VectorMA( re.origin, 30, d, re.origin );
	}
	return qtrue;
}

// Railgun: Quake 2 zieht eine blaue Spirale um einen grauen Strahl, Doom und Quake 1 sehen nur den Strahl, Unreal den violetten der Shock Rifle.
qboolean CG_EraRail( const vec3_t from, const vec3_t to, int weapon ) {
	vec3_t	d, side, up, at, p;
	float	len, i, a, step, x = 0, y = 0;

	if ( CG_ViewEra() == ERA_Q3 ) {
		return qfalse;
	}
	VectorSubtract( to, from, d );
	len = VectorNormalize( d );
	PerpendicularVector( side, d );
	CrossProduct( d, side, up );
	if ( CG_ViewEra() == ERA_U4 && weapon == WP_RAILGUN ) {	// Lightning Gun: ein gezackter Blitz
		for ( i = 0, a = 0 ; i < MIN( len, 3000 ) ; i += step ) {
			step = i < 250 ? 0.8f : 4;	// nah am Auge dicht, sonst sieht man einzelne Punkte
			if ( i >= a ) {
				a = i + 24;
				p[0] = 0.4f * crandom() - 0.012f * x;	// zurück zur Mitte
				p[1] = 0.4f * crandom() - 0.012f * y;
			}
			x += p[0] * step;
			y += p[1] * step;
			VectorMA( from, i, d, at );
			VectorMA( at, x, side, at );
			VectorMA( at, y, up, at );
			Dots( at, NULL, 1, 0, 0, 0, 1.2f, 450, 170, 200, 255 );
		}
		return qtrue;
	}
	len = MIN( len, 1400 );		// shortcut: 1500 Punkte im Bild sind die Grenze, weiter entfernte Teile fehlen
	for ( i = 0 ; i < len ; i += 7 ) {
		VectorMA( from, i, d, at );
		if ( UNREAL( CG_ViewEra() ) ) {
			Dots( at, NULL, 1, 5, 0, 0, 5, 500, 150, 90, 255 );
			continue;
		}
		Dots( at, NULL, 1, 6, 0, 0, 1.5f, 700, 190, 190, 200 );
		if ( CG_ViewEra() == ERA_Q2 ) {
			a = i * 0.1f;
			VectorMA( at, 3 * cos( a ), side, p );
			VectorMA( p, 3 * sin( a ), up, p );
			Dots( p, NULL, 1, 5, 0, 0, 1.5f, 900, 60, 110, 255 );
		}
	}
	return qtrue;
}

qboolean CG_EraBounce( int num ) {
	int	era = CG_ViewEra();

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	trap_S_StartSound( NULL, num, CHAN_AUTO, Snd( era == ERA_DUKE ? "duke/snd/bounce" : UNREAL( era ) ? va( "%s/snd/bladehit", dirs[era] ) : era == ERA_Q2 ? "q2/snd/weapons_grenlb1b" : "q1/snd/weapons_bounce" ) );
	return qtrue;
}
