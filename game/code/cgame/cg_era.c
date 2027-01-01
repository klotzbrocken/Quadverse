// Quadverse: alles, was der Client je Ära anders zeichnet oder abspielt.
// Quake 3 läuft über den Originalcode, hier stehen alle anderen.
#include "cg_local.h"

#define TIC				(1000 / 35.0f)
#define MAX_GENPICS		6500
#define MAX_FX			512
#define MAX_DOTS		3000
#define ARSENAL			WP_NUM_WEAPONS
#define FLAT( era )		( ( era ) == ERA_DOOM || BUILD( era ) )	// Figuren und Waffen sind Bilder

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
	float		grow;							// ein einzelnes Bild, das um so viel wächst und dabei verblasst, siehe Glow
} fx_t;

typedef struct {	// Strahl, der kurz stehen bleibt
	vec3_t		from, to;
	int			start, life;
	qhandle_t	shader;
	float		width;
	byte		rgb[3];
	qboolean	gun;	// beginnt vor der eigenen Waffe, auch wenn der Rückstoß die Sicht schiebt
} ray_t;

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
	int			deadTime, diedAt, teleport;	// diedAt: letzter Tod des Spielers. teleport: EF_TELEPORT_BIT der Leiche
	vec3_t		trail;
	int			trailTime;
	int			loop;		// laufende Schleife der Waffe, Stelle in fireLoops + 1
	int			bomb, bombTime;	// s.frame einer Bombe im letzten Bild, wann das war
	qboolean	small;		// war im letzten Bild geschrumpft
} entAnim_t;

typedef struct { int first, last; } range_t;

#define EXTRA	20		// wie „spiel“ in Importer.swift
#define SWAY	1
#define RELOAD	2

// Aussehen einer Waffe: Name, in der Hand, am Boden, Schussklang, in der Hand der Figur, Bilder in der Hand (Schuss, Ruhe) und der Figur
typedef struct {
	const char	*name, *view, *ground, *sound, *hold;
	range_t		fire, idle, attack;
	int			loop;		// so viele Bilder kreisen beim Dauerfeuer
	int			extra;		// was hinter dem Wegstecken folgt, je EXTRA Bilder: Ruhebewegung, Nachladen
} look_t;

static const look_t looks[ARMS_COUNT][ARSENAL] = {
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
		[WP_MACHINEGUN] = { "Minigun", "v_mini", "g_mini", "ut/snd/mini", "w_mini", { 0, 7 }, { 8, 8 }, { 0, 0 }, 8, .extra = SWAY },
		[WP_SHOTGUN] = { "Flak Cannon", "v_flak", "g_flak", "ut/snd/flak", "w_flak", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_PLASMAGUN] = { "Pulse Gun", "v_pulse", "g_pulse", "ut/snd/pulse", "w_pulse", { 0, 7 }, { 8, 8 }, { 0, 0 }, 8 },
		[WP_ROCKET_LAUNCHER] = { "Rocket Launcher", "v_eight", "g_eight", "ut/snd/eight", "w_eight", { 0, 7 }, { 8, 8 } },
		[WP_GRENADE_LAUNCHER] = { "GES Bio Rifle", "v_bio", "g_bio", "ut/snd/bio", "w_bio", { 0, 6 }, { 7, 7 } },
		[WP_RAILGUN] = { "Sniper Rifle", "v_sniper", "g_sniper", "ut/snd/sniper", "w_sniper", { 0, 5 }, { 6, 6 } },
		[WP_BFG] = { "Redeemer", "v_war", "g_war", "ut/snd/war", "w_war", { 0, 7 }, { 8, 8 }, .extra = SWAY },
		[WP_ERA_SHOTGUN] = { "Ripper", "v_ripper", "g_ripper", "ut/snd/ripper", "w_ripper", { 0, 3 }, { 4, 4 }, .extra = SWAY },
		[WP_ERA_SIDEARM] = { "Enforcer", "v_enforcer", "g_enforcer", "ut/snd/enforcer", "w_enforcer", { 0, 3 }, { 4, 4 }, .extra = SWAY },
		[WP_ERA_EXTRA] = { "Shock Rifle", "v_shock", "g_shock", "ut/snd/shock", "w_shock", { 0, 6 }, { 7, 7 }, .extra = SWAY },
		[WP_ERA_FOUR] = { "Chainsaw", "v_four", "g_four", "ut/snd/four", "w_four", { 0, 5 }, { 16, 16 }, { 0, 0 }, 6, .extra = SWAY },	// dahinter bis 15 der Hieb des zweiten Feuers, siehe U4Frame
		[WP_ERA_FIVE] = { "Double Enforcers", "v_enforcer", "g_five", "ut/snd/enforcer", "w_five", { 0, 3 }, { 4, 4 }, .extra = SWAY },	// links v_five, siehe LeftGun
	},	{	// Duke Nukem 3D: Bilder der Waffe siehe DukeWeapon
		[WP_GAUNTLET] = { "Mighty Foot", NULL, NULL, "duke/snd/kickhit" },
		[WP_MACHINEGUN] = { "Chaingun Cannon", NULL, "s22", "duke/snd/chaingun" },
		[WP_SHOTGUN] = { "Shotgun", NULL, "s28", "duke/snd/shotgun" },
		[WP_PLASMAGUN] = { "Freezethrower", NULL, "s24", "duke/snd/freeze" },
		[WP_ROCKET_LAUNCHER] = { "RPG", NULL, "s23", "duke/snd/rpg" },
		[WP_GRENADE_LAUNCHER] = { "Pipe Bombs", NULL, "s26" },
		[WP_BFG] = { "Devastator", NULL, "s29", "duke/snd/rpg" },
		[WP_ERA_SIDEARM] = { "Pistol", NULL, "s21", "duke/snd/pistol" },
		[WP_ERA_EXTRA] = { "Laser Tripbomb", NULL, "s27", "duke/snd/trip" },
		[WP_ERA_FOUR] = { "Shrinker", NULL, "s25", "duke/snd/shrinker" },
		[WP_ERA_FIVE] = { "Expander", NULL, "s32", "duke/snd/expander" },
	},
	{	// Unreal Tournament 2004: gleiche Namen wie oben, Bilder 20 je Sekunde (Importer.ut2004): Schuss, Ruhe, 5 Ziehen, 5 Wegstecken
		[WP_GAUNTLET] = { "Shield Gun", "v_hammer", NULL, "u4/snd/hammer", "w_hammer", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "Minigun", "v_mini", "g_mini", "u4/snd/mini", "w_mini", { 0, 9 }, { 10, 10 }, { 0, 0 }, 10, .extra = SWAY },
		[WP_SHOTGUN] = { "Flak Cannon", "v_flak", "g_flak", "u4/snd/flak", "w_flak", { 0, 16 }, { 17, 17 }, .extra = SWAY },
		[WP_PLASMAGUN] = { "Link Gun", "v_pulse", "g_pulse", "u4/snd/pulse", "w_pulse", { 0, 7 }, { 8, 8 }, .extra = SWAY },
		[WP_ROCKET_LAUNCHER] = { "Rocket Launcher", "v_eight", "g_eight", "u4/snd/eight", "w_eight", { 0, 12 }, { 13, 13 }, .extra = SWAY },
		[WP_GRENADE_LAUNCHER] = { "Bio-Rifle", "v_bio", "g_bio", "u4/snd/bio", "w_bio", { 0, 6 }, { 7, 7 }, .extra = SWAY },
		[WP_RAILGUN] = { "Lightning Gun", "v_sniper", "g_sniper", "u4/snd/sniper", "w_sniper", { 0, 39 }, { 40, 40 }, .extra = SWAY },
		[WP_BFG] = { "Redeemer", "v_war", "g_war", "u4/snd/war", "w_war", { 0, 10 }, { 11, 11 }, .extra = SWAY },
		[WP_ERA_SIDEARM] = { "Assault Rifle", "v_enforcer", "g_enforcer", "u4/snd/enforcer", "w_enforcer", { 0, 8 }, { 9, 9 }, .extra = SWAY },
		[WP_ERA_EXTRA] = { "Shock Rifle", "v_shock", "g_shock", "u4/snd/shock", "w_shock", { 0, 8 }, { 9, 9 }, .extra = SWAY },
		[WP_ERA_SHOTGUN] = { "Sniper Rifle", "v_ripper", "g_ripper", "u4/snd/ripper", "w_ripper", { 0, 13 }, { 14, 14 }, .extra = SWAY },
		[WP_ERA_FOUR] = { "Dual Assault Rifles", "v_enforcer", "g_four", "u4/snd/enforcer", "w_four", { 0, 8 }, { 9, 9 }, .extra = SWAY },	// links v_four
	},
	{	// Turok 2: Namen und Bilder wie bei UT2004 (Importer.turok)
		[WP_GAUNTLET] = { "War Blade", "v_hammer", NULL, "tk/snd/hammer", NULL, { 0, 17 }, { 18, 18 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "Mag 60", "v_mini", "g_mini", "tk/snd/mini", "w_mini", { 0, 3 }, { 4, 4 }, { 0, 0 }, 4, .extra = SWAY },
		[WP_SHOTGUN] = { "Shotgun", "v_flak", "g_flak", "tk/snd/flak", "w_flak", { 0, 16 }, { 17, 17 }, .extra = SWAY },
		[WP_PLASMAGUN] = { "Firestorm Cannon", "v_pulse", "g_pulse", "tk/snd/pulse", "w_pulse", { 0, 7 }, { 8, 8 }, { 0, 0 }, 8, .extra = SWAY },
		[WP_ERA_SIDEARM] = { "Plasma Rifle", "v_enforcer", "g_enforcer", "tk/snd/enforcer", "w_enforcer", { 0, 11 }, { 12, 12 }, .extra = SWAY },
		[WP_ROCKET_LAUNCHER] = { "Scorpion Launcher", "v_eight", "g_eight", "tk/snd/eight", "w_eight", { 0, 13 }, { 14, 14 }, .extra = SWAY },
		[WP_GRENADE_LAUNCHER] = { "Grenade Launcher", "v_bio", "g_bio", "tk/snd/bio", "w_bio", { 0, 13 }, { 14, 14 }, .extra = SWAY },
		[WP_RAILGUN] = { "Cerebral Bore", "v_sniper", "g_sniper", "tk/snd/sniper", "w_sniper", { 0, 16 }, { 17, 17 }, .extra = SWAY },
		[WP_BFG] = { "Nuke", "v_war", "g_war", "tk/snd/war", "w_war", { 0, 20 }, { 21, 21 }, .extra = SWAY },
		[WP_ERA_EXTRA] = { "Razor Wind", "v_shock", "g_shock", "tk/snd/shock", "w_shock", { 0, 8 }, { 9, 9 } },
		[WP_ERA_SHOTGUN] = { "PFM Layer", "v_ripper", "g_ripper", "tk/snd/ripper", "w_ripper", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_LIGHTNING] = { "Flamethrower", "v_sun", "g_sun", "tk/snd/sun", "w_sun", { 0, 3 }, { 4, 4 }, { 0, 0 }, 4, .extra = SWAY },
		[WP_ERA_FOUR] = { "Shredder", "v_four", "g_four", "tk/snd/four", "w_four", { 0, 19 }, { 20, 20 }, .extra = SWAY },
	},
	{	// Hexen II: Bilder wie bei UT2004 (Importer.hexen), dahinter die Bewegung in der Ruhe. Sie steht hier, wo sonst die der Figur steht: Die Figuren tragen ihre Waffe im Modell
		[WP_GAUNTLET] = { "Gauntlets", "v_hammer", NULL, "h2/snd/hammer", NULL, { 0, 12 }, { 13, 13 } },
		[WP_MACHINEGUN] = { "Purifier", "v_mini", "g_mini", "h2/snd/mini", NULL, { 0, 11 }, { 12, 12 }, { 0, 0 }, 12 },
		[WP_SHOTGUN] = { "Bone Shards", "v_flak", "g_flak", "h2/snd/flak", NULL, { 0, 11 }, { 12, 12 }, { 23, 44 } },
		[WP_PLASMAGUN] = { "Magic Missile", "v_pulse", "g_pulse", "h2/snd/pulse", NULL, { 0, 7 }, { 8, 8 }, { 19, 40 }, 8 },
		[WP_ROCKET_LAUNCHER] = { "Meteor Staff", "v_eight", "g_eight", "h2/snd/eight", NULL, { 0, 8 }, { 9, 9 } },
		[WP_GRENADE_LAUNCHER] = { "Grenades", "v_bio", "g_bio", "h2/snd/bio", NULL, { 0, 11 }, { 12, 12 } },
		[WP_LIGHTNING] = { "Lightbringer", "v_sun", "g_sun", "h2/snd/sun", NULL, { 0, 9 }, { 10, 10 }, { 21, 51 }, 10 },
		[WP_RAILGUN] = { "Set Staff", "v_sniper", "g_sniper", "h2/snd/sniper", NULL, { 0, 14 }, { 15, 15 } },
		[WP_BFG] = { "Raven Staff", "v_war", "g_war", "h2/snd/war", NULL, { 0, 3 }, { 4, 4 } },
		[WP_ERA_SHOTGUN] = { "Crossbow", "v_ripper", "g_ripper", "h2/snd/ripper", NULL, { 0, 17 }, { 18, 18 } },
		[WP_ERA_SIDEARM] = { "Ice Mace", "v_enforcer", "g_enforcer", "h2/snd/enforcer", NULL, { 0, 14 }, { 15, 15 }, { 26, 41 }, 15 },
		[WP_ERA_EXTRA] = { "Axe", "v_shock", "g_shock", "h2/snd/shock", NULL, { 0, 18 }, { 19, 19 } },
		[WP_ERA_FOUR] = { "Vorpal Sword", "v_four", "g_four", "h2/snd/four", NULL, { 0, 12 }, { 13, 13 } },
		[WP_ERA_FIVE] = { "Warhammer", "v_five", NULL, "h2/snd/five", NULL, { 0, 11 }, { 12, 12 } },
	},
	{	// Enemy Territory: Namen und Bilder wie bei UT2004 (Importer.enemyTerritory). Die zweite Figur trägt andere Waffen, siehe WeaponName
		[WP_GAUNTLET] = { "Knife", "v_hammer", NULL, "et/snd/hammer", "w_hammer", { 0, 4 }, { 5, 5 } },
		[WP_MACHINEGUN] = { "Thompson", "v_mini", "g_mini", "et/snd/mini", "w_mini", { 0, 2 }, { 3, 3 }, .extra = RELOAD },
		[WP_SHOTGUN] = { "Garand", "v_flak", "g_flak", "et/snd/flak", "w_flak", { 0, 9 }, { 10, 10 }, .extra = RELOAD },
		[WP_PLASMAGUN] = { "FG42", "v_pulse", "g_pulse", "et/snd/pulse", "w_pulse", { 0, 4 }, { 5, 5 }, .extra = RELOAD },
		[WP_ROCKET_LAUNCHER] = { "Panzerfaust", "v_eight", "g_eight", "et/snd/eight", "w_eight", { 0, 35 }, { 36, 36 } },
		[WP_GRENADE_LAUNCHER] = { "Grenade", "v_bio", "g_bio", "et/snd/bio", "w_bio", { 0, 3 }, { 4, 4 } },
		[WP_LIGHTNING] = { "Flamethrower", "v_sun", "g_sun", "et/snd/sun", "w_sun", { 0, 0 }, { 1, 1 } },
		[WP_RAILGUN] = { "Scoped Garand", "v_sniper", "g_sniper", "et/snd/sniper", "w_sniper", { 0, 9 }, { 10, 10 }, .extra = RELOAD },
		[WP_BFG] = { "Mortar", "v_war", "g_war", "et/snd/war", "w_war", { 0, 16 }, { 17, 17 } },
		[WP_ERA_SHOTGUN] = { "Rifle Grenade", "v_ripper", "g_ripper", "et/snd/ripper", "w_ripper", { 0, 9 }, { 10, 10 } },
		[WP_ERA_SIDEARM] = { ".45ACP 1911", "v_enforcer", "g_enforcer", "et/snd/enforcer", "w_enforcer", { 0, 5 }, { 6, 6 }, .extra = RELOAD },
		[WP_ERA_EXTRA] = { "Mobile MG42", "v_shock", "g_shock", "et/snd/shock", "w_shock", { 0, 7 }, { 8, 8 }, { 0, 0 }, 8, .extra = RELOAD },
	},
	{	// Elite Force II: Namen und Bilder wie bei UT2004 (Importer.eliteForce)
		[WP_GAUNTLET] = { "Bat'leth", "v_hammer", NULL, "ef/snd/hammer", "w_hammer", { 0, 12 }, { 13, 13 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "Enhanced Compression Rifle", "v_mini", "g_mini", "ef/snd/mini", "w_mini", { 0, 8 }, { 9, 9 }, { 0, 0 }, 9, .extra = SWAY | RELOAD },
		[WP_SHOTGUN] = { "Assault Rifle", "v_flak", "g_flak", "ef/snd/flak", "w_flak", { 0, 15 }, { 16, 16 }, .extra = SWAY | RELOAD },
		[WP_PLASMAGUN] = { "Compression Rifle", "v_pulse", "g_pulse", "ef/snd/pulse", "w_pulse", { 0, 7 }, { 8, 8 }, .extra = SWAY | RELOAD },
		[WP_ROCKET_LAUNCHER] = { "Quantum Burst", "v_eight", "g_eight", "ef/snd/eight", "w_eight", { 0, 29 }, { 30, 30 }, .extra = SWAY | RELOAD },
		[WP_GRENADE_LAUNCHER] = { "Grenade Launcher", "v_bio", "g_bio", "ef/snd/bio", "w_bio", { 0, 20 }, { 21, 21 }, .extra = SWAY | RELOAD },
		[WP_LIGHTNING] = { "Phaser", "v_sun", "g_sun", "ef/snd/sun", "w_sun", { 0, 1 }, { 2, 2 }, { 0, 0 }, 2, .extra = SWAY },
		[WP_RAILGUN] = { "Sniper Rifle", "v_sniper", "g_sniper", "ef/snd/sniper", "w_sniper", { 0, 14 }, { 15, 15 }, .extra = SWAY },
		[WP_BFG] = { "Radiation Disruptor", "v_war", "g_war", "ef/snd/waralt", "w_war", { 0, 10 }, { 11, 11 }, .extra = SWAY },
		[WP_ERA_SHOTGUN] = { "Arc Launcher", "v_ripper", "g_ripper", "ef/snd/ripper", "w_ripper", { 0, 13 }, { 14, 14 }, .extra = SWAY | RELOAD },
		[WP_ERA_SIDEARM] = { "Tetryon Gatling Gun", "v_enforcer", "g_enforcer", "ef/snd/enforcer", "w_enforcer", { 0, 16 }, { 17, 17 }, { 0, 0 }, 17, .extra = SWAY | RELOAD },
		[WP_ERA_EXTRA] = { "I-Mod", "v_shock", "g_shock", "ef/snd/shock", "w_shock", { 0, 10 }, { 11, 11 }, .extra = SWAY | RELOAD },
		[WP_ERA_FOUR] = { "Romulan Disruptor", "v_four", "g_four", "ef/snd/four", "w_four", { 0, 4 }, { 5, 5 }, .extra = SWAY },
		[WP_ERA_FIVE] = { "Drull Staff", "v_five", "g_five", "ef/snd/five", "w_five", { 0, 18 }, { 19, 19 }, .extra = SWAY | RELOAD },
	},
	{	// Blood: Bilder der Waffe siehe BloodWeapon
		[WP_GAUNTLET] = { "Pitchfork", NULL, NULL, "bl/snd/fork" },
		[WP_MACHINEGUN] = { "Tommy Gun", NULL, "s558", "bl/snd/tommy" },
		[WP_SHOTGUN] = { "Sawed-off Shotgun", NULL, "s559", "bl/snd/shotgun" },
		[WP_PLASMAGUN] = { "Tesla Cannon", NULL, "s539", "bl/snd/tesla" },
		[WP_ROCKET_LAUNCHER] = { "Napalm Launcher", NULL, "s526", "bl/snd/napalm" },
		[WP_GRENADE_LAUNCHER] = { "Dynamite", NULL, "s589", "bl/snd/toss" },
		[WP_LIGHTNING] = { "Aerosol Can", NULL, "s618", "bl/snd/spray" },
		[WP_RAILGUN] = { "Voodoo Doll", NULL, "s525", "bl/snd/voodoo" },
		[WP_BFG] = { "Life Leech", NULL, "s800", "bl/snd/leech" },
		[WP_ERA_SIDEARM] = { "Flare Pistol", NULL, "s524", "bl/snd/flare" },
		[WP_ERA_FOUR] = { "Proximity TNT", NULL, "s811", "bl/snd/toss" },
		[WP_ERA_FIVE] = { "Remote TNT", NULL, "s810", "bl/snd/toss" },
	},
	{	// Half-Life: Namen und Bilder wie bei UT2004 (Importer.halfLife)
		[WP_GAUNTLET] = { "Crowbar", "v_hammer", NULL, "hl/snd/hammer", "w_hammer", { 0, 7 }, { 8, 8 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "MP5", "v_mini", "g_mini", "hl/snd/mini", "w_mini", { 0, 7 }, { 8, 8 }, .extra = SWAY | RELOAD },
		[WP_SHOTGUN] = { "Shotgun", "v_flak", "g_flak", "hl/snd/flak", "w_flak", { 0, 17 }, { 18, 18 }, .extra = SWAY | RELOAD },
		[WP_PLASMAGUN] = { "Hivehand", "v_pulse", "g_pulse", "hl/snd/pulse", "w_pulse", { 0, 7 }, { 8, 8 }, .extra = SWAY },
		[WP_ROCKET_LAUNCHER] = { "RPG", "v_eight", "g_eight", "hl/snd/eight", "w_eight", { 0, 15 }, { 16, 16 }, .extra = SWAY | RELOAD },
		[WP_GRENADE_LAUNCHER] = { "Hand Grenade", "v_bio", "g_bio", "hl/snd/bio", "w_bio", { 0, 15 }, { 16, 16 }, .extra = SWAY },
		[WP_LIGHTNING] = { "Gluon Gun", "v_sun", "g_sun", "hl/snd/sun", "w_sun", { 0, 9 }, { 10, 10 }, { 0, 0 }, 10, .extra = SWAY },
		[WP_RAILGUN] = { "Crossbow", "v_sniper", "g_sniper", "hl/snd/sniper", "w_sniper", { 0, 17 }, { 18, 18 }, .extra = SWAY | RELOAD },
		[WP_BFG] = { "Tau Cannon", "v_war", "g_war", "hl/snd/war", "w_war", { 0, 17 }, { 18, 18 }, .extra = SWAY },
		[WP_ERA_SIDEARM] = { "9mm Pistol", "v_enforcer", "g_enforcer", "hl/snd/enforcer", "w_enforcer", { 0, 9 }, { 10, 10 }, .extra = SWAY | RELOAD },
		[WP_ERA_EXTRA] = { ".357 Magnum", "v_shock", "g_shock", "hl/snd/shock", "w_shock", { 0, 15 }, { 16, 16 }, .extra = SWAY | RELOAD },
		[WP_ERA_SHOTGUN] = { "Snarks", "v_ripper", "g_ripper", "hl/snd/ripper", "w_ripper", { 0, 10 }, { 11, 11 }, .extra = SWAY },
		[WP_ERA_FOUR] = { "Satchel Charge", "v_four", "g_four", "hl/snd/four", "w_four", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_ERA_FIVE] = { "Tripmine", "v_five", "g_five", "hl/snd/five", "w_five", { 0, 6 }, { 7, 7 }, .extra = SWAY },
	},
	{	// Unreal: Namen und Bilder wie bei UT2004 (Importer.unreal98)
		[WP_GAUNTLET] = { "Dispersion Pistol", "v_hammer", NULL, "u1/snd/hammer", "w_hammer", { 0, 5 }, { 6, 6 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "Minigun", "v_mini", "g_mini", "u1/snd/mini", "w_mini", { 0, 9 }, { 10, 10 }, { 0, 0 }, 10 },
		[WP_SHOTGUN] = { "Flak Cannon", "v_flak", "g_flak", "u1/snd/flak", "w_flak", { 0, 16 }, { 17, 17 }, .extra = SWAY },
		[WP_PLASMAGUN] = { "Stinger", "v_pulse", "g_pulse", "u1/snd/pulse", "w_pulse", { 0, 3 }, { 4, 4 } },
		[WP_ROCKET_LAUNCHER] = { "Eightball Gun", "v_eight", "g_eight", "u1/snd/eight", "w_eight", { 0, 15 }, { 16, 16 }, .extra = SWAY },
		[WP_GRENADE_LAUNCHER] = { "GES BioRifle", "v_bio", "g_bio", "u1/snd/bio", "w_bio", { 0, 7 }, { 8, 8 } },
		[WP_RAILGUN] = { "Rifle", "v_sniper", "g_sniper", "u1/snd/sniper", "w_sniper", { 0, 9 }, { 10, 10 } },
		[WP_ERA_SHOTGUN] = { "Razorjack", "v_ripper", "g_ripper", "u1/snd/ripper", "w_ripper", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_ERA_SIDEARM] = { "AutoMag", "v_enforcer", "g_enforcer", "u1/snd/enforcer", "w_enforcer", { 0, 5 }, { 6, 6 }, .extra = SWAY },
		[WP_ERA_EXTRA] = { "ASMD", "v_shock", "g_shock", "u1/snd/shock", "w_shock", { 0, 8 }, { 9, 9 }, .extra = SWAY },
	},
	{	// Blood II: Namen und Bilder wie bei UT2004 (Importer.blood2)
		[WP_GAUNTLET] = { "Chosen Knife", "v_hammer", NULL, "b2/snd/hammer", "w_hammer", { 0, 10 }, { 11, 11 } },
		[WP_MACHINEGUN] = { "M16 Assault Rifle", "v_mini", "g_mini", "b2/snd/mini", "w_mini", { 0, 3 }, { 4, 4 } },
		[WP_SHOTGUN] = { "Sawed-off Shotgun", "v_flak", "g_flak", "b2/snd/flak", "w_flak", { 0, 7 }, { 8, 8 } },
		[WP_PLASMAGUN] = { "Tesla Cannon", "v_pulse", "g_pulse", "b2/snd/pulse", "w_pulse", { 0, 3 }, { 4, 4 } },
		[WP_ROCKET_LAUNCHER] = { "Napalm Cannon", "v_eight", "g_eight", "b2/snd/eight", "w_eight", { 0, 14 }, { 15, 15 } },
		[WP_GRENADE_LAUNCHER] = { "50mm Howitzer", "v_bio", "g_bio", "b2/snd/bio", "w_bio", { 0, 19 }, { 20, 20 } },
		[WP_LIGHTNING] = { "Bug Spray", "v_sun", "g_sun", "b2/snd/sun", "w_sun", { 0, 5 }, { 6, 6 }, { 0, 0 }, 6 },
		[WP_RAILGUN] = { "BMG Sniper Rifle", "v_sniper", "g_sniper", "b2/snd/sniper", "w_sniper", { 0, 19 }, { 20, 20 }, .extra = SWAY },
		[WP_BFG] = { "Singularity Cannon", "v_war", "g_war", "b2/snd/war", "w_war", { 0, 9 }, { 10, 10 } },
		[WP_ERA_SHOTGUN] = { "Flare Gun", "v_ripper", "g_ripper", "b2/snd/ripper", "w_ripper", { 0, 7 }, { 8, 8 } },
		[WP_ERA_SIDEARM] = { "Beretta 92F", "v_enforcer", "g_enforcer", "b2/snd/enforcer", "w_enforcer", { 0, 3 }, { 4, 4 } },
		[WP_ERA_EXTRA] = { "Cabalco Death-Ray", "v_shock", "g_shock", "b2/snd/shock", "w_shock", { 0, 5 }, { 6, 6 } },
		[WP_ERA_FOUR] = { "Proximity Bomb", "v_four", "g_four", "b2/snd/four", "w_four", { 0, 9 }, { 10, 10 } },
		[WP_ERA_FIVE] = { "Remote Bomb", "v_five", "g_five", "b2/snd/five", "w_five", { 0, 9 }, { 10, 10 } },
	},
	{	// Aliens versus Predator, der Predator (Importer.avp)
		[WP_GAUNTLET] = { "Wrist Blades", "v_hammer", NULL, "av/snd/hammer", "w_hammer", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "Plasma Pistol", "v_mini", "g_mini", "av/snd/mini", "w_mini", { 0, 4 }, { 5, 5 }, .extra = SWAY },
		[WP_SHOTGUN] = { "Speargun", "v_flak", "g_flak", "av/snd/flak", "w_flak", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_PLASMAGUN] = { "Plasma Caster", "v_pulse", "g_pulse", "av/snd/pulse", "w_pulse", { 0, 3 }, { 4, 4 }, .extra = SWAY },
		[WP_ROCKET_LAUNCHER] = { "Smart Disc", "v_eight", "g_eight", "av/snd/eight", "w_eight", { 0, 15 }, { 16, 16 }, .extra = SWAY },
		[WP_ERA_FIVE] = { "Combistick", "v_five", "g_five", "av/snd/five", "w_five", { 0, 9 }, { 10, 10 }, .extra = SWAY },
	},
	{	// SiN (Importer.sinSpiel)
		[WP_GAUNTLET] = { "Fists", "v_hammer", NULL, "si/snd/hammer", "w_hammer", { 0, 5 }, { 6, 6 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "Assault Rifle", "v_mini", "g_mini", "si/snd/mini", "w_mini", { 0, 3 }, { 4, 4 }, .extra = SWAY },
		[WP_SHOTGUN] = { "Shotgun", "v_flak", "g_flak", "si/snd/flak", "w_flak", { 0, 19 }, { 20, 20 }, .extra = SWAY },
		[WP_PLASMAGUN] = { "Pulse Rifle", "v_pulse", "g_pulse", "si/snd/pulse", "w_pulse", { 0, 5 }, { 6, 6 }, .extra = SWAY },
		[WP_ROCKET_LAUNCHER] = { "Rocket Launcher", "v_eight", "g_eight", "si/snd/eight", "w_eight", { 0, 11 }, { 12, 12 }, .extra = SWAY },
		[WP_GRENADE_LAUNCHER] = { "HV Grenades", "v_bio", "g_bio", "si/snd/bio", "w_bio", { 0, 11 }, { 12, 12 }, .extra = SWAY },
		[WP_RAILGUN] = { "Sniper Rifle", "v_sniper", "g_sniper", "si/snd/sniper", "w_sniper", { 0, 5 }, { 6, 6 }, .extra = SWAY },
		[WP_BFG] = { "Quantum Destabilizer", "v_war", "g_war", "si/snd/war", "w_war", { 0, 19 }, { 20, 20 }, .extra = SWAY },
		[WP_ERA_SHOTGUN] = { "Speargun", "v_ripper", "g_ripper", "si/snd/ripper", "w_ripper", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_ERA_SIDEARM] = { "Magnum", "v_enforcer", "g_enforcer", "si/snd/enforcer", "w_enforcer", { 0, 5 }, { 6, 6 }, .extra = SWAY },
		[WP_ERA_EXTRA] = { "HV Gun", "v_shock", "g_shock", "si/snd/shock", "w_shock", { 0, 5 }, { 6, 6 }, .extra = SWAY },
		[WP_ERA_FOUR] = { "Spider Mine", "v_four", "g_four", "si/snd/four", "w_four", { 0, 9 }, { 10, 10 }, .extra = SWAY },
	},
	{	// Deus Ex (DeusEx.swift)
		[WP_GAUNTLET] = { "Dragon's Tooth", "v_hammer", NULL, "dx/snd/hammer", "w_hammer", { 0, 9 }, { 10, 10 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "Assault Rifle", "v_mini", "g_mini", "dx/snd/mini", "w_mini", { 0, 7 }, { 8, 8 }, .extra = SWAY | RELOAD },
		[WP_SHOTGUN] = { "Sawed-off Shotgun", "v_flak", "g_flak", "dx/snd/flak", "w_flak", { 0, 19 }, { 20, 20 }, .extra = SWAY | RELOAD },
		[WP_PLASMAGUN] = { "Plasma Rifle", "v_pulse", "g_pulse", "dx/snd/pulse", "w_pulse", { 0, 7 }, { 8, 8 }, .extra = SWAY | RELOAD },
		[WP_ROCKET_LAUNCHER] = { "GEP Gun", "v_eight", "g_eight", "dx/snd/eight", "w_eight", { 0, 7 }, { 8, 8 }, .extra = SWAY | RELOAD },
		[WP_GRENADE_LAUNCHER] = { "20mm HE Launcher", "v_bio", "g_bio", "dx/snd/bio", "w_bio", { 0, 7 }, { 8, 8 }, .extra = SWAY | RELOAD },
		[WP_LIGHTNING] = { "Flamethrower", "v_sun", "g_sun", "dx/snd/sun", "w_sun", { 0, 7 }, { 8, 8 }, { 0, 0 }, 8, .extra = SWAY | RELOAD },
		[WP_RAILGUN] = { "Sniper Rifle", "v_sniper", "g_sniper", "dx/snd/sniper", "w_sniper", { 0, 7 }, { 8, 8 }, .extra = SWAY | RELOAD },
		[WP_BFG] = { "LAW", "v_war", "g_war", "dx/snd/war", "w_war", { 0, 13 }, { 14, 14 }, .extra = SWAY },
		[WP_ERA_SHOTGUN] = { "Assault Shotgun", "v_ripper", "g_ripper", "dx/snd/ripper", "w_ripper", { 0, 7 }, { 8, 8 }, .extra = SWAY | RELOAD },
		[WP_ERA_SIDEARM] = { "Pistol", "v_enforcer", "g_enforcer", "dx/snd/enforcer", "w_enforcer", { 0, 4 }, { 5, 5 }, .extra = SWAY | RELOAD },
		[WP_ERA_EXTRA] = { "Mini-Crossbow", "v_shock", "g_shock", "dx/snd/shock", "w_shock", { 0, 15 }, { 16, 16 }, .extra = SWAY | RELOAD },
		[WP_ERA_FOUR] = { "LAM", "v_four", "g_four", "dx/snd/four", "w_four", { 0, 9 }, { 10, 10 }, .extra = SWAY },
	},
	{	// der Marine, dieselben Dateinamen mit m
		[WP_GAUNTLET] = { "Cudgel", "v_mhammer", NULL, "av/snd/mhammer", "w_mhammer", { 0, 11 }, { 12, 12 }, .extra = SWAY },
		[WP_MACHINEGUN] = { "Pulse Rifle", "v_mmini", "g_mmini", "av/snd/mmini", "w_mmini", { 0, 3 }, { 4, 4 }, .extra = SWAY },
		[WP_SHOTGUN] = { "Pistol", "v_mflak", "g_mflak", "av/snd/mflak", "w_mflak", { 0, 14 }, { 15, 15 }, .extra = SWAY },
		[WP_PLASMAGUN] = { "Smartgun", "v_mpulse", "g_mpulse", "av/snd/mpulse", "w_mpulse", { 0, 3 }, { 4, 4 }, .extra = SWAY },
		[WP_ROCKET_LAUNCHER] = { "SADAR", "v_meight", "g_meight", "av/snd/meight", "w_meight", { 0, 15 }, { 16, 16 }, .extra = SWAY },
		[WP_GRENADE_LAUNCHER] = { "Grenade Launcher", "v_mbio", "g_mbio", "av/snd/mbio", "w_mbio", { 0, 19 }, { 20, 20 }, .extra = SWAY },
		[WP_LIGHTNING] = { "Flamethrower", "v_msun", "g_msun", "av/snd/msun", "w_msun", { 0, 3 }, { 4, 4 }, .extra = SWAY },
		[WP_BFG] = { "Skeeter", "v_mwar", "g_mwar", "av/snd/mwar", "w_mwar", { 0, 19 }, { 20, 20 }, .extra = SWAY },
		[WP_ERA_SIDEARM] = { "Two Pistols", "v_menforcer", "g_menforcer", "av/snd/mflak", "w_menforcer", { 0, 11 }, { 12, 12 }, .extra = SWAY },
		[WP_ERA_EXTRA] = { "Minigun", "v_mshock", "g_mshock", "av/snd/mshock", "w_mshock", { 0, 5 }, { 6, 6 }, .loop = 6, .extra = SWAY },
	},
};

static genPic_t		pics[MAX_GENPICS];
static int			numPics;
static const genPic_t *glyphs[ERA_COUNT][128];	// Schrift jeder Ära, Bilder „f65“ für A
static fx_t			fx[MAX_FX];
static dot_t		dots[MAX_DOTS];
static ray_t		rays[256];
static int			nextFx, nextDot, nextRay;
int					cg_eraLook;					// EF_LOOK des Geschosses, das gerade einschlägt
qboolean			cg_eraMarine;				// Aliens versus Predator: Das Geschoss, das gerade einschlägt, ist eines des Marines
qboolean			cg_eraBeamHit;				// der Einschlag stammt von einem Strahl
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
	{ 0.80f, 0.24f, 0.18f, 1 }, { 0.62f, 0.44f, 0.16f, 1 }, { 0.26f, 0.56f, 0.20f, 1 }, { 0.20f, 0.44f, 0.78f, 1 }, { 0.52f, 0.30f, 0.74f, 1 }, { 0.76f, 0.58f, 0.08f, 1 }, { 0.12f, 0.56f, 0.56f, 1 }, { 0.76f, 0.30f, 0.50f, 1 }, { 0.44f, 0.52f, 0.64f, 1 }, { 0.52f, 0.52f, 0.28f, 1 }, { 0.78f, 0.40f, 0.12f, 1 }, { 0.50f, 0.05f, 0.16f, 1 }, { 0.95f, 0.60f, 0.16f, 1 }, { 0.16f, 0.60f, 0.36f, 1 }, { 0.68f, 0.16f, 0.08f, 1 }, { 0.40f, 0.66f, 0.14f, 1 }, { 0.30f, 0.34f, 0.86f, 1 }, { 0.62f, 0.54f, 0.34f, 1 } };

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
	case WP_PLASMAGUN:
	case WP_ERA_FOUR:			// ihre Geschosse, wo es keine eigenen Bilder gibt
	case WP_ERA_FIVE:			return 3;
	case WP_ROCKET_LAUNCHER:	return 4;
	case WP_GRENADE_LAUNCHER:	return 5;
	case WP_BFG:				return 6;
	case WP_LIGHTNING:			return 7;
	case WP_RAILGUN:			return 8;
	}
	return 1;
}

// Blitzt es an der Mündung? Nicht im Nahkampf und beim Werfen
static qboolean Flashes( int weapon, int era ) {
	int	cost;

	return Slot( weapon ) && !BG_EraBomb( weapon, era ) && BG_EraPool( weapon, era, &cost ) != WP_GAUNTLET
		&& !( era == ERA_DX && ( weapon == WP_PLASMAGUN || weapon == WP_ROCKET_LAUNCHER || weapon == WP_BFG || weapon == WP_ERA_EXTRA ) );	// im Original ohne Mündungsfeuer
}

// Der Purifier aus Hexen II hat zwei Läufe, die abwechselnd feuern: gezählt werden die eigenen Schüsse
static int	shots, shotTime[8];
static int	shotKind;	// eventParm des letzten eigenen Schusses, siehe BG_EraAlt

// War der Schuss, der auf dem Server um diese Zeit fiel, einer aus dem linken Lauf?
static qboolean LeftBarrel( int time ) {
	int	i, best = shots;

	for ( i = shots ; i > shots - 8 && i > 0 ; i-- ) {
		if ( abs( shotTime[i & 7] - time ) < abs( shotTime[best & 7] - time ) ) {
			best = i;
		}
	}
	return best & 1;
}

// So weit rechts von der Blickachse sitzt die Mündung. Hexen II: gemessen an den Modellen, die meisten Stäbe stehen in der Mitte
static float MuzzleSide( int era, int weapon, qboolean left ) {
	static const float	hexen[WP_NUM_WEAPONS] = { [WP_MACHINEGUN] = 8, [WP_ROCKET_LAUNCHER] = 5, [WP_GRENADE_LAUNCHER] = 14, [WP_ERA_EXTRA] = 17 };

	if ( era == ERA_HEXEN ) {
		return weapon == WP_MACHINEGUN && left ? -hexen[weapon] : hexen[weapon];
	}
	return FLAT( era ) ? 0 : era != ERA_Q1 ? 8 : Slot( weapon ) != 1 ? 0 : left ? -4 : 4;
}

static sfxHandle_t Snd( const char *name ) {
	return trap_S_RegisterSound( va( "gen/%s.wav", name ), qfalse );
}

static const char	*dirs[ERA_COUNT] = { "d", "q1", "q2", "q3", "ut", "duke", "u4", "tk", "h2", "et", "ef", "bl", "hl", "u1", "b2", "av", "si", "dx" };

static qhandle_t Model( int era, const char *name ) {
	return trap_R_RegisterModel( va( "gen/%s/%s.md3", dirs[era], name ) );
}

// Zweite und dritte Figur einer Ära: eigene Dateien mit angehängter 2 oder 3, sonst alles gleich. Wer sie nicht hat, sieht die erste
static int Figure( const entityState_t *es ) {
	int	fig = es->clientNum >= 0 && es->clientNum < MAX_CLIENTS ? cgs.clientinfo[es->clientNum].figure : 0;

	// Aliens versus Predator: Die Waffen entscheiden, sie kommen mit dem Respawn oder durch Chaos Swap
	return IS_MARINE( es->generic1 ) ? 1 : es->generic1 == ERA_AVP && fig == 1 ? 0 : fig;
}

// Zeile in looks für die Waffen einer Figur, wie sie in dieser Ära aussehen
static int Arms( int era, const entityState_t *es ) {
	return era == ERA_AVP && Figure( es ) == 1 ? ERA_COUNT : era;
}

// Dasselbe für den Betrachter
static int ViewArms( void ) {
	return cg.snap ? BG_EraArms( cg.snap->ps.generic1 ) : ERA_Q3;
}

static qboolean Second( const entityState_t *es ) {
	return Figure( es ) == 1;
}

// Rot oder Blau, außerhalb von Teamspielen TEAM_FREE
static team_t TeamOf( int num ) {
	return cgs.gametype >= GT_TEAM && num >= 0 && num < MAX_CLIENTS ? cgs.clientinfo[num].team : TEAM_FREE;
}

static const vec4_t	teamColor[TEAM_NUM_TEAMS] = { { 1, 1, 1, 1 }, { 0.85f, 0.15f, 0.12f, 1 }, { 0.15f, 0.35f, 0.95f, 1 }, { 1, 1, 1, 1 } };

// Die Flagge einer Ära. 0: Dort steht die von Quake 3
static qhandle_t FlagModel( int era, int team ) {
	return era == ERA_Q3 ? 0 : Model( era, team == TEAM_RED ? "flagr" : "flagb" );
}

// Haken, Glied des Seils und Scheibe: aus dem Spiel, sonst das eigene Modell. 0: ein Seil als Band
static qhandle_t ToolModel( int era, const char *name ) {
	qhandle_t	m = era == ERA_Q3 || FLAT( era ) ? 0 : Model( era, name );

	return m || !strcmp( name, "chain" ) ? m : trap_R_RegisterModel( va( "models/slip/%s_%s.md3", dirs[era], name ) );
}

// Rote und blaue Haut einer Figur
static qhandle_t TeamSkin( int era, const entityState_t *es ) {
	int	team = TeamOf( es->clientNum ), fig = Figure( es );

	return team == TEAM_RED || team == TEAM_BLUE ? trap_R_RegisterSkin( va( "gen/%s/player%s_%c.skin", dirs[era], fig == 2 ? "3" : fig ? "2" : "", team == TEAM_RED ? 'r' : 'b' ) ) : 0;
}

static const char	*doomBodies[3] = { "PLAY", "PLY2", "PLY3" };

static qhandle_t FigureModel( int era, const char *name, const entityState_t *es ) {
	int			fig = Figure( es );
	qhandle_t	own = fig ? Model( era, name[1] == '_' ? va( "%c%i%s", name[0], fig + 1, name + 1 ) : va( "%s%i", name, fig + 1 ) ) : 0;

	return own ? own : Model( era, name );
}

// Enemy Territory: Waffen, die bei den Achsenmächten anders aussehen, klingen und heißen
static const char	*axisGuns[ARSENAL] = { [WP_MACHINEGUN] = "MP40", [WP_SHOTGUN] = "K43", [WP_RAILGUN] = "Scoped K43", [WP_ERA_SHOTGUN] = "Rifle Grenade", [WP_ERA_SIDEARM] = "Luger 9mm" };

static const char *WeaponName( int era, int weapon, const entityState_t *es ) {
	if ( weapon == SLIP_GUN ) {
		return !bg_instagib ? "The Slipstream" : era == ERA_HEXEN ? "Firestorm" : "Instagib Rifle";
	}
	if ( era == ERA_HEXEN && weapon == WP_GAUNTLET && Figure( es ) ) {	// die Assassine und der Nekromant
		return Figure( es ) == 1 ? "Katar" : "Sickle";
	}
	return era == ERA_ET && axisGuns[weapon] && Second( es ) ? axisGuns[weapon] : looks[Arms( era, es )][weapon].name;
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
	static const char	*probe[ERA_COUNT] = { [ERA_DOOM] = "d/STBAR", [ERA_Q1] = "q1/SBAR", [ERA_Q2] = "q2/i_health", [ERA_UT] = "ut/hud", [ERA_DUKE] = "duke/BAR", [ERA_U4] = "u4/hud", [ERA_TUROK] = "tk/face", [ERA_HEXEN] = "h2/topbar1", [ERA_ET] = "et/i_mini", [ERA_EF] = "ef/i_mini", [ERA_BLOOD] = "bl/BAR", [ERA_HL] = "hl/health", [ERA_U1] = "u1/skull", [ERA_B2] = "b2/health", [ERA_AVP] = "av/cross", [ERA_SIN] = "si/health", [ERA_DX] = "dx/cross" };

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
	"q2/snd/weapons_machgf2b q2/snd/weapons_machgf3b q2/snd/weapons_machgf4b q2/snd/weapons_machgf5b q2/snd/weapons_hyprbl1a q2/snd/weapons_hyprbd1a q2/snd/weapons_rockfly q2/snd/weapons_rg_hum "
	"d/snd/dssawidl q2/snd/weapons_chngnl1a q2/snd/weapons_chngnu1a q2/snd/weapons_chngnd1a q2/snd/weapons_bfg__l1a "
	"ut/snd/hammeralt ut/snd/eightalt ut/snd/ripperalt ut/snd/pulsedown ut/snd/bladefly u4/snd/enforceralt "
	"ut/snd/four ut/snd/sawidle u4/snd/zoomin u4/snd/zoomout",
*utSounds /* ohne Ordner */ =
	"hammer mini flak pulse eight bio sniper war ripper enforcer shock minialt minidown pulsealt flakalt shockalt nukefly rload rturn gload "
	"boom nuke plasmahit shockhit gelhit bladehit w_pkup am_pkup ar_pkup health "
	"bighealth amp tele gib jump land death1 death2 death3 death4 "
	"pain1 pain2 pain3 pain4 death1b death2b death3b death4b pain1b pain2b pain3b pain4b jumpb landb rocketfly",
*turokSounds =
	"four sun ripper hammer2 pulsedown enforcer hammer mini flak pulse eight bio sniper war shock boom nuke plasmahit shockhit gelhit bladehit bounce w_pkup am_pkup ar_pkup health "
	"bighealth amp tele gib jump land death1 death2 death3 death4 "
	"pain1 pain2 pain3 pain4 death1b death2b death3b death4b pain1b pain2b pain3b pain4b jumpb landb rocketfly bladefly boring",
*hexenSounds =
	"four five vorpal hammer mini flak pulse eight bio sun sunhum sniper war ripper enforcer shock boom nuke plasmahit shockhit gelhit bladehit icehit bonehit arrowhit "
	"fist fistwall bounce bladefly w_pkup am_pkup ar_pkup health bighealth amp tele gib jump land gasp behead death1 death2 death3 death4 "
	"pain1 pain2 pain3 pain4 death1b death2b death3b death4b pain1b pain2b pain3b pain4b jumpb landb gaspb beheadb",
*etSounds =
	"hammer hammer2 hammer3 mini mini2 flak flak2 pulse eight bio sun flame sniper sniper2 war ripper ripper2 enforcer enforcer2 shock boom nuke gelhit bounce fist fistwall "
	"spin rocketfly shellfly tele w_pkup am_pkup ar_pkup health bighealth amp gib gasp land death1 death2 death3 death4 pain1 pain2 pain3 pain4 stein1 stein2 stein3 stein4",
*efSounds =
	"four fouralt five fivealt disfly stafffly hammer mini minialt flak flakalt pulse pulsealt eight bio sun sunalt sundown sniper war waralt ripper ripperalt enforcer enforceralt shock shockalt boom gelhit photonhit nuke goo "
	"rocketfly shellfly gelfly bounce ballbounce fist fistwall tele w_pkup am_pkup ar_pkup health bighealth amp gib gasp land jump jumpb jumpc death1 death2 death3 death4 "
	"death1b death2b death3b death4b death1c death2c death3c death4c pain1 pain2 pain3 pain4 pain1b pain2b pain3b pain4b pain1c pain2c pain3c pain4c",
*bloodSounds =
	"arm det remote fork shotgun tommy napalm toss spray tesla leech voodoo flare load fuse boom naphit teshit leechhit flarehit forkhit forkwall laugh ricochet ricochet2 ricochet3 bounce get ammo weapon armor heal power "
	"tele respawn gib land jump gasp pain1 pain2 pain3 pain4 pain1b pain2b pain3b pain4b pain1c pain2c pain3c pain4c death1 death2 death3 death4 death1b death2b death3b death4b death1c death2c death3c death4c "
	"kill1 kill2 kill3 kill4 kill5 kill6 kill7 kill9 kill11 kill12 kill13 kill15 kill16 kill17 kill18 kill19 kill20 kill21 kill22",
*hlSounds =
	"four five ripper trip charge snark snarkbite hammer enforcer mini mini2 minialt flak flakalt sniper eight sun sunrun sundown pulse war bio shock boom boom2 boom3 gelhit nuke rocketfly bounce fist fistwall fistwall2 bolthit boltbody fly sting cock "
	"tele w_pkup am_pkup ar_pkup health bighealth amp gib gasp land jump pain1 pain2 pain3 pain4 death1 death2 death3 death4 ric1 ric2 ric3 ric4 shell shell2",
*unrealSounds =
	"hammer hammeralt mini minialt minidown flak flakalt pulse pulsealt pulsedown eight eightalt bio sniper ripper ripperalt enforcer shock shockalt boom plasmahit shockhit gelhit bladehit starhit bounce rload rturn gload "
	"rocketfly bladefly dispfly shell tele w_pkup am_pkup ar_pkup health bighealth amp gib gasp gaspb gaspc land landb landc jump jumpb jumpc death1 death2 death3 death4 "
	"death1b death2b death3b death4b death1c death2c death3c death4c pain1 pain2 pain3 pain4 pain1b pain2b pain3b pain4b pain1c pain2c pain3c pain4c",
*blood2Sounds =
	"hammer hammeralt enforcer mini minialt flak flakalt ripper ripperalt pulse pulsealt eight eightalt bio bioalt sun sunalt sniper war shock four five arm det detonate stick boom boom2 boom3 naphit plasmahit flarehit lashit nuke gelhit "
	"rocketfly teslafly nukefly flarefly shellfly bounce fist fistwall ric1 ric2 ric3 ric4 shell shell2 tele w_pkup am_pkup ar_pkup health bighealth amp flagtk flagcap flagret gib gasp land jump jumpb jumpc death1 death2 death3 death4 "
	"death1b death2b death3b death4b death1c death2c death3c death4c pain1 pain2 pain3 pain4 pain1b pain2b pain3b pain4b pain1c pain2c pain3c pain4c",
*avpSounds =
	"mhammer mmini mminirun mminidown mminialt mflak mpulse meight mbio msun msunrun msundown mwar mshock mshockdown hammer hammeralt mini flak pulse pulsealt eight five boom plasmahit plasmaboom pistolhit spearhit dischit discflesh discfly bounce fist fistwall ric1 ric2 ric3 ric4 tele w_pkup am_pkup ar_pkup health bighealth amp quad flagtk flagcap flagret "
	"gib gasp land jump jumpb jumpc death1 death2 death3 death4 death1b death2b death3b death4b death1c death2c death3c death4c pain1 pain2 pain3 pain4 pain1b pain2b pain3b pain4b pain1c pain2c pain3c pain4c",
*sinSounds =
	"hammer hammeralt enforcer mini flak shock bio pulse eight sniper war ripper four rocketfly plasmahit nuke speerhit arm detonate stick fist fistwall bounce shell shell2 boom boom2 boom3 ric1 ric2 ric3 ric4 "
	"tele w_pkup am_pkup ar_pkup health bighealth amp quad flagtk flagcap flagret change empty gib gasp land jump jumpb jumpc death1 death2 death3 death4 death1b death2b death3b death4b death1c death2c death3c death4c "
	"pain1 pain2 pain3 pain4 pain1b pain2b pain3b pain4b pain1c pain2c pain3c pain4c",
*dxSounds =
	"hammer enforcer mini flak shock bio pulse eight sniper war ripper four sun rocketfly plasmahit nuke dart arm stick fist fistwall bounce shell shell2 boom boom2 boom3 ric1 ric2 ric3 ric4 "
	"tele w_pkup am_pkup ar_pkup health bighealth amp ampout quad respawn flagtk flagcap flagret change empty gib gasp land jump death1 death2 death3 death4 pain1 pain2 pain3 pain4",
*dukeSounds =
	"shrinker expander shrink shrinkhit trip tripon kickhit clipout clipin pistol chaingun shotgun shotcock rpg freeze boom bounce ricochet get drink weapon atomic tele gib land pain1 pain2 pain3 pain4 death pigpain pigdeath quip1 quip2 quip3 quip4 quip5";

// Klänge von Quake 3 und was die anderen Spiele an ihrer Stelle spielten: Doom, Quake 1, Quake 2, -, Unreal Tournament, Duke, UT2004.
// "null": dort war es still. NULL: Quake 3 bleibt. %i: Schritte 1 bis 4
static const struct { const char *q3, *to[ERA_COUNT]; } worldSounds[] = {
	{ "sound/movers/doors/dr1_strt.wav", { "dsdoropn", "doors_doormv1", "doors_dr1_strt", NULL, "door", "door", "door", "door", "door", "door", "door", "door", "door", "door", "door", "door", "door", "door" } },
	{ "sound/movers/doors/dr1_end.wav", { "null", "doors_drclos4", "doors_dr1_end", NULL, "doorend", "null", "doorend", "doorend", "doorend", "doorend", "doorend", "null", "doorend", "doorend", "doorend", "doorend", "doorend", "doorend" } },
	{ "sound/movers/plats/pt1_strt.wav", { "dspstart", "plats_medplat1", "plats_pt1_strt", NULL, "lift", "lift", "door", "lift", "lift", "lift", "lift", "lift", "lift", "lift", "lift", "lift", "lift", "lift" } },
	{ "sound/movers/plats/pt1_end.wav", { "dspstop", "plats_medplat2", "plats_pt1_end", NULL, "liftend", "liftend", "doorend", "liftend", "liftend", "liftend", "liftend", "liftend", "liftend", "liftend", "liftend", "liftend", "liftend", "liftend" } },
	{ "sound/movers/switches/butn2.wav", { "dsswtchn", "buttons_airbut1", "switches_butn2", NULL, "button", "button", "button", "button", "button", "button", "button", "button", "button", "button", "button", "button", "button", "button" } },
	{ "sound/world/fire1.wav", { "null", "amb_fire", "amb_fire", NULL, "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire" } },	// Dauergeräusche der Maps von Quake 3
	{ "sound/world/firesoft.wav", { "null", "amb_fire", "amb_fire", NULL, "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire" } },
	{ "sound/world/fireloud.wav", { "null", "amb_fire", "amb_fire", NULL, "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire" } },
	{ "sound/world/lava_short.wav", { "null", "amb_fire", "amb_fire", NULL, "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire", "amb_fire" } },
	{ "sound/world/wind1.wav", { "null", "amb_wind", "amb_wind", NULL, "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind" } },
	{ "sound/world/drone6.wav", { "null", "amb_hum", "amb_hum", NULL, "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum", "amb_hum" } },
	{ "sound/world/portal01.wav", { "null", "amb_machine", "amb_machine", NULL, "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine", "amb_machine" } },
	{ "sound/world/ambient/x_ominous.wav", { "null", "amb_wind", "amb_wind", NULL, "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind", "amb_wind" } },
	{ "sound/world/jumppad.wav", { "dsskeswg", "ambience_windfly", "misc_windfly", NULL, "pad", "pad", "pad", "pad", "pad", "pad", "pad", "jump", "pad", "pad", "pad", "pad", "pad", "pad" } },
	{ "sound/items/respawn1.wav", { "dsitmbk", "items_itembk2", "items_respawn1", NULL, "respawn", "tele", "tele", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn" } },
	{ "sound/items/poweruprespawn.wav", { "dsitmbk", "items_itembk2", "items_respawn1", NULL, "respawn", "tele", "tele", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn", "respawn" } },
	{ "sound/items/damage3.wav", { "null", "items_damage3", "items_damage3", NULL, "quad", "null", "quad", "quad", "quad", "quad", "quad", "null", "quad", "quad", "quad", "quad", "quad", "quad" } },
	{ "sound/items/wearoff.wav", { NULL, "items_damage2", "items_damage2", NULL, "ampout", NULL, NULL, NULL, "ampout", "ampout", "ampout", NULL, "ampout", "ampout", "ampout", "ampout", "ampout", "ampout" } },
	{ "sound/weapons/change.wav", { "null", "null", "null", NULL, "null", "weapon", "null", "null", "null", "change", "change", "null", "change", "null", "null", "change", "change", "change" } },
	{ "sound/player/land1.wav", { "dsoof", "player_land", "player_land1", NULL, "land", "land", "land", "land", "land", "step1", "land", "land", "land", "land", "land", "land", "land", "land" } },
	{ "sound/player/watr_in.wav", { "null", "player_inh2o", "player_watr_in", NULL, "waterin", "waterin", "waterin", "waterin", "waterin", "waterin", "waterin", "waterin", "waterin", "waterin", "waterin", "waterin", "waterin", "waterin" } },
	{ "sound/player/watr_out.wav", { "null", "misc_outwater", "player_watr_out", NULL, "waterout", "null", "waterout", "waterout", "waterout", "waterout", "waterout", "waterout", "waterout", "waterout", "waterout", "waterout", "waterout", "waterout" } },
	{ "sound/player/watr_un.wav", { "null", "null", "player_watr_un", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/player/footsteps/step%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "step%i", "step%i", "step%i", "step%i" } },
	{ "sound/player/footsteps/boot%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "step%i", "step%i", "step%i", "step%i" } },
	{ "sound/player/footsteps/flesh%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "step%i", "step%i", "step%i", "step%i" } },
	{ "sound/player/footsteps/mech%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "step%i", "step%i", "step%i", "step%i" } },
	{ "sound/player/footsteps/energy%i.wav", { "null", "null", "player_step%i", NULL, "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "null", "step%i", "step%i", "step%i", "step%i", "step%i", "step%i" } },
	{ "sound/player/footsteps/clank%i.wav", { "null", "null", "player_step%i", NULL, "metal%i", "null", "metal%i", "metal%i", "null", "metal%i", "metal%i", "null", "metal%i", "metal%i", "metal%i", "metal%i", "metal%i", "metal%i" } },
	{ "sound/player/footsteps/splash%i.wav", { "null", "misc_water1", "player_wade1", NULL, "splash", "splash", "splash", "splash", "splash", "splash", "splash", "splash", "splash", "splash", "splash", "splash", "splash", "splash" } },
	// Der Ansager. Doom, Quake 1, Quake 2 und Duke hatten keinen; Lob gibt es bei Unreal für Serien, siehe Praise
	{ "sound/feedback/three.wav", { "null", "null", "null", NULL, "three", "null", "three", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/two.wav", { "null", "null", "null", NULL, "two", "null", "two", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/one.wav", { "null", "null", "null", NULL, "one", "null", "one", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/fight.wav", { "null", "null", "null", NULL, "null", "null", "play", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/prepare.wav", { "null", "null", "null", NULL, "prepare", "null", "prepare", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/takenlead.wav", { "null", "null", "null", NULL, "lead", "null", "lead", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/lostlead.wav", { "null", "null", "null", NULL, "lost", "null", "lost", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/tiedlead.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/1_minute.wav", { "null", "null", "null", NULL, "min1", "null", "min1", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/5_minute.wav", { "null", "null", "null", NULL, "min5", "null", "min5", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/sudden_death.wav", { "null", "null", "null", NULL, "null", "null", "overtime", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/1_frag.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/2_frags.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/3_frags.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/impressive.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/excellent.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/humiliation.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/denied.wav", { "null", "null", "null", NULL, "null", "null", "denied", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/voc_holyshit.wav", { "null", "null", "null", NULL, "null", "null", "multi7", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/vote_now.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/vote_passed.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/vote_failed.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	// Capture the Flag. Wer es nicht kannte, nimmt einen Klang aus seinem Spiel
	{ "sound/teamplay/flagtaken_yourteam.wav", { "dsitemup", "flagtk", "flagtk", NULL, "flagtk", "get", "null", "amp", "amp", "w_pkup", "null", "power", "amp", "amp", "flagtk", "flagtk", "flagtk", "flagtk" } },
	{ "sound/teamplay/flagtaken_opponent.wav", { "dsitemup", "flagtk", "flagtk", NULL, "flagtk", "get", "null", "amp", "amp", "w_pkup", "null", "power", "amp", "amp", "flagtk", "flagtk", "flagtk", "flagtk" } },
	{ "sound/teamplay/flagcapture_yourteam.wav", { "dsgetpow", "flagcap", "flagcap", NULL, "flagcap", "atomic", "flagcap", "bighealth", "bighealth", "bighealth", "null", "laugh", "bighealth", "bighealth", "flagcap", "flagcap", "flagcap", "flagcap" } },
	{ "sound/teamplay/flagcapture_opponent.wav", { "dsgetpow", "flagcap", "flagcap", NULL, "flagcap", "atomic", "flagcap", "bighealth", "bighealth", "bighealth", "null", "laugh", "bighealth", "bighealth", "flagcap", "flagcap", "flagcap", "flagcap" } },
	{ "sound/teamplay/flagreturn_yourteam.wav", { "dsitmbk", "flagret", "flagret", NULL, "flagret", "tele", "null", "respawn", "respawn", "respawn", "null", "tele", "respawn", "respawn", "flagret", "flagret", "flagret", "flagret" } },
	{ "sound/teamplay/flagreturn_opponent.wav", { "dsitmbk", "flagret", "flagret", NULL, "flagret", "tele", "null", "respawn", "respawn", "respawn", "null", "tele", "respawn", "respawn", "flagret", "flagret", "flagret", "flagret" } },
	{ "sound/teamplay/voc_you_flag.wav", { "dsitemup", "flagtk", "flagtk", NULL, "flagtk", "get", "null", "amp", "amp", "w_pkup", "null", "power", "amp", "amp", "flagtk", "flagtk", "flagtk", "flagtk" } },
	{ "sound/teamplay/voc_team_flag.wav", { "dsitemup", "flagtk", "flagtk", NULL, "flagtk", "get", "null", "amp", "amp", "w_pkup", "null", "power", "amp", "amp", "flagtk", "flagtk", "flagtk", "flagtk" } },
	{ "sound/teamplay/voc_enemy_flag.wav", { "dsitemup", "flagtk", "flagtk", NULL, "flagtk", "get", "null", "amp", "amp", "w_pkup", "null", "power", "amp", "amp", "flagtk", "flagtk", "flagtk", "flagtk" } },
	{ "sound/teamplay/voc_red_returned.wav", { "null", "null", "null", NULL, "null", "null", "redret", "null", "null", "null", "redret", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/teamplay/voc_blue_returned.wav", { "null", "null", "null", NULL, "null", "null", "blueret", "null", "null", "null", "blueret", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/teamplay/voc_red_scores.wav", { "null", "null", "null", NULL, "null", "null", "redscores", "null", "null", "null", "redscores", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/teamplay/voc_blue_scores.wav", { "null", "null", "null", NULL, "null", "null", "bluescores", "null", "null", "null", "bluescores", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/redleads.wav", { "null", "null", "null", NULL, "null", "null", "redleads", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/blueleads.wav", { "null", "null", "null", NULL, "null", "null", "blueleads", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null", "null" } },
	{ "sound/feedback/teamstied.wav", { "null", "null", "null", NULL, "null", "null", "null", "null", "null", "null", "tied", "null", "null", "null", "null", "null", "null", "null" } },
};
static struct { sfxHandle_t q3, to[ERA_COUNT]; } soundMap[ARRAY_LEN( worldSounds ) * 4];
static int	numMapped;

static const struct { int pause, multi, spree; const char *multiText[7], *spreeText[6]; } praise[ERA_COUNT] = {
	[ERA_UT] = { 3000, 4, 5, { "Double Kill!", "Multi Kill!", "Ultra Kill!!", "M O N S T E R  K I L L !!!" }, { "Killing Spree!", "Rampage!", "Dominating!", "Unstoppable!", "Godlike!" } },
	[ERA_U4] = { 4000, 7, 6, { "Double Kill!", "MultiKill!", "Mega Kill!", "ULTRA KILL!!", "M O N S T E R  K I L L !!!", "L U D I C R O U S  K I L L !!!", "H O L Y  S H I T !!!" },
		{ "Killing Spree!", "Rampage!", "Dominating!", "Unstoppable!", "Godlike!", "WICKED SICK!" } },
};

static const char *allModels[ERA_COUNT] = { "",
	"player player2 player3 backpack armor quaddama missile s_spike gib1 gib2 gib3 h_player v_axe v_nail v_shot2 v_nail2 v_rock2 g_nail g_shot g_nail2 g_rock2 "
	"b_bh10 b_bh25 b_bh100 b_nail0 b_nail1 b_rock1 b_shell1 v_shot v_rock v_light g_rock g_light grenade bolt2 lavaball",
	"player player2 player3 head2 w3_shotgun w3_chaingun w3_glauncher w3_railgun w3_bfg w3_blaster w3_machinegun w3_sshotgun w3_hyperblaster w3_rlauncher w2_shotgun w2_chaingun w2_glauncher w2_railgun w2_bfg w2_blaster w2_machinegun w2_sshotgun w2_hyperblaster w2_rlauncher body bullets cells chest combat explode large laser medium mega quaddama r_explode rocket rockets shard shells sm_meat stimpack "
	"v_blast v_machn v_shotg2 v_hyperb v_rocket g_machn g_shotg2 g_hyperb g_rocket w_blaster w_machinegun w_sshotgun w_hyperblaster w_rlauncher "
	"v_shotg v_chain v_handgr v_launch v_rail v_bfg g_shotg g_chain g_launch g_rail g_bfg w_shotgun w_chaingun w_glauncher w_railgun w_bfg grenade grenades slugs", "",
	"player player2 player3 w3_hammer w3_mini w3_flak w3_pulse w3_eight w3_bio w3_sniper w3_war w3_ripper w3_enforcer w3_shock shell w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sniper w2_war w2_ripper w2_enforcer w2_shock "
	"medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war rocket gel warhead chunk blade "
	"gib1 gib2 gib3 gib4 v_hammer v_mini v_flak v_pulse v_eight v_bio v_sniper v_war v_ripper v_enforcer v_shock g_mini g_flak g_pulse g_eight g_bio "
	"g_sniper g_war g_ripper g_enforcer g_shock w_hammer w_mini w_flak w_pulse w_eight w_bio w_sniper w_war w_ripper w_enforcer w_shock "
	"v_four v_five g_four g_five w_four w_five w2_four w2_five w3_four w3_five", "",
	"player player2 player3 w3_hammer w3_mini w3_flak w3_pulse w3_eight w3_bio w3_sniper w3_war w3_enforcer w3_shock w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sniper w2_war w2_enforcer w2_shock "
	"medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war rocket gel warhead chunk link "
	"gib1 gib2 gib3 gib4 v_hammer v_mini v_flak v_pulse v_eight v_bio v_sniper v_war v_enforcer v_shock g_mini g_flak g_pulse g_eight g_bio "
	"g_sniper g_war g_enforcer g_shock w_hammer w_mini w_flak w_pulse w_eight w_bio w_sniper w_war w_enforcer w_shock "
	"v_ripper v_four v_five g_ripper g_four g_five w_ripper w_four w_five w2_ripper w2_four w2_five w3_ripper w3_four w3_five",
	"player player2 player3 v_enforcer g_enforcer w_enforcer "
	"medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war rocket gel warhead blade bore "
	"gib1 gib2 gib3 gib4 v_hammer v_mini v_flak v_pulse v_eight v_bio v_sniper v_war v_shock g_mini g_flak g_pulse g_eight g_bio "
	"g_sniper g_war g_shock w_mini w_flak w_pulse w_eight w_bio w_sniper w_war w_shock "
	"v_ripper v_sun v_four g_ripper g_sun g_four w_ripper w_sun w_four mine",
	"player player2 player3 head head2 head3 medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war "
	"rocket gel warhead chunk arrow fire ice blade bore ball star gib1 gib2 gib3 gib4 "
	"v_hammer v_mini v_flak v_pulse v_eight v_bio v_sun v_sniper v_war v_ripper v_enforcer v_shock "
	"g_mini g_flak g_pulse g_eight g_bio g_sun g_sniper g_war g_ripper g_enforcer g_shock v_four v_five v2_hammer v3_hammer g_four",
	"player player2 player3 head head2 head3 helm2 pack2 shell medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war rocket gel warhead chunk "
	"v_hammer v_mini v_flak v_pulse v_eight v_bio v_sun v_sniper v_war v_ripper v_enforcer v_shock v2_hammer v2_mini v2_flak v2_pulse v2_eight v2_bio v2_sun v2_sniper v2_war v2_ripper v2_enforcer v2_shock "
	"g_mini g_flak g_pulse g_eight g_bio g_sun g_sniper g_war g_ripper g_enforcer g_shock w_hammer w_mini w_flak w_pulse w_eight w_bio w_sun w_sniper w_war w_ripper w_enforcer w_shock "
	"w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sun w2_sniper w2_war w2_ripper w2_enforcer w2_shock",
	"player player2 player3 head head2 head3 medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war gel chunk "
	"v_hammer v_mini v_flak v_pulse v_eight v_bio v_sun v_sniper v_war v_ripper v_enforcer v_shock g_mini g_flak g_pulse g_eight g_bio g_sun g_sniper g_war g_ripper g_enforcer g_shock "
	"w_hammer w_mini w_flak w_pulse w_eight w_bio w_sun w_sniper w_war w_ripper w_enforcer w_shock w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sun w2_sniper w2_war w2_ripper w2_enforcer w2_shock "
	"w3_hammer w3_mini w3_flak w3_pulse w3_eight w3_bio w3_sun w3_sniper w3_war w3_ripper w3_enforcer w3_shock "
	"v_four v_five g_four g_five w_four w_five w2_four w2_five w3_four w3_five", "",
	"player player2 player3 head head2 head3 medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war rocket gel gel2 chunk star shell shell2 gib1 gib2 gib3 gib4 "
	"v_hammer v_mini v_flak v_pulse v_eight v_bio v_sun v_sniper v_war v_enforcer v_shock g_mini g_flak g_pulse g_eight g_bio g_sun g_sniper g_war g_enforcer g_shock "
	"w_hammer w_mini w_flak w_pulse w_eight w_bio w_sun w_sniper w_war w_enforcer w_shock w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sun w2_sniper w2_war w2_enforcer w2_shock "
	"w3_hammer w3_mini w3_flak w3_pulse w3_eight w3_bio w3_sun w3_sniper w3_war w3_enforcer w3_shock "
	"v_ripper v_four v_five v_radio g_ripper g_four g_five w_ripper w_four w_five w2_ripper w2_four w2_five w3_ripper w3_four w3_five mine satchel snark",
	"player player2 player3 head head2 head3 medbox medbox_l vial keg shard thigh armor udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock rocket grenade gel star chunk flakshell blade shell gib2 gib3 gib4 "
	"v_hammer v_mini v_flak v_pulse v_eight v_bio v_sniper v_ripper v_enforcer v_shock g_mini g_flak g_pulse g_eight g_bio g_sniper g_ripper g_enforcer g_shock "
	"w_hammer w_mini w_flak w_pulse w_eight w_bio w_sniper w_ripper w_enforcer w_shock w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sniper w2_ripper w2_enforcer w2_shock "
	"w3_hammer w3_mini w3_flak w3_pulse w3_eight w3_bio w3_sniper w3_ripper w3_enforcer w3_shock",
	"player player2 player3 head head2 head3 medbox medbox_l vial keg shard thigh armor belt udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war grenade shell shell2 gib1 gib2 gib3 gib4 mine satchel "
	"v_hammer v_mini v_flak v_pulse v_eight v_bio v_sun v_sniper v_war v_ripper v_enforcer v_shock v_four v_five "
	"g_mini g_flak g_pulse g_eight g_bio g_sun g_sniper g_war g_ripper g_enforcer g_shock g_four g_five "
	"w_hammer w_mini w_flak w_pulse w_eight w_bio w_sun w_sniper w_war w_ripper w_enforcer w_shock w_four w_five "
	"w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sun w2_sniper w2_war w2_ripper w2_enforcer w2_shock w2_four w2_five "
	"w3_hammer w3_mini w3_flak w3_pulse w3_eight w3_bio w3_sun w3_sniper w3_war w3_ripper w3_enforcer w3_shock w3_four w3_five",
	"player player2 player3 head head2 head3 medbox medbox_l vial keg shard thigh armor belt udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war spear gib1 gib2 gib3 gib4 "
	"v_hammer v_mini v_flak v_pulse v_eight v_five g_mini g_flak g_pulse g_eight g_five w_hammer w_mini w_flak w_pulse w_eight w_five "
	"v_mhammer v_mmini v_mflak v_mpulse v_meight v_mbio v_msun v_mwar v_menforcer v_menforcer2 v_mshock g_mmini g_mflak g_mpulse g_meight g_mbio g_msun g_mwar g_menforcer g_mshock "
	"w_mhammer w_mmini w_mflak w_mpulse w_meight w_mbio w_msun w_mwar w_menforcer w_mshock a_mmini a_mflak a_mpulse a_mrocket a_mbio a_msniper a_mshock a_mwar mgib1 mgib2 mgib4 mdisk mgrenade mrocket",
	"player player2 player3 head head2 head3 medbox medbox_l vial keg shard thigh armor belt udamage a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war grenade mine satchel shell shell2 gib1 gib2 gib3 gib4 rocket spear "
	"v_hammer v_mini v_flak v_pulse v_eight v_bio v_sniper v_war v_ripper v_enforcer v_shock v_four g_mini g_flak g_pulse g_eight g_bio g_sniper g_war g_ripper g_enforcer g_shock g_four "
	"w_hammer w_mini w_flak w_pulse w_eight w_bio w_sniper w_war w_ripper w_enforcer w_shock w_four w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sniper w2_war w2_ripper w2_enforcer w2_shock w2_four w3_hammer w3_mini w3_flak w3_pulse w3_eight w3_bio w3_sniper w3_war w3_ripper w3_enforcer w3_shock w3_four",
	"player player2 player3 medbox medbox_l vial keg shard thigh armor belt udamage a_clip a_mini a_flak a_pulse a_rocket a_bio a_sniper a_shock a_war a_sun grenade mine dart shell shell2 gib1 gib2 gib3 gib4 rocket rakete "
	"v_hammer v_mini v_flak v_pulse v_eight v_bio v_sun v_sniper v_war v_ripper v_enforcer v_shock v_four g_mini g_flak g_pulse g_eight g_bio g_sun g_sniper g_war g_ripper g_enforcer g_shock g_four "
	"w_hammer w_mini w_flak w_pulse w_eight w_bio w_sun w_sniper w_war w_ripper w_enforcer w_shock w_four "
	"w2_hammer w2_mini w2_flak w2_pulse w2_eight w2_bio w2_sun w2_sniper w2_war w2_ripper w2_enforcer w2_shock w2_four "
	"w3_hammer w3_mini w3_flak w3_pulse w3_eight w3_bio w3_sun w3_sniper w3_war w3_ripper w3_enforcer w3_shock w3_four"
};

static char *ReadText( const char *path, qboolean needed ) {
	static char	buffer[524288];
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
		trap_R_RemapShader( name, to[era][0] == '-' ? name : to[era], "0" );
	}
	worldEra = era;
}

// Quake 3 hat keine Klänge für Aufzüge. Ohne Klang der Ära klingen sie wie Türen
sfxHandle_t CG_EraMissingSound( const char *name ) {
	int	i, era = CG_ViewEra();

	for ( i = 0 ; i < ARRAY_LEN( worldSounds ) ; i++ ) {
		if ( !strcmp( worldSounds[i].q3, name ) && worldSounds[i].to[era] && HasEra( era ) ) {
			return Snd( strcmp( worldSounds[i].to[era], "null" ) ? va( "%s/snd/%s", dirs[era], worldSounds[i].to[era] ) : "null" );
		}
	}
	return strncmp( name, "sound/movers/plats/", 19 ) ? 0 : trap_S_RegisterSound( strstr( name, "end" ) ? "sound/movers/doors/dr1_end.wav" : "sound/movers/doors/dr1_strt.wav", qfalse );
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

	if ( !cg_eraMusic.integer ) {	// eigener Schalter, damit s_musicVolume bleibt, wie es im Spiel gestellt ist
		trap_S_StartBackgroundTrack( "", "" );
		return qtrue;
	}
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
	if ( cgs.gametype == GT_CTF && ( era == ERA_U4 || era == ERA_EF ) ) {	// diese Ansager nannten die Farbe der Flagge
		qboolean	ours = sfx == cgs.media.enemyTookYourFlagSound;
		if ( ours || sfx == cgs.media.yourTeamTookEnemyFlagSound || sfx == cgs.media.youHaveFlagSound ) {
			return Snd( va( "%s/snd/%s", dirs[era], ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_RED ) == ours ? "redtk" : "bluetk" ) );
		}
	}
	for ( i = 0 ; i < numMapped ; i++ ) {
		if ( soundMap[i].q3 == sfx ) {
			return soundMap[i].to[era] ? soundMap[i].to[era] : sfx;
		}
	}
	return sfx;
}

// Bilder und Schriften, zuerst von allem. Mit allen Spielen dauert das Sekunden, deshalb kommen die der eigenen Ära vorweg und mit ihnen der Ladebildschirm
void CG_EraPics( void ) {
	char	*p, *s, own[16];
	int		i, c, pass;

	trap_Cvar_VariableStringBuffer( "era", own, sizeof( own ) );
	Com_sprintf( own, sizeof( own ), "%s/", dirs[BG_Era( atoi( own ) )] );
	for ( pass = 0 ; pass < 2 ; pass++ ) {
		p = ReadText( "gen/pics.txt", qtrue );
		for ( numPics = 0 ; numPics < MAX_GENPICS ; numPics++ ) {
			genPic_t *g = &pics[numPics];
			Q_strncpyz( g->name, COM_Parse( &p ), sizeof( g->name ) );
			if ( !g->name[0] ) {
				break;
			}
			s = COM_Parse( &p );
			if ( pass || !strncmp( g->name, own, strlen( own ) ) ) {
				g->shader = strstr( s, "/pic/" ) ? trap_R_RegisterShaderNoMip( s ) : trap_R_RegisterShader( s );
			}
			g->w = atoi( COM_Parse( &p ) );
			g->h = atoi( COM_Parse( &p ) );
			g->left = atoi( COM_Parse( &p ) );
			g->top = atoi( COM_Parse( &p ) );
			g->s = atof( COM_Parse( &p ) );
			g->t = atof( COM_Parse( &p ) );
			g->flip = atoi( COM_Parse( &p ) );
		}
		if ( !pass ) {
			for ( i = 0 ; i < ERA_COUNT ; i++ ) {
				for ( c = 0 ; c < 128 ; c++ ) {
					glyphs[i][c] = Pic( va( "%s/f%i", dirs[i], c ) );
				}
			}
			LoadMusic();
			CG_LoadingString( "pictures" );
		}
	}
}

void CG_EraInit( void ) {
	char	*p, *s;
	int		i;

	memset( fx, 0, sizeof( fx ) );
	memset( dots, 0, sizeof( dots ) );
	memset( anims, 0, sizeof( anims ) );
	memset( rays, 0, sizeof( rays ) );
	nextFx = nextDot = reloadStep = 0;
	lastEra = -1;
	CG_EraRestart();
	trap_Cvar_Register( &r_eraLook, "r_eraLook", "0", 0 );

	if ( trap_Key_GetKey( "+button12" ) < 0 ) {	// Zweitfeuer: nur beim ersten Mal belegen, danach gilt die eigene Wahl
		trap_SendConsoleCommand( "bind MOUSE2 +button12\n" );
	}
	if ( trap_Key_GetKey( "+button13" ) < 0 ) {	// Haken und Translocator
		trap_SendConsoleCommand( "bind f +button13\n" );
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
		i = *s == 'd' ? ERA_DOOM : !Q_strncmp( s, "q1", 2 ) ? ERA_Q1 : !Q_strncmp( s, "q2", 2 ) ? ERA_Q2 : !Q_strncmp( s, "ut", 2 ) ? ERA_UT : !Q_strncmp( s, "u4", 2 ) ? ERA_U4 : ERA_Q3;
		if ( HasEra( i ) ) {
			Snd( s );
		}
	}
	for ( i = ERA_UT ; i < ERA_COUNT ; i++ ) {
		p = !HasEra( i ) ? "" : i == ERA_DUKE ? (char *)dukeSounds : i == ERA_TUROK ? (char *)turokSounds : i == ERA_HEXEN ? (char *)hexenSounds : i == ERA_ET ? (char *)etSounds : i == ERA_EF ? (char *)efSounds : i == ERA_BLOOD ? (char *)bloodSounds : i == ERA_HL ? (char *)hlSounds : i == ERA_U1 ? (char *)unrealSounds : i == ERA_B2 ? (char *)blood2Sounds : i == ERA_AVP ? (char *)avpSounds : i == ERA_SIN ? (char *)sinSounds : i == ERA_DX ? (char *)dxSounds : (char *)utSounds;
		while ( *( s = COM_Parse( &p ) ) ) {
			Snd( va( "%s/snd/%s", dirs[i], s ) );
		}
	}
	LoadWorldSounds();
	for ( i = 0 ; cgs.gametype == GT_CTF && i < ERA_COUNT ; i++ ) {
		if ( HasEra( i ) && ( i == ERA_U4 || i == ERA_EF ) ) {
			Snd( va( "%s/snd/redtk", dirs[i] ) );
			Snd( va( "%s/snd/bluetk", dirs[i] ) );
		}
		FlagModel( i, TEAM_RED );
		FlagModel( i, TEAM_BLUE );
		if ( HasEra( i ) && !FLAT( i ) ) {
			ToolModel( i, "hook" );
			ToolModel( i, "disc" );
			ToolModel( i, "chain" );
		}
	}
	LoadAmbients();
	dotShader = trap_R_RegisterShader( "gen/dot" );
	// Alle Texturen jetzt laden, damit die Übernahme im Spiel nicht hakt
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		SetWorld( i );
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

static float	spriteSize = 1;		// kleiner für Geschrumpfte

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
	k = Pull( at, pull ) * spriteSize;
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

// Bilderfolge aus Hexen II und Enemy Territory
static fx_t *Puff( const char *seq, const vec3_t origin, int frames, int light, float r, float g, float b ) {
	fx_t	*f = NewFx( origin, frames, 50 );

	f->sprite = seq;
	f->era = CG_ViewEra();
	f->light = light;
	VectorSet( f->color, r, g, b );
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

// Leuchtendes Bild, das wächst und verblasst (Elite Force II). size und grow: halbe Breite in Einheiten
static fx_t *Glow( const char *pic, const vec3_t origin, float size, float grow, int ms, float r, float g, float b ) {
	fx_t	*f = NewFx( origin, 1, ms );

	f->sprite = pic;
	f->radius = size;
	f->grow = grow;
	VectorSet( f->color, r, g, b );
	return f;
}

// Bild, das zum Betrachter zeigt, um seine Mitte gedreht
static void Card( const char *pic, const vec3_t at, float size, float angle, float r, float g, float b ) {
	const genPic_t	*p = Pic( pic );
	byte			c[4] = { 255 * r, 255 * g, 255 * b, 255 };
	vec3_t			right, up;
	float			s = sin( angle ), k = cos( angle );

	if ( p ) {
		VectorScale( cg.refdef.viewaxis[1], -k, right );
		VectorMA( right, s, cg.refdef.viewaxis[2], right );
		VectorScale( cg.refdef.viewaxis[1], s, up );
		VectorMA( up, k, cg.refdef.viewaxis[2], up );
		Quad( p->shader, at, right, up, -size, size, -size * p->h / p->w, size * p->h / p->w, 0, p->s, p->t, c );
	}
}

static void Beam( const vec3_t from, const vec3_t to, qhandle_t shader, float width, byte r, byte g, byte b );

static void Ray( const vec3_t from, const vec3_t to, qhandle_t shader, float width, int life, byte r, byte g, byte b ) {
	ray_t	*y = &rays[nextRay++ % ARRAY_LEN( rays )];

	VectorCopy( from, y->from );
	VectorCopy( to, y->to );
	y->start = cg.time;
	y->life = life;
	y->shader = shader;
	y->width = width;
	y->rgb[0] = r;
	y->rgb[1] = g;
	y->rgb[2] = b;
	y->gun = qfalse;
}

// Ein Ring aus Lichtperlen, der sich dreht. lit: so viel davon leuchtet voll
static void Ring( const vec3_t at, const vec3_t normal, float radius, float lit, int r, int g, int b ) {
	const int	beads = 12;
	vec3_t		n, side, up, from, to;
	float		a, shine;
	int			i;

	VectorNormalize2( normal, n );
	PerpendicularVector( side, n );
	CrossProduct( n, side, up );
	for ( i = 0 ; i < beads ; i++ ) {
		a = ( i + cg.time * 0.006f ) * 2 * M_PI / beads;
		VectorMA( at, radius * cos( a ), side, from );
		VectorMA( from, radius * sin( a ), up, from );
		a += 1.6f * 2 * M_PI / beads;
		VectorMA( at, radius * cos( a ), side, to );
		VectorMA( to, radius * sin( a ), up, to );
		shine = i < lit * beads ? 1 : 0.2f;
		Beam( from, to, dotShader, radius * 0.22f, r * shine, g * shine, b * shine );
	}
}

// Der Ring der Slipstream sieht in jeder Ära gleich aus. Beim Nachladen füllt er sich, bei den anderen glimmt er so lange nur.
void CG_EraSlipRing( const vec3_t at, const vec3_t normal, float radius, const entityState_t *es ) {
	float	lit = !( es->powerups & ( 1 << PW_SLIP ) );

	if ( cg.snap && es->number == cg.snap->ps.clientNum ) {
		lit = Com_Clamp( 0, 1, 1 - ( cg.predictedPlayerState.powerups[PW_SLIP] - cg.time ) / (float)SLIP_RELOAD );
	}
	Ring( at, normal, radius, lit, 90, 220, 255 );
	if ( lit >= 1 ) {
		Ring( at, normal, radius * 0.6f, 1, 170, 110, 255 );
		trap_R_AddLightToScene( at, 60, 0.3f, 0.7f, 1 );
	}
}

// Was an der Waffe leuchtet: bei der Slipstream der Ring, beim Instagib-Gewehr der Ladebalken und das Mündungsfeuer. Die Achsen tragen die Größe
void CG_EraGunLights( const refEntity_t *gun, int era, const entityState_t *es ) {
	qboolean			me = es->number == cg.snap->ps.clientNum;
	const centity_t		*cent = me ? &cg.predictedPlayerEntity : &cg_entities[es->number];
	refEntity_t			re = *gun;
	vec3_t				at;
	float				lit, turn;

	if ( !bg_instagib ) {
		VectorMA( gun->origin, 24, gun->axis[0], at );
		VectorMA( at, 1, gun->axis[2], at );
		CG_EraSlipRing( at, gun->axis[0], 3.5f * VectorLength( gun->axis[0] ), es );
		return;
	}
	re.nonNormalizedAxes = qtrue;
	re.customShader = re.customSkin = 0;
	re.frame = re.oldframe = 0;
	if ( cent->muzzleFlashTime && cg.time - cent->muzzleFlashTime < 90 ) {
		VectorMA( gun->origin, 22, gun->axis[0], at );
		trap_R_AddLightToScene( at, 220, 1, 0.6f, 0.25f );
		if ( era != ERA_HEXEN ) {
			VectorMA( at, 3, gun->axis[2], re.origin );
			turn = ( cent->muzzleFlashTime % 360 ) * M_PI / 180;
			VectorScale( gun->axis[1], cos( turn ), re.axis[1] );
			VectorMA( re.axis[1], sin( turn ), gun->axis[2], re.axis[1] );
			VectorScale( gun->axis[2], cos( turn ), re.axis[2] );
			VectorMA( re.axis[2], -sin( turn ), gun->axis[1], re.axis[2] );
			VectorCopy( re.origin, re.oldorigin );
			re.hModel = trap_R_RegisterModel( "models/slip/i_blitz.md3" );
			trap_R_AddRefEntityToScene( &re );
		}
	}
	lit = me ? Com_Clamp( 0, 1, 1 - ( cg.predictedPlayerState.powerups[PW_SLIP] - cg.time ) / (float)SLIP_RELOAD ) : !( es->powerups & ( 1 << PW_SLIP ) );
	if ( era != ERA_HEXEN && lit > 0 ) {	// wächst von links nach rechts
		re = *gun;
		re.nonNormalizedAxes = qtrue;
		VectorMA( re.origin, 1.4f, gun->axis[1], re.origin );
		VectorScale( gun->axis[1], lit, re.axis[1] );
		VectorCopy( re.origin, re.oldorigin );
		re.hModel = trap_R_RegisterModel( "models/slip/i_balken.md3" );
		trap_R_AddRefEntityToScene( &re );
	}
}

void CG_EraAddEffects( void ) {
	int			i;
	float		t, age, px, size;
	qboolean	q2 = CG_ViewEra() >= ERA_Q2 && !FLAT( CG_ViewEra() );	// weiche Punkte

	AddAmbients();
	for ( i = 0 ; i < ARRAY_LEN( rays ) ; i++ ) {
		age = rays[i].life ? (float)( cg.time - rays[i].start ) / rays[i].life : 1;
		if ( age >= 0 && age < 1 ) {
			if ( rays[i].gun ) {
				VectorMA( cg.refdef.vieworg, 22, cg.refdef.viewaxis[0], rays[i].from );
				VectorMA( rays[i].from, cg_drawGun.integer == 2 ? -1 : cg_drawGun.integer == 3 ? -5 : -9, cg.refdef.viewaxis[1], rays[i].from );
				VectorMA( rays[i].from, -6, cg.refdef.viewaxis[2], rays[i].from );
			}
			Beam( rays[i].from, rays[i].to, rays[i].shader, rays[i].width, rays[i].rgb[0] * ( 1 - age ), rays[i].rgb[1] * ( 1 - age ), rays[i].rgb[2] * ( 1 - age ) );
		}
	}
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
					trap_S_StartSound( tr.endpos, ENTITYNUM_WORLD, CHAN_AUTO, Snd( CG_ViewEra() == ERA_HL || CG_ViewEra() == ERA_B2 || CG_ViewEra() == ERA_SIN || CG_ViewEra() == ERA_DX ? va( "%s/snd/shell%s", dirs[CG_ViewEra()], f->model == Model( CG_ViewEra(), "shell2" ) ? "2" : "" ) : CG_ViewEra() == ERA_ET ? "et/snd/shell" : CG_ViewEra() == ERA_U1 ? "u1/snd/shell" : "ut/snd/shell" ) );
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
		if ( f->grow ) {
			age = (float)( cg.time - f->start ) / f->frameTime;
			size = f->radius + f->grow * age;
			size *= Pull( at, 24 );
			Card( f->sprite, at, size, f->start, f->color[0] * ( 1 - age ), f->color[1] * ( 1 - age ), f->color[2] * ( 1 - age ) );
		} else if ( f->sprite && ( strlen( f->sprite ) == 6 || ( f->era >= ERA_HEXEN && !FLAT( f->era ) ) ) ) {	// Bilderfolge: "EXPLOD" Quake 1, "s_bfg3" Quake 2, "u....." Unreal
			const genPic_t	*g = Pic( f->era >= ERA_HEXEN ? va( "%s/%s%i", dirs[f->era], f->sprite, frame + f->baseFrame ) : f->sprite[0] == 'E' ? va( "q1/%s%i", f->sprite, frame ) : f->sprite[0] == 'u' ? va( "%s/%s%i", dirs[MESH( CG_ViewEra() ) ? CG_ViewEra() : ERA_UT], f->sprite, frame ) : va( "q2/%s_%i", f->sprite, frame ) );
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
			if ( f->model ) {
				trap_R_AddRefEntityToScene( &re );
			}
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

// Waffen, die im Original durchlaufen, solange gefeuert wird (AmbientSound in Unreal, weapon_sound in Quake 2).
// shots: dazu klingt jeder Schuss einzeln
static const struct { byte arms, weapon, alt, shots; const char *loop, *start, *end; } fireLoops[] = {
	{ ERA_Q2, WP_PLASMAGUN, 0, 1, "q2/snd/weapons_hyprbl1a", NULL, "q2/snd/weapons_hyprbd1a" },
	{ ERA_Q2, WP_ERA_SIDEARM, 0, 1, "q2/snd/weapons_chngnl1a", "q2/snd/weapons_chngnu1a", "q2/snd/weapons_chngnd1a" },
	{ ERA_UT, WP_PLASMAGUN, 0, 0, "ut/snd/pulse", NULL, "ut/snd/pulsedown" },
	{ ERA_UT, WP_PLASMAGUN, 1, 0, "ut/snd/pulsealt", NULL, "ut/snd/pulsedown" },
	{ ERA_UT, WP_MACHINEGUN, 0, 0, "ut/snd/mini", NULL, "ut/snd/minidown" },
	{ ERA_UT, WP_MACHINEGUN, 1, 0, "ut/snd/minialt", NULL, "ut/snd/minidown" },
	{ ERA_U4, WP_MACHINEGUN, 0, 0, "u4/snd/mini", NULL, "u4/snd/minidown" },
	{ ERA_U4, WP_MACHINEGUN, 1, 0, "u4/snd/minialt", NULL, "u4/snd/minidown" },
	{ ERA_U4, WP_PLASMAGUN, 1, 0, "u4/snd/pulsealt", NULL, NULL },
	{ ERA_U1, WP_MACHINEGUN, 0, 0, "u1/snd/mini", NULL, "u1/snd/minidown" },
	{ ERA_U1, WP_MACHINEGUN, 1, 0, "u1/snd/minialt", NULL, "u1/snd/minidown" },
	{ ERA_TUROK, WP_PLASMAGUN, 0, 0, "tk/snd/pulse", NULL, "tk/snd/pulsedown" },
	{ ERA_EF, WP_LIGHTNING, 0, 0, "ef/snd/sun", NULL, "ef/snd/sundown" },
	{ ERA_EF, WP_LIGHTNING, 1, 0, "ef/snd/sunalt", NULL, "ef/snd/sundown" },
	{ ERA_EF, WP_ERA_SIDEARM, 0, 0, "ef/snd/enforcer", NULL, NULL },
	{ ERA_BLOOD, WP_LIGHTNING, 0, 0, "bl/snd/spray", NULL, NULL },
	{ ERA_TUROK, WP_LIGHTNING, 0, 0, "tk/snd/sun", NULL, NULL },
	{ ERA_UT, WP_ERA_FOUR, 0, 0, "ut/snd/four", NULL, NULL },
	{ ERA_HL, WP_LIGHTNING, 0, 0, "hl/snd/sunrun", "hl/snd/sun", "hl/snd/sundown" },
	{ ERA_B2, WP_LIGHTNING, 0, 0, "b2/snd/sun", NULL, NULL },
	{ ERA_DX, WP_LIGHTNING, 0, 0, "dx/snd/sun", NULL, NULL },
	{ ERA_COUNT, WP_MACHINEGUN, 0, 0, "av/snd/mminirun", "av/snd/mmini", "av/snd/mminidown" },	// der Marine
	{ ERA_COUNT, WP_LIGHTNING, 0, 0, "av/snd/msunrun", "av/snd/msun", "av/snd/msundown" },
	{ ERA_COUNT, WP_ERA_EXTRA, 0, 0, "av/snd/mshock", NULL, "av/snd/mshockdown" },
};

// CG_EraFireSound merkt sich beim Schuss die Schleife, hier läuft sie bis zum Loslassen
static void FireLoop( const centity_t *cent, int era, int sinceFire, qboolean dead ) {
	const entityState_t	*es = &cent->currentState;
	entAnim_t			*a = &anims[es->number];
	int					i = a->loop - 1;

	if ( i < 0 ) {
		return;
	}
	if ( !dead && fireLoops[i].arms == Arms( era, es ) && fireLoops[i].weapon == es->weapon && sinceFire < ( es->eFlags & ( EF_FIRING | EF_ALTFIRE ) ? 400 : 150 ) ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, vec3_origin, Snd( fireLoops[i].loop ) );
		return;
	}
	a->loop = 0;
	if ( fireLoops[i].end && sinceFire < 1000 ) {
		trap_S_StartSound( NULL, es->number, CHAN_AUTO, Snd( fireLoops[i].end ) );
	}
}

// Die Slipstream hat in jeder Ära ein eigenes Modell (tools/slipstream.py). Die Mitte des Rings liegt bei allen an derselben Stelle.
static void SlipGun( refEntity_t *re, int era, float scale, entityState_t *es ) {
	int		i;

	re->hModel = trap_R_RegisterModel( va( "models/slip/%s%s.md3", bg_instagib ? "i_" : "", dirs[era] ) );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorScale( re->axis[i], scale, re->axis[i] );
	}
	re->nonNormalizedAxes = qtrue;
	VectorCopy( re->origin, re->oldorigin );
	CG_AddRefEntityWithPowerups( re, es, TEAM_FREE );
	if ( !( re->renderfx & RF_THIRD_PERSON ) ) {	// die eigene Figur ist nur im Spiegel zu sehen, der Ring wäre es überall
		CG_EraGunLights( re, era, es );
	}
}

// Doom, Duke und Blood: Das Instagib-Gewehr vor der Brust ist ein Bild aus acht Richtungen, 48 Einheiten breit
static void GunSprite( const centity_t *cent, int era, qboolean bright ) {
	vec3_t	at, right, up = { 0, 0, 1 };
	byte	rgba[4];
	int		n = Rotation( cent->lerpOrigin, cent->lerpAngles[YAW] ) - 1;

	AngleVectors( cent->lerpAngles, right, NULL, NULL );
	right[2] = 0;
	VectorNormalize( right );
	VectorMA( cent->lerpOrigin, 15, right, at );
	at[2] += era == ERA_DOOM ? 8 : 15;
	VectorSet( right, -cg.refdef.viewaxis[1][0], -cg.refdef.viewaxis[1][1], 0 );
	VectorNormalize( right );
	LightAt( at, bright, rgba );
	Quad( trap_R_RegisterShader( va( "models/slip/i_%s_r%i", dirs[era], n ) ), at, right, up, -19, 19, -19, 19, 0, 1, 1, rgba );
}

// Die Flagge, wie der Betrachter sie kennt. Alle sind gleich hoch und stehen auf ihrem Ursprung
#define FLAG_FRAMES		48	// wie flaggenBilder in CtfTeile.swift

static qboolean Flag( int team, const vec3_t foot, const vec3_t angles, float scale, const vec3_t light ) {
	refEntity_t	re;
	float		f = cg.time * 0.012f;
	int			i;

	if ( FLAT( CG_ViewEra() ) ) {
		const genPic_t	*g = Pic( va( "%s/FLG%c%i", dirs[CG_ViewEra()], team == TEAM_RED ? 'r' : 'b', ( cg.time / 100 ) & 7 ) );
		vec3_t			right, up = { 0, 0, 1 };
		byte			rgba[4];

		if ( g ) {
			VectorSet( right, -cg.refdef.viewaxis[1][0], -cg.refdef.viewaxis[1][1], 0 );
			VectorNormalize( right );
			LightAt( light, qfalse, rgba );
			Quad( g->shader, foot, right, up, -g->left * scale, ( g->w - g->left ) * scale, ( g->top - g->h ) * scale, g->top * scale, 0, g->s, g->t, rgba );
		}
		return g != NULL;
	}
	memset( &re, 0, sizeof( re ) );
	re.hModel = FlagModel( CG_ViewEra(), team );
	if ( !re.hModel ) {
		return qfalse;
	}
	re.oldframe = (int)f % FLAG_FRAMES;
	re.frame = ( re.oldframe + 1 ) % FLAG_FRAMES;
	re.backlerp = 1 - ( f - (int)f );
	AnglesToAxis( angles, re.axis );
	for ( i = 0 ; scale != 1 && i < 3 ; i++ ) {
		VectorScale( re.axis[i], scale, re.axis[i] );
	}
	re.nonNormalizedAxes = scale != 1;
	VectorCopy( foot, re.origin );
	VectorCopy( foot, re.oldorigin );
	VectorCopy( light, re.lightingOrigin );
	re.renderfx = RF_MINLIGHT | RF_LIGHTING_ORIGIN;
	trap_R_AddRefEntityToScene( &re );
	return qtrue;
}

// Die Flagge auf dem Rücken dessen, der sie trägt. qfalse: Er trägt keine, oder sie sieht aus wie in Quake 3
qboolean CG_EraCarry( centity_t *cent ) {
	const int	p = cent->currentState.powerups, team = p & ( 1 << PW_REDFLAG ) ? TEAM_RED : p & ( 1 << PW_BLUEFLAG ) ? TEAM_BLUE : TEAM_FREE;
	vec3_t		angles, back, foot;

	if ( team == TEAM_FREE || ( cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) ) {
		return qfalse;
	}
	VectorSet( angles, 0, cent->lerpAngles[YAW], 0 );
	AngleVectors( angles, back, NULL, NULL );
	VectorMA( cent->lerpOrigin, -11, back, foot );
	foot[2] -= 6;
	angles[PITCH] = -22;	// schräg nach hinten
	if ( !Flag( team, foot, angles, 0.8f, cent->lerpOrigin ) ) {
		refEntity_t	re;

		if ( EntEra( cent->currentState.number ) == ERA_Q3 ) {
			return qfalse;	// Quake 3 hängt sie seiner Figur selbst um
		}
		memset( &re, 0, sizeof( re ) );
		re.hModel = team == TEAM_RED ? cgs.media.redFlagModel : cgs.media.blueFlagModel;
		VectorMA( cent->lerpOrigin, -16, back, re.origin );
		re.origin[2] += 16;
		angles[PITCH] = 0;
		angles[YAW] += 90;
		AnglesToAxis( angles, re.axis );
		trap_R_AddRefEntityToScene( &re );
	}
	trap_R_AddLightToScene( cent->lerpOrigin, 200, teamColor[team][0], teamColor[team][1], teamColor[team][2] );
	return qtrue;
}

// Wo die Figur ihre Waffe hält. Das steht Bild für Bild im Kopf der umgewandelten Waffenmodelle, als kleinster und größter Punkt
#define HAND_FRAMES	200
static void HandAt( int era, int frame, vec3_t at ) {
	static const char	*guns[ERA_COUNT] = { [ERA_Q2] = "w_railgun", [ERA_UT] = "w_shock", [ERA_U4] = "w_shock", [ERA_TUROK] = "w_eight", [ERA_ET] = "w_ripper", [ERA_EF] = "w_shock", [ERA_HL] = "w_shock", [ERA_U1] = "w_shock", [ERA_B2] = "w_mini", [ERA_AVP] = "w_mini", [ERA_SIN] = "w_sniper", [ERA_DX] = "w_mini" };
	static float		boxes[ERA_COUNT][HAND_FRAMES][14];
	static int			count[ERA_COUNT];
	int					head[27], i;
	fileHandle_t		f;

	if ( !count[era] ) {
		count[era] = -1;
		if ( guns[era] && trap_FS_FOpenFile( va( "gen/%s/%s.md3", dirs[era], guns[era] ), &f, FS_READ ) > (int)sizeof( head ) ) {
			trap_FS_Read( head, sizeof( head ), f );
			if ( head[23] == sizeof( head ) ) {		// die Bilder folgen direkt auf den Kopf
				count[era] = MIN( head[19], HAND_FRAMES );
				trap_FS_Read( boxes[era], count[era] * sizeof( boxes[0][0] ), f );
			}
			trap_FS_FCloseFile( f );
		}
	}
	VectorSet( at, 14, -6, era == ERA_Q1 ? 16 : 10 );		// Quake 1 und Hexen II: dort gehört die Waffe zur Figur
	if ( frame < count[era] ) {
		for ( i = 0 ; i < 3 ; i++ ) {
			at[i] = ( boxes[era][frame][i] + boxes[era][frame][i + 3] ) / 2;
		}
	}
}

// Wohin die Figur läuft, von ihrem Blick aus: 0 nach vorn, 1 rückwärts, 2 nach links, 3 nach rechts
static int Step( const centity_t *cent ) {
	vec3_t	angles, forward, right;
	float	f, r;

	VectorSet( angles, 0, cent->lerpAngles[YAW], 0 );
	AngleVectors( angles, forward, right, NULL );
	f = DotProduct( cent->currentState.pos.trDelta, forward );
	r = DotProduct( cent->currentState.pos.trDelta, right );
	return fabs( r ) > fabs( f ) * 1.5f ? ( r < 0 ? 2 : 3 ) : f < 0;	// schräg gilt als vorwärts oder rückwärts
}

qboolean CG_EraPlayer( centity_t *cent ) {
	static const range_t	q1death[6] = { { 50, 60 }, { 61, 69 }, { 70, 84 }, { 85, 93 }, { 94, 102 }, { 94, 102 } };	// die letzte fiel im Original doppelt so oft
	static const range_t	q2death[3] = { { 178, 183 }, { 184, 189 }, { 190, 197 } };
	static const range_t	utdeath[3] = { { 49, 61 }, { 62, 73 }, { 74, 86 } };
	static const vec3_t		quadTint = { 0.5f, 0.6f, 1 };
	entityState_t	*es = &cent->currentState, look1;
	int				era = EntEra( es->number ), num = es->number, slot = Slot( es->weapon );
	int				legs = es->legsAnim & ~ANIM_TOGGLEBIT, sinceFire, sincePain, sinceDeath, step, frame = -1;
	int				fall = es->frame ? es->frame : 1 + es->clientNum + ( legs >> 1 );	// welche Art zu sterben, siehe player_die
	qboolean		dead = ( es->eFlags & EF_DEAD ) || legs <= BOTH_DEAD3, moving, air, quad = ( es->powerups & ( 1 << PW_QUAD ) ) != 0;
	const look_t	*look = &looks[Arms( era, es )][es->weapon];
	refEntity_t		re;
	vec3_t			angles, feet;
	range_t			r;
	const qboolean	small = !dead && ( es->powerups & ( 1 << PW_SHRUNK ) );

	if ( small && !anims[num].small ) {
		trap_S_StartSound( NULL, num, CHAN_AUTO, Snd( "duke/snd/shrink" ) );
	}
	anims[num].small = small;

	if ( !dead && ( es->powerups & ( 1 << PW_EXILE ) ) && num != cg.snap->ps.clientNum ) {	// ein Verbannter zählt doppelt, das soll man sehen
		VectorCopy( cent->lerpOrigin, feet );
		feet[2] += MINS_Z + 4;
		Ring( feet, axisDefault[2], 26, 1, 255, 150, 40 );
	}
	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( !dead && FLAT( era ) && es->weapon == SLIP_GUN && ( num != cg.snap->ps.clientNum || cg.renderingThirdPerson ) ) {	// Sprites halten nichts in der Hand, hier zeigt der Ring vor der Brust die Waffe
		AngleVectors( cent->lerpAngles, angles, NULL, NULL );
		VectorMA( cent->lerpOrigin, 22, angles, feet );
		feet[2] += 8;
		if ( bg_instagib ) {
			GunSprite( cent, era, cent->muzzleFlashTime && cg.time - cent->muzzleFlashTime < 100 );
		} else {
			CG_EraSlipRing( feet, angles, 6, es );
		}
	}
	sinceFire = cent->muzzleFlashTime ? cg.time - cent->muzzleFlashTime : 99999;
	if ( !dead && sinceFire < 80 && es->weapon == SLIP_GUN ) {
		trap_R_AddLightToScene( cent->lerpOrigin, 200, 0.2f, 0.5f, 0.8f );
	} else if ( !dead && sinceFire < 80 && Flashes( es->weapon, era ) ) {
		trap_R_AddLightToScene( cent->lerpOrigin, 200, 1, 0.8f, 0.4f );
	}
	if ( !dead && quad ) {	// den Träger soll jeder erkennen, gleich in welcher Ära er steckt
		trap_R_AddLightToScene( cent->lerpOrigin, 200 + ( rand() & 31 ), 0.2f, 0.2f, 1 );
	}
	if ( !dead && era == ERA_Q2 && es->weapon == WP_RAILGUN ) {
		trap_S_AddLoopingSound( num, cent->lerpOrigin, vec3_origin, Snd( "q2/snd/weapons_rg_hum" ) );
	} else if ( !dead && era == ERA_HEXEN && es->weapon == WP_LIGHTNING && ( es->eFlags & EF_FIRING ) ) {
		trap_S_AddLoopingSound( num, cent->lerpOrigin, vec3_origin, Snd( "h2/snd/sunhum" ) );
	} else if ( !dead && era == ERA_ET && es->weapon == WP_LIGHTNING && ( es->eFlags & EF_FIRING ) ) {
		trap_S_AddLoopingSound( num, cent->lerpOrigin, vec3_origin, Snd( "et/snd/flame" ) );
	} else if ( !dead && era == ERA_DOOM && es->weapon == WP_ERA_EXTRA && sinceFire > 250 ) {	// die Säge tuckert im Leerlauf
		trap_S_AddLoopingSound( num, cent->lerpOrigin, vec3_origin, Snd( "d/snd/dssawidl" ) );
	} else if ( !dead && era == ERA_UT && es->weapon == WP_ERA_FOUR && sinceFire > 400 ) {
		trap_S_AddLoopingSound( num, cent->lerpOrigin, vec3_origin, Snd( "ut/snd/sawidle" ) );
	}
	FireLoop( cent, era, sinceFire, dead );
	if ( num >= MAX_CLIENTS && anims[num].teleport != ( es->eFlags & EF_TELEPORT_BIT ) ) {	// der Platz gehört jetzt einer anderen Leiche
		anims[num].teleport = es->eFlags & EF_TELEPORT_BIT;
		anims[num].deadTime = 0;
	}
	if ( !dead ) {
		anims[num].deadTime = 0;
	} else if ( !anims[num].deadTime ) {
		// Leichen wandern beim Respawn in eine eigene Entity. Wer schnell zurückkommt, dessen Leiche fällt dort zu Ende
		if ( num < MAX_CLIENTS ) {
			anims[num].diedAt = cg.time;
		}
		anims[num].deadTime = num < MAX_CLIENTS ? cg.time : cg.time - anims[es->clientNum].diedAt < 3000 ? anims[es->clientNum].diedAt : cg.time - 5000;
		if ( era == ERA_HEXEN && es->frame == 100 && num < MAX_CLIENTS ) {	// der Kopf fliegt davon
			fx_t	*f = NewFx( cent->lerpOrigin, 1, 8000 );

			f->model = FigureModel( era, "head", es );
			f->origin[2] += 24;
			f->bounce = f->blood = qtrue;
			VectorSet( f->velocity, crandom() * 120, crandom() * 120, 300 );
			RandomAxis( f );
		}
	}
	if ( num == cg.snap->ps.clientNum && !cg.renderingThirdPerson && FLAT( era ) ) {
		return qtrue;	// Sprites kennen kein "nur im Spiegel"
	}
	sinceDeath = cg.time - anims[num].deadTime;
	sincePain = cent->pe.painTime ? cg.time - cent->pe.painTime : 99999;
	moving = es->pos.trDelta[0] * es->pos.trDelta[0] + es->pos.trDelta[1] * es->pos.trDelta[1] > 40 * 40;
	air = es->groundEntityNum == ENTITYNUM_NONE;
	spriteSize = small ? SHRUNK_SIZE : 1;

	if ( era == ERA_DOOM ) {
		char		name[16];
		const char	*body = TeamOf( es->clientNum ) == TEAM_RED ? "PLY2" : TeamOf( es->clientNum ) == TEAM_BLUE ? "PLYB" : doomBodies[Figure( es )];

		VectorCopy( cent->lerpOrigin, feet );
		feet[2] += MINS_Z;
		if ( dead ) {
			frame = sinceDeath / ( 10 * TIC );
			Com_sprintf( name, sizeof( name ), "d/%s%c0", body, 'H' + ( frame > 6 ? 6 : frame ) );
		} else {
			int c = moving ? 'A' + (int)( cg.time / ( 4 * TIC ) ) % 4 : 'A';
			if ( sincePain < 8 * TIC ) {
				c = 'G';
			} else if ( sinceFire < 6 * TIC ) {
				c = 'F';
			} else if ( sinceFire < 12 * TIC ) {
				c = 'E';
			}
			Com_sprintf( name, sizeof( name ), "d/%s%c%i", body, c, Rotation( cent->lerpOrigin, cent->lerpAngles[YAW] ) );
		}
		Sprite( name, feet, !dead && sinceFire < 6 * TIC, quad ? quadTint : NULL, 0 );
	} else if ( era == ERA_DUKE ) {	// Aktionen des Spielers aus GAME.CON
		static const char	*walks[3] = { "PLAY", "PIGS", "LIZS" }, *falls[3] = { "DEAD", "PIGD", "LIZD" };
		char				name[16];
		int					fig = Figure( es );
		const char			*team = TeamOf( es->clientNum ) == TEAM_RED ? "r" : TeamOf( es->clientNum ) == TEAM_BLUE ? "b" : "";

		VectorCopy( cent->lerpOrigin, feet );
		feet[2] += MINS_Z;
		if ( dead || sincePain < 380 ) {
			frame = dead ? sinceDeath / 170 : 0;
			Com_sprintf( name, sizeof( name ), "duke/%s%s%c0", team, falls[fig], 'A' + ( frame > 5 ? 5 : frame ) );
		} else {
			int c = air ? ( es->pos.trDelta[2] > 0 ? 'G' : 'H' ) : !slot && sinceFire < 300 ? 'F' : moving ? 'B' + ( cg.time / 115 ) % 4 : 'A';
			Com_sprintf( name, sizeof( name ), "duke/%s%s%c%i", team, walks[fig], c, Rotation( cent->lerpOrigin, cent->lerpAngles[YAW] ) );
		}
		Sprite( name, feet, !dead && sinceFire < 100, quad ? quadTint : NULL, 0 );
	} else if ( era == ERA_BLOOD ) {	// Stehen A, Schritte B bis G, Angriff H, Schmerz I; im Fallen sieben Bilder
		static const char	*bodies[3] = { "CAL", "CUL", "ZOM" };
		char				name[20];
		const char			*team = TeamOf( es->clientNum ) == TEAM_RED ? "r" : TeamOf( es->clientNum ) == TEAM_BLUE ? "b" : "";

		VectorCopy( cent->lerpOrigin, feet );
		feet[2] += MINS_Z;
		if ( dead ) {
			frame = sinceDeath / 130;
			Com_sprintf( name, sizeof( name ), "bl/%s%sD%c0", team, bodies[Figure( es )], 'A' + ( frame > 6 ? 6 : frame ) );
		} else {
			int c = sincePain < 250 ? 'I' : sinceFire < 200 ? 'H' : moving ? 'B' + ( cg.time / 100 ) % 6 : 'A';
			Com_sprintf( name, sizeof( name ), "bl/%s%sS%c%i", team, bodies[Figure( es )], c, Rotation( cent->lerpOrigin, cent->lerpAngles[YAW] ) );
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
		} else if ( MESH( era ) ) {
			if ( dead ) {
				r = utdeath[era == ERA_DX ? ( CG_PointContents( cent->lerpOrigin, -1 ) & MASK_WATER ) ? 2 : ( es->clientNum + ( legs >> 1 ) ) & 1 : era != ERA_HEXEN ? ( es->clientNum + ( legs >> 1 ) ) % 3 : es->frame == 100 ? 2 : ( es->clientNum + ( legs >> 1 ) ) & 1];
				frame = Once( r, sinceDeath, 10 );
				frame = frame < 0 ? r.last : frame;
			} else if ( sincePain < 150 ) {
				frame = 23;
			} else if ( air && ( CG_PointContents( cent->lerpOrigin, -1 ) & MASK_WATER ) ) {
				frame = Loop( (range_t){ 42, 47 }, 6 );
			} else if ( air ) {
				frame = es->pos.trDelta[2] < -100 ? 48 : 22;
			} else if ( moving && ( step = Step( cent ) ) ) {	// rückwärts, links, rechts
				frame = Loop( (range_t){ 18 + 6 * step, 23 + 6 * step }, era == ERA_HEXEN ? 10 : 17 );
			} else {
				r = moving ? ( sinceFire < 400 ? (range_t){ 13, 18 } : (range_t){ 7, 12 } ) : sinceFire < 300 ? (range_t){ 19, 21 } : (range_t){ 0, 6 };
				frame = Loop( r, moving ? ( era == ERA_HEXEN ? 10 : 17 ) : sinceFire < 300 ? 15 : 6 );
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
		if ( small ) {
			int	k;

			for ( k = 0 ; k < 3 ; k++ ) {
				VectorScale( re.axis[k], SHRUNK_SIZE, re.axis[k] );
			}
			re.nonNormalizedAxes = qtrue;
			re.origin[2] += MINS_Z * ( 1 - SHRUNK_SIZE );
			VectorCopy( re.origin, re.oldorigin );
		}
		re.renderfx = RF_LIGHTING_ORIGIN | RF_MINLIGHT;
		if ( num == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
			re.renderfx |= RF_THIRD_PERSON;
		}
		re.hModel = FigureModel( era, "player", es );
		re.customSkin = TeamSkin( era, es );
		if ( era == ERA_Q1 ) {	// dort leuchtete der Träger, eine Hülle hatte er nicht
			look1 = *es;
			look1.powerups &= ~( 1 << PW_QUAD );
			es = &look1;
		}
		CG_AddRefEntityWithPowerups( &re, es, TEAM_FREE );
		re.customSkin = 0;
		if ( !dead && look->hold ) {
			re.hModel = FigureModel( era, look->hold, es );
			CG_AddRefEntityWithPowerups( &re, es, TEAM_FREE );
		}
		if ( !dead && es->weapon == SLIP_GUN ) {
			vec3_t	hand, old;
			int		k;

			HandAt( era, re.frame, hand );
			HandAt( era, re.oldframe, old );
			for ( k = 0 ; k < 3 ; k++ ) {
				VectorMA( re.origin, hand[k] + ( old[k] - hand[k] ) * re.backlerp, re.axis[k], re.origin );
			}
			if ( bg_instagib ) {	// der Griff des Gewehrs liegt weiter hinten als die Mitte der Waffe, nach der HandAt geht
				VectorMA( re.origin, era == ERA_AVP ? -16 : era == ERA_Q1 ? -10 : era == ERA_ET || era == ERA_SIN || era == ERA_DX ? -8 : era == ERA_HEXEN ? -3 : 0, re.axis[0], re.origin );
				re.origin[2] += era == ERA_HEXEN ? 7 : era == ERA_Q1 ? -11 : era == ERA_AVP ? -9 : 0;
			}
			angles[PITCH] = cent->lerpAngles[PITCH];
			AnglesToAxis( angles, re.axis );
			re.frame = re.oldframe = 0;
			SlipGun( &re, era, 0.8f, es );
		}
	}
	spriteSize = 1;
	if ( !dead && ( num != cg.snap->ps.clientNum || cg.renderingThirdPerson ) ) {
		Shield( es, cent->lerpOrigin, cent->lerpAngles, 100 );
		CG_EraCarry( cent );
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
	const char	*q2, *ut, *duke, *blood;
} items[] = {
	{ "item_armor_shard", "BON2ABCDCB", "armor", 0, 0.5f, "shard", "shard", "s54k", "s2628k" },
	{ "item_armor_combat", "ARM1AB", "armor", 1, 1, "combat", "thigh", "s54", "s2628" },
	{ "item_armor_body", "ARM2AB", "armor", 2, 1, "body", "armor", "s54", "s2594" },
	{ "item_health_small", "BON1ABCDCB", "b_bh10", 0, 0.5f, "stimpack", "vial", "s51", "s519k" },
	{ "item_health", "STIMA", "b_bh10", 0, 1, "medium", "medbox", "s52", "s2169" },
	{ "item_health_large", "MEDIA", "b_bh25", 0, 1, "large", "medbox_l", "s53", "s519" },
	{ "item_health_mega", "SOULABCDCB", "b_bh100", 0, 1, "mega", "keg", "s100", "s2433" },
	{ "item_quad", "PSTRA", "quaddama", 0, 1, "quaddama", "udamage", "s55", "s829" },
	{ "ammo_bullets", "AMMOA", "b_nail1", 0, 1, "bullets", "a_mini", "s41", "s817" },
	{ "ammo_shells", "SBOXA", "b_shell1", 0, 1, "shells", "a_flak", "s49", "s812" },
	{ "ammo_cells", "CELPA", "b_nail0", 0, 1, "cells", "a_pulse", "s37", "s548" },
	{ "ammo_rockets", "BROKA", "b_rock1", 0, 1, "rockets", "a_rocket", "s44", "s801" },
	{ "ammo_grenades", "BROKA", "b_rock1", 0, 1, "grenades", "a_bio", "s47", "s809" },
	{ "ammo_slugs", "CELPA", "b_nail0", 0, 1, "slugs", "a_sniper", "s42", "s525" },
	{ "ammo_lightning", "CELPA", "b_nail0", 0, 1, "cells", "a_shock", "s37", "s618" },
	{ "ammo_bfg", "CELPA", "b_nail0", 0, 1, "cells", "a_war", "s42", "s820" },
};

// Grad je Sekunde. Quake 1: EF_ROTATE steckt im Modell, Quake 2: in g_items.c, Unreal: RotationRate
static float ItemSpin( int era, const gitem_t *item ) {
	const itemType_t	type = item->giType;
	static const float	spin[ERA_COUNT][4] = {	// Waffe, Rüstung, Gesundheit, Verstärker. Munition drehte sich nur in Hexen II
		[ERA_Q1] = { 100, 100, 0, 100 }, [ERA_Q2] = { 100, 100, 0, 100 }, [ERA_UT] = { 27.5f, 0, 0, 27.5f }, [ERA_U1] = { 27.5f, 0, 0, 27.5f }, [ERA_U4] = { 180, 132, 132, 132 }, [ERA_TUROK] = { 100, 100, 100, 100 }, [ERA_HEXEN] = { 100, 100, 100, 100 }, [ERA_EF] = { 0, 150, 0, 0 } };

	if ( era == ERA_U4 && type == IT_HEALTH && item->quantity == 100 ) {
		return 11;
	}
	return type == IT_WEAPON ? spin[era][0] : type == IT_ARMOR ? spin[era][1] : type == IT_HEALTH ? spin[era][2] : type == IT_AMMO && era != ERA_HEXEN ? 0 : spin[era][3];
}

// So hoch über dem Boden sitzt der Nullpunkt des Modells, unten und oben sind seine Grenzen. Werte aus den Spieldateien, shortcut: Turok 2 geschätzt
static float ItemLift( int era, const gitem_t *item, const centity_t *cent, float low, float high ) {
	const itemType_t	type = item->giType;
	const float			mid = ( low + high ) / 2;

	switch ( era ) {
	case ERA_Q1:	return type == IT_POWERUP ? 24 : 0;		// Waffen und Rüstungen schweben schon im Modell
	case ERA_Q2:	return ITEM_RADIUS;
	case ERA_HEXEN:	return 38 + 5.5f * sin( cent->lerpOrigin[0] + cent->lerpOrigin[1] + ( cg.time & 0xfffff ) * 0.003f );
	case ERA_U4:	return type == IT_AMMO ? -low : ( type == IT_WEAPON ? 30 : type == IT_HEALTH && item->quantity == 5 ? 18 : type == IT_POWERUP || item->quantity == 100 ? 36 : 28 ) - mid;	// über ihren Sockeln, ein Viertel tiefer als im Original
	case ERA_EF:	return type == IT_WEAPON ? 23 : -low;
	case ERA_TUROK:	return ( type == IT_AMMO ? 0 : 6 ) - low;
	case ERA_UT:
	case ERA_U1:	return ( type == IT_POWERUP ? 6 : type == IT_ARMOR && era == ERA_UT ? item->quantity == 100 ? 5 : 11 : type == IT_WEAPON ? 1 : 0 ) - low;
	}
	return -low;
}

#define CLEAR	10		// so hoch schwebt auf fremden Maps alles mindestens, sonst verdecken es Sockel und Unebenheiten

// Auf fremden Maps wächst, was dort neben den anderen Funden unterginge, und schrumpft, was sie erschlägt
static float ItemGrow( const gitem_t *item, float a, float b ) {	// die zwei längsten Seiten
	const float		size = a + b;
	const qboolean	compact = MIN( a, b ) > 0.34f * MAX( a, b );	// Granate, Dynamit, Mine: nicht so lang wie ein Gewehr
	const qboolean	big = item->giType == IT_POWERUP || item->quantity == 100;
	const float		least = item->giType == IT_WEAPON ? compact ? 34 : 50 : big ? 40 : 24, most = item->giType == IT_WEAPON ? 80 : big ? 70 : 55;

	return size <= 0 ? 1 : size > most ? most / size : Com_Clamp( 1, 3, least / size );
}

static void ItemSprite( const char *name, const gitem_t *item, const centity_t *cent, vec3_t feet, qboolean bright, qboolean home ) {
	const genPic_t	*g = Pic( name );
	float			low;

	if ( !g ) {
		return;
	}
	spriteSize = home ? 1 : ItemGrow( item, g->w, g->h );
	low = ( g->top - g->h ) * spriteSize;
	if ( home ) {
		feet[2] -= MIN( 0, low );
	} else if ( cent->currentState.groundEntityNum ) {
		feet[2] += CLEAR - low;
	} else {
		feet[2] += ITEM_RADIUS - low - g->h * spriteSize / 2;
	}
	Sprite( name, feet, bright, NULL, 0 );
	spriteSize = 1;
}

static const char *DoomClip( int tag ) {	// ein einzelnes Magazin statt der Kiste
	return tag == WP_MACHINEGUN ? "CLIPA" : tag == WP_SHOTGUN ? "SHELA" : tag == WP_ROCKET_LAUNCHER ? "ROCKA" : "CELLA";
}

// Auf fremden Maps: groß genug, frei über dem Boden, dreht sich um die eigene Mitte. Was flach liegt, steht auf
static void ItemAway( int era, const gitem_t *item, const centity_t *cent, refEntity_t *re, const vec3_t mins, const vec3_t maxs, float *scale, vec3_t feet ) {
	const float	lift = ItemLift( era, item, cent, mins[2] * *scale, maxs[2] * *scale ) + ( mins[2] + maxs[2] ) / 2 * *scale;
	vec3_t		size, old;
	int			i, up = 2;
	float		longest;

	VectorSubtract( maxs, mins, size );
	longest = MAX( size[0], MAX( size[1], size[2] ) );
	*scale *= ItemGrow( item, longest * *scale, ( size[0] + size[1] + size[2] - longest - MIN( size[0], MIN( size[1], size[2] ) ) ) * *scale );
	i = size[0] < size[1] ? 0 : 1;
	if ( size[2] < size[i] / 2 ) {
		up = i;
		VectorCopy( re->axis[i], old );
		VectorCopy( re->axis[2], re->axis[i] );
		VectorNegate( old, re->axis[2] );
	}
	feet[2] += cent->currentState.groundEntityNum ? MAX( lift, MAX( item->giType == IT_WEAPON ? 22 : 0, CLEAR + size[up] * *scale / 2 ) ) : ITEM_RADIUS;
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( feet, -( mins[i] + maxs[i] ) / 2 * *scale, re->axis[i], feet );
	}
}

qboolean CG_EraItem( centity_t *cent ) {
	int			i, era = CG_ViewEra();
	const gitem_t *item = &bg_itemlist[cent->currentState.modelindex];
	const char	*classname = item->classname, *art;
	int			gun = BG_ItemGun( &cent->currentState, cg.snap->ps.generic1, cg.snap->ps.stats[STAT_WEAPONS] );
	refEntity_t	re;
	vec3_t		mins, maxs, feet;
	float		scale, spin = ItemSpin( era, item );
	qboolean	home = era == bg_mapEra, here = home && !cent->currentState.modelindex2, hangs;

	if ( item->giType == IT_TEAM ) {
		VectorCopy( cent->lerpOrigin, feet );
		feet[2] -= ITEM_RADIUS;
		VectorSet( mins, 0, cent->currentState.angles[YAW], 0 );
		return ( item->giTag == PW_REDFLAG || item->giTag == PW_BLUEFLAG ) && Flag( item->giTag == PW_REDFLAG ? TEAM_RED : TEAM_BLUE, feet, mins, 1, cent->lerpOrigin );
	}
	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( gun ) {
		i = -1;
		art = looks[ViewArms()][gun].ground;
		if ( !art && item->giType == IT_AMMO ) {
			gun = 0;	// Quake 2s Handgranaten: Die Waffe ist die Munition
		}
	}
	if ( gun ) {
		if ( !art ) {
			return qfalse;
		}
		if ( era == ERA_Q1 && cent->currentState.modelindex2 == 1 && Model( era, "backpack" ) ) {
			art = "backpack";	// wer starb, ließ in Quake 1 einen Rucksack fallen
		}
	} else {
		if ( item->giType == IT_AMMO && !( era == ERA_HEXEN && bg_arsenal ) ) {	// Munition, die es in dieser Welt nicht gibt, sieht aus wie die, die man dafür bekommt
			int	cost;
			switch ( BG_EraPool( BG_ItemWeapon( &cent->currentState, cg.snap->ps.generic1 ), cg.snap->ps.generic1, &cost ) ) {
			case WP_ERA_SIDEARM:
			case WP_MACHINEGUN:			classname = "ammo_bullets"; break;
			case WP_SHOTGUN:			classname = "ammo_shells"; break;
			case WP_ROCKET_LAUNCHER:	classname = "ammo_rockets"; break;
			case WP_GRENADE_LAUNCHER:	classname = "ammo_grenades"; break;
			case WP_RAILGUN:			classname = "ammo_slugs"; break;
			case WP_ERA_EXTRA:
			case WP_LIGHTNING:			classname = "ammo_lightning"; break;
			case WP_BFG:				classname = "ammo_bfg"; break;
			case WP_ERA_SHOTGUN:		classname = era == ERA_EF ? "ammo_cells" : "ammo_shells"; break;
			default:					classname = "ammo_cells"; break;
			}
		}
		for ( i = 0 ; i < ARRAY_LEN( items ) && strcmp( items[i].classname, classname ) ; i++ ) {
		}
		if ( i == ARRAY_LEN( items ) ) {
			return qfalse;
		}
		art = era == ERA_DOOM ? !bg_pureDoom ? items[i].doom : DOOM_PACK( item->giType, item->giTag ) ? "BPAKA" : item->giType == IT_AMMO && cent->currentState.generic1 ? DoomClip( item->giTag ) : items[i].doom : era == ERA_Q1 ? items[i].q1 : MESH( era ) ? items[i].ut : era == ERA_DUKE ? items[i].duke : era == ERA_BLOOD ? items[i].blood : items[i].q2;
		if ( IS_MARINE( cg.snap->ps.generic1 ) && !strncmp( art, "a_", 2 ) ) {	// der Marine findet Magazine statt Energie
			art = va( "a_m%s", art + 2 );
		}
	}
	VectorCopy( cent->lerpOrigin, feet );
	feet[2] -= ITEM_RADIUS;
	if ( BUILD( era ) ) {
		if ( here && cent->currentState.time2 >> 8 ) {
			art = va( "s%i", cent->currentState.time2 >> 8 );
		}
		ItemSprite( va( "%s/%s", dirs[era], art ), item, cent, feet, qfalse, home );
		return qtrue;
	}
	if ( era == ERA_DOOM ) {
		const char	*seq = art;
		char		name[16];
		Com_sprintf( name, sizeof( name ), "d/%.4s%c0", seq, seq[4 + (int)( cg.time / ( 6 * TIC ) ) % ( strlen( seq ) - 4 )] );
		ItemSprite( name, item, cent, feet, seq[0] == 'S' && seq[1] == 'O', home );
		return qtrue;
	}
	memset( &re, 0, sizeof( re ) );
	re.hModel = Model( era, art );
	scale = era == ERA_Q1 && i >= 0 ? items[i].scale : 1;
	hangs = here && ( UNREAL( era ) || era == ERA_DX ) && !cent->currentState.groundEntityNum;	// im Regal oder in der Luft, siehe Fund.swift
	if ( !home && !spin ) {
		spin = 100;
	}
	VectorSet( mins, 0, spin ? AngleNormalize360( ( cg.time & 0xfffff ) * 0.001f * spin ) : cent->currentState.angles[YAW], 0 );
	if ( hangs && !spin ) {
		VectorCopy( cent->currentState.angles, mins );
	}
	AnglesToAxis( mins, re.axis );
	trap_R_ModelBounds( re.hModel, mins, maxs );
	if ( home ) {
		feet[2] += hangs ? ITEM_RADIUS : ItemLift( era, item, cent, mins[2] * scale, maxs[2] * scale );
	} else {
		ItemAway( era, item, cent, &re, mins, maxs, &scale, feet );
	}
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
		if ( cent->currentState.generic1 != TIER_LIGHT ) {	// das Modell selbst ist grün
			re.customShader = trap_R_RegisterShader( va( "gen/q1/%s%i", items[i].q1, items[i].skin ) );
		}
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

// Geschosse aus Enemy Territory. Was es dort nicht gab, ist eine Leuchtspur
static void EtMissile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	refEntity_t			re;
	const char			*model = slot == 4 ? "rocket" : slot == 6 ? "warhead" : slot != 5 ? NULL : es->frame == ERA_SHELL ? "chunk" : "gel";

	memset( &re, 0, sizeof( re ) );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	if ( !model ) {
		static const byte	glow[4] = { 255, 200, 110, 230 };
		re.reType = RT_SPRITE;
		re.radius = 4;
		re.customShader = dotShader;
		memcpy( re.shaderRGBA, glow, 4 );
		trap_R_AddRefEntityToScene( &re );
		return;
	}
	if ( slot != 5 || es->frame == ERA_SHELL ) {
		Trail( cent, at, ERA_ET, qfalse );
	}
	if ( slot != 5 ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( slot == 4 ? "et/snd/rocketfly" : "et/snd/shellfly" ) );
	}
	if ( slot == 4 ) {
		trap_R_AddLightToScene( at, 200, 1, 0.75f, 0.3f );
	}
	re.hModel = Model( ERA_ET, model );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	if ( slot == 5 && es->frame != ERA_SHELL ) {	// die Handgranate überschlägt sich, bis sie liegt
		vec3_t	angles = { es->pos.trType == TR_STATIONARY ? 90 : ( cg.time / 2 ) % 360, 0, 0 };
		if ( es->pos.trType != TR_STATIONARY ) {
			angles[YAW] = YawOf( es->pos.trDelta );
		}
		AnglesToAxis( angles, re.axis );
	} else {
		BG_EvaluateTrajectoryDelta( &es->pos, cg.time, re.axis[0] );	// die Mörsergranate neigt sich mit der Flugbahn
		if ( VectorNormalize( re.axis[0] ) == 0 ) {
			re.axis[0][0] = 1;
		}
		RotateAroundDirection( re.axis, 0 );
	}
	trap_R_AddRefEntityToScene( &re );
}

// Mündung der eigenen Waffe, aus den Modellen der Hände (tag_barrel): vorn, links, oben
static void EfMuzzle( int weapon, vec3_t at ) {
	static const vec3_t	tip[ARSENAL] = { [WP_MACHINEGUN] = { 31.8f, -5.4f, -5.3f }, [WP_SHOTGUN] = { 27.3f, -6.1f, -1.1f }, [WP_PLASMAGUN] = { 32.3f, -5.8f, -8.6f }, [WP_LIGHTNING] = { 28.4f, -6.4f, -8.4f },
		[WP_RAILGUN] = { 43.5f, -8.5f, -0.6f }, [WP_ERA_SHOTGUN] = { 67.5f, -15.5f, -8.2f }, [WP_ERA_SIDEARM] = { 53.4f, -9.4f, -14.8f }, [WP_ERA_EXTRA] = { 32.5f, -8.2f, -10 },
		[WP_ERA_FOUR] = { 41, -5.4f, -8.1f }, [WP_ERA_FIVE] = { 40, -26, -2.2f } };
	int			i;

	VectorCopy( cg.refdef.vieworg, at );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( at, tip[weapon][i], cg.refdef.viewaxis[i], at );
	}
}

// Geschosse aus Elite Force II: Lichter, nur die Granaten sind Modelle
static void EfMissile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	const float			turn = cg.time * 0.006f;
	const char			*fly = NULL;
	refEntity_t			re;

	if ( es->weapon == WP_ERA_FOUR && es->EF_LOOK == 5 ) {	// Romulan Disruptor, je nach Ladung
		fly = "disfly";
		Card( "ef/stern", at, 14 + 6 * es->frame + 2 * sin( cg.time * 0.02f ), turn, 0.35f, 1, 0.4f );
		Card( "ef/ring", at, 5 + 2 * es->frame, -2 * turn, 0.5f, 1, 0.5f );
		trap_R_AddLightToScene( at, 130 + 40 * es->frame, 0.3f, 1, 0.35f );
	} else if ( es->weapon == WP_ERA_FIVE && es->generic1 == ERA_EF ) {	// Drull Staff
		fly = "stafffly";
		Card( "ef/drull", at, 16, turn, 1, 1, 1 );
		trap_R_AddLightToScene( at, 170, 0.6f, 0.5f, 1 );
	} else if ( slot == 4 ) {			// Quantentorpedo
		fly = "rocketfly";
		Card( "ef/stern", at, 34 + 4 * sin( cg.time * 0.02f ), turn, 0.5f, 0.6f, 1 );
		Card( "ef/ring", at, 11, -2 * turn, 0.7f, 0.8f, 1 );
		trap_R_AddLightToScene( at, 240, 0.35f, 0.5f, 1 );
	} else if ( slot == 6 ) {	// Kugel des Radiation Disruptor
		fly = "shellfly";
		Card( "ef/kugel", at, 34 + 3 * sin( cg.time * 0.015f ), turn, 1, 0.8f, 0.5f );
		Card( "ef/glut", at, 60, -turn, 1, 0.55f, 0.2f );
		trap_R_AddLightToScene( at, 300, 1, 0.5f, 0.15f );
	} else if ( slot == 5 ) {
		Trail( cent, at, ERA_EF, qfalse );
		memset( &re, 0, sizeof( re ) );
		VectorCopy( at, re.origin );
		VectorCopy( at, re.oldorigin );
		re.hModel = Model( ERA_EF, es->frame == ERA_SHELL ? "chunk" : "gel" );
		re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
		if ( VectorNormalize2( es->pos.trDelta, re.axis[0] ) == 0 ) {
			re.axis[0][0] = 1;
		}
		RotateAroundDirection( re.axis, es->pos.trType == TR_STATIONARY ? 0 : cg.time / 2 );
		trap_R_AddRefEntityToScene( &re );
		return;
	} else if ( es->EF_LOOK == 1 ) {	// Assault Rifle
		Card( "ef/ring2", at, 15, 2 * turn, 1, 1, 1 );
		Card( "ef/spike", at, 14, turn, 0.5f, 0.6f, 1 );
		trap_R_AddLightToScene( at, 160, 0.3f, 0.45f, 1 );
	} else if ( es->EF_LOOK == 3 ) {	// Tetryon Gatling
		Card( "ef/funke", at, 11, 3 * turn, 1, 0.8f, 0.5f );
		trap_R_AddLightToScene( at, 120, 1, 0.45f, 0.15f );
	} else if ( es->EF_LOOK == 4 ) {	// Gaskanister des Arc Launcher
		static int	next[MAX_GENTITIES];

		fly = "gelfly";
		Card( "ef/gas", at, 9, turn, 0.6f, 1, 0.5f );
		if ( cg.time - next[es->number] >= 30 || cg.time < next[es->number] ) {
			next[es->number] = cg.time;
			Glow( "ef/gas", at, 5, 9, 500, 0.35f, 0.7f, 0.25f );
		}
	} else {	// Kompressionsgewehr und alles aus anderen Ären
		Card( "ef/spike", at, es->EF_LOOK == 2 ? 15 : 7, turn, 1, 0.7f, 0.15f );
		trap_R_AddLightToScene( at, es->EF_LOOK == 2 ? 160 : 90, 0.6f, 0.4f, 0.05f );
	}
	if ( fly ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( va( "ef/snd/%s", fly ) ) );
	}
}

// Geschosse aus Half-Life. Was es dort nicht gab, wird zur Hornisse oder zum Leuchtpunkt
static void HlMissile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	const char			*model = slot == 4 ? "rocket" : slot == 5 ? es->frame == ERA_SHELL ? "gel2" : "gel" : slot == 3 ? "star" : slot == 2 ? "chunk" : NULL;
	refEntity_t			re;

	if ( !model ) {
		Card( "hl/glut0", at, slot == 6 ? 40 : 7, cg.time * 0.004f, 1, 0.7f, 0.3f );
		trap_R_AddLightToScene( at, slot == 6 ? 260 : 90, 1, 0.6f, 0.2f );
		return;
	}
	if ( slot == 4 ) {
		Trail( cent, at, ERA_HL, qfalse );
		Card( "hl/glut0", at, 14, 0, 1, 0.8f, 0.5f );
		trap_R_AddLightToScene( at, 200, 1, 0.75f, 0.3f );
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "hl/snd/rocketfly" ) );
	} else if ( slot == 3 ) {	// der rote Schweif der Hornisse
		static int	next[MAX_GENTITIES];

		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "hl/snd/fly" ) );
		if ( cg.time - next[es->number] >= 25 || cg.time < next[es->number] ) {
			next[es->number] = cg.time;
			Glow( "hl/punkt0", at, 3, -2, 500, 0.9f, 0.3f, 0.05f );
		}
	}
	memset( &re, 0, sizeof( re ) );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	re.hModel = Model( ERA_HL, model );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	if ( slot == 5 && es->frame != ERA_SHELL ) {	// die Handgranate überschlägt sich, bis sie liegt
		vec3_t	angles = { es->pos.trType == TR_STATIONARY ? 90 : ( cg.time / 2 ) % 360, 0, 0 };
		if ( es->pos.trType != TR_STATIONARY ) {
			angles[YAW] = YawOf( es->pos.trDelta );
		}
		AnglesToAxis( angles, re.axis );
	} else {
		BG_EvaluateTrajectoryDelta( &es->pos, cg.time, re.axis[0] );
		if ( VectorNormalize( re.axis[0] ) == 0 ) {
			re.axis[0][0] = 1;
		}
		RotateAroundDirection( re.axis, 0 );
	}
	trap_R_AddRefEntityToScene( &re );
}

// Geschosse aus Blood II: leuchtende Bilder, nur Granaten sind Modelle
static void Blood2Missile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	const int			t = cg.time / 70;
	const char			*fly = NULL;
	refEntity_t			re;

	if ( slot == 3 ) {	// Tesla, im zweiten Feuer eine große Kugel
		fly = "teslafly";
		Card( va( es->frame == 1 ? "b2/kugel%i" : "b2/tesla%i", t % ( es->frame == 1 ? 5 : 4 ) ), at, es->frame == 1 ? 34 : 18, 0, 1, 1, 1 );
		trap_R_AddLightToScene( at, es->frame == 1 ? 260 : 150, 0.3f, 0.5f, 1 );
	} else if ( slot == 4 || slot == 7 || ( slot == 5 && es->EF_LOOK == 1 ) ) {	// Napalm und brennendes Insektenspray
		fly = "rocketfly";
		Card( va( "b2/napalm%i", t % 7 ), at, slot == 5 ? 14 : 20, 0, 1, 1, 1 );
		Trail( cent, at, ERA_B2, qfalse );
		trap_R_AddLightToScene( at, 200, 1, 0.65f, 0.25f );
	} else if ( slot == 5 ) {
		fly = "shellfly";
		Trail( cent, at, ERA_B2, qfalse );
		memset( &re, 0, sizeof( re ) );
		VectorCopy( at, re.origin );
		VectorCopy( at, re.oldorigin );
		re.hModel = Model( ERA_B2, "grenade" );
		re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
		BG_EvaluateTrajectoryDelta( &es->pos, cg.time, re.axis[0] );
		if ( VectorNormalize( re.axis[0] ) == 0 ) {
			re.axis[0][0] = 1;
		}
		RotateAroundDirection( re.axis, 0 );
		trap_R_AddRefEntityToScene( &re );
	} else if ( slot == 6 ) {	// Singularität
		fly = "nukefly";
		Card( va( "b2/sing%i", t % 13 ), at, 70, 0, 1, 1, 1 );
		trap_R_AddLightToScene( at, 300, 0.5f, 0.6f, 1 );
	} else if ( slot == 2 ) {	// Leuchtkugel
		static int	next[MAX_GENTITIES];

		fly = "flarefly";
		Card( "b2/funke0", at, 12, cg.time * 0.004f, 1, 1, 1 );
		trap_R_AddLightToScene( at, 180, 1, 0.5f, 0.2f );
		if ( cg.time - next[es->number] >= 25 || cg.time < next[es->number] ) {
			next[es->number] = cg.time;
			Glow( "b2/licht0", at, 5, -3, 350, 0.9f, 0.35f, 0.1f );
		}
	} else {
		Card( "b2/laser0", at, 9, 0, 1, 1, 1 );
		trap_R_AddLightToScene( at, 120, 0.3f, 1, 0.2f );
	}
	if ( fly ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( va( "b2/snd/%s", fly ) ) );
	}
}

// Kam das Geschoss vom Marine? Geschosse anderer Ären sehen aus wie die des Betrachters
qboolean CG_EraMarineShot( const entityState_t *es ) {
	return cg.snap && IS_MARINE( BG_Era( es->generic1 ) == ERA_AVP ? es->generic1 : cg.snap->ps.generic1 );
}

// Aliens versus Predator: Plasma sind leuchtende Bilder, Diskus und Speer Modelle. Fremde Geschosse bekommen, was am nächsten kommt
static void AvpMissile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	const float			turn = cg.time * 0.006f;
	vec3_t				angles = { 0, cg.time % 360, 0 };
	const qboolean		marine = CG_EraMarineShot( es );
	refEntity_t			re;

	if ( !marine && slot == 5 ) {
		Card( "av/kugel", at, 8, turn, 1, 0.6f, 0.25f );
		Trail( cent, at, ERA_AVP, qfalse );
		trap_R_AddLightToScene( at, 120, 1, 0.6f, 0.25f );
		return;
	}
	if ( marine && slot == 4 ) {	// die Rakete brennt hinten
		Card( "av/glanz", at, 12, turn, 1, 0.6f, 0.25f );
		trap_R_AddLightToScene( at, 200, 1, 0.6f, 0.25f );
	}
	if ( marine && ( slot == 4 || slot == 5 ) ) {
		Trail( cent, at, ERA_AVP, qfalse );
	} else if ( marine && slot == 6 ) {	// die Scheibe des Skeeters
		Card( "av/plasma", at, 16, turn, 0.4f, 0.65f, 1 );
		trap_R_AddLightToScene( at, 200, 0.3f, 0.5f, 1 );
	} else if ( slot != 2 && slot != 4 && slot != 8 ) {	// die Pistole grün, die Schulterkanone blau, geladen größer
		const qboolean	green = slot == 1;
		const float		size = slot == 6 ? 34 : slot == 3 ? es->frame == 1 ? 22 : 13 : 9;

		Card( "av/plasma", at, size, turn, green ? 0.35f : 0.4f, green ? 1 : 0.65f, green ? 0.45f : 1 );
		Card( "av/kugel", at, size * 0.5f, 0, 0.9f, 1, 1 );
		trap_R_AddLightToScene( at, 60 + 8 * size, green ? 0.2f : 0.3f, green ? 1 : 0.5f, green ? 0.3f : 1 );
		return;
	}
	memset( &re, 0, sizeof( re ) );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	re.hModel = Model( ERA_AVP, marine && slot != 8 ? slot == 6 ? "mdisk" : slot == 5 ? "mgrenade" : "mrocket" : slot == 4 ? "a_rocket" : "spear" );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	if ( slot == 6 || ( slot == 4 && !marine ) ) {	// der Diskus liegt flach in der Luft und dreht sich
		AnglesToAxis( angles, re.axis );
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "av/snd/discfly" ) );
	} else {
		BG_EvaluateTrajectoryDelta( &es->pos, cg.time, re.axis[0] );
		if ( VectorNormalize( re.axis[0] ) == 0 ) {
			re.axis[0][0] = 1;
		}
		RotateAroundDirection( re.axis, 0 );
	}
	trap_R_AddRefEntityToScene( &re );
}

// Geschosse aus SiN: leuchtende Bilder, Rakete, Granate und Speer sind Modelle
static void SinMissile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	refEntity_t			re;

	if ( slot == 6 ) {	// Quantum Destabilizer
		Card( va( "si/schweif%i", cg.time / 60 % 6 ), at, 60, cg.time * 0.003f, 1, 1, 1 );
		Card( va( "si/orb%i", cg.time / 70 % 4 ), at, 36, 0, 1, 1, 1 );
		trap_R_AddLightToScene( at, 300, 0.5f, 0.7f, 1 );
		return;
	}
	if ( slot != 2 && slot != 4 && slot != 5 ) {	// Pulse Rifle und alles aus anderen Ären
		Card( va( "si/kugel%i", cg.time / 50 % 10 ), at, 14, 0, 1, 1, 1 );
		trap_R_AddLightToScene( at, 140, 0.4f, 0.7f, 1 );
		return;
	}
	memset( &re, 0, sizeof( re ) );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	re.hModel = Model( ERA_SIN, slot == 2 ? "spear" : slot == 4 ? "rocket" : "grenade" );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	BG_EvaluateTrajectoryDelta( &es->pos, cg.time, re.axis[0] );
	if ( VectorNormalize( re.axis[0] ) == 0 ) {
		re.axis[0][0] = 1;
	}
	RotateAroundDirection( re.axis, slot == 5 && es->pos.trType != TR_STATIONARY ? cg.time / 2 : 0 );
	trap_R_AddRefEntityToScene( &re );
	if ( slot == 4 ) {
		Trail( cent, at, ERA_SIN, qfalse );
		Card( "si/licht0", at, 16, 0, 1, 0.7f, 0.35f );
		trap_R_AddLightToScene( at, 200, 1, 0.7f, 0.3f );
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "si/snd/rocketfly" ) );
	}
}

// Geschosse aus Deus Ex: Plasma ist ein leuchtendes Bild, alles andere sind Modelle
static void DxMissile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	const qboolean		dart = es->weapon == WP_ERA_EXTRA || slot == 2;
	refEntity_t			re;

	if ( !dart && ( slot < 4 || slot > 6 ) ) {	// Plasma Rifle und alles aus anderen Ären
		Card( "dx/kugel0", at, 14, cg.time * 0.01f, 1, 1, 1 );
		trap_R_AddLightToScene( at, 140, 0.4f, 1, 0.5f );
		return;
	}
	memset( &re, 0, sizeof( re ) );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	re.hModel = Model( ERA_DX, dart ? "dart" : slot == 4 ? "rocket" : slot == 6 ? "rakete" : "grenade" );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	BG_EvaluateTrajectoryDelta( &es->pos, cg.time, re.axis[0] );
	if ( VectorNormalize( re.axis[0] ) == 0 ) {
		re.axis[0][0] = 1;
	}
	RotateAroundDirection( re.axis, slot == 5 && es->pos.trType != TR_STATIONARY ? cg.time / 2 : 0 );
	trap_R_AddRefEntityToScene( &re );
	if ( !dart && slot != 5 ) {
		Trail( cent, at, ERA_DX, qfalse );
		Card( "dx/licht0", at, slot == 6 ? 24 : 16, 0, 1, 0.7f, 0.35f );
		trap_R_AddLightToScene( at, 200, 1, 0.7f, 0.3f );
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "dx/snd/rocketfly" ) );
	}
}

// Geschosse aus Unreal: Lichtkugeln der Dispersion Pistol und der ASMD, alles andere sind Modelle
static void UnrealMissile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	const qboolean		ball = es->weapon == WP_ERA_EXTRA && UNREAL( es->generic1 ), shell = es->frame == ERA_SHELL;
	refEntity_t			re;
	vec3_t				spin;
	float				size = 1;
	int					i;

	if ( ball || slot == 6 || es->weapon == WP_GAUNTLET ) {	// eine geladene Kugel ist größer
		const qboolean	disp = es->weapon == WP_GAUNTLET;

		Card( va( disp ? "u1/udisp%i" : "u1/ushock%i", ( disp ? 1 : 3 ) + ( cg.time / 60 ) % 3 ), at, disp ? 11 + 3 * Com_Clamp( 0, 5, es->frame ) : slot == 6 ? 40 : 20, 0, 1, 1, 1 );
		trap_R_AddLightToScene( at, 130, disp ? 0.9f : 0.3f, disp ? 1 : 0.4f, disp ? 0.2f : 1 );
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "u1/snd/dispfly" ) );
		return;
	}
	memset( &re, 0, sizeof( re ) );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	re.hModel = Model( ERA_U1, slot == 4 ? "rocket" : slot == 5 ? !shell ? "gel" : es->eFlags & EF_BOUNCE_HALF ? "grenade" : "flakshell" : slot == 2 || slot == 0 ? "blade" : "star" );
	if ( slot == 4 ) {
		Trail( cent, at, ERA_U1, qfalse );
		trap_R_AddLightToScene( at, 200, 1, 0.75f, 0.3f );
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "u1/snd/rocketfly" ) );
	}
	if ( slot == 2 || slot == 0 ) {	// die Klinge liegt flach und kreist
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "u1/snd/bladefly" ) );
		VectorSet( spin, 0, ( cg.time * 2 ) % 360, 0 );
		AnglesToAxis( spin, re.axis );
	} else {
		if ( VectorNormalize2( es->pos.trDelta, re.axis[0] ) == 0 ) {
			re.axis[0][2] = 1;
		}
		RotateAroundDirection( re.axis, 0 );
	}
	if ( slot == 5 && !shell ) {
		size = 1 + es->frame * 0.25f;	// geladenes Gel wächst
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorScale( re.axis[i], size, re.axis[i] );
		}
		re.nonNormalizedAxes = qtrue;
	}
	trap_R_AddRefEntityToScene( &re );
}

// Geschosse aus Blood: alles Bilder, die im Kreis laufen
static void BloodMissile( centity_t *cent, const vec3_t at, int slot ) {
	static const struct { const char *seq; int ms; float r, g, b; } shots[9] = {	// nach Slot
		{ "FLARABCDEF", 60, 1, 0.4f, 0.3f }, { "FLARABCDEF", 60, 1, 0.3f, 0.2f }, { "FLARABCDEF", 60, 1, 0.4f, 0.3f }, { "TESBABCDE", 50, 0.4f, 0.6f, 1 }, { "FIRBABCDEF", 60, 1, 0.7f, 0.3f },
		{ "TNTBABCD", 90 }, { "LEEBAB", 80, 0.6f, 1, 0.4f }, { "FLARABCDEF", 60, 1, 0.4f, 0.3f }, { "FLARABCDEF", 60, 1, 0.4f, 0.3f } };
	const entityState_t	*es = &cent->currentState;
	const char			*seq = shots[slot].seq;
	const qboolean		ball = slot == 3 && es->frame == 1;

	if ( slot == 5 && es->EF_LOOK == 1 ) {	// die geworfene Spraydose
		Sprite( "bl/s618", at, qfalse, NULL, 0 );
		return;
	}
	if ( slot == 5 && es->EF_LOOK == 2 ) {	// Napalm
		slot = 4;
		seq = shots[4].seq;
	}
	if ( ball ) {	// der Kugelblitz ist dreimal so groß
		spriteSize = 3;
	}
	if ( slot == 5 ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "bl/snd/fuse" ) );
	} else {
		trap_R_AddLightToScene( at, slot == 4 ? 220 : 120, shots[slot].r, shots[slot].g, shots[slot].b );
	}
	if ( slot == 4 ) {	// der Feuerball zieht Rauch
		Trail( cent, at, ERA_Q1, qfalse );
	}
	Sprite( va( "bl/%.4s%c0", seq, seq[4 + ( es->pos.trType == TR_STATIONARY ? 0 : cg.time / shots[slot].ms ) % ( strlen( seq ) - 4 )] ), at, slot != 5, NULL, 0 );
	spriteSize = 1;
}

// Geschosse aus Hexen II, je Waffe ein eigenes Modell
static void HexenMissile( centity_t *cent, const vec3_t at, int slot ) {
	const entityState_t	*es = &cent->currentState;
	const qboolean		sun = es->weapon == WP_ERA_EXTRA && UNREAL( es->generic1 );	// Kugel der Shock Rifle
	const char			*model = sun || slot == 3 ? "ball" : slot == 4 ? "rocket" : slot == 5 ? "gel" : slot == 6 ? "warhead" : slot == 8 ? "bore" : slot == 2 ? "arrow" :
		es->weapon == WP_ERA_SIDEARM ? "ice" : es->weapon == WP_ERA_EXTRA ? "blade" : "fire";
	refEntity_t			re;
	vec3_t				spin;
	int					i;

	memset( &re, 0, sizeof( re ) );
	memset( re.shaderRGBA, 255, 4 );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	re.hModel = Model( ERA_HEXEN, model );
	if ( slot == 4 ) {
		Trail( cent, at, ERA_Q1, qfalse );
		trap_R_AddLightToScene( at, 200, 1, 0.6f, 0.25f );
	} else if ( slot == 3 || sun ) {	// eine Kugel mit zwei kreisenden Sternen
		trap_R_AddLightToScene( at, 130, 0.5f, 0.5f, 1 );
		for ( i = 0 ; i < 3 ; i++ ) {
			re.hModel = Model( ERA_HEXEN, i ? "star" : "ball" );
			VectorSet( spin, ( cg.time * ( i ? 0.7f : 0.3f ) ) + i * 90, ( cg.time * ( i & 1 ? 0.5f : -0.4f ) ), i * 45 );
			AnglesToAxis( spin, re.axis );
			trap_R_AddRefEntityToScene( &re );
		}
		return;
	} else if ( slot != 5 && slot != 2 && es->weapon != WP_ERA_EXTRA ) {
		trap_R_AddLightToScene( at, slot == 6 ? 160 : 100, es->weapon == WP_ERA_SIDEARM ? 0.4f : 1, slot == 6 ? 0.4f : 0.7f, es->weapon == WP_ERA_SIDEARM || slot == 6 ? 1 : 0.3f );
	}
	if ( es->weapon == WP_ERA_EXTRA ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "h2/snd/bladefly" ) );
		VectorSet( spin, 0, cg.time * 2 % 360, 0 );	// das Beil liegt flach und kreist
		AnglesToAxis( spin, re.axis );
	} else {
		if ( VectorNormalize2( es->pos.trDelta, re.axis[0] ) == 0 ) {
			re.axis[0][2] = 1;
		}
		RotateAroundDirection( re.axis, slot == 5 || slot == 4 ? cg.time / 3 : 0 );
	}
	trap_R_AddRefEntityToScene( &re );
}

// Capture the Flag: Haken mit Seil oder die Scheibe des Translocators, beide aus der Welt des Betrachters
#define ROPE_LINKS	64

static void Rope( int era, const vec3_t hook, const vec3_t hand ) {
	static const char	*tex[ERA_COUNT] = { "kette", "tau", "kabel", "kette", "kabel", "kabel", "kabel", "sehne", "kette", "kabel", "kabel", "kette", "kabel", "kette", "kette", "kabel", "kabel", "kabel" };
	const qhandle_t		link = ToolModel( era, "chain" );
	const float			period = !strcmp( tex[era], "kette" ) ? 8 : 6;
	vec3_t				d, side, eye, mid;
	byte				rgba[4];
	float				len, step = era == ERA_Q2 ? 32 : 30, at;

	VectorSubtract( hand, hook, d );
	len = VectorNormalize( d );
	if ( len < 4 ) {
		return;
	}
	if ( link ) {	// wie im Original ein Glied hinter dem anderen
		refEntity_t	re;
		vec3_t		angles;

		if ( len / step > ROPE_LINKS ) {
			step = len / ROPE_LINKS;
		}
		memset( &re, 0, sizeof( re ) );
		re.hModel = link;
		vectoangles( d, angles );
		AnglesToAxis( angles, re.axis );
		for ( at = era == ERA_Q1 ? 0 : 16 ; at < len ; at += step ) {	// das Glied von Quake 1 hat den Ursprung am Ende
			VectorMA( hook, at, d, re.origin );
			VectorCopy( re.origin, re.oldorigin );
			trap_R_AddRefEntityToScene( &re );
		}
		return;
	}
	VectorSubtract( cg.refdef.vieworg, hook, eye );
	CrossProduct( d, eye, side );
	if ( VectorNormalize( side ) > 0.01f ) {
		VectorMA( hook, len * 0.5f, d, mid );
		LightAt( mid, qfalse, rgba );
		Quad( trap_R_RegisterShader( va( "models/slip/seil_%s", tex[era] ) ), hook, d, side, 0, len, -1.5f, 1.5f, 0, len / period, 1, rgba );
	}
}

void CG_EraTool( centity_t *cent ) {
	static const char	*pull[ERA_COUNT] = { [ERA_Q2] = "q2/snd/toolzug", [ERA_HEXEN] = "h2/snd/toolzug" };
	const entityState_t	*es = &cent->currentState;
	const int			era = CG_ViewEra(), owner = es->otherEntityNum, porter = BG_EraPorter( es->generic1 );
	const int			team = TeamOf( owner );
	refEntity_t			re;
	vec3_t				hand, angles;

	memset( &re, 0, sizeof( re ) );
	VectorCopy( cent->lerpOrigin, re.origin );
	if ( owner < 0 || owner >= MAX_CLIENTS ) {
		return;
	}
	if ( porter ) {
		VectorSet( angles, 0, es->pos.trType == TR_GRAVITY ? cg.time * 0.7f : 0, 0 );
		trap_R_AddLightToScene( re.origin, 70, teamColor[team][0], teamColor[team][1], teamColor[team][2] );
	} else {
		if ( owner == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
			VectorMA( cg.refdef.vieworg, 8, cg.refdef.viewaxis[0], hand );
			VectorMA( hand, -7, cg.refdef.viewaxis[1], hand );
			VectorMA( hand, -9, cg.refdef.viewaxis[2], hand );
		} else {
			VectorCopy( cg_entities[owner].lerpOrigin, hand );
			hand[2] += 10;
		}
		VectorSubtract( re.origin, hand, re.axis[0] );
		vectoangles( re.axis[0], angles );
		if ( es->eType == ET_GRAPPLE ) {
			if ( pull[era] ) {
				trap_S_AddLoopingSound( es->number, cent->lerpOrigin, vec3_origin, Snd( pull[era] ) );
			}
		} else if ( era == ERA_Q1 ) {
			angles[ROLL] = cg.time * 0.5f;	// der Morgenstern drehte sich im Flug
		}
		Rope( era, re.origin, hand );
	}
	if ( FLAT( era ) ) {
		vec3_t	right, up = { 0, 0, 1 };
		byte	rgba[4];

		VectorSet( right, -cg.refdef.viewaxis[1][0], -cg.refdef.viewaxis[1][1], 0 );
		VectorNormalize( right );
		LightAt( re.origin, qfalse, rgba );
		Quad( trap_R_RegisterShader( va( "models/slip/%s_%s", dirs[era], porter ? "disc" : "hook" ) ), re.origin, right, up, -10, 10, porter ? -6 : -10, porter ? 14 : 10, 0, 1, 1, rgba );
		return;
	}
	re.hModel = ToolModel( era, porter ? "disc" : "hook" );
	AnglesToAxis( angles, re.axis );
	VectorCopy( re.origin, re.oldorigin );
	trap_R_AddRefEntityToScene( &re );
}

void CG_EraToolSound( int num, int what ) {
	static const char	*snd[ERA_COUNT][6] = {	// Schuss, Treffer, Loslassen, Wurf, Zurückholen, geht nicht
		{ "dsdbload", "dsdbcls", "dsdbopn", "dsskeswg", "dsitmbk", "dsoof" },
		{ "tool0", "tool1", "weapons_lock4", "weapons_ax1", "items_itembk2", "buttons_airbut1" },
		{ "tool0", "tool1", "tool2", "weapons_hgrent1a", "items_respawn1", "switches_butn2" },
		{ "weapons/grenade/grenlf1a", "weapons/grenade/hgrenb1a", "weapons/change", "weapons/grenade/grenlf1a", "items/respawn1", "weapons/noammo" },
		{ "bladefly", "bladehit", "button", "tool3", "tool4", "button" },
		{ "shotcock", "kickhit", "button", "weapon", "tele", "button" },
		{ "tool3", "bladehit", "button", "tool3", "tool4", "tool5" },
		{ "bladefly", "bladehit", "button", "bladefly", "respawn", "button" },
		{ "tool0", "tool1", "button", "bladefly", "respawn", "button" },
		{ "shellfly", "bounce", "button", "shellfly", "respawn", "button" },
		{ "change", "ballbounce", "button", "change", "respawn", "noammo" },
		{ "toss", "forkwall", "button", "toss", "respawn", "button" },
		{ "cock", "bolthit", "button", "change", "respawn", "button" },
		{ "bladefly", "bladehit", "button", "bladefly", "respawn", "button" },
		{ "four", "fistwall", "button", "four", "respawn", "button" },
		{ "flak", "spearhit", "button", "eight", "respawn", "button" },
		{ "ripper", "speerhit", "button", "four", "respawn", "empty" },
		{ "shock", "dart", "button", "change", "respawn", "empty" }
	};
	const int			era = CG_ViewEra();

	if ( what >= 0 && what < ARRAY_LEN( snd[0] ) ) {
		trap_S_StartSound( NULL, num, CHAN_ITEM, era == ERA_Q3 ? trap_S_RegisterSound( va( "sound/%s.wav", snd[era][what] ), qfalse ) : Snd( va( "%s/snd/%s", dirs[era], snd[era][what] ) ) );
	}
}

// Bomben, Minen und Snarks mit eigenem Aussehen. qfalse: In dieser Ära sieht so etwas aus wie ihre Granate
static qboolean Bomb( centity_t *cent, const vec3_t from, bomb_t kind, int era ) {
	static const char	*armed[ERA_COUNT] = { [ERA_DUKE] = "duke/snd/tripon", [ERA_BLOOD] = "bl/snd/arm", [ERA_HL] = "hl/snd/trip", [ERA_B2] = "b2/snd/arm", [ERA_SIN] = "si/snd/arm", [ERA_DX] = "dx/snd/arm" };
	const entityState_t	*es = &cent->currentState;
	entAnim_t			*a = &anims[es->number];
	const char			*model = NULL;
	refEntity_t			re;
	vec3_t				normal = { 0, 0, 1 }, at, ahead;
	int					i;

	VectorCopy( from, at );
	if ( es->frame == 2 && a->bomb == 1 && cg.time - a->bombTime < 300 && armed[BG_Era( es->generic1 )] ) {
		trap_S_StartSound( NULL, es->number, CHAN_AUTO, Snd( armed[BG_Era( es->generic1 )] ) );
	}
	a->bomb = es->frame;
	a->bombTime = cg.time;
	if ( kind == BOMB_WIRE ) {
		AngleVectors( es->angles, normal, NULL, NULL );
		if ( es->frame == 2 ) {
			const qboolean	red = es->generic1 != ERA_HL;
			Beam( at, es->origin2, dotShader, 1, red ? 255 : 0, red ? 30 : 214, red ? 20 : 198 );
		}
	}
	if ( es->generic1 == ERA_DX ) {
		const int	left = LAM_FUSE - ( cg.time - es->time2 ), pause = left < 750 ? 100 : 300;

		if ( VectorLengthSquared( es->origin2 ) > 0.5f ) {
			VectorCopy( es->origin2, normal );
		} else if ( left > 0 && left / pause != ( left + cg.frametime ) / pause ) {	// geworfen piept sie, am Ende schneller
			trap_S_StartSound( NULL, es->number, CHAN_AUTO, Snd( "dx/snd/beep" ) );
		}
	}
	if ( era == ERA_DUKE && kind == BOMB_WIRE ) {
		VectorMA( at, 2, normal, at );
		Sprite( "duke/s27", at, qfalse, NULL, 0 );
		return qtrue;
	}
	if ( era == ERA_BLOOD && ( kind == BOMB_PROX || kind == BOMB_REMOTE ) ) {
		if ( es->pos.trType == TR_STATIONARY ) {
			at[2] += 2;		// der Bezugspunkt der Bilder ist ihre Mitte
			Sprite( va( "bl/%s%c0", kind == BOMB_PROX ? "PROX" : "REMO", es->frame == 2 && ( cg.time / 250 ) & 1 ? 'B' : 'A' ), at, qfalse, NULL, 0 );
		} else {
			Sprite( va( "bl/%s%c0", kind == BOMB_PROX ? "PRXB" : "REMB", 'A' + ( cg.time / 90 ) % 4 ), at, qfalse, NULL, 0 );
		}
		return qtrue;
	}
	if ( era == ERA_HL ) {
		model = kind == BOMB_SNARK ? "snark" : kind == BOMB_REMOTE ? "satchel" : "mine";
	} else if ( era == ERA_B2 || era == ERA_SIN ) {
		model = kind == BOMB_REMOTE ? "satchel" : "mine";
	} else if ( ( era == ERA_TUROK || era == ERA_DX ) && kind != BOMB_SNARK ) {
		model = "mine";
	}
	if ( !model ) {
		return qfalse;
	}
	memset( &re, 0, sizeof( re ) );
	re.hModel = Model( era, model );
	re.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	if ( es->pos.trType == TR_STATIONARY ) {
		VectorSet( ahead, cos( es->number ), sin( es->number ), 0 );	// jede liegt anders
	} else {
		VectorSet( ahead, es->pos.trDelta[0], es->pos.trDelta[1], 0 );
	}
	if ( era == ERA_HL && kind != BOMB_SNARK && kind != BOMB_REMOTE ) {	// die Tripmine klebt mit dem Rücken an der Wand
		VectorCopy( normal, re.axis[0] );
		PerpendicularVector( re.axis[1], normal );
		if ( fabs( normal[2] ) < 0.9f ) {
			VectorSet( ahead, -normal[1], normal[0], 0 );
			VectorNormalize2( ahead, re.axis[1] );
		}
		CrossProduct( re.axis[0], re.axis[1], re.axis[2] );
		VectorMA( at, 5.6f, normal, at );
		VectorMA( at, -4.8f, re.axis[2], at );
	} else {
		VectorCopy( normal, re.axis[2] );
		VectorMA( ahead, -DotProduct( ahead, normal ), normal, ahead );
		if ( VectorNormalize2( ahead, re.axis[0] ) == 0 ) {
			PerpendicularVector( re.axis[0], normal );
		}
		CrossProduct( re.axis[2], re.axis[0], re.axis[1] );
		VectorMA( at, era == ERA_TUROK ? 2 : 0, normal, at );
		if ( era == ERA_DX ) {	// das LAM liegt flach auf seiner X-Achse
			VectorCopy( re.axis[2], ahead );
			VectorCopy( re.axis[0], re.axis[2] );
			VectorCopy( ahead, re.axis[0] );
			VectorNegate( re.axis[1], re.axis[1] );
			VectorMA( at, 1.1f, normal, at );
		}
	}
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	for ( i = 0 ; i < 3 && kind == BOMB_REMOTE && era == ERA_HL ; i++ ) {	// der Rucksack ist im Modell so groß wie der halbe Spieler
		VectorScale( re.axis[i], 0.7f, re.axis[i] );
		re.nonNormalizedAxes = qtrue;
	}
	trap_R_AddRefEntityToScene( &re );
	return qtrue;
}

qboolean CG_EraMissile( centity_t *cent ) {
	entityState_t	*es = &cent->currentState;
	int				era = CG_ViewEra(), slot = Slot( es->weapon );
	refEntity_t		re;
	const char		*model;
	vec3_t			at, dir, right, up = { 0, 0, 1 };
	float			side, size = 1;
	int				i;
	const bomb_t	bomb = BG_EraBomb( es->weapon, es->generic1 );
	const int		since = cg.time - ( bomb ? es->time2 : es->pos.trTime );	// Bomben prallen ab, dabei beginnt ihre Bahn von vorn

	if ( bomb ) {
		slot = 5;
	}
	if ( era == ERA_Q3 && slot > 2 && es->weapon != WP_RAILGUN && ( bomb || es->weapon < WP_ERA_FOUR ) ) {	// die Cerebral Bore kennt Quake 3 nicht
		return qfalse;
	}
	// Das Geschoss fliegt genau auf der Blickachse, von hinten sieht man es dort nicht. Gezeigt wird es wie im Original
	// ab der Mündung (Quake 2: rechts unten) und läuft in 0,6 s auf die echte Bahn.
	VectorCopy( cent->lerpOrigin, at );
	side = bomb == BOMB_WIRE ? 0 : Com_Clamp( 0, 1, 1 - since / 600.0f );
	if ( era != ERA_Q3 && side > 0 ) {
		VectorNormalize2( es->pos.trDelta, dir );
		CrossProduct( dir, up, right );
		VectorNormalize( right );
		CrossProduct( right, dir, up );
		VectorMA( at, side * MuzzleSide( era, es->weapon, Distance( es->pos.trBase, cg.refdef.vieworg ) < 200 ? LeftBarrel( es->pos.trTime + 50 ) : es->number & 1 ), right, at );
		VectorMA( at, side * ( FLAT( era ) ? -9 : era == ERA_Q1 ? -6 : -8 ), up, at );
	}
	if ( bomb && Bomb( cent, at, bomb, era ) ) {
		return qtrue;
	}
	if ( slot == 4 && ( era == ERA_Q2 || MESH( era ) ) && era < ERA_HEXEN ) {	// Doom, Quake 1 und Duke schossen stumme Raketen
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( era == ERA_Q2 ? "q2/snd/weapons_rockfly" : va( "%s/snd/rocketfly", dirs[era] ) ) );
	}
	if ( slot == 6 && ( era == ERA_Q2 || UNREAL( era ) ) ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( era == ERA_Q2 ? "q2/snd/weapons_bfg__l1a" : va( "%s/snd/nukefly", dirs[era] ) ) );
	} else if ( era == ERA_UT && slot == 2 ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( "ut/snd/bladefly" ) );
	}
	if ( era == ERA_HEXEN ) {
		HexenMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_ET ) {
		EtMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_EF ) {
		EfMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_HL ) {
		HlMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_U1 ) {
		UnrealMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_B2 ) {
		Blood2Missile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_AVP ) {
		AvpMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_SIN ) {
		SinMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_DX ) {
		DxMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_BLOOD ) {
		BloodMissile( cent, at, slot );
		return qtrue;
	}
	if ( era == ERA_TUROK && ( slot == 0 || slot == 8 ) ) {
		trap_S_AddLoopingSound( es->number, cent->lerpOrigin, es->pos.trDelta, Snd( slot ? "tk/snd/boring" : "tk/snd/bladefly" ) );
	} else if ( slot == 4 ) {
		trap_R_AddLightToScene( at, 200, 1, 0.75f, 0.3f );
	} else if ( slot == 6 ) {
		trap_R_AddLightToScene( at, 260, era == ERA_Q1 ? 1 : 0.3f, era == ERA_Q1 ? 0.6f : era == ERA_TUROK ? 0.5f : 1, era == ERA_TUROK ? 1 : 0.2f );	// die Nuke leuchtet blau
	} else if ( slot == 5 ) {	// Granaten leuchten nicht
	} else if ( UNREAL( era ) && es->weapon == WP_ERA_EXTRA ) {
		trap_R_AddLightToScene( at, 110, 0.6f, 0.4f, 1 );
	} else if ( MESH( era ) ) {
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
		} else if ( es->weapon == WP_ERA_FOUR && es->generic1 == ERA_DUKE ) {
			Sprite( va( "duke/SHRK%c0", 'A' + ( cg.time / 60 ) % 4 ), at, qtrue, NULL, 0 );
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
	if ( ( era == ERA_UT && slot < 4 && slot != 2 ) || ( era == ERA_TUROK && ( slot == 1 || slot == 3 ) ) ) {	// Pulse Gun, Plasma Rifle
		const genPic_t	*g = Pic( era == ERA_UT ? "ut/uplasm0" : "tk/bolt" );
		byte			white[4] = { 255, 255, 255, 255 };
		if ( g ) {
			VectorNegate( cg.refdef.viewaxis[1], right );
			Quad( g->shader, at, right, cg.refdef.viewaxis[2], -g->w * 0.4f, g->w * 0.4f, -g->h * 0.4f, g->h * 0.4f, 0, g->s, g->t, white );
		}
		return qtrue;
	}
	if ( MESH( era ) ) {
		if ( slot == 4 || slot == 6 ) {
			Trail( cent, at, era, qfalse );
		}
		if ( slot == 5 && era != ERA_TUROK ) {
			size = es->frame == ERA_SHELL ? 2 : 1 + es->frame * 0.25f;	// geladenes Gel wächst
		}
		model = slot == 5 ? es->frame == ERA_SHELL && era != ERA_TUROK ? "chunk" : "gel" : slot == 6 ? "warhead" : slot == 4 ? "rocket" : era == ERA_U4 ? "link" : era == ERA_TUROK && slot == 8 ? "bore" : "blade";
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
	RotateAroundDirection( re.axis, slot > 4 && !UNREAL( era ) ? cg.time / ( slot == 8 ? 1 : 4 ) : 0 );
	if ( ( era == ERA_UT && slot == 2 ) || ( era == ERA_TUROK && ( slot == 0 || slot == 2 ) ) ) {	// das Sägeblatt liegt flach und kreist um seine Achse
		VectorSet( dir, 0, ( cg.time * 2 ) % 360, 0 );
		AnglesToAxis( dir, re.axis );
	}
	if ( slot < 4 && !MESH( era ) ) {	// die Originale sind nur 1,5 Einheiten dick und bei 1500 Einheiten/s kaum zu sehen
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

// Schuss aus Elite Force II, der sofort trifft: ein Lichtstrahl ab der Mündung
static void EfShot( const vec3_t from, const vec3_t to, int weapon ) {
	static const struct { const char *pic; float width; int life; byte r, g, b; } shots[ARSENAL] = {
		[WP_MACHINEGUN] = { "burst", 1.6f, 130, 255, 255, 255 }, [WP_SHOTGUN] = { "assault", 1.5f, 170, 255, 255, 255 }, [WP_PLASMAGUN] = { "phaser", 2.6f, 200, 255, 255, 255 },
		[WP_RAILGUN] = { "phaser", 2.2f, 600, 255, 220, 180 }, [WP_ERA_SHOTGUN] = { "arc", 4, 150, 255, 255, 255 }, [WP_ERA_SIDEARM] = { "tetryon", 1.5f, 90, 255, 255, 255 }, [WP_ERA_EXTRA] = { "imod", 2.6f, 320, 255, 255, 255 },
		[WP_ERA_FOUR] = { "phaser", 2, 150, 90, 255, 100 } };
	const int	w = weapon >= 0 && weapon < ARSENAL && shots[weapon].pic ? weapon : WP_MACHINEGUN;
	vec3_t		at;

	VectorCopy( from, at );
	if ( !cg.renderingThirdPerson && Distance( from, cg.refdef.vieworg ) < 60 ) {
		EfMuzzle( w, at );
	}
	Ray( at, to, trap_R_RegisterShader( va( "gen/ef/beam/%s", shots[w].pic ) ), shots[w].width, shots[w].life, shots[w].r, shots[w].g, shots[w].b );
}

// Splitter der Flak Cannon. Der Treffer zählt sofort, die Splitter fliegen nur fürs Auge hinterher und prallen einmal ab.
// shortcut: schneller als im Original, damit Bild und Treffer zusammenpassen. Echte Geschosse nehmen, falls Flak langsam fliegen soll.
void CG_EraChunk( const vec3_t start, const trace_t *hit ) {
	int		era = CG_ViewEra();
	vec3_t	d, right, up, from;
	float	len;
	fx_t	*f;

	if ( era == ERA_EF ) {
		EfShot( start, hit->endpos, WP_SHOTGUN );
		return;
	}
	if ( !UNREAL( era ) && era != ERA_HEXEN ) {
		return;
	}
	VectorSubtract( hit->endpos, start, d );
	VectorNormalize( d );
	BG_ShotgunAxis( d, right, up );
	VectorMA( start, MuzzleSide( era, WP_SHOTGUN, qfalse ), right, from );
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
void CG_EraMeleeHit( vec3_t origin, int era, int weapon ) {
	if ( era == ERA_HEXEN && weapon == WP_ERA_FOUR ) {
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "h2/snd/vorpal" ) );
	} else if ( era == ERA_DUKE || era == ERA_BLOOD || era == ERA_HL || era == ERA_B2 || era == ERA_AVP || era == ERA_SIN || era == ERA_DX ) {
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( era == ERA_DX ? "dx/snd/fist" : era == ERA_SIN ? "si/snd/fist" : era == ERA_AVP ? "av/snd/fist" : era == ERA_B2 ? "b2/snd/fist" : era == ERA_HL ? "hl/snd/fist" : era == ERA_BLOOD ? "bl/snd/forkhit" : "duke/snd/kickhit" ) );
	} else if ( era == ERA_DOOM || QUAKE1( era ) || era == ERA_ET || era == ERA_EF ) {
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( era == ERA_HEXEN ? "h2/snd/fist" : era == ERA_ET ? "et/snd/fist" : era == ERA_EF ? "ef/snd/fist" : era ? "q1/snd/player_axhit1" : weapon == WP_ERA_EXTRA ? "d/snd/dssawhit" : "d/snd/dspunch" ) );
	}
}

// Spuren an der Wand. Doom und die ersten beiden Quakes hatten keine
static void Mark( int era, const char *name, const vec3_t at, const vec3_t dir, float radius ) {
	CG_ImpactMark( trap_R_RegisterShader( va( "gen/%s/mark/%s", dirs[era], name ) ), at, dir, random() * 360, 1, 1, 1, 1, qtrue, radius, qfalse );
}

static void HexenHit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	const char	*snd = "plasmahit";

	if ( weapon == WP_NONE ) {
		snd = "fistwall";
		Dots( at, dir, 6, 30, 20, 100, 1.5f, 400, 130, 120, 110 );
	} else if ( slot == 4 || slot == 5 ) {
		snd = slot == 4 ? "boom" : "gelhit";
		Puff( "boom", at, 12, 300, 1, 0.7f, 0.3f );
		Dots( at, NULL, 60, 180, 0, 100, 2, 700, 255, 160, 50 );
	} else if ( slot == 6 ) {
		snd = "nuke";
		Puff( "raven", at, 12, 250, 0.5f, 0.4f, 1 );
	} else if ( slot == 3 ) {
		snd = "boom";
		Puff( "magic", at, 17, 160, 0.5f, 0.5f, 1 );
	} else if ( slot == 2 ) {
		snd = weapon == WP_ERA_SHOTGUN ? "arrowhit" : rand() & 3 ? NULL : "bonehit";
		Puff( "smoke", at, 5, 0, 0, 0, 0 );
	} else if ( slot >= 7 ) {
		snd = slot == 7 ? NULL : "boom";
		Dots( at, dir, slot == 7 ? 4 : 30, 50, 40, 200, 1.6f, 400, 255, 220, 90 );
	} else if ( weapon == WP_ERA_SIDEARM ) {
		snd = "icehit";
		Puff( "frost", at, 6, 80, 0.4f, 0.7f, 1 );
	} else if ( weapon == WP_ERA_EXTRA ) {
		snd = "bladehit";
		Dots( at, dir, 12, 60, 60, 300, 1.5f, 500, 255, 210, 120 );
	} else {
		Puff( "spark", at, 12, 90, 1, 0.8f, 0.4f );
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "h2/snd/%s", snd ) ) );
	}
}

static void EtHit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	const char	*snd = NULL;

	if ( weapon == WP_NONE ) {
		snd = "fistwall";
	} else if ( slot >= 4 && slot <= 6 ) {
		snd = slot == 4 ? "boom" : slot == 5 ? "gelhit" : "nuke";
		Puff( slot == 6 ? "gross" : "boom", at, 12, slot == 6 ? 450 : 300, 1, 0.7f, 0.3f )->frameTime = 70;
		Puff( "qualm", at, 12, 0, 0, 0, 0 )->frameTime = 110;
		fx[( nextFx - 1 ) % MAX_FX].start += 250;
		fx[( nextFx - 1 ) % MAX_FX].velocity[2] = 40;
		Dots( at, NULL, 50, 260, 0, 500, 2, 900, 90, 75, 55 );	// Erde und Splitter
		Mark( ERA_ET, "burn", origin, dir, slot == 6 ? 90 : 50 );
	} else if ( slot == 7 ) {
		if ( rand() % 4 == 0 ) {
			Puff( "feuer", at, 12, 0, 0, 0, 0 );
		}
	} else {
		Dots( at, dir, 9, 40, 60, 400, 1.6f, 500, 150, 135, 110 );
		Mark( ERA_ET, "bullet", origin, dir, 3 );
		snd = rand() & 1 ? va( "stein%i", 1 + rand() % 4 ) : NULL;	// erst nach Mark, das überschreibt den Puffer von va
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "et/snd/%s", snd ) ) );
	}
}

static void EfHit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	const char	*snd = NULL;
	int			i;

	if ( weapon == WP_NONE ) {
		snd = "fistwall";
		Dots( at, dir, 10, 50, 60, 400, 1.3f, 400, 255, 220, 150 );
	} else if ( slot == 4 ) {
		snd = "photonhit";
		for ( i = 0 ; i < 6 ; i++ ) {
			Glow( "ef/ring", at, 20 + 6 * i, 90 - 8 * i, 500 + 60 * i, 0.5f, 0.6f, 1 )->start += 30 * i;
		}
		Glow( "ef/stern", at, 80, 60, 450, 0.7f, 0.8f, 1 )->light = 420;
		Dots( at, NULL, 50, 230, 0, 100, 2, 700, 130, 170, 255 );
	} else if ( cg_eraLook == 5 ) {		// Romulan Disruptor, geladen
		snd = "boom";
		Glow( "ef/stern", at, 30, 60, 350, 0.35f, 1, 0.4f )->light = 260;
		Glow( "ef/ring2", at, 15, 70, 450, 0.4f, 1, 0.5f );
		Dots( at, NULL, 40, 180, 0, 200, 1.8f, 600, 110, 255, 120 );
	} else if ( cg_eraLook == 6 ) {		// der Stoß rund um den Drull Staff, 195 Einheiten weit
		Glow( "ef/welle", at, 30, 390, 500, 0.8f, 0.8f, 1 )->light = 300;
	} else if ( weapon == WP_ERA_FIVE ) {
		snd = "goo";
		Glow( "ef/drull", at, 18, 60, 350, 1, 1, 1 )->light = 200;
	} else if ( slot == 5 || cg_eraLook == 1 || cg_eraLook == 2 ) {
		snd = slot == 5 ? "gelhit" : "boom";
		Puff( slot == 5 ? "feuer" : "boom", at, 12, 300, 1, 0.65f, 0.3f );
		Glow( cg_eraLook == 1 ? "ef/ring2" : "ef/aufprall", at, 20, 70, 400, 0.8f, 0.8f, 1 );
		Dots( at, NULL, 40, 200, 0, 400, 2, 700, 255, 170, 80 );
	} else if ( slot == 6 ) {
		snd = "nuke";
		Glow( "ef/kugel", at, 60, 330, 900, 1, 0.7f, 0.35f )->light = 700;
		Glow( "ef/glut", at, 120, 380, 700, 1, 0.5f, 0.2f );
		Puff( "feuer", at, 12, 0, 0, 0, 0 )->frameTime = 80;
		Dots( at, NULL, 160, 400, 0, 200, 2.5f, 900, 255, 150, 50 );
	} else if ( cg_eraLook == 4 ) {
		snd = "goo";
		for ( i = 0 ; i < 5 ; i++ ) {
			Glow( "ef/gas", at, 30, 70 + 20 * i, 500 + 120 * i, 0.5f, 1, 0.4f );
		}
		Glow( "ef/stern", at, 60, 80, 350, 0.5f, 1, 0.5f )->light = 380;
	} else if ( slot != 7 || rand() % 4 == 0 ) {	// Strahl und Kugel
		const qboolean	blue = weapon == WP_ERA_SHOTGUN, green = weapon == WP_ERA_EXTRA;

		Glow( "ef/aufprall", at, 7, 6, 200, blue ? 0.4f : green ? 0.6f : 1, green ? 1 : 0.7f, blue ? 1 : 0.4f );
		Dots( at, dir, 6, 40, 50, 400, 1.3f, 450, blue ? 120 : green ? 180 : 255, green ? 255 : 170, blue ? 255 : 80 );
	}
	if ( weapon && slot != 7 && cg_eraLook != 6 ) {
		Mark( ERA_EF, slot >= 4 && slot <= 6 ? "burn" : "bullet", origin, dir, slot == 6 ? 90 : slot == 4 || slot == 5 || cg_eraLook ? 35 : 3 );
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "ef/snd/%s", snd ) ) );
	}
}

static void HlHit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	const char	*snd = NULL;

	if ( weapon == WP_NONE ) {
		snd = rand() & 1 ? "fistwall" : "fistwall2";
		Dots( at, dir, 6, 40, 40, 400, 1.2f, 350, 255, 200, 120 );
	} else if ( slot >= 4 && slot <= 6 ) {
		snd = rand() & 1 ? slot == 6 ? "nuke" : "boom" : rand() & 1 ? "boom2" : "boom3";
		Puff( slot == 6 ? "gross" : "boom", at, 12, slot == 6 ? 450 : 320, 1, 0.7f, 0.3f )->frameTime = 65;
		Puff( "wolke", at, 12, 0, 0, 0, 0 )->frameTime = 110;
		fx[( nextFx - 1 ) % MAX_FX].start += 300;
		fx[( nextFx - 1 ) % MAX_FX].velocity[2] = 40;
		Dots( at, NULL, 40, 230, 0, 500, 1.6f, 700, 255, 200, 110 );	// Funken
		Mark( ERA_HL, "burn", origin, dir, slot == 6 ? 80 : 45 );
	} else if ( slot == 3 ) {	// Hornisse
		snd = "sting";
		Dots( at, dir, 6, 30, 30, 300, 1.3f, 350, 190, 150, 60 );
	} else if ( slot == 7 ) {
		if ( rand() & 1 ) {
			Glow( "hl/glut0", at, 14, 20, 200, 0.3f, 0.4f, 1 );
		}
	} else {
		const float	r = random();

		Dots( at, dir, 7, 45, 60, 400, 1.2f, 400, 255, 210, 130 );
		Mark( ERA_HL, "bullet", origin, dir, 2.5f );
		snd = weapon == WP_RAILGUN ? "bolthit" : r < 0.35f ? va( "ric%i", 1 + rand() % 4 ) : NULL;	// erst nach Mark, das überschreibt den Puffer von va
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "hl/snd/%s", snd ) ) );
	}
}

static void Blood2Hit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	static int		hell;
	static vec3_t	hier;
	const char		*snd = NULL;
	char			name[16];	// nicht in va() lassen: das hat zwei Puffer, und Mark und Dots brauchen sie auch

	if ( weapon == WP_NONE ) {
		snd = "fistwall";
		Dots( at, dir, 6, 40, 40, 400, 1.2f, 350, 255, 200, 120 );
	} else if ( slot == 3 ) {
		snd = "plasmahit";
		Puff( "teshit", at, 5, 220, 0.3f, 0.5f, 1 )->frameTime = 60;
		Mark( ERA_B2, "burn", origin, dir, 14 );
	} else if ( slot >= 4 && slot <= 6 ) {
		snd = slot == 4 ? "naphit" : slot == 6 ? "nuke" : name;
		Com_sprintf( name, sizeof( name ), "boom%s", rand() % 3 == 0 ? "" : rand() & 1 ? "2" : "3" );
		Puff( slot == 4 ? "brand" : "boom", at, slot == 4 ? 14 : 15, 320, 1, 0.7f, 0.3f )->frameTime = 60;
		if ( slot == 6 ) {
			Glow( "b2/ring0", at, 50, 330, 700, 0.6f, 0.7f, 1 )->light = 600;
		} else {
			Dots( at, NULL, 40, 230, 0, 500, 1.6f, 700, 255, 180, 90 );
		}
		Mark( ERA_B2, "burn", origin, dir, slot == 6 ? 80 : 45 );
	} else if ( slot == 7 ) {
		if ( rand() % 4 == 0 ) {
			Glow( "b2/rauch0", at, 10, 14, 500, 0.35f, 0.6f, 0.15f );
		}
	} else if ( weapon == WP_ERA_SHOTGUN ) {	// Leuchtkugel
		snd = "flarehit";
		Glow( "b2/funke0", at, 16, 14, 400, 1, 0.8f, 0.5f )->light = 220;
		Dots( at, dir, 14, 70, 60, 400, 1.5f, 700, 255, 140, 50 );
		Mark( ERA_B2, "burn", origin, dir, 9 );
	} else if ( slot == 0 ) {	// Death-Ray
		snd = "lashit";
		Glow( "b2/laser0", at, 9, 10, 250, 1, 1, 1 )->light = 160;
		Dots( at, dir, 10, 50, 50, 400, 1.3f, 400, 120, 255, 70 );
		Mark( ERA_B2, "burn", origin, dir, 7 );
	} else {
		snd = random() < 0.35f ? name : NULL;
		Com_sprintf( name, sizeof( name ), "ric%i", 1 + rand() % 4 );
		Dots( at, dir, 7, 45, 60, 400, 1.2f, 400, 255, 210, 130 );
		Mark( ERA_B2, "bullet", origin, dir, 2.5f );
	}
	// Leuchtkugeln und Napalm treffen zu mehreren: ein Licht je Stelle, sonst addieren sie sich zu einem grellen Kasten
	if ( fx[( nextFx - 1 ) % MAX_FX].light && fx[( nextFx - 1 ) % MAX_FX].start == cg.time ) {
		if ( cg.time >= hell && cg.time - hell < 250 && Distance( at, hier ) < 150 ) {
			fx[( nextFx - 1 ) % MAX_FX].light = 0;
		} else {
			hell = cg.time;
			VectorCopy( at, hier );
		}
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "b2/snd/%s", snd ) ) );
	}
}

static vec3_t	shotAt;		// wohin die letzte Kugel flog, siehe CG_EraTracer: So lassen sich Kugel und Plasma derselben Waffe unterscheiden
static int		shotAtTime;
static qboolean	shotSpear;

static void AvpHit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	const qboolean	shot = shotAtTime == cg.time && DistanceSquared( origin, shotAt ) < 4;
	const char		*snd = NULL;
	char			name[16];	// nicht in va() lassen, siehe Blood2Hit
	int				i;

	if ( weapon == WP_NONE ) {
		snd = "fistwall";
		Dots( at, dir, 8, 40, 50, 400, 1.2f, 350, 255, 210, 130 );
	} else if ( slot >= 4 && slot <= 6 ) {
		snd = slot == 4 && !cg_eraMarine ? "dischit" : "boom";
		for ( i = 0 ; i < 3 ; i++ ) {	// drei Flammen statt einer Bilderfolge: Das Original streut Partikel
			Glow( va( "av/flamme%i", i ), at, 20 + 8 * i, slot == 6 ? 90 : 38, 300 + 110 * i, 1, 0.6f - 0.12f * i, 0.25f )->light = i ? 0 : 320;
		}
		Dots( at, NULL, 40, 230, 0, 500, 1.6f, 700, 255, 180, 90 );
		Mark( ERA_AVP, "burn", origin, dir, slot == 6 ? 80 : 35 );
	} else if ( slot == 7 && !shot ) {	// Flammen versengen die Wand
		Mark( ERA_AVP, "burn", origin, dir, 10 );
	} else if ( shot ? shotSpear : slot == 8 ) {	// Speer
		snd = "spearhit";
		Dots( at, dir, 14, 60, 80, 500, 1.4f, 500, 255, 220, 150 );
		Mark( ERA_AVP, "bullet", origin, dir, 4 );
	} else if ( shot || slot == 2 ) {
		snd = random() < 0.35f ? name : NULL;
		Com_sprintf( name, sizeof( name ), "ric%i", 1 + rand() % 4 );
		Dots( at, dir, 7, 45, 60, 400, 1.2f, 400, 255, 210, 130 );
		Mark( ERA_AVP, "bullet", origin, dir, 2.5f );
	} else {
		const qboolean	green = slot == 1;

		snd = green ? "pistolhit" : "plasmahit";
		Glow( "av/plasma", at, green ? 10 : 16, green ? 14 : 26, 260, green ? 0.35f : 0.4f, green ? 1 : 0.65f, green ? 0.45f : 1 )->light = green ? 130 : 200;
		Dots( at, dir, 12, 70, 60, 300, 1.5f, 450, green ? 100 : 120, green ? 255 : 180, green ? 130 : 255 );
		Mark( ERA_AVP, "burn", origin, dir, green ? 7 : 14 );
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "av/snd/%s", snd ) ) );
	}
}

static void SinHit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	const char	*snd = NULL;
	char		name[16];	// nicht in va() lassen, siehe Blood2Hit

	if ( weapon == WP_NONE ) {
		snd = "fistwall";
		Dots( at, dir, 6, 40, 40, 400, 1.2f, 350, 255, 200, 120 );
	} else if ( slot >= 4 && slot <= 6 ) {
		snd = slot == 6 ? "nuke" : name;
		Com_sprintf( name, sizeof( name ), "boom%s", rand() % 3 == 0 ? "" : rand() & 1 ? "2" : "3" );
		if ( slot == 6 ) {
			Glow( "si/welle0", at, 40, 330, 700, 0.6f, 0.75f, 1 )->light = 600;
		}
		Puff( "boom", at, 11, 320, 1, 0.7f, 0.3f )->frameTime = 65;
		Puff( "rauch", at, 2, 0, 0, 0, 0 )->frameTime = 350;
		fx[( nextFx - 1 ) % MAX_FX].start += 400;
		fx[( nextFx - 1 ) % MAX_FX].velocity[2] = 40;
		Dots( at, NULL, 40, 230, 0, 500, 1.6f, 700, 255, 180, 90 );
		Mark( ERA_SIN, "burn", origin, dir, slot == 6 ? 80 : 45 );
	} else if ( slot == 3 ) {
		snd = "plasmahit";
		Puff( "puhit", at, 9, 200, 0.4f, 0.7f, 1 )->frameTime = 40;
		Mark( ERA_SIN, "burn", origin, dir, 10 );
	} else if ( slot == 7 ) {
		if ( rand() % 4 == 0 ) {
			Glow( "si/licht0", at, 10, 14, 250, 0.5f, 0.7f, 1 );
		}
	} else {
		snd = weapon == WP_ERA_SHOTGUN ? "speerhit" : random() < 0.35f ? name : NULL;
		Com_sprintf( name, sizeof( name ), "ric%i", 1 + rand() % 4 );
		Dots( at, dir, 7, 45, 60, 400, 1.2f, 400, 255, 210, 130 );
		Mark( ERA_SIN, "bullet", origin, dir, weapon == WP_ERA_EXTRA || weapon == WP_RAILGUN ? 3.5f : 2.5f );
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "si/snd/%s", snd ) ) );
	}
}

static void DxHit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	const char	*snd = NULL;
	char		name[16];	// nicht in va() lassen, siehe Blood2Hit

	if ( weapon == WP_NONE ) {
		snd = "fistwall";
		Dots( at, dir, 6, 40, 40, 400, 1.2f, 350, 200, 220, 255 );
	} else if ( slot >= 4 && slot <= 6 ) {
		snd = slot == 6 ? "nuke" : name;
		Com_sprintf( name, sizeof( name ), "boom%s", rand() % 3 == 0 ? "" : rand() & 1 ? "2" : "3" );
		if ( slot == 6 ) {
			Glow( "dx/welle0", at, 40, 330, 700, 1, 0.8f, 0.5f )->light = 600;
		}
		Puff( "boom", at, 8, 320, 1, 0.7f, 0.3f )->frameTime = 80;
		Dots( at, NULL, 40, 230, 0, 500, 1.6f, 700, 255, 180, 90 );
		Mark( ERA_DX, "burn", origin, dir, slot == 6 ? 80 : 45 );
	} else if ( slot == 3 ) {
		snd = "plasmahit";
		Puff( "mittel", at, 6, 200, 0.4f, 1, 0.5f )->frameTime = 50;
		Mark( ERA_DX, "burn", origin, dir, 10 );
	} else if ( slot == 7 ) {
		if ( rand() % 4 == 0 ) {
			Glow( va( "dx/flamme%i", rand() & 3 ), at, 10, 14, 250, 1, 1, 1 );
		}
	} else {
		snd = weapon == WP_ERA_EXTRA ? "dart" : random() < 0.35f ? name : NULL;
		Com_sprintf( name, sizeof( name ), "ric%i", 1 + rand() % 4 );
		if ( weapon != WP_ERA_EXTRA ) {
			Puff( "puff", at, 4, 0, 0, 0, 0 )->frameTime = 60;
		}
		Dots( at, dir, 5, 45, 60, 400, 1.2f, 400, 255, 210, 130 );
		Mark( ERA_DX, "bullet", origin, dir, weapon == WP_RAILGUN ? 3.5f : 2.5f );
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "dx/snd/%s", snd ) ) );
	}
}

static void BloodHit( int weapon, int slot, const vec3_t origin, const vec3_t at, const vec3_t dir ) {
	static const struct { const char *snd, *seq; float tics; int light; float r, g, b; } hits[9] = {	// nach Slot
		{ "flarehit", "SPARABCDEF", 2 }, { NULL, "SPARABCDEF", 2 }, { NULL, "SPARABCDEF", 2 }, { "teshit", "TESHABCDE", 2.5f, 200, 0.4f, 0.6f, 1 }, { "naphit", "NAPBABCDEFGHIJK", 2.6f, 320, 1, 0.7f, 0.3f },
		{ "boom", "BOOMABCDEFGHIJKLM", 2.4f, 340, 1, 0.7f, 0.3f }, { "leechhit", "TESHABCDE", 3, 260, 0.6f, 1, 0.4f }, { NULL, "FLAMABCDEFGHIJKLMN", 1.5f }, { NULL, "SPARABCDEF", 2 } };
	const char	*snd = weapon == WP_ERA_SIDEARM ? "flarehit" : hits[slot].snd;

	if ( weapon == WP_NONE ) {
		snd = "forkwall";
		SpriteFx( ERA_BLOOD, "SPARABCDEF", at, 2, 0 );
	} else if ( slot != 7 || rand() % 4 == 0 ) {
		SpriteFx( ERA_BLOOD, hits[slot].seq, at, hits[slot].tics, 0 );
		fx[( nextFx - 1 ) % MAX_FX].light = hits[slot].light;
		VectorSet( fx[( nextFx - 1 ) % MAX_FX].color, hits[slot].r, hits[slot].g, hits[slot].b );
	}
	if ( weapon && ( slot == 1 || slot == 2 ) ) {
		Mark( ERA_BLOOD, "bullet", origin, dir, 3 );
		SpriteFx( ERA_BLOOD, "DUSTABCDEFGH", at, 3, 10 );
		if ( !snd && slot == 1 && rand() % 4 == 0 ) {
			snd = va( "ricochet%s", rand() % 3 == 0 ? "" : rand() & 1 ? "2" : "3" );
		}
	}
	if ( snd ) {
		trap_S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "bl/snd/%s", snd ) ) );
	}
}

qboolean CG_EraHitWall( int weapon, vec3_t origin, vec3_t dir ) {
	int		era = CG_ViewEra(), slot = Slot( weapon ), i;
	vec3_t	at;
	fx_t	*f;

	if ( weapon == SLIP_GUN && bg_instagib ) {
		if ( era == ERA_HEXEN ) {
			VectorMA( origin, 12, dir, at );
			Puff( "boom", at, 12, 300, 1, 0.6f, 0.2f );
			Dots( at, dir, 40, 120, 60, 150, 2.2f, 700, 255, 130, 30 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "h2/snd/boom" ) );
		} else {
			Dots( origin, dir, 40, 90, 90, 300, 1.8f, 500, 255, 190, 90 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, trap_S_RegisterSound( "sound/weapons/plasma/plasmx1a.wav", qfalse ) );
		}
		return qtrue;
	}
	if ( weapon == SLIP_GUN ) {		// verpufft in jeder Ära gleich
		Dots( origin, dir, 50, 110, 60, 0, 2.2f, 700, 90, 220, 255 );
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, trap_S_RegisterSound( "sound/world/teleout.wav", qfalse ) );
		return qtrue;
	}
	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( weapon == WP_NONE && era == ERA_Q1 ) {	// Nahkampf gegen die Wand
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "q1/snd/player_axhit2" ) );
	}
	VectorMA( origin, slot >= 4 && slot <= 6 ? 12 : 3, dir, at );
	if ( era == ERA_HEXEN ) {
		HexenHit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_ET ) {
		EtHit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_EF ) {
		EfHit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_HL ) {
		HlHit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_B2 ) {
		Blood2Hit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_AVP ) {
		AvpHit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_SIN ) {
		SinHit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_DX ) {
		DxHit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_BLOOD ) {
		BloodHit( weapon, slot, origin, at, dir );
		return qtrue;
	}
	if ( era == ERA_DUKE ) {
		if ( slot >= 4 && slot <= 6 ) {
			SpriteFx( era, "BOOMABCDEFGHIJKLMNOPQRSTU", at, 1.35f, 0 );
			fx[( nextFx - 1 ) % MAX_FX].light = 300;
			VectorSet( fx[( nextFx - 1 ) % MAX_FX].color, 1, 0.7f, 0.3f );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "duke/snd/boom" ) );
		} else if ( weapon == WP_NONE ) {
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "duke/snd/kickhit" ) );
		} else if ( weapon == WP_ERA_FOUR && !cg_eraLook ) {
			SpriteFx( era, "SHRXABCDEFGH", at, 2, 0 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "duke/snd/shrinkhit" ) );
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
	if ( UNREAL( era ) && cg_eraLook == COMBO_LOOK ) {	// Shock Combo: eine Kugel aus Licht, so groß wie ihre Wirkung
		const char	*pic = era == ERA_UT ? "ut/ushock0" : era == ERA_U4 ? "u4/ushock0" : "u1/ushock0";

		Mark( era, "burn", origin, dir, 90 );
		Glow( pic, at, 110, 260, 500, 0.7f, 0.45f, 1 )->light = 700;
		Glow( pic, at, 160, 60, 350, 1, 0.9f, 1 );
		Dots( at, NULL, 220, 380, 0, 0, 3, 700, 190, 120, 255 );
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "%s/snd/boom", dirs[era] ) ) );
		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( va( "%s/snd/shockhit", dirs[era] ) ) );
		return qtrue;
	}
	if ( MESH( era ) ) {
		static const char	*snd[9] = { "plasmahit", NULL, NULL, "plasmahit", "boom", "gelhit", "nuke", "shockhit", "shockhit" };

		if ( era == ERA_TUROK && slot == 5 ) {	// dort eine Granate und kein Gel
			slot = 4;
		} else if ( era == ERA_TUROK && slot == 0 ) {	// Scheibe des Razor Wind
			slot = 1;
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "tk/snd/bladehit" ) );
		} else if ( era == ERA_U1 && ( slot == 3 || weapon == WP_ERA_SHOTGUN ) ) {	// Splitter des Stinger, Klinge des Razorjack
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( slot == 3 ? "u1/snd/starhit" : "u1/snd/bladehit" ) );
			slot = 1;
		}

		if ( slot != 5 && slot != 7 && weapon ) {
			Mark( era, slot == 1 || slot == 2 ? "bullet" : slot == 4 || slot == 6 ? "burn" : era == ERA_UT || era == ERA_U1 ? "shock" : "burn", origin, dir, slot == 6 ? 90 : slot == 4 ? 30 : slot == 1 || slot == 2 ? 2 : weapon == WP_ERA_EXTRA ? 14 : 7 );
		}
		if ( slot == 4 || slot == 6 ) {
			f = NewFx( at, 8, slot == 6 ? 110 : 65 );
			f->sprite = slot == 6 && era != ERA_U1 ? "unukex" : rand() & 1 ? "uboomA" : "uboomB";
			f->light = slot == 6 ? 700 : 300;
			VectorSet( f->color, 1, 0.75f, 0.4f );
			Dots( at, NULL, slot == 6 ? 200 : 40, slot == 6 ? 420 : 200, 0, 300, 2, 700, 255, 200, 110 );
		} else if ( slot == 5 ) {
			Dots( at, dir, 60, 110, 80, 500, 3, 700, 70, 230, 40 );
		} else if ( slot == 1 || slot == 2 ) {
			Dots( at, dir, 8, 40, 50, 300, 1.3f, 450, 255, 215, 140 );
		} else if ( era != ERA_UT || slot != 3 || !cg_eraBeamHit ) {	// den Strahl der Pulse Gun beleuchtet CG_EraBolt. Zehn Einschläge je Sekunde dazu blenden vor einer Wand
			f = NewFx( at, era == ERA_U1 ? 10 : slot >= 7 ? 12 : 5, slot >= 7 ? 40 : 60 );
			f->sprite = slot >= 7 ? "ushock" : era == ERA_U1 && weapon == WP_GAUNTLET ? "udisp" : "uplasm";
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
	int			era = CG_ViewEra();
	qboolean	green = entityNum >= 0 && entityNum < MAX_CLIENTS && EntEra( entityNum ) == era && ( ( era == ERA_AVP && !IS_MARINE( cg_entities[entityNum].currentState.generic1 ) ) || ( ( era == ERA_EF || era == ERA_U1 ) && cgs.clientinfo[entityNum].figure == 2 ) );	// der Predator, der Klingone, der Skaarj

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( entityNum == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		return qtrue;	// eigenes Blut nicht vor die Kamera
	}
	if ( ( ( MESH( era ) && era != ERA_HEXEN ) || BUILD( era ) ) && rand() & 1 && !( green && era == ERA_U1 ) ) {	// spritzt an die nächste Wand
		trace_t	tr;
		vec3_t	end;

		VectorSet( end, origin[0] + crandom() * 140, origin[1] + crandom() * 140, origin[2] - random() * 60 );
		CG_Trace( &tr, origin, NULL, NULL, end, entityNum, CONTENTS_SOLID );
		if ( tr.fraction < 1 && !( tr.surfaceFlags & SURF_NOMARKS ) ) {
			Mark( era, green ? "bloodg" : "blood", tr.endpos, tr.plane.normal, 8 + rand() % 7 );
		}
	}
	if ( era == ERA_DOOM ) {
		SpriteFx( era, "BLUDCBA", origin, 8, -20 );
	} else if ( era == ERA_DUKE ) {
		SpriteFx( era, "BLUDABCD", origin, 5, -20 );
	} else if ( era == ERA_BLOOD ) {
		SpriteFx( era, "BLUDABCDE", origin, 4, -20 );
		Dots( origin, NULL, 10, 60, 0, 500, 1.8f, 600, 120, 0, 0 );
	} else {
		// dunkles Blutrot wie in der Palette von Quake 2, helles Rot würde beim Ausblenden rosa
		Dots( origin, NULL, 14, 45, 0, MESH( era ) ? 350 : 40, 1.6f, 600, green ? era == ERA_AVP ? 90 : 30 : 135, green ? era == ERA_AVP ? 220 : 120 : era == ERA_Q2 ? 22 : 8, green ? era == ERA_AVP ? 20 : 40 : 0 );
	}
	return qtrue;
}

qboolean CG_EraGib( centity_t *cent ) {
	static const char	*parts[ERA_COUNT][4] = { { NULL }, { "h_player", "gib1", "gib2", "gib3" }, { "head2", "sm_meat", "sm_meat", "sm_meat" }, { NULL }, { "gib1", "gib2", "gib3", "gib4" }, { "JIBSA", "JIBSB", "JIBSC", "JIBSD" }, { "gib1", "gib2", "gib3", "gib4" }, { "gib1", "gib2", "gib3", "gib4" }, { "head", "gib1", "gib2", "gib3" },
		[ERA_BLOOD] = { "JIBSB", "JIBSA", "JIBSC", "JIBSD" }, [ERA_HL] = { "gib1", "gib2", "gib3", "gib4" }, [ERA_U1] = { "head", "gib2", "gib3", "gib4" }, [ERA_B2] = { "gib1", "gib2", "gib3", "gib4" }, [ERA_AVP] = { "head", "gib1", "gib2", "gib4" }, [ERA_SIN] = { "gib1", "gib2", "gib3", "gib4" }, [ERA_DX] = { "gib1", "gib2", "gib3", "gib4" } };
	static const char	*snd[ERA_COUNT] = { "d/snd/dsslop", "q1/snd/player_udeath", "q2/snd/misc_udeath", NULL, "ut/snd/gib", "duke/snd/gib", "u4/snd/gib", "tk/snd/gib", "h2/snd/gib", "et/snd/gib", "ef/snd/gib", "bl/snd/gib", "hl/snd/gib", "u1/snd/gib", "b2/snd/gib", "av/snd/gib", "si/snd/gib", "dx/snd/gib" };
	int					i, era = EntEra( cent->currentState.number );
	fx_t				*f;
	vec3_t				at;
	const qboolean		green = era == ERA_AVP && !Second( &cent->currentState );

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	trap_S_StartSound( NULL, cent->currentState.number, CHAN_BODY, Snd( snd[era] ) );
	VectorCopy( cent->lerpOrigin, at );
	if ( era == ERA_EF ) {	// der Phaser löste seine Opfer auf, Stücke gab es nicht
		Glow( "ef/stern", at, 50, 40, 700, 1, 0.6f, 0.25f )->light = 300;
		Dots( at, NULL, 120, 90, 0, -60, 2, 1100, 255, 170, 80 );
		return qtrue;
	}
	if ( era == ERA_DOOM ) {
		at[2] += MINS_Z;
		static const char	*bursts[3] = { "PLAYOPQRSTUVW", "PLY2OPQRSTUVW", "PLY3OPQRSTUVW" };

		SpriteFx( era, bursts[Figure( &cent->currentState )], at, 5, 0 );
		fx[( nextFx - 1 ) % MAX_FX].hold = 6000;
		return qtrue;
	}
	for ( i = 0 ; i < 8 ; i++ ) {
		const char	*part = parts[era][i ? 1 + i % 3 : 0];	// nur einen Kopf

		if ( era == ERA_ET ) {	// das Original zerlegte niemanden: Helm und Rucksack fliegen davon
			if ( i > 1 ) {
				break;
			}
			part = Second( &cent->currentState ) ? i ? "pack2" : "helm2" : i ? "thigh" : "shard";
		}

		f = NewFx( at, 1, QUAKE1( era ) || era == ERA_Q2 ? 10000 + rand() % 10000 : 3000 + rand() % 2000 );
		if ( BUILD( era ) ) {
			f->sprite = part;
			f->era = era;
		} else {
			f->model = Model( era, era == ERA_AVP && !green ? va( i ? "m%s" : "%s2", part ) : part );
			if ( !f->model ) {
				f->model = Model( era, "chest" );
			}
			f->blood = QUAKE1( era ) || era == ERA_Q2;
		}
		f->bounce = qtrue;
		VectorSet( f->velocity, crandom() * 250, crandom() * 250, 250 + crandom() * 120 );
		RandomAxis( f );
	}
	Dots( at, NULL, 60, 120, 0, 400, 2, 900, green ? 90 : 130, green ? 220 : 12, green ? 20 : 0 );
	return qtrue;
}

// Leere Hülsen, für Duke, UT99, Enemy Territory, Blood und Half-Life. Quake 3 wirft seine eigenen, die anderen warfen keine
void CG_EraBrass( centity_t *cent ) {
	int			era = EntEra( cent->currentState.number ), weapon = cent->currentState.weapon;
	qboolean	mine = cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson;
	vec3_t		axis[3], at;
	fx_t		*f;

	if ( !( BUILD( era ) || era == ERA_UT || era == ERA_U1 || era == ERA_ET || era == ERA_HL || era == ERA_B2 || era == ERA_SIN || era == ERA_DX ) || ( era == ERA_BLOOD && weapon == WP_ERA_SIDEARM ) || !( weapon == WP_ERA_SIDEARM || ( era == ERA_UT && weapon == WP_ERA_FIVE ) || weapon == WP_MACHINEGUN || ( era == ERA_ET && ( weapon == WP_SHOTGUN || weapon == WP_PLASMAGUN || weapon == WP_ERA_EXTRA ) ) || weapon == ( BUILD( era ) || era == ERA_HL || era == ERA_B2 || era == ERA_SIN || era == ERA_DX ? WP_SHOTGUN : WP_RAILGUN ) ) || cg_brassTime.integer <= 0 ) {
		return;
	}
	AnglesToAxis( cent->lerpAngles, axis );
	VectorCopy( mine ? cg.refdef.vieworg : cent->lerpOrigin, at );
	VectorMA( at, 18, axis[0], at );
	VectorMA( at, -7, axis[1], at );
	VectorMA( at, mine ? -7 : 12, axis[2], at );
	f = NewFx( at, 1, 2500 );
	if ( BUILD( era ) ) {
		f->sprite = weapon == WP_SHOTGUN ? "SHLBA" : "SHLAA";
		f->era = era;
		f->start += weapon == WP_SHOTGUN ? 350 : 0;		// erst beim Durchladen
	} else {
		f->model = Model( era, ( era == ERA_HL || era == ERA_B2 || era == ERA_SIN || era == ERA_DX ) && weapon == WP_SHOTGUN ? "shell2" : "shell" );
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
	} else if ( MESH( era ) ) {
		Dots( at, NULL, 40, 70, 0, 0, 2, 700, era == ERA_U4 ? 255 : 170, era == ERA_U4 ? 220 : 200, era == ERA_U4 ? 90 : 255 );
	}
}

qboolean CG_EraTeleport( vec3_t origin ) {
	static const char	*snd[ERA_COUNT] = { "d/snd/dstelept", "q1/snd/misc_r_tele1", "q2/snd/misc_tele1", NULL, "ut/snd/tele", "duke/snd/tele", "u4/snd/tele", "tk/snd/tele", "h2/snd/tele", "et/snd/tele", "ef/snd/tele", "bl/snd/tele", "hl/snd/tele", "u1/snd/tele", "b2/snd/tele", "av/snd/tele", "si/snd/tele", "dx/snd/tele" };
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
	} else if ( BUILD( era ) ) {
		at[2] += era == ERA_BLOOD ? MINS_Z : 0;
		SpriteFx( era, "STARABCDEF", at, 3, 0 );
	} else if ( era == ERA_HL ) {
		Puff( "tele", at, 12, 250, 0.4f, 1, 0.4f )->frameTime = 60;
	} else if ( era == ERA_EF ) {	// der Transporter: eine Säule aus blauem Glitzern
		vec3_t	p;
		int		i;

		for ( i = 0 ; i < 160 ; i++ ) {
			VectorSet( p, at[0] + crandom() * 16, at[1] + crandom() * 16, at[2] - 24 + random() * 56 );
			Dots( p, NULL, 1, 4, 0, -20, 1.8f, 1300, 130, 180, 255 );
		}
		Glow( "ef/stern", at, 45, 10, 1200, 0.35f, 0.5f, 1 )->light = 220;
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
	static int	humTime[MAX_GENTITIES], lastShot[MAX_GENTITIES];
	static const int	altSounds[3] = {	// Zweitfeuer mit eigenem Klang: Unreal Tournament, UT2004, Unreal
		1 << WP_GAUNTLET | 1 << WP_SHOTGUN | 1 << WP_ROCKET_LAUNCHER | 1 << WP_ERA_SHOTGUN | 1 << WP_ERA_EXTRA,
		1 << WP_SHOTGUN | 1 << WP_ERA_SIDEARM | 1 << WP_ERA_EXTRA | 1 << WP_ERA_FOUR,
		1 << WP_SHOTGUN | 1 << WP_ROCKET_LAUNCHER | 1 << WP_PLASMAGUN | 1 << WP_ERA_SHOTGUN | 1 << WP_ERA_EXTRA };
	int			num = cent->currentState.number, era = EntEra( num ), weapon = cent->currentState.weapon;
	const char	*snd = looks[Arms( era, &cent->currentState )][weapon].sound;
	qboolean	alt = cent->currentState.eventParm > 0, fresh = cg.time - lastShot[num] > 300 || cg.time < lastShot[num];
	int			i;

	if ( num == cg.snap->ps.clientNum ) {
		shotTime[++shots & 7] = cg.time;
		shotKind = cent->currentState.eventParm;
	}
	if ( bg_instagib && weapon == SLIP_GUN && era == ERA_HEXEN ) {
		trap_S_StartSound( NULL, num, CHAN_WEAPON, Snd( Model( era, "v_storm" ) ? "h2/snd/storm" : "h2/snd/eight" ) );
		return qtrue;
	}
	if ( era == ERA_Q3 || weapon == SLIP_GUN ) {
		return qfalse;
	}
	lastShot[num] = cg.time;
	if ( cent->currentState.eventParm == DETONATE ) {	// der Fernzünder aus Half-Life war stumm
		if ( era == ERA_BLOOD ) {
			trap_S_StartSound( NULL, num, CHAN_WEAPON, Snd( "bl/snd/remote" ) );
		}
		return qtrue;
	}
	for ( i = 0 ; i < ARRAY_LEN( fireLoops ) ; i++ ) {
		if ( fireLoops[i].arms == Arms( era, &cent->currentState ) && fireLoops[i].weapon == weapon && fireLoops[i].alt == alt ) {
			if ( fireLoops[i].start && !anims[num].loop ) {
				trap_S_StartSound( NULL, num, CHAN_AUTO, Snd( fireLoops[i].start ) );
			}
			anims[num].loop = i + 1;
			if ( fireLoops[i].shots ) {
				break;
			}
			return qtrue;
		}
	}
	if ( alt && ( era == ERA_EF ? weapon != WP_GAUNTLET && weapon != WP_ROCKET_LAUNCHER : UNREAL( era ) && ( altSounds[era == ERA_U1 ? 2 : era == ERA_U4] & 1 << weapon ) ) ) {
		snd = va( "%salt", snd );
	}
	if ( era == ERA_B2 && alt && weapon != WP_ERA_SIDEARM && weapon < WP_ERA_FOUR ) {
		snd = va( "%salt", snd );
	}
	if ( era == ERA_AVP && alt && ( weapon == WP_GAUNTLET || weapon == WP_PLASMAGUN || weapon == WP_MACHINEGUN ) ) {
		snd = va( "%salt", snd );
	}
	if ( era == ERA_SIN && weapon == WP_GAUNTLET && rand() & 1 ) {
		snd = va( "%salt", snd );
	}
	if ( era == ERA_BLOOD && alt && weapon == WP_LIGHTNING ) {	// die Dose fliegt
		snd = "bl/snd/toss";
		weapon = WP_GRENADE_LAUNCHER;
	}
	if ( era == ERA_HL && ( weapon == WP_MACHINEGUN || weapon == WP_SHOTGUN ) && ( alt || ( weapon == WP_MACHINEGUN && rand() & 1 ) ) ) {
		snd = va( "%s%s", snd, alt ? "alt" : "2" );
	}
	if ( weapon == WP_GAUNTLET && ( era == ERA_ET || era == ERA_TUROK ) && ( i = rand() % ( era == ERA_ET ? 3 : 2 ) ) != 0 ) {	// Messer und War Blade zischen verschieden
		snd = va( "%s%i", snd, i + 1 );
	}
	if ( era == ERA_Q1 && weapon == WP_LIGHTNING && fresh ) {
		trap_S_StartSound( NULL, num, CHAN_AUTO, Snd( "q1/snd/weapons_lstart" ) );
	}
	if ( era == ERA_Q2 && ( weapon == WP_MACHINEGUN || weapon == WP_ERA_SIDEARM ) ) {
		snd = va( "q2/snd/weapons_machgf%ib", 1 + rand() % 5 );
	}
	if ( weapon == WP_LIGHTNING ) {	// der Donner aus Quake 1 dauert länger als ein Schuss, beim Lightbringer klingt nur der erste
		if ( cg.time - humTime[num] >= 0 && cg.time - humTime[num] < ( era >= ERA_HEXEN ? 200 : 600 ) ) {
			if ( era >= ERA_HEXEN ) {
				humTime[num] = cg.time;
			}
			return qtrue;
		}
		humTime[num] = cg.time;
	}
	if ( era == ERA_ET && axisGuns[weapon] && Second( &cent->currentState ) ) {
		snd = va( "%s2", snd );
	}
	if ( snd ) {
		trap_S_StartSound( NULL, num, CHAN_WEAPON, Snd( snd ) );
	}
	return qtrue;
}

// Schmerz, Tod, Sprung und Sturz in der Ära der Figur. 0 = Quake 3 ist zuständig.
sfxHandle_t CG_EraCustomSound( int num, const char *name ) {
	int			era = EntEra( num );
	int			second = num >= 0 && num < MAX_GENTITIES ? Figure( &cg_entities[num].currentState ) : 0;
	const char	*n = name + 1, *b = second == 1 ? "b" : second && ( UNREAL( era ) || era == ERA_EF || era == ERA_BLOOD || era == ERA_B2 || era == ERA_AVP || era == ERA_SIN ) ? "c" : "", *sex;

	if ( era == ERA_Q3 || name[0] != '*' ) {
		return 0;
	}
	if ( era == ERA_HEXEN && ( !strncmp( n, "gasp", 4 ) || ( !strncmp( n, "death", 5 ) && num < MAX_GENTITIES && cg_entities[num].currentState.frame == 100 ) ) ) {
		return Snd( va( "h2/snd/%s%s", *n == 'g' ? "gasp" : "behead", b ) );
	}
	if ( !strncmp( n, "gasp", 4 ) && era < ERA_U4 ) {
		return Snd( era == ERA_DOOM ? "null" : era == ERA_Q1 ? "q1/snd/player_gasp2" : era == ERA_Q2 ? "q2/snd/player_gasp1" : va( "%s/snd/gasp", dirs[era] ) );
	}
	sex = second == 1 && Model( ERA_Q2, "player2" ) ? "female" : second == 2 && Model( ERA_Q2, "player3" ) ? "cyborg" : "male";
	if ( MESH( era ) || BUILD( era ) ) {
		if ( era == ERA_DUKE && second && ( !strncmp( n, "death", 5 ) || !strncmp( n, "pain", 4 ) ) ) {
			return Snd( va( "duke/snd/%s%s", second == 1 ? "pig" : "liz", *n == 'd' ? "death" : "pain" ) );
		}
		b = era == ERA_DUKE || era == ERA_ET || era == ERA_HL || era == ERA_DX || ( era == ERA_BLOOD && *n != 'd' && *n != 'p' ) ? "" : b;
		return era >= ERA_ET && !strncmp( n, "gasp", 4 ) ? Snd( va( "%s/snd/gasp%s", dirs[era], era == ERA_U1 ? b : "" ) ) : !strncmp( n, "death", 5 ) ? Snd( era == ERA_DUKE ? "duke/snd/death" : va( "%s/snd/death%i%s", dirs[era], 1 + rand() % 4, b ) )
			: !strncmp( n, "pain", 4 ) ? Snd( va( "%s/snd/pain%i%s", dirs[era], 1 + rand() % 4, b ) )
			: !strncmp( n, "jump", 4 ) ? Snd( era == ERA_DUKE || era == ERA_ET ? "null" : va( "%s/snd/jump%s", dirs[era], b ) ) : !strncmp( n, "fall1", 5 ) ? Snd( va( "%s/snd/land%s", dirs[era], era == ERA_EF || era == ERA_B2 || era == ERA_AVP || era == ERA_SIN ? "" : b ) )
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
	if ( era == ERA_BLOOD ) {
		return Snd( item->giType == IT_WEAPON ? "bl/snd/weapon" : item->giType == IT_AMMO ? "bl/snd/ammo" : item->giType == IT_ARMOR ? "bl/snd/armor" : item->giType == IT_HEALTH && item->quantity < 100 ? "bl/snd/heal" : "bl/snd/power" );
	}
	if ( MESH( era ) ) {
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

// So lange lädt die Waffe nach dem letzten Schuss nach. 0: gar nicht, das Magazin ist nicht leer
static int ReloadTime( const playerState_t *ps ) {
	static int	shot, time;
	int			cost, pool;

	if ( shot != cg.predictedPlayerEntity.muzzleFlashTime ) {	// nur beim Schuss selbst: Danach kann ein Fundstück den Vorrat ändern
		shot = cg.predictedPlayerEntity.muzzleFlashTime;
		pool = BG_EraPool( ps->weapon, ps->generic1, &cost );
		time = ps->ammo[pool] >= cost ? BG_EraPause( ps->weapon, ps->generic1, ps->ammo[pool] ) : 0;
	}
	return time;
}

// Waffe aus Unreal Tournament 2004: Schuss, Ziehen und Wegstecken, fließend zwischen den Bildern
// Den Fernzünder hält man, solange eine Ladung liegt. ms: so lange dauert der Wurf oder der Druck auf den Knopf
static qboolean Radio( const playerState_t *ps, int since, int ms ) {
	return BG_EraBomb( ps->weapon, ps->generic1 ) == BOMB_REMOTE && ( since < ms ? shotKind == DETONATE : ps->stats[STAT_BOMB] > 0 );
}

static void U4Frame( refEntity_t *re, const look_t *look, const playerState_t *ps, int since ) {
	int		first = look->fire.first, last = look->fire.last, rest = look->idle.first;
	int		extra = rest + 11, wait = BG_EraFireTime( ps->weapon, ps->generic1, qfalse );
	float	at = since * ( BG_Era( ps->generic1 ) == ERA_UT ? 0.01f : 0.02f ), drop = WeaponDrop( ps );
	const int	reload = ReloadTime( ps );
	const qboolean	swing = ps->weapon == WP_ERA_FOUR && BG_Era( ps->generic1 ) == ERA_UT && shotKind;	// Hieb der Kettensäge
	const int	loop = swing ? 0 : look->loop;

	if ( swing ) {
		first = 6;
		last = 15;
	}
	if ( drop > 0 ) {
		first = rest + ( ps->weaponstate == WEAPON_RAISING ? 1 : 6 );
		last = first + 4;
		at = 4.99f * ( ps->weaponstate == WEAPON_RAISING ? 1 - drop : drop );
	} else if ( loop ) {	// der Lauf der Minigun dreht sich dreimal je Sekunde
		at = since < 150 ? fmod( cg.time * ( ps->weapon == WP_MACHINEGUN ? 0.03 : 0.02 ), loop ) : 1000;
		if ( ps->generic1 == ERA_HEXEN && ps->weapon == WP_MACHINEGUN && since < 150 ) {	// ein Lauf je Schuss, der linke zuerst
			at = MIN( since * 0.03f, 2.99f ) + ( shots & 1 ? 0 : 3 );
		}
	}
	if ( drop <= 0 && ( look->extra & RELOAD ) && since >= wait && since < wait + reload ) {
		first = extra + ( look->extra & SWAY ? EXTRA : 0 );
		last = first + EXTRA - 1;
		at = ( EXTRA - 1 ) * (float)( since - wait ) / reload;
	} else if ( drop <= 0 && ( look->extra & SWAY ) && first + (int)at > last ) {
		at = fmod( ( since - ( loop ? 150 : ( last + 1 - first ) / ( BG_Era( ps->generic1 ) == ERA_UT ? 0.01f : 0.02f ) ) ) * 0.006f, EXTRA );
		re->oldframe = extra + (int)at;
		re->backlerp = 1 - ( at - (int)at );
		re->frame = re->oldframe == extra + EXTRA - 1 ? extra : re->oldframe + 1;
		return;
	}
	re->oldframe = first + (int)at;
	re->backlerp = 1 - ( at - (int)at );
	re->frame = re->oldframe + 1;
	if ( re->oldframe > last && look->attack.last && drop <= 0 ) {	// Hexen II: Die Hand bewegt sich auch in der Ruhe
		at = fmod( cg.time * 0.01, look->attack.last - look->attack.first + 1 );
		re->oldframe = look->attack.first + (int)at;
		re->backlerp = 1 - ( at - (int)at );
		re->frame = re->oldframe == look->attack.last ? look->attack.first : re->oldframe + 1;
	} else if ( re->oldframe > last ) {
		re->oldframe = re->frame = rest;
	} else if ( re->frame > last ) {
		re->frame = drop > 0 && ps->weaponstate == WEAPON_DROPPING ? last : loop && drop <= 0 ? first : rest;
	}
}

// Die zweite Waffe in der linken Hand. shortcut: die Figuren zeigen nur eine
static const char *LeftGun( int era, int weapon ) {
	return era == ERA_UT && weapon == WP_ERA_FIVE ? "v_five" : era == ERA_U4 && weapon == WP_ERA_FOUR ? "v_four" : era == ERA_AVP && weapon == WP_ERA_SIDEARM ? "v_menforcer2" : NULL;
}

// Deus Ex zeigt Waffen mit 75 Grad Blickwinkel im Format 4:3. So viel breiter und höher sehen sie hier genauso groß aus
static float DxWide( void ) {
	return tan( cg.refdef.fov_y * M_PI / 360 ) / ( 0.75f * tan( 37.5f * M_PI / 180 ) );
}

// Mündung im Bild, auf 34 Einheiten Abstand. Vorn, links und oben am Modell gemessen, die Schrotflinten im Rückstoß
static void DxMuzzle( int weapon, vec3_t at ) {
	static const vec3_t	muzzle[ARSENAL] = { [WP_ERA_SIDEARM] = { 50.6f, -7.8f, -9.6f }, [WP_MACHINEGUN] = { 40, -4.5f, -10.3f }, [WP_SHOTGUN] = { 27.5f, -10.5f, -6 }, [WP_ERA_SHOTGUN] = { 30.2f, -12.6f, -2 },
		[WP_RAILGUN] = { 81.2f, -5.1f, -12.9f }, [WP_LIGHTNING] = { 65.8f, -5, -6.7f } };
	const float			*m = muzzle[weapon][0] ? muzzle[weapon] : muzzle[WP_MACHINEGUN], k = 34 / m[0] * DxWide();

	VectorMA( cg.refdef.vieworg, 34, cg.refdef.viewaxis[0], at );
	VectorMA( at, k * m[1], cg.refdef.viewaxis[1], at );
	VectorMA( at, k * m[2], cg.refdef.viewaxis[2], at );
}

// Bewegung des zweiten Feuers aus den Unreal-Spielen, Modell v_…a (Importer.swift, 20 Bilder je Sekunde). qfalse: gerade keine
static qboolean AltFrame( refEntity_t *re, const playerState_t *ps, const char *view, int since ) {
	enum { NONE, SHOT, HOLD, TURN, LOAD };	// nach dem Schuss, solange gedrückt, seitlich halten, Laden
	static const struct { int kind, frames, step; }	moves[3][ARSENAL] = {
		{ [WP_ERA_SIDEARM] = { TURN }, [WP_ERA_FIVE] = { TURN }, [WP_PLASMAGUN] = { HOLD, 10 }, [WP_SHOTGUN] = { SHOT, 10 }, [WP_ERA_EXTRA] = { SHOT, 10 }, [WP_GRENADE_LAUNCHER] = { LOAD, 20, 4 }, [WP_ROCKET_LAUNCHER] = { LOAD, 48, 8 } },
		{ [WP_ERA_SIDEARM] = { SHOT, 9 }, [WP_ERA_FOUR] = { SHOT, 9 }, [WP_PLASMAGUN] = { HOLD, 4 }, [WP_SHOTGUN] = { SHOT, 16 }, [WP_ERA_EXTRA] = { SHOT, 15 }, [WP_GRENADE_LAUNCHER] = { LOAD, 20, 4 }, [WP_ROCKET_LAUNCHER] = { LOAD, 12, 12 } },
		{ [WP_ERA_SIDEARM] = { TURN }, [WP_PLASMAGUN] = { SHOT, 7 }, [WP_SHOTGUN] = { SHOT, 15 }, [WP_ERA_EXTRA] = { SHOT, 10 }, [WP_ERA_SHOTGUN] = { SHOT, 14 }, [WP_GRENADE_LAUNCHER] = { LOAD, 20, 4 }, [WP_ROCKET_LAUNCHER] = { LOAD, 48, 8 }, [WP_GAUNTLET] = { LOAD, 20, 4 } } };
	static int		gun, load, loadTime, held, heldTime;
	const int		era = BG_Era( ps->generic1 ), row = era == ERA_UT ? 0 : era == ERA_U4 ? 1 : 2, now = ps->stats[STAT_LOAD], hold = ( ps->eFlags & EF_ALTFIRE ) != 0;
	const eraAlt_t	*alt = BG_EraAlt( ps->weapon, ps->generic1 );
	int				first = 0, last = moves[row][ps->weapon].frames - 1, kind = moves[row][ps->weapon].kind, step = moves[row][ps->weapon].step;
	float			at;
	qhandle_t		model;

	if ( gun != era * ARSENAL + ps->weapon ) {
		gun = era * ARSENAL + ps->weapon;
		load = held = 0;
		heldTime = -1000;
	}
	if ( now != load ) {
		load = now;
		loadTime = cg.time;
	}
	if ( hold != held ) {
		held = hold;
		heldTime = cg.time;
	}
	if ( !UNREAL( era ) || !kind || !alt || WeaponDrop( ps ) > 0 ) {
		return qfalse;
	}
	at = since * 0.02f;
	if ( kind == TURN ) {
		if ( cg.time - heldTime < 150 ) {
			at = ( cg.time - heldTime ) * 0.02f;
			first = held ? 0 : 7;
			last = first + 2;
		} else if ( !held ) {
			return qfalse;
		} else if ( at < 4 ) {
			first = 3;
			last = 6;
		} else {
			first = last = 2;
			at = 0;
		}
	} else if ( kind == HOLD ) {
		if ( !hold ) {
			return qfalse;
		}
		at = fmod( cg.time * 0.02f, last + 1 );
	} else if ( kind == LOAD && load ) {
		first = ( ( load - 1 ) * step ) % ( last + 1 );
		last = first + step - 1;
		at = MIN( step - 1, (float)( cg.time - loadTime ) * step / alt->loadTime );
	} else if ( era == ERA_U4 && ps->weapon == WP_ROCKET_LAUNCHER && since >= 350 ) {	// lädt nach jedem Schuss hörbar die nächste Rakete nach
		static int	shot, sounds;

		at = ( since - 350 ) * 0.02f;
		if ( at > last ) {
			return qfalse;
		}
		if ( shot != shots ) {
			shot = shots;
			sounds = 0;
		}
		if ( sounds < ( at < 4 ? 1 : 2 ) ) {
			trap_S_StartSound( NULL, ps->clientNum, CHAN_ITEM, Snd( sounds++ ? "u4/snd/rload" : "u4/snd/rturn" ) );
		}
	} else if ( kind == LOAD || !shotKind || at > last ) {
		return qfalse;
	}
	model = Model( era, va( cg_eraHand.integer == HAND_LEFT ? "%sa_l" : "%sa", view ) );
	if ( !model ) {
		return qfalse;
	}
	re->hModel = model;
	re->oldframe = MIN( last, first + (int)at );
	re->frame = MIN( last, re->oldframe + 1 );
	re->backlerp = 1 - ( at - (int)at );
	return qtrue;
}

qboolean CG_EraViewWeapon( playerState_t *ps ) {
	static lerp_t	lerp;
	// So weit sitzt die Waffe in Unreal rechts, siehe die Lage in Importer.swift
	static const float	utSide[ARSENAL] = { [WP_GAUNTLET] = 12.8f, [WP_MACHINEGUN] = 2.8f, [WP_SHOTGUN] = 8, [WP_PLASMAGUN] = 0, [WP_ROCKET_LAUNCHER] = 8, [WP_GRENADE_LAUNCHER] = 6.8f,
		[WP_RAILGUN] = 12.8f, [WP_BFG] = 8, [WP_ERA_EXTRA] = 12.8f, [WP_ERA_SIDEARM] = 16, [WP_ERA_SHOTGUN] = 13.6f, [WP_ERA_FOUR] = 8.8f };
	static const float	u4Side[ARSENAL] = { [WP_GAUNTLET] = 96, [WP_MACHINEGUN] = 55, [WP_SHOTGUN] = 140, [WP_PLASMAGUN] = 39, [WP_ROCKET_LAUNCHER] = 148, [WP_GRENADE_LAUNCHER] = 133,
		[WP_RAILGUN] = 49, [WP_BFG] = 125, [WP_ERA_EXTRA] = 96, [WP_ERA_SIDEARM] = 94, [WP_ERA_SHOTGUN] = 58 };	// SmallViewOffset gegen CenteredOffsetY
	static const float	u1Side[ARSENAL] = { [WP_GAUNTLET] = 16, [WP_MACHINEGUN] = 12, [WP_SHOTGUN] = 12, [WP_PLASMAGUN] = 24, [WP_GRENADE_LAUNCHER] = 5.6f, [WP_RAILGUN] = 9.6f, [WP_ERA_EXTRA] = 14.4f, [WP_ERA_SIDEARM] = 13.6f };
	int			era = CG_ViewEra(), slot = Slot( ps->weapon ), since, frame = 0;
	int			hand = era == ERA_Q2 || UNREAL( era ) ? cg_eraHand.integer : HAND_RIGHT;	// nur dort gab es die Wahl
	const look_t *look = &looks[BG_EraArms( ps->generic1 )][ps->weapon];
	refEntity_t	re;
	vec3_t		angles;
	float		up;
	const char	*left;

	if ( ps->weapon == SLIP_GUN ) {
		if ( !FLAT( era ) && !cg.zoomed ) {		// Doom und Duke zeichnen sie als Bild, siehe SlipPic
			since = cg.predictedPlayerEntity.muzzleFlashTime ? cg.time - cg.predictedPlayerEntity.muzzleFlashTime : 99999;
			memset( &re, 0, sizeof( re ) );
			CG_CalculateWeaponPosition( re.origin, angles );
			AnglesToAxis( angles, re.axis );
			if ( bg_instagib && era == ERA_HEXEN && ( re.hModel = Model( era, "v_storm" ) ) != 0 ) {	// die echte Firestorm aus Portal of Praevus, sonst unser Feuerkorb
				VectorMA( re.origin, 6 - 24 * WeaponDrop( ps ), cg.refdef.viewaxis[2], re.origin );
				VectorCopy( re.origin, re.oldorigin );
				re.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON | RF_MINLIGHT;
				frame = Once( (range_t){ 0, 29 }, since, 20 );		// 1,5 s, so lange lädt sie auch nach
				re.frame = re.oldframe = frame < 0 ? Loop( (range_t){ 30, 77 }, 20 ) : frame;
				CG_AddRefEntityWithPowerups( &re, &cg.predictedPlayerEntity.currentState, TEAM_FREE );
				CG_EraGunLights( &re, era, &cg.predictedPlayerEntity.currentState );
				return qtrue;
			}
			VectorMA( re.origin, ( bg_instagib && era != ERA_HEXEN ? 9.5f : 13 ) - ( bg_instagib ? 2.5f : 5 ) * Com_Clamp( 0, 1, 1 - since / 350.0f ), re.axis[0], re.origin );
			VectorMA( re.origin, hand == HAND_LEFT ? 7 : hand == HAND_CENTER ? 0 : -7, re.axis[1], re.origin );
			VectorMA( re.origin, ( bg_instagib && era == ERA_HEXEN ? -4 : -7 ) - 24 * WeaponDrop( ps ), re.axis[2], re.origin );
			re.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON | RF_MINLIGHT;
			SlipGun( &re, era, !bg_instagib ? 0.7f : era == ERA_HEXEN ? 0.55f : 0.5f, &cg.predictedPlayerEntity.currentState );
		}
		return qtrue;
	}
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
		if ( era == ERA_U4 && ps->weapon == WP_PLASMAGUN ) {	// Mündung der Link Gun, sie sitzt höher und weiter außen
			VectorMA( cg.refdef.vieworg, 30, cg.refdef.viewaxis[0], angles );
			VectorMA( angles, hand == HAND_CENTER ? 0 : hand == HAND_LEFT ? 10.5f : -10.5f, cg.refdef.viewaxis[1], angles );
			VectorMA( angles, -3.5f, cg.refdef.viewaxis[2], angles );
		}
		if ( era == ERA_ET ) {	// Mündung des Flammenwerfers
			VectorMA( cg.refdef.vieworg, 23, cg.refdef.viewaxis[0], angles );
			VectorMA( angles, -5, cg.refdef.viewaxis[1], angles );
			VectorMA( angles, -5, cg.refdef.viewaxis[2], angles );
		}
		if ( era == ERA_B2 ) {	// Düse der Spraydose
			VectorMA( cg.refdef.vieworg, 26, cg.refdef.viewaxis[0], angles );
			VectorMA( angles, -7, cg.refdef.viewaxis[1], angles );
			VectorMA( angles, -5, cg.refdef.viewaxis[2], angles );
		}
		if ( era == ERA_AVP ) {
			VectorMA( cg.refdef.vieworg, 30, cg.refdef.viewaxis[0], angles );
			VectorMA( angles, -7, cg.refdef.viewaxis[1], angles );
			VectorMA( angles, -7, cg.refdef.viewaxis[2], angles );
		}
		if ( era == ERA_TUROK ) {
			VectorMA( cg.refdef.vieworg, 100, cg.refdef.viewaxis[0], angles );
			VectorMA( angles, -16.5f, cg.refdef.viewaxis[1], angles );
			VectorMA( angles, -18, cg.refdef.viewaxis[2], angles );
		}
		if ( era == ERA_DX ) {
			DxMuzzle( WP_LIGHTNING, angles );
		}
		if ( era == ERA_EF ) {
			EfMuzzle( WP_LIGHTNING, angles );
		}
		CG_LightningBolt( &cg.predictedPlayerEntity, angles );
	}
	if ( cg.zoomed && ( UNREAL( era ) || era == ERA_ET || era == ERA_EF || era == ERA_HL || era == ERA_B2 || era == ERA_SIN || era == ERA_DX ) ) {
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
	up = era >= ERA_UT && era != ERA_DUKE ? 0 : -24 * WeaponDrop( ps );
	if ( QUAKE1( era ) ) {
		up += 2;	// wie im Original bei voller Statusleiste, sonst verschwinden die Schrotflinten dahinter
	} else if ( cg_fov.integer > 90 && era != ERA_DX ) {
		up -= 0.1f * ( cg_fov.integer - 90 );
	}
	VectorMA( re.origin, up, cg.refdef.viewaxis[2], re.origin );
	if ( hand == HAND_CENTER ) {
		VectorMA( re.origin, ( era == ERA_U4 ? u4Side : era == ERA_U1 ? u1Side : utSide )[ps->weapon], cg.refdef.viewaxis[1], re.origin );
	}
	VectorCopy( re.origin, re.oldorigin );
	AnglesToAxis( angles, re.axis );
	if ( era == ERA_DX ) {
		VectorScale( re.axis[1], DxWide(), re.axis[1] );
		VectorScale( re.axis[2], DxWide(), re.axis[2] );
		re.nonNormalizedAxes = qtrue;
	}
	re.hModel = Model( era, hand == HAND_LEFT ? va( "%s_l", look->view ) : look->view );
	if ( era == ERA_ET || ( era == ERA_HEXEN && ps->weapon == WP_GAUNTLET ) ) {
		re.hModel = FigureModel( era, look->view, &cg.predictedPlayerEntity.currentState );
	}
	if ( era == ERA_HL && Radio( ps, since, 500 ) ) {
		re.hModel = Model( era, hand == HAND_LEFT ? "v_radio_l" : "v_radio" );
	}
	if ( ( left = LeftGun( era, ps->weapon ) ) != NULL ) {	// zwei Waffen: Jede zeigt ihren eigenen letzten Schuss
		refEntity_t	other = re;

		other.hModel = Model( era, hand == HAND_LEFT ? va( "%s_l", left ) : left );
		other.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON | RF_MINLIGHT;
		if ( !AltFrame( &other, ps, left, cg.time - shotTime[( shots & 1 ? shots : shots - 1 ) & 7] ) ) {
			U4Frame( &other, look, ps, cg.time - shotTime[( shots & 1 ? shots : shots - 1 ) & 7] );
		}
		CG_AddRefEntityWithPowerups( &other, &cg.predictedPlayerEntity.currentState, TEAM_FREE );
		since = cg.time - shotTime[( shots & 1 ? shots - 1 : shots ) & 7];
	}
	if ( MESH( era ) ) {	// auch Turok 2 und Hexen II
		if ( !AltFrame( &re, ps, look->view, since ) ) {
			U4Frame( &re, look, ps, since );
		}
	} else {
		Lerp( &lerp, &re, era * ARSENAL + ps->weapon, frame );
		if ( since < 100 ) {
			re.backlerp = 0;	// der Schuss ist sofort zu sehen
		}
	}
	re.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON | RF_MINLIGHT;
	CG_AddRefEntityWithPowerups( &re, &cg.predictedPlayerEntity.currentState, TEAM_FREE );
	if ( since < 80 && Flashes( ps->weapon, era ) ) {
		trap_R_AddLightToScene( cg.refdef.vieworg, 250, 1, 0.8f, 0.4f );
	}
	if ( era == ERA_HL && since < 50 && ( slot == 1 || ps->weapon == WP_SHOTGUN || ps->weapon == WP_ERA_EXTRA ) ) {	// Mündungsfeuer
		VectorMA( cg.refdef.vieworg, 34, cg.refdef.viewaxis[0], angles );
		VectorMA( angles, -6, cg.refdef.viewaxis[1], angles );
		VectorMA( angles, -5.5f, cg.refdef.viewaxis[2], angles );
		Card( va( "hl/blitz%i", cg.predictedPlayerEntity.muzzleFlashTime % 3 ), angles, 9, cg.predictedPlayerEntity.muzzleFlashTime, 1, 1, 1 );
	}
	if ( era == ERA_B2 && since < 60 && Flashes( ps->weapon, era ) && slot != 4 && slot != 6 && slot != 7 ) {
		VectorMA( cg.refdef.vieworg, 34, cg.refdef.viewaxis[0], angles );
		VectorMA( angles, -7, cg.refdef.viewaxis[1], angles );
		VectorMA( angles, -5.5f, cg.refdef.viewaxis[2], angles );
		Card( slot == 3 ? "b2/blitz3" : slot == 1 ? "b2/blitz0" : slot == 8 ? "b2/blitz2" : "b2/blitz1", angles, slot == 1 ? 9 : 14, slot == 8 ? 0 : cg.predictedPlayerEntity.muzzleFlashTime, 1, 1, 1 );
	}
	if ( IS_MARINE( ps->generic1 ) && since < 60 && ( slot <= 3 && ps->weapon != WP_GAUNTLET ) && !( ps->weapon == WP_MACHINEGUN && shotKind ) ) {
		VectorMA( cg.refdef.vieworg, 34, cg.refdef.viewaxis[0], angles );
		VectorMA( angles, ps->weapon == WP_ERA_SIDEARM && shots & 1 ? 7 : -7, cg.refdef.viewaxis[1], angles );
		VectorMA( angles, -5, cg.refdef.viewaxis[2], angles );
		Card( "av/stern", angles, slot == 2 ? 6 : 8, since, 1, 0.8f, 0.4f );
	}
	if ( era == ERA_SIN && since < 60 && Flashes( ps->weapon, era ) && ps->weapon != WP_ERA_SHOTGUN && slot != 4 && slot != 5 ) {
		VectorMA( cg.refdef.vieworg, 34, cg.refdef.viewaxis[0], angles );
		VectorMA( angles, -7, cg.refdef.viewaxis[1], angles );
		VectorMA( angles, -5.5f, cg.refdef.viewaxis[2], angles );
		Card( slot == 3 ? "si/puls0" : "si/blitz0", angles, slot == 1 ? 9 : 13, cg.predictedPlayerEntity.muzzleFlashTime, 1, 1, 1 );
	}
	if ( era == ERA_DX && since < 60 && Flashes( ps->weapon, era ) && ps->weapon != WP_LIGHTNING && slot != 4 && slot != 5 ) {
		DxMuzzle( ps->weapon, angles );
		Card( va( "dx/blitz%i", cg.predictedPlayerEntity.muzzleFlashTime % 7 ), angles, slot == 1 ? 5 : 8, 0, 1, 1, 1 );
	}
	if ( era == ERA_AVP && !IS_MARINE( ps->generic1 ) && since < 80 && ( slot == 1 || ps->weapon == WP_PLASMAGUN ) ) {	// die Schulterkanone sitzt neben dem Kopf
		VectorMA( cg.refdef.vieworg, 34, cg.refdef.viewaxis[0], angles );
		VectorMA( angles, slot == 1 ? -7 : 9, cg.refdef.viewaxis[1], angles );
		VectorMA( angles, slot == 1 ? -5 : 8, cg.refdef.viewaxis[2], angles );
		Card( "av/stern", angles, slot == 1 ? 7 : 10, since, slot == 1 ? 0.35f : 0.4f, slot == 1 ? 1 : 0.65f, slot == 1 ? 0.45f : 1 );
	}
	if ( era == ERA_B2 && since < 80 && ps->weapon == WP_ERA_EXTRA ) {
		VectorMA( cg.refdef.vieworg, 34, cg.refdef.viewaxis[0], angles );
		VectorMA( angles, -7, cg.refdef.viewaxis[1], angles );
		VectorMA( angles, -5.5f, cg.refdef.viewaxis[2], angles );
		Card( "b2/laser0", angles, 7, 0, 1, 1, 1 );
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

static void Plate( float x, float y, float w, float h, float r, float g, float b, float a );

static void PutMinus( float x, float y, float w, float h, float r, float g, float b ) {	// für Spiele, deren Ziffern kein Minus haben
	Plate( ox + x * sx, y * sy, w * sx, h * sy, r, g, b, 1 );
}

// Punktestand ohne Vorzeichen, gibt den linken Rand der Ziffern zurück
static float PutScore( const char *prefix, int value, float right, float y, float width, int maxDigits ) {
	value = MIN( abs( value ), maxDigits == 2 ? 99 : 999 );
	PutNum( prefix, value, right, y, width, maxDigits );
	return right - ( value > 99 ? 3 : value > 9 ? 2 : 1 ) * width;
}

// Doom und Duke zeigen Waffen als Bild. Die Nummer sagt, wie weit der Ring geladen ist: 0 leer, 4 voll, 5 Schuss
static void SlipPic( const playerState_t *ps, int era, int since, float x, float y, float w ) {
	int		n = since < 150 ? 5 : 4 * Com_Clamp( 0, 1, 1 - ( ps->powerups[PW_SLIP] - cg.time ) / (float)SLIP_RELOAD );

	trap_R_DrawStretchPic( ox + x * sx, y * sy, w * sx, w * sx, 0, 0, 1, 1, trap_R_RegisterShaderNoMip( va( "models/slip/%s%s%i.tga", bg_instagib ? "i_" : "", dirs[era], n ) ) );
}

// Bildschritt der Doppelflinte. Ohne den echten Takt (g_doomSSG) lädt sie im Ausgewogenen schneller
static float SsgTic( int since ) {
	return since / TIC * ( cgs.eraSSG || bg_arsenal == ORIGINAL ? 1 : 1.6f );
}

// Öffnen, Laden und Schließen der Doppelflinte klingen auch ohne sichtbare Waffe
static void DoomReload( const playerState_t *ps ) {
	static const struct { short tic; const char *snd; } steps[] = { { 21, "d/snd/dsdbopn" }, { 35, "d/snd/dsdbload" }, { 48, "d/snd/dsdbcls" } };
	static int	last = 99;
	int			i, tic;

	if ( ps->weapon != WP_SHOTGUN || ps->stats[STAT_HEALTH] <= 0 || !cg.predictedPlayerEntity.muzzleFlashTime ) {
		last = 99;
		return;
	}
	tic = MIN( 99, SsgTic( cg.time - cg.predictedPlayerEntity.muzzleFlashTime ) );
	for ( i = 0 ; i < ARRAY_LEN( steps ) ; i++ ) {
		if ( last < steps[i].tic && tic >= steps[i].tic && tic < 60 ) {
			trap_S_StartLocalSound( Snd( steps[i].snd ), CHAN_AUTO );
		}
	}
	last = tic;
}

static void DoomWeapon( playerState_t *ps ) {
	static const struct { char pic; int tics; } ssg[] = { { 'A', 7 }, { 'B', 7 }, { 'C', 7 }, { 'D', 7 }, { 'E', 7 }, { 'F', 7 }, { 'G', 6 }, { 'H', 6 }, { 'A', 3 } };
	static const struct { char pic; int tics; } fist[] = { { 'B', 4 }, { 'C', 4 }, { 'D', 5 }, { 'C', 4 }, { 'B', 5 } };
	int			since, i;
	float		tic, x, y, bob;
	char		base = 'A', flash[16] = "";
	const char	*art = looks[ERA_DOOM][ps->weapon].view;
	byte		rgba[4];
	vec4_t		color;

	if ( ( !art && ps->weapon != SLIP_GUN ) || ps->stats[STAT_HEALTH] <= 0 || !cg_drawGun.integer || cg.renderingThirdPerson ) {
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
	case WP_BFG:	// im Ausgewogenen ohne die 20 Tics Aufladen vor dem Blitz
		if ( bg_arsenal == ORIGINAL ) {
			tic -= 20;
			if ( tic < 0 ) {
				break;
			}
			base = 'B';
		}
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
		tic = SsgTic( since );
		if ( tic < 7 ) {
			Com_sprintf( flash, sizeof( flash ), "d/SHT2%c0", tic < 4 ? 'I' : 'J' );
		}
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
	// Dooms Waffenpendeln: 16 Einheiten bei vollem Lauf, Pause beim Schießen
	bob = since < 300 || !cg_eraBob.integer ? 0 : Com_Clamp( 0, 16, cg.xyspeed / 24 );
	x = bob * cos( cg.time * 0.001f * 35 / 64 * 2 * M_PI );
	y = 16 + bob * fabs( sin( cg.time * 0.001f * 35 / 64 * 2 * M_PI ) ) + 100 * WeaponDrop( ps );
	LightAt( cg.refdef.vieworg, since < 110, rgba );
	color[0] = rgba[0] / 255.0f; color[1] = rgba[1] / 255.0f; color[2] = rgba[2] / 255.0f; color[3] = 1;
	trap_R_SetColor( color );
	if ( ps->weapon == SLIP_GUN ) {
		SlipPic( ps, ERA_DOOM, since, x + 100, y + 64 + ( since < 200 ? 6 : 0 ), 120 );
	} else {
		PutPic( va( "d/%s%c0", art, base ), x, y );
	}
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
	case SLIP_GUN:
		SlipPic( ps, ERA_DUKE, since, x + 150, y + 150 + ( since < 200 ? 6 : 0 ), 120 );
		break;
	case WP_ERA_SIDEARM:
		if ( since >= 167 && since < 167 + ReloadTime( ps ) ) {	// Magazin raus, neues hinein, Schlitten zurück
			tick = 5 + 22 * ( since - 167 ) / ReloadTime( ps );
			if ( lastTick < 5 || lastTick > tick ) {
				trap_S_StartLocalSound( Snd( "duke/snd/clipout" ), CHAN_AUTO );
			} else if ( lastTick < 15 && tick >= 15 ) {
				trap_S_StartLocalSound( Snd( "duke/snd/clipin" ), CHAN_AUTO );
			}
			lastTick = tick;
			if ( tick < 10 ) {
				PutPic( "duke/v2528", x + 182, y + 230 );
			} else if ( tick < 20 ) {
				PutPic( "duke/v2530", x + ( tick < 15 ? 232 - tick * 8 : 112 + tick * 2 ), y + ( tick < 15 ? 130 + tick * 16 : 430 - tick * 8 ) );
				PutPic( "duke/v2529", x + 212, y + 220 );
			} else if ( tick < 25 ) {
				PutPic( "duke/v2532", x + ( tick < 23 ? 172 : 152 ), y + ( tick < 23 ? 235 : 245 ) );
				PutPic( "duke/v2529", x + 212, y + ( tick < 23 ? 210 : 220 ) );
			} else {
				PutPic( "duke/v2529", x + 188, y + 235 );
			}
			break;
		}
		lastTick = 0;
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
	case WP_ERA_FOUR:		// Shrinker und Expander: der Kristall steckt hinter dem Gehäuse, der des Expanders leuchtet rot
	case WP_ERA_FIVE: {
		const int	big = ps->weapon == WP_ERA_FIVE, busy = since < ( big ? 130 : 330 ), wild = busy ? ( cg.time / 33 ) & 3 : 0;

		if ( big ) {
			color[1] *= 0.35f;
			color[2] *= 0.25f;
			trap_R_SetColor( color );
		}
		PutPic( va( "duke/v%i", busy ? 2559 + ( cg.time / 60 ) % 3 : 2558 ), x + 212 - wild, y + 258 + wild );
		color[1] = rgba[1] / 255.0f;
		color[2] = rgba[2] / 255.0f;
		trap_R_SetColor( color );
		PutPic( va( "duke/v%i", ( big ? 2554 : 2556 ) + busy ), x + 216 - wild, y + 258 + wild );
		break;
	}
	case WP_ERA_EXTRA: {	// Laser Tripbomb: zwei Hände drücken sie an die Wand
		const genPic_t	*g = Pic( va( "duke/v%i", tick < 16 ? 2563 + MIN( 2, tick >> 2 ) : 2563 ) );
		const float		down = tick > 6 && tick < 30 ? tick < 16 ? ( tick - 6 ) * 8 : MAX( 0, 30 - tick ) * 6 : 0;

		if ( tick < 4 || tick >= 16 ) {
			PutPic( "duke/v2566", x + 150, y + 224 + down );
		}
		if ( g ) {
			PutPic( g->name, x + 138, y + 239 + down );
			trap_R_DrawStretchPic( ox + ( x + 160 - ( g->w - g->left ) ) * sx, ( y + 239 + down - g->top ) * sy, g->w * sx, g->h * sy, g->s, 0, 0, g->t, g->shader );
		}
		break;
	}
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

// Waffen aus Blood (QAV-Dateien): ganze Bilder an ihrem Platz auf 320 x 200, 120 Schritte je Sekunde
static void BloodWeapon( playerState_t *ps ) {
	static const struct bloodGun { const char *name; int idle, shots, ticks, up, down; } guns[ARSENAL] = {	// wie blutWaffen in Blood.swift, dahinter die Bilder beim Ziehen und Wegstecken
		[WP_GAUNTLET] = { "FORK", 1, 10, 5, 5, 5 }, [WP_SHOTGUN] = { "SHOT", 1, 8, 5, 5, 5 }, [WP_MACHINEGUN] = { "TOMM", 1, 8, 8, 6, 6 }, [WP_ROCKET_LAUNCHER] = { "NAPA", 5, 9, 7, 6, 6 }, [WP_GRENADE_LAUNCHER] = { "BUND", 3, 17, 5, 6, 6 },
		[WP_LIGHTNING] = { "SPRA", 3, 4, 5, 0, 5 }, [WP_PLASMAGUN] = { "TESL", 3, 8, 6, 6, 6 }, [WP_BFG] = { "LEEC", 0, 13, 5, 5, 4 }, [WP_RAILGUN] = { "VOOD", 1, 12, 5, 4, 4 }, [WP_ERA_SIDEARM] = { "FLAR", 1, 8, 8, 6, 5 },
		[WP_ERA_FOUR] = { "PROX", 5, 13, 6, 5, 5 }, [WP_ERA_FIVE] = { "REMO", 6, 13, 6, 5, 6 } }, radio = { "REMD", 6, 9, 5, 5, 5 };
	const struct bloodGun	*gun = &guns[ps->weapon < ARSENAL ? ps->weapon : WP_NONE];
	static float	sway;
	static int		lastTime, loaded;
	const float		step = Com_Clamp( 0, 0.1f, ( cg.time - lastTime ) * 0.001f ), drop = WeaponDrop( ps );
	int				since, frame;
	float			x, y;
	byte			rgba[4];
	vec4_t			color;

	lastTime = cg.time;
	if ( ps->stats[STAT_HEALTH] <= 0 || !cg_drawGun.integer || cg.renderingThirdPerson ) {
		return;
	}
	since = cg.predictedPlayerEntity.muzzleFlashTime ? cg.time - cg.predictedPlayerEntity.muzzleFlashTime : 99999;
	if ( cg_eraBob.integer && ps->groundEntityNum != ENTITYNUM_NONE ) {
		sway += step * 6 * Com_Clamp( 0, 1, cg.xyspeed / 366 );
	}
	if ( Radio( ps, since, shotKind == DETONATE ? 370 : 650 ) ) {
		gun = &radio;
	}
	x = 8 * sin( sway );
	y = 5 * fabs( cos( sway ) ) + ( ps->weapon == SLIP_GUN ? 100 * drop : 0 );
	LightAt( cg.refdef.vieworg, since < 110, rgba );
	color[0] = rgba[0] / 255.0f; color[1] = rgba[1] / 255.0f; color[2] = rgba[2] / 255.0f; color[3] = 1;
	trap_R_SetColor( color );
	if ( ps->weapon == SLIP_GUN ) {
		SlipPic( ps, ERA_BLOOD, since, x + 100, y + 84 + ( since < 200 ? 6 : 0 ), 120 );
	} else if ( gun->name && drop > 0 ) {
		if ( ps->weaponstate == WEAPON_RAISING && gun->up ) {
			PutPic( va( "bl/v%sU%i", gun->name, (int)( ( 1 - drop ) * ( gun->up - 0.01f ) ) ), x, y );
		} else {
			PutPic( va( "bl/v%sD%i", gun->name, (int)( drop * ( gun->down - 0.01f ) ) ), x, y );
		}
	} else if ( gun->name ) {
		frame = since < 3000 ? (int)( since * 0.12f / gun->ticks ) : 999;
		if ( ps->weapon == WP_LIGHTNING && since < 150 ) {
			frame = ( cg.time / 42 ) % gun->shots;
		}
		if ( ps->weapon == WP_SHOTGUN && since >= 333 && frame < 22 && ps->weaponstate == WEAPON_FIRING && since + ps->weaponTime > 500 ) {	// beide Läufe leer: nachladen
			if ( loaded != cg.predictedPlayerEntity.muzzleFlashTime ) {
				loaded = cg.predictedPlayerEntity.muzzleFlashTime;
				trap_S_StartLocalSound( Snd( "bl/snd/load" ), CHAN_AUTO );
			}
			PutPic( va( "bl/vSHOTF%i", frame ), x, y );
		} else if ( frame < gun->shots ) {
			PutPic( va( "bl/v%sF%i", gun->name, frame ), x, y );
		} else if ( !gun->idle ) {	// der Schädel ruht dort, wo sein Schuss beginnt
			PutPic( va( "bl/v%sF0", gun->name ), x, y );
		} else {
			PutPic( va( "bl/v%sI%i", gun->name, ( cg.time / 100 ) % gun->idle ), x, y );
		}
	}
	trap_R_SetColor( NULL );
}

/*
======================================================================
Wackeln beim Laufen, wie im jeweiligen Original
======================================================================
*/

static float Quake1Bob( void ) {	// V_CalcBob, Half-Life rechnet genauso, aber ruhiger
	const float	turn = CG_ViewEra() == ERA_HL ? 0.8f : 0.6f;
	float	cycle = fmod( cg.time * 0.001f, turn ) / turn * 2 * M_PI, bob = cg.xyspeed * ( CG_ViewEra() == ERA_HL ? 0.01f : 0.02f );

	return Com_Clamp( -7, 4, bob * 0.3f + bob * 0.7f * sin( cycle ) );
}

// Rückstoß im Blick, das Ziel bewegt er nicht. Doom, Duke und Quake 3 hatten keinen.
void CG_EraKick( vec3_t origin, vec3_t angles ) {
	static const signed char	q2[ARSENAL] = { [WP_GAUNTLET] = -1, [WP_SHOTGUN] = -2, [WP_ERA_SHOTGUN] = -2, [WP_PLASMAGUN] = -1, [WP_ROCKET_LAUNCHER] = -1, [WP_GRENADE_LAUNCHER] = -1, [WP_RAILGUN] = -3 };
	const centity_t	*me = &cg.predictedPlayerEntity;
	// ShakeView: { Rolle in Grad, Dauer in ms, nach unten } für UT99, { zurück, Dauer, nach oben } für UT2004, Längen in unseren Einheiten
	static const float	ut[ARSENAL][3] = { [WP_ERA_SIDEARM] = { 1.1f, 100, 1.2f }, [WP_MACHINEGUN] = { 0.75f, 100, 2 }, [WP_PLASMAGUN] = { 0.75f, 100, 2 }, [WP_SHOTGUN] = { 1.9f, 150, 2 },
		[WP_ROCKET_LAUNCHER] = { 1.9f, 200, 2 }, [WP_BFG] = { 1.9f, 200, 2 }, [WP_RAILGUN] = { 2.2f, 150, 2 }, [WP_ERA_SHOTGUN] = { 0.65f, 100, 1.2f }, [WP_ERA_EXTRA] = { 1.65f, 100, 1.2f }, [WP_GRENADE_LAUNCHER] = { 1.65f, 100, 1.2f }, [WP_ERA_FIVE] = { 1.1f, 100, 1.2f } };
	static const float	u4[ARSENAL][3] = { [WP_SHOTGUN] = { 14, 200, 0 }, [WP_ROCKET_LAUNCHER] = { 14, 200, 0 }, [WP_ERA_EXTRA] = { 6, 150, 0 }, [WP_ERA_SHOTGUN] = { 6, 150, 0 }, [WP_RAILGUN] = { 11, 200, 7 }, [WP_BFG] = { 14, 200, 0 } };
	static const byte	hl[ARSENAL] = { [WP_ERA_SIDEARM] = 2, [WP_ERA_EXTRA] = 10, [WP_MACHINEGUN] = 2, [WP_SHOTGUN] = 5, [WP_RAILGUN] = 2, [WP_ROCKET_LAUNCHER] = 5, [WP_BFG] = 5 };	// punchangle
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
	case ERA_HL:	// V_DropPunchAngle: 10 Grad je Sekunde und die Hälfte des Rests
		angles[PITCH] -= MAX( 0, hl[weapon] * ( 1 - since * 0.0005f ) - since * 0.01f );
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
	case ERA_U1:
		if ( since < ut[weapon][1] ) {
			k = 1 - since / ut[weapon][1];
			angles[ROLL] += k * ut[weapon][0] * ( me->muzzleFlashTime & 1 ? 1 : -1 );
			origin[2] -= k * ut[weapon][2];
		}
		break;
	case ERA_U4:
		if ( weapon == WP_MACHINEGUN || weapon == WP_ERA_SIDEARM || weapon == WP_ERA_FOUR ) {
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
	static int	last[MAX_GENTITIES];
	int			era = EntEra( num ), weapon = cg_entities[num].currentState.weapon;
	qboolean	first = cg.time - last[num] > 600 || cg.time < last[num];

	last[num] = cg.time;
	if ( UNREAL( era ) && HasEra( era ) && weapon == WP_ROCKET_LAUNCHER ) {	// erst dreht sich der Lauf, dann rutscht die Rakete hinein
		trap_S_StartSound( NULL, num, CHAN_ITEM, Snd( va( "%s/snd/rturn", dirs[era] ) ) );
		trap_S_StartSound( NULL, num, CHAN_BODY, Snd( va( "%s/snd/rload", dirs[era] ) ) );
		return;
	}
	if ( UNREAL( era ) && HasEra( era ) && weapon == WP_GRENADE_LAUNCHER ) {	// ein einziges Geräusch für das ganze Laden
		if ( first ) {
			trap_S_StartSound( NULL, num, CHAN_ITEM, Snd( va( "%s/snd/gload", dirs[era] ) ) );
		}
		return;
	}

	if ( era == ERA_ET && HasEra( era ) ) {	// die Panzerfaust lädt auf, 0,75 s
		trap_S_StartSound( NULL, num, CHAN_WEAPON, Snd( "et/snd/spin" ) );
		return;
	}
	if ( era == ERA_HL && HasEra( era ) ) {	// die Tau Cannon läuft an
		if ( first ) {
			trap_S_StartSound( NULL, num, CHAN_ITEM, Snd( "hl/snd/spin" ) );
		}
		return;
	}
	if ( era == ERA_U1 && cg_entities[num].currentState.weapon == WP_GAUNTLET ) {
		trap_S_StartSound( NULL, num, CHAN_ITEM, Snd( "u1/snd/hammeralt" ) );
		return;
	}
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
	case ERA_HEXEN:
		origin[2] += Quake1Bob();
		side = DotProduct( cg.predictedPlayerState.velocity, cg.refdef.viewaxis[1] );
		angles[ROLL] -= Com_Clamp( -2, 2, side / 100 );	// V_CalcRoll
		return qtrue;
	case ERA_HL:
		origin[2] += Quake1Bob();
		return qtrue;
	case ERA_BLOOD:
	case ERA_DUKE:
		bobTime += frame * ( CG_ViewEra() == ERA_BLOOD ? 6 : 4 ) * Com_Clamp( 0, 1, cg.xyspeed / 294 );
		if ( cg.predictedPlayerState.groundEntityNum != ENTITYNUM_NONE ) {
			origin[2] += 4 * Com_Clamp( 0, 1, cg.xyspeed / 294 ) * fabs( sin( bobTime ) );
		}
		return qtrue;
	case ERA_UT:
	case ERA_U1:
	case ERA_U4:	// Pawn.CheckBob, Längen mal 0,8
		bobTime += cg.xyspeed < 8 ? 0.2f * frame : frame * ( 0.3f + 0.7f * cg.xyspeed / 320 );
		if ( cg.predictedPlayerState.groundEntityNum != ENTITYNUM_NONE ) {
			VectorMA( origin, ( CG_ViewEra() == ERA_U4 ? 0.006f : 0.0064f ) * cg.xyspeed * sin( 8 * bobTime ), cg.refdef.viewaxis[1], origin );
			origin[2] += ( CG_ViewEra() == ERA_U4 ? 0.0045f : 0.0048f ) * cg.xyspeed * sin( 16 * bobTime );
		}
		return qtrue;
	}
	return qfalse;
}

// Lage der Waffe zum Auge. qfalse: wie in cg_weapons.c
qboolean CG_EraGunBob( vec3_t origin ) {
	if ( ( QUAKE1( CG_ViewEra() ) || CG_ViewEra() == ERA_HL ) && cg_eraBob.integer ) {
		VectorMA( origin, Quake1Bob() * 0.4f, cg.refdef.viewaxis[0], origin );
	}
	return !cg_eraBob.integer || QUAKE1( CG_ViewEra() ) || UNREAL( CG_ViewEra() ) || CG_ViewEra() == ERA_HL;
}

/*
======================================================================
Fadenkreuz und Punktetafel
======================================================================
*/

enum { LEFT, MIDDLE, RIGHT };

static char	deathText[128];	// wie der Betrachter zuletzt starb, im Wortlaut seiner Ära
static int	boardTime;		// die Punktetafel steht gerade

// Größe der Schrift für Unreal und Turok 2, die Bilder kommen verschieden groß
static float TextScale( int era ) {
	return cgs.glconfig.vidHeight / 900.0f * ( era == ERA_U4 ? 0.5f : era == ERA_TUROK || era == ERA_ET ? 0.6f : era == ERA_HEXEN ? 2.2f : era == ERA_EF ? 1.4f : era == ERA_HL ? 1.9f : era == ERA_B2 || era == ERA_AVP || era == ERA_SIN ? 1.7f : 1 );
}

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
			c = ( FLAT( era ) && era != ERA_BLOOD ) || era == ERA_TUROK ? toupper( s[i] & 127 ) : s[i] & 127;
			g = glyphs[era][c];
			if ( g && pass ) {
				trap_R_DrawStretchPic( x, y, g->w * kx, g->h * ky, 0, 0, g->s, g->t, g->shader );
			}
			*( pass ? &x : &w ) += kx * ( QUAKE1( era ) || era == ERA_Q2 ? 8 : g ? g->w + ( era == ERA_DUKE ) + 2 * ( era == ERA_TUROK ) : FLAT( era ) ? 4 : era >= ERA_U4 ? 12 : 6 );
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

// Die großen Schriften von Duke Nukem 3D und Blood kennen nur Großbuchstaben und Ziffern
static void DukeTitle( int era, const char *s, float y ) {
	int		pass, i;
	float	x = 160;

	for ( pass = 0 ; pass < 2 ; pass++ ) {
		float	at = x;
		for ( i = 0 ; s[i] ; i++ ) {
			const genPic_t	*g = Pic( va( "%s/titel%i", dirs[era], toupper( s[i] & 127 ) ) );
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
	FullPic( era == ERA_EF ? "" : era == ERA_U4 ? va( "u4/load%i", (int)( map[0] + strlen( map ) ) & 3 ) : va( "%s/load", dirs[era] ) );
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
	case ERA_HEXEN:
		Centered( va( "%s/loading", dirs[era] ), 64 );
		break;
	case ERA_Q2:
		Canvas( 240 );
		Centered( "q2/loading", 112 );
		break;
	case ERA_DUKE:
		DukeTitle( era, "Entering", 82 );
		DukeTitle( era, title, 106 );
		break;
	case ERA_BLOOD:
		DukeTitle( era, "Loading", 14 );
		DukeTitle( era, title, 174 );
		break;
	case ERA_HL:	// "LOADING" steht schon im Bild
		Write( era, title, cgs.glconfig.vidWidth / 2, 432 * k, 1.2f * k, 1.2f * k, MIDDLE, colorWhite );
		break;
	case ERA_UT:
		Write( era, "LOADING", cgs.glconfig.vidWidth / 2 - 280 * k, 60 * k, 1.2f * k, 1.2f * k, LEFT, colorWhite );	// links neben dem Zeichen
		for ( p = text ; *( word = COM_Parse( &p ) ) ; y += 22 ) {	// ein Wort je Zeile, daneben ist wenig Platz
			Write( era, word, cgs.glconfig.vidWidth / 2 - 280 * k, y * k, 0.8f * k, 0.8f * k, LEFT, colorWhite );
		}
		break;
	case ERA_ET: {	// Foto der Karte auf der Landkarte Europas
		const genPic_t	*g = Pic( va( "et/shot_%s", map ) );
		if ( !g ) {
			g = Pic( "et/shot" );
		}
		if ( g ) {
			trap_R_DrawStretchPic( cgs.glconfig.vidWidth / 2 - 110 * k, 100 * k, 220 * k, 220 * k, 0, 0, g->s, g->t, g->shader );
		}
		Plate( cgs.glconfig.vidWidth / 2 - 170 * k, 340 * k, 340 * k, 30 * k, 0, 0, 0, 0.6f );
		Write( era, title, cgs.glconfig.vidWidth / 2, 344 * k, 0.6f * k, 0.6f * k, MIDDLE, colorWhite );
		break;
	}
	case ERA_EF: {	// Zeichen der Föderation, darüber der Schriftzug, daneben das Bild der Karte
		const genPic_t	*g = Pic( "ef/load" ), *logo = Pic( "ef/logo" ), *shot = Pic( va( "ef/shot_%s", map ) );
		const float		mid = cgs.glconfig.vidWidth / 2;

		if ( logo ) {
			trap_R_DrawStretchPic( mid - 160 * k, -30 * k, 320 * k, 160 * k, 0, 0, logo->s, logo->t, logo->shader );
		}
		if ( g ) {
			trap_R_DrawStretchPic( mid - ( shot ? 270 : 130 ) * k, 110 * k, 260 * k, 260 * k, 0, 0, g->s, g->t, g->shader );
		}
		if ( shot ) {
			trap_R_DrawStretchPic( mid + 20 * k, 120 * k, 240 * k, 240 * k, 0, 0, shot->s, shot->t, shot->shader );
		}
		Write( era, title, mid, 400 * k, 1.5f * k, 1.5f * k, MIDDLE, colorWhite );
		break;
	}
	case ERA_AVP:
	case ERA_SIN:
	case ERA_DX:
	case ERA_B2:	// rechts unten steht schon der Schriftzug
		Write( era, va( "Loading %s", title ), cgs.glconfig.vidWidth / 2, 30 * k, 1.6f * k, 1.6f * k, MIDDLE, colorWhite );
		break;
	default:
		Write( era, va( "Loading %s", title ), cgs.glconfig.vidWidth / 2 + 300 * k, 420 * k, 0.8f * k, 0.8f * k, RIGHT, colorWhite );
	}
	return qtrue;
}

static void Plus( float x, float y, float size, float thick, const float *color ) {
	trap_R_SetColor( color );
	trap_R_DrawStretchPic( x - size / 2, y - thick / 2, size, thick, 0, 0, 0, 0, cgs.media.whiteShader );
	trap_R_DrawStretchPic( x - thick / 2, y - size / 2, thick, size, 0, 0, 0, 0, cgs.media.whiteShader );
	trap_R_SetColor( NULL );
}

static void Tile( const genPic_t *g, float x, float y, float w, float h, float sx, float sy, float sw, float sh ) {	// Ausschnitt in Punkten der Vorlage mit 512 x 512, negativ: gespiegelt
	trap_R_DrawStretchPic( x, y, w, h, sx / 512 * g->s, sy / 512 * g->t, ( sx + sw ) / 512 * g->s, ( sy + sh ) / 512 * g->t, g->shader );
}

// Zielfernrohre aus UT2004: die Lightning Gun (SniperRifle.uc) und das alte Gewehr (ClassicSniperRifle.uc), dazu die Anzeige, wie weit der nächste Schuss ist
static void U4Scope( const playerState_t *ps ) {
	const float		w = cgs.glconfig.vidWidth, h = cgs.glconfig.vidHeight, k = h / 480, cx = w / 2, cy = h / 2;
	const float		ready = Com_Clamp( 0, 1, 1 - ( ps->weaponstate == WEAPON_FIRING ? ps->weaponTime : 0 ) / (float)MAX( 1, BG_EraFireTime( ps->weapon, ps->generic1, qfalse ) ) );
	vec4_t			blue = { 0.28f, 0.35f, 0.49f, 1 }, red = { 1, 0, 0, 1 }, bar = { ready, 0, 1, 0.8f };
	int				i;

	if ( ps->weapon == WP_RAILGUN ) {
		const float	part = MIN( 0.5f, 0.25f * ( w / h ) / ( 4 / 3.0f ) );

		trap_R_DrawStretchPic( 0, 0, w, h, 0.5f - part, 0.25f, 0.5f + part, 0.75f, trap_R_RegisterShaderNoMip( "gen/u4/pic/zoom" ) );
		for ( i = 0 ; i < 4 ; i++ ) {	// vier Winkel um die Mitte und ein roter Strich an jeder Seite
			const int	sx = i & 1 ? 1 : -1, sy = i & 2 ? 1 : -1;

			trap_R_SetColor( blue );
			trap_R_DrawStretchPic( cx + sx * 135 * k - ( sx > 0 ? 40 * k : 0 ), cy + sy * 105 * k - k, 40 * k, 2 * k, 0, 0, 0, 0, cgs.media.whiteShader );
			trap_R_DrawStretchPic( cx + sx * 135 * k - k, cy + sy * 105 * k - ( sy > 0 ? 40 * k : 0 ), 2 * k, 40 * k, 0, 0, 0, 0, cgs.media.whiteShader );
			trap_R_SetColor( red );
			if ( i & 1 ) {
				trap_R_DrawStretchPic( cx - k, cy + sy * 36 * k - 6 * k, 2 * k, 12 * k, 0, 0, 0, 0, cgs.media.whiteShader );
			} else {
				trap_R_DrawStretchPic( cx + sy * 36 * k - 6 * k, cy - k, 12 * k, 2 * k, 0, 0, 0, 0, cgs.media.whiteShader );
			}
		}
	} else {
		const genPic_t	*g = Pic( "u4/scope2" );
		const float		s = h / 768, b = 160 * s;

		Tile( g, cx - 169 * s, cy - 155 * s, 169 * s, 310 * s, 164, 35, 169, 310 );
		Tile( g, cx, cy - 155 * s, 169 * s, 310 * s, 332, 345, -169, -310 );
		for ( i = 0 ; i < 4 ; i++ ) {
			const int	right = i & 1, low = i >> 1;

			Tile( g, right ? w - b - 111 * s : b, low ? h - b - 111 * s : b, 111 * s, 111 * s, right ? 111 : 0, low ? 111 : 0, right ? -111 : 111, low ? -111 : 111 );
			Tile( g, right ? w - b : 0, low ? h - b : 0, b, b, right ? 159 : 0, low ? 116 : 274, right ? -159 : 159, low ? 158 : -158 );
		}
		Tile( g, b, 0, w - 2 * b, b, 284, 512, 32, -160 );
		Tile( g, b, h - b, w - 2 * b, b, 284, 352, 32, 160 );
		Tile( g, 0, b, b, h - 2 * b, 0, 308, 160, 32 );
		Tile( g, w - b, b, b, h - 2 * b, 160, 308, -160, 32 );
	}
	if ( ready >= 1 ) {
		VectorSet( bar, 0, 1, 0 );
	}
	trap_R_SetColor( bar );
	trap_R_DrawStretchPic( cx - 135 * k, cy + 112 * k, 270 * k * ready, 4 * k, 0, 0, 0, 0, cgs.media.whiteShader );
	trap_R_SetColor( NULL );
}

// qfalse: Quake 3 zeichnet sein eigenes Fadenkreuz
qboolean CG_EraCrosshair( void ) {
	static const vec4_t	green = { 0, 0.94f, 0, 1 }, orange = { 1, 0.55f, 0.1f, 1 }, gold = { 0.8f, 0.68f, 0.36f, 1 }, red = { 0.9f, 0.1f, 0.08f, 1 };
	// Mitte des Sichtfelds: In Quake 1 und Duke endet es über der Statusleiste
	float				cx = cg.refdef.x + cg.refdef.width / 2.0f, cy = cg.refdef.y + cg.refdef.height / 2.0f, k = cgs.glconfig.vidHeight / 240.0f;
	const genPic_t		*g = NULL;

	if ( cg.zoomed && CG_ViewEra() == ERA_U4 && SCOPED( cg.predictedPlayerState.weapon, ERA_U4 ) && Pic( "u4/scope2" ) ) {
		U4Scope( &cg.predictedPlayerState );
		return qtrue;
	}
	if ( cg.zoomed && SCOPED( cg.predictedPlayerState.weapon, CG_ViewEra() ) && ( UNREAL( CG_ViewEra() ) || CG_ViewEra() == ERA_DX ) && ( g = Pic( CG_ViewEra() == ERA_DX ? "dx/fadenkreuz" : va( "%s/scope", dirs[CG_ViewEra()] ) ) ) != NULL ) {	// Zielfernrohr, auf 640 x 480 gerechnet. Es ersetzt das Fadenkreuz
		k = cgs.glconfig.vidHeight / 480.0f;
		trap_R_DrawStretchPic( cx - 128 * k, cy - 128 * k, 256 * k, 256 * k, 0, 0, g->s, g->t, g->shader );
		Write( CG_ViewEra(), va( "X%.1f", cg_fov.value / cg.refdef.fov_x ), cx + 64 * k, cy + 96 * k, 0.5f * k, 0.5f * k, 0, green );
		return qtrue;
	}
	if ( !cg_eraCross.integer ) {
		return qfalse;
	}
	switch ( CG_ViewEra() ) {
	case ERA_DOOM:	Plus( cx, cy, 8 * k, k, red ); return qtrue;	// Doom hatte keins. Das Plus aus seiner Schrift ist zu dick, um damit zu zielen
	case ERA_Q1:	Write( ERA_Q1, "+", cx, cy - 4 * k, k, k, MIDDLE, NULL ); return qtrue;
	case ERA_HEXEN:	// das Plus aus seiner Schrift, aber ohne deren Schatten: Der sah aus wie ein zweites Fadenkreuz
		Plus( cx, cy, 6 * k, 1.5f * k, gold );
		return qtrue;
	case ERA_Q2:	g = Pic( "q2/ch1" ); break;
	case ERA_DUKE:	g = Pic( "duke/v2523" ); k = cgs.glconfig.vidHeight / 200.0f; break;
	case ERA_TUROK:	// vier kurze, dünne Striche, die Mitte ist frei
		k = cgs.glconfig.vidHeight / 900.0f;
		trap_R_SetColor( orange );
		trap_R_DrawStretchPic( cx - 13 * k, cy - k, 8 * k, 2 * k, 0, 0, 0, 0, cgs.media.whiteShader );
		trap_R_DrawStretchPic( cx + 5 * k, cy - k, 8 * k, 2 * k, 0, 0, 0, 0, cgs.media.whiteShader );
		trap_R_DrawStretchPic( cx - k, cy - 13 * k, 2 * k, 8 * k, 0, 0, 0, 0, cgs.media.whiteShader );
		trap_R_DrawStretchPic( cx - k, cy + 5 * k, 2 * k, 8 * k, 0, 0, 0, 0, cgs.media.whiteShader );
		trap_R_SetColor( NULL );
		return qtrue;
	case ERA_ET:	g = Pic( "et/cross" ); k = cgs.glconfig.vidHeight / 640.0f; break;	// 48 von 480 Zeilen, das Bild hat 64
	case ERA_EF:
	case ERA_SIN:
	case ERA_DX:
	case ERA_B2:	g = Pic( va( "%s/cross", dirs[CG_ViewEra()] ) ); k = cgs.glconfig.vidHeight / 480.0f; break;
	case ERA_BLOOD:	Plus( cx, cy, 7 * k, k, red ); return qtrue;
	case ERA_HL: {	// je Waffe ein eigenes, Brechstange und Granate haben keins
		const int	w = cg.predictedPlayerState.weapon;

		if ( w > WP_NONE && w < ARSENAL && looks[ERA_HL][w].view ) {
			g = Pic( va( "hl/c_%s", looks[ERA_HL][w].view + 2 ) );
		}
		if ( !g ) {
			return qtrue;
		}
		k = cgs.glconfig.vidHeight / 480.0f;
		break;
	}
	case ERA_U1:	g = Pic( "u1/cross" ); k = cgs.glconfig.vidHeight / 600.0f; break;
	case ERA_AVP:	g = Pic( IS_MARINE( cg.snap->ps.generic1 ) ? "av/cross2" : "av/cross" ); k = cgs.glconfig.vidHeight / 900.0f; break;	// das rote Dreieck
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
	return num >= 0 && num < strlen( eraDigits ) && eraDigits[num] >= 'a' && eraDigits[num] < 'a' + ERA_COUNT ? eraDigits[num] - 'a' : EntEra( num );
}

// Farbe neben einem Namen: das Team, sonst die Ära
static const float *TagColor( int num ) {
	return TeamOf( num ) != TEAM_FREE ? teamColor[TeamOf( num )] : eraColor[ClientEra( num )];
}

// Gesicht des Spielers aus seiner Ära in einem Feld auf Quake 3s 640 x 480. qfalse: der Kopf aus Quake 3
qboolean CG_EraFace( float x, float y, float w, float h, int clientNum ) {
	static const char	*faces[ERA_COUNT] = { "d/STFST01", "q1/FACE1", "q2/face", NULL, "ut/face", "duke/FACE", "u4/face", "tk/face", "h2/face", [ERA_DX] = "dx/face" };
	static const vec4_t	back = { 0, 0, 0, 0.6f }, shirt[2][3] = { { { 0.2f, 0.45f, 0.15f, 1 }, { 0.6f, 0.1f, 0.1f, 1 }, { 0.25f, 0.25f, 0.28f, 1 } }, { { 0, 0, 0, 0.6f }, { 0.1f, 0.1f, 0.75f, 1 }, { 0.6f, 0.1f, 0.1f, 1 } } };	// Doom und Quake 1 zeigen dasselbe Gesicht, dahinter die Farbe
	int					era = ClientEra( clientNum ), second = clientNum >= 0 && clientNum < MAX_CLIENTS ? cgs.clientinfo[clientNum].figure : 0;
	const genPic_t		*g = second && era > ERA_Q1 && faces[era] ? Pic( va( "%s%i", faces[era], second + 1 ) ) : NULL;
	float				k;

	if ( era == ERA_ET || era == ERA_EF || era == ERA_HL || era == ERA_U1 || era == ERA_B2 || era == ERA_AVP || era == ERA_SIN ) {	// dort dreht sich der Kopf der Figur
		qhandle_t	head = Model( era, second == 2 ? "head3" : second ? "head2" : "head" );
		vec3_t		origin = { 40, 0, -4 }, angles = { 0, 180, 0 };

		if ( !head ) {
			return qfalse;
		}
		angles[YAW] += 14 * sin( cg.time * 0.0008f + clientNum );
		CG_FillRect( x, y, w, h, back );
		CG_Draw3DModel( x, y, w, h, head, 0, origin, angles );
		return qtrue;
	}
	if ( era == ERA_BLOOD ) {
		g = Pic( second == 2 ? "bl/FACEZOM" : second ? "bl/FACECUL" : "bl/FACECAL" );
	}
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
	CG_FillRect( x - w * 0.12f, y, w * 0.1f, s, TagColor( num ) );
	CG_DrawHead( x, y, w, s, num, angles );
}

static void Plate( float x, float y, float w, float h, float r, float g, float b, float a ) {	// Bildschirmpunkte
	vec4_t	c = { r, g, b, a };

	trap_R_SetColor( c );
	trap_R_DrawStretchPic( x, y, w, h, 0, 0, 0, 0, cgs.media.whiteShader );
	trap_R_SetColor( NULL );
}

static int TeamScore( int team ) {
	int	s = team == TEAM_RED ? cgs.scores1 : cgs.scores2;

	return s == SCORE_NOT_PRESENT ? 0 : s;
}

// Punktetafel in der Gestalt der eigenen Ära. qfalse: Quake 3 zeichnet seine eigene
qboolean CG_EraScoreboard( void ) {
	static const vec4_t	gold = { 1, 0.84f, 0, 1 }, blau = { 0.5f, 1, 1, 1 }, amber = { 1, 0.63f, 0, 1 }, white = { 1, 1, 1, 1 }, green = { 0.5f, 1, 0.5f, 1 };
	int			era = CG_ViewEra(), i, n = cg.numScores > 12 ? 12 : cg.numScores;
	const int	top = era == ERA_HEXEN ? 66 : 37, row = era == ERA_HEXEN ? 13 : 18;	// die Tafel von Hexen II hängt tief
	float		u = cgs.glconfig.vidHeight / 900.0f, mid = cgs.glconfig.vidWidth / 2.0f, x, y;
	float		t = TextScale( era );	// the UT2004 font comes at twice the size
	char		map[MAX_QPATH];
	const float	*cyan = era == ERA_HL ? amber : blau;
	const char	*killer = !cg.killerName[0] ? NULL : deathText[0] ? deathText : va( "Fragged by %s", cg.killerName );
	int			k, order[MAX_CLIENTS], place[MAX_CLIENTS], teams[2] = { 0, 0 };

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	for ( i = 0 ; i < n ; i++ ) {	// in Teamspielen erst die Roten, dann die Blauen, jeweils nach Punkten
		order[i] = place[i] = i;
	}
	if ( cgs.gametype >= GT_TEAM ) {
		int	pass;

		for ( pass = k = 0 ; pass < 3 ; pass++ ) {
			for ( i = 0 ; i < n ; i++ ) {
				team_t	team = TeamOf( cg.scores[i].client );
				if ( ( team == TEAM_RED ? 0 : team == TEAM_BLUE ? 1 : 2 ) == pass ) {
					place[k] = era == ERA_Q2 && pass < 2 ? pass * 6 + teams[pass]++ : k;	// Quake 2 stellte die Teams nebeneinander
					order[k++] = i;
				}
			}
		}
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
	case ERA_HEXEN:
		Plate( ox + 28 * sx, ( top - 3 ) * sy, 264 * sx, ( 4 + n * row ) * sy, 0, 0, 0, 0.45f );
		Centered( va( "%s/RANKING", dirs[era] ), era == ERA_Q1 ? 8 : 0 );
		break;
	case ERA_Q2:
		Plate( ox - 6 * sx, 26 * sy, 332 * sx, ( n > 6 ? 6 : n ) * 32 * sy + 8 * sy, 0, 0, 0, 0.4f );
		break;
	case ERA_BLOOD:
	case ERA_DUKE:
		Plate( ox + 28 * sx, 14 * sy, 264 * sx, ( 24 + n * 16 ) * sy, 0, 0, 0, 0.55f );
		if ( era == ERA_BLOOD ) {
			if ( !killer ) {	// sonst steht dort, wer es war
				DukeTitle( era, "BloodBath", 17 );
			}
		} else {
			Write( era, "MULTIPLAYER TOTALS", mid, 17 * sy, 1.4f * sx, 1.4f * sy, MIDDLE, white );
		}
		Write( era, era == ERA_BLOOD ? "Frags" : "KILLS", ox + ( era == ERA_BLOOD ? 246 : 236 ) * sx, 26 * sy, sx, sy, RIGHT, white );
		Write( era, "PING", ox + 284 * sx, 26 * sy, sx, sy, RIGHT, white );
		break;
	case ERA_UT:
	case ERA_U4:
	case ERA_TUROK:
	case ERA_ET:
	case ERA_EF:
	case ERA_HL:
	case ERA_U1:
	case ERA_B2:
	case ERA_AVP:
	case ERA_SIN:
	case ERA_DX:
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
		case ERA_BLOOD:	Write( era, killer, mid, 16 * sy, sx, sy, MIDDLE, white ); break;
		case ERA_DUKE:
		case ERA_DOOM:	Write( era, killer, mid, 3 * sy, sx, sy, MIDDLE, white ); break;
		case ERA_U4:
		case ERA_TUROK:
		case ERA_ET:
		case ERA_EF:
		case ERA_HL:
		case ERA_U1:
		case ERA_B2:
		case ERA_AVP:
		case ERA_SIN:
		case ERA_DX:
		case ERA_UT:	Write( era, killer, mid, 86 * u, t, t, MIDDLE, white ); break;
		default:		Write( era, killer, mid, ( QUAKE1( era ) ? 226 : 14 ) * sy, sx, sy, MIDDLE, white ); break;
		}
	}
	for ( k = 0 ; k < n ; k++ ) {
		const score_t	*s = &cg.scores[order[k]];
		const char		*name;
		qboolean		self = s->client == cg.snap->ps.clientNum;

		if ( s->client < 0 || s->client >= cgs.maxclients ) {
			continue;
		}
		i = place[k];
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
		case ERA_BLOOD:
		case ERA_DUKE:
			y = 36 + i * 16;
			if ( self ) {
				Plate( ox + 28 * sx, ( y - 1 ) * sy, 264 * sx, 16 * sy, 0.8f, 0.55f, 0, 0.3f );
			}
			ScoreFace( s->client, ox + 36 * sx, y * sy, 14 * sy );
			Write( era, name, ox + 62 * sx, ( y + 5 ) * sy, sx, sy, LEFT, white );
			Write( era, va( "%i", s->score ), ox + ( era == ERA_BLOOD ? 246 : 236 ) * sx, ( y + 5 ) * sy, sx, sy, RIGHT, gold );
			Write( era, va( "%i", s->ping ), ox + 284 * sx, ( y + 5 ) * sy, sx, sy, RIGHT, white );
			break;
		case ERA_Q1:	// Sbar_DeathmatchOverlay: Farbfeld mit Punkten, eigene Zeile zwischen Klammern
		case ERA_HEXEN:
			y = top + i * row;
			ScoreFace( s->client, ox + 36 * sx, y * sy, ( row - 2 ) * sy );
			Plate( ox + 64 * sx, ( y + 3 ) * sy, 40 * sx, 10 * sy, TagColor( s->client )[0], TagColor( s->client )[1], TagColor( s->client )[2], 1 );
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
		case ERA_TUROK:
		case ERA_ET:
		case ERA_EF:
		case ERA_HL:
		case ERA_U1:
		case ERA_B2:
		case ERA_AVP:
		case ERA_SIN:
		case ERA_DX:
			y = ( 190 + i * 58 ) * u;
			if ( era == ERA_ET && ( self || !( i & 1 ) ) ) {	// jede zweite Zeile heller, die eigene bläulich
				Plate( mid - 440 * u, y - 4 * u, 880 * u, 58 * u, self ? 0.5f : 0.31f, self ? 0.5f : 0.31f, self ? 0.6f : 0.31f, 0.3f );
			}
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
	float			x;
	static const int ammoWeapons[4] = { WP_MACHINEGUN, WP_SHOTGUN, WP_PLASMAGUN, WP_ROCKET_LAUNCHER };
	static const int ammoY[4] = { 173, 179, 191, 185 };

	Canvas( 200 );
	DoomReload( ps );
	DoomWeapon( ps );
	Backdrop( "d/GRNROCK", 168, 32 );
	PutPic( "d/STBAR", 0, 168 );
	if ( PoolAmmo( ps ) >= 0 ) {
		PutNum( "d/STTNUM", PoolAmmo( ps ), 44, 171, 14, 3 );
	}
	PutNum( "d/STTNUM", health, 90, 171, 14, 3 );
	PutPic( "d/STTPRCNT", 90, 171 );
	x = PutScore( "d/STTNUM", ps->persistant[PERS_SCORE], 138, 171, 14, 2 );
	if ( ps->persistant[PERS_SCORE] < 0 ) {
		PutPic( "d/STTMINUS", x - 8, 171 );
	}
	PutNum( "d/STTNUM", ps->stats[STAT_ARMOR], 221, 171, 14, 3 );
	PutPic( "d/STTPRCNT", 221, 171 );
	for ( i = 0 ; i < 4 ; i++ ) {
		PutNum( "d/STYSNUM", ps->ammo[ammoWeapons[i]], 288, ammoY[i], 4, 3 );
		PutNum( "d/STYSNUM", BG_EraLimit( ps, ammoWeapons[i] ), 314, ammoY[i], 4, 3 );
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
			if ( !g ) {	// das Minus fehlt im Original
				if ( pass ) {
					PutMinus( x, y + 4, 5, 2, 0.77f, 0.18f, 0.07f );
				}
				x += 6;
				continue;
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
		{ WP_ROCKET_LAUNCHER, 5, 129, 178 }, { WP_GRENADE_LAUNCHER, 6, 129, 184 }, { WP_ERA_FOUR, 7, 129, 190 }, { WP_BFG, 8, 163, 178 }, { WP_ERA_EXTRA, 9, 163, 184 }, { WP_PLASMAGUN, 0, 163, 190 } };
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
		const int	w = list[i].weapon == WP_ERA_FOUR && ( ps->weapon == WP_ERA_FIVE || !( ps->stats[STAT_WEAPONS] & ( 1 << WP_ERA_FOUR ) ) ) ? WP_ERA_FIVE : list[i].weapon;	// Shrinker und Expander teilen sich die 7

		if ( ps->stats[STAT_WEAPONS] & ( 1 << w ) ) {
			const float	hell = ps->weapon == w ? 1 : 0.55f;
			vec4_t		c = { hell, hell, hell, 1 };
			int			cost, pool = BG_EraPool( w, ERA_DUKE, &cost ), breit = list[i].x == 129 ? 2 : 3;
			const float	x = list[i].x + ( list[i].x < 129 ? -1 : list[i].x > 129 ) * side * 2 / 3;

			trap_R_SetColor( c );
			PutPic( va( "duke/SMAL%i", list[i].key ), x, list[i].y );
			PutPic( "duke/SMAL10", x + 4, list[i].y );
			PutNum( "duke/SMAL", ps->ammo[pool], x + 8 + 4 * breit, list[i].y, 4, breit );
			PutPic( "duke/SMAL11", x + 8 + 4 * breit, list[i].y );
			PutNum( "duke/SMAL", BG_EraMaxAmmo( pool, ERA_DUKE ), x + 12 + 8 * breit, list[i].y, 4, breit );
			trap_R_SetColor( NULL );
		}
	}
	PutPic( "duke/KILLS", 277 + side, 170 );
	DukeNum( ps->persistant[PERS_SCORE], 287 + side, 183 );
}

// Die Leiste liegt über dem Bild, wie im Original bei voller Sicht. Orte aus dem Spiel für 320 x 200
static void BloodHud( playerState_t *ps ) {
	static const int	order[10] = { WP_ERA_SIDEARM, WP_SHOTGUN, WP_MACHINEGUN, WP_ROCKET_LAUNCHER, WP_GRENADE_LAUNCHER, WP_LIGHTNING, WP_PLASMAGUN, WP_BFG, WP_RAILGUN };
	const int			health = MAX( 0, ps->stats[STAT_HEALTH] ), armor = ps->stats[STAT_ARMOR], own = ps->weapon ? BG_EraItems( ERA_BLOOD ) : 0;
	vec4_t				c = { 1, 1, 1, 1 };
	int					i, cost, pool;
	float				x;

	Canvas( 200 );
	BloodWeapon( ps );
	PutPic( "bl/BAR", 0, 144 );
	if ( health >= 16 || ( cg.time / 125 ) & 1 ) {	// unter 16 blinkt es
		PutNum( "bl/DIGI", health, 95 + 4 * ( health > 99 ? 3 : health > 9 ? 2 : 1 ), 178, 8, 3 );
	}
	i = PoolAmmo( ps );
	if ( i >= 0 ) {
		PutNum( "bl/BLUE", i, 225 + 4 * ( i > 99 ? 3 : i > 9 ? 2 : 1 ), 178, 8, 3 );
	}
	for ( i = 0 ; i < 9 ; i++ ) {
		pool = BG_EraPool( order[i], ERA_BLOOD, &cost );
		c[0] = c[1] = c[2] = ps->weapon == order[i] || ( ps->weapon >= WP_ERA_FOUR && ps->weapon < ARSENAL && order[i] == WP_GRENADE_LAUNCHER ) ? 1 : ps->stats[STAT_WEAPONS] & ( 1 << order[i] ) ? 0.7f : 0.3f;
		trap_R_SetColor( c );
		PutNum( "bl/SMAL", MAX( 0, ps->ammo[pool] ), 146 + ( i / 3 ) * 23, 179.5f + ( i % 3 ) * 6, 4, 3 );
	}
	trap_R_SetColor( NULL );
	for ( i = 0 ; i < 3 ; i++ ) {	// drei Rüstungen, wir haben eine: jede Zeile steht für ein Drittel
		const genPic_t	*g = Pic( va( "bl/ARMR%i", i ) );
		const float		full = Com_Clamp( 0, 1, armor / ( own ? 200.0f : 200 / 3.0f ) - ( own ? 0 : i ) );
		if ( g && full > 0 ) {
			trap_R_DrawStretchPic( ox + 44 * sx, ( 174 + 8 * i ) * sy, g->w * full * sx, g->h * sy, 0, 0, g->s * full, g->t, g->shader );
		}
	}
	x = PutScore( "bl/SMAL", ps->persistant[PERS_SCORE], 273, 178, 4, 3 );
	if ( ps->persistant[PERS_SCORE] < 0 ) {
		PutMinus( x - 4, 180, 3, 1, 0.58f, 0.58f, 0.58f );
	}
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
		const float	*c = TagColor( cg.scores[i].client );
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
		i = BG_EraItems( ERA_Q1 ) ? ps->stats[STAT_ARMOR_KIND] >= 1 << TIER_BODY ? 150 : ps->stats[STAT_ARMOR_KIND] & 1 << TIER_LIGHT ? 0 : 100 : armor;	// rot, gelb, grün
		PutPic( i >= 150 ? "q1/SB_ARMOR3" : i >= 100 ? "q1/SB_ARMOR2" : "q1/SB_ARMOR1", 0, 216 );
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
	float	x;

	Canvas( 240 );
	if ( health > 0 && cg.damageTime && cg.time - cg.damageTime < 300 ) {
		PutPic( "q2/field_3", 0, 216 );
	}
	PutNum( health <= 25 ? "q2/anum_" : "q2/num_", health, 48, 216, 16, 3 );
	x = PutScore( "q2/num_", ps->persistant[PERS_SCORE], 318 + ox / sx, 2, 16, 3 );
	if ( ps->persistant[PERS_SCORE] < 0 ) {
		PutPic( "q2/num_minus", x - 16, 2 );
	}
	if ( ps->powerups[PW_QUAD] > cg.time ) {
		PutNum( "q2/num_", ( ps->powerups[PW_QUAD] - cg.time ) / 1000, 294, 190, 16, 2 );
		PutPic( "q2/p_quad", 296, 190 );
	}
	PutPic( "q2/i_health", 50, 216 );
	if ( ammo >= 0 ) {
		PutNum( ammo <= 5 ? "q2/anum_" : "q2/num_", ammo, 148, 216, 16, 3 );
	}
	if ( ps->weapon != SLIP_GUN ) {
		PutPic( ammoPics[BG_EraPool( ps->weapon, ERA_Q2, &cost )], 150, 216 );
	}
	if ( armor > 0 ) {
		PutNum( "q2/num_", armor, 248, 216, 16, 3 );
		if ( BG_EraItems( ERA_Q2 ) ) {	// zeigt das Teil, nicht die Menge
			armor = ps->stats[STAT_ARMOR_KIND] >= 1 << TIER_BODY ? 100 : ps->stats[STAT_ARMOR_KIND] & 1 << TIER_LIGHT ? 0 : 50;
		}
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
	Com_sprintf( buf, sizeof( buf ), "%i", (int)Com_Clamp( -99, 999, value ) );
	len = strlen( buf );
	for ( i = 0 ; i < len ; i++ ) {
		UtPart( "ut/hud", x + 4 + ( 3 - len + i ) * 25, y + 16, 25, 40, buf[i] == '-' ? 0 : ( buf[i] - '0' ) * 25, buf[i] == '-' ? 64 : 0, 25, 40, 1, low ? 0.25f : 1, low ? 0.2f : 1 );
	}
}

static const byte	utKeys[10][4] = { { WP_GAUNTLET, WP_ERA_FOUR }, { WP_ERA_SIDEARM, WP_ERA_FIVE }, { WP_GRENADE_LAUNCHER }, { WP_ERA_EXTRA }, { WP_PLASMAGUN }, { WP_ERA_SHOTGUN }, { WP_MACHINEGUN }, { WP_SHOTGUN }, { WP_ROCKET_LAUNCHER }, { WP_RAILGUN, WP_BFG } };

static void UtHud( playerState_t *ps ) {
	static const byte	fair[6] = { WP_GAUNTLET, WP_MACHINEGUN, WP_SHOTGUN, WP_PLASMAGUN, WP_ROCKET_LAUNCHER, WP_RAILGUN };
	int		health = ps->stats[STAT_HEALTH], armor = ps->stats[STAT_ARMOR], ammo = PoolAmmo( ps ), i, n = bg_arsenal ? 10 : 6;
	float	right = 900.0f * cgs.glconfig.vidWidth / cgs.glconfig.vidHeight;

	UtPart( "ut/man", right - 128, 0, 128, 256, 0, 0, 128, 256, 0.5f, 0.62f, 0.85f );
	if ( armor > 0 ) {
		UtPart( "ut/man", right - 128, 0, 128, 256, 128, 0, 128, 256, 0.9f, 0.75f, 0.2f );
	}
	UtBox( right - 268, 0, 0, 192, armor, qfalse );
	UtBox( right - 268, 64, 128, 128, MAX( 0, health ), health <= 25 );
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
	static const short	icon[12][4] = { { 169, 39, 241, 77 }, { 245, 39, 329, 79 }, { 179, 127, 241, 175 }, { 250, 110, 330, 145 }, { 169, 78, 244, 124 }, { 246, 80, 332, 106 }, { 169, 172, 245, 208 }, { 253, 146, 333, 181 }, { 246, 182, 331, 210 }, { 4, 350, 110, 395 }, { 169, 39, 241, 77 }, { 429, 179, 506, 207 } };
	static const short	ammoIcon[12][4] = { { 0 }, { 336, 82, 382, 125 }, { 383, 82, 412, 129 }, { 400, 130, 426, 179 }, { 413, 82, 457, 125 }, { 338, 40, 393, 79 }, { 394, 40, 457, 81 }, { 458, 34, 511, 78 }, { 458, 82, 491, 133 }, { 0 }, { 336, 82, 382, 125 }, { 458, 82, 491, 133 } };
	// Schieber im Original: 1 Schild, 2 Sturmgewehr, 3 Bio, 4 Shock, 5 Link, 6 Minigun, 7 Flak, 8 Raketen, 9 Blitz, 0 Redeemer. Dahinter: zwei Sturmgewehre, altes Scharfschützengewehr
	static const byte	slots[12] = { WP_GAUNTLET, WP_ERA_SIDEARM, WP_GRENADE_LAUNCHER, WP_ERA_EXTRA, WP_PLASMAGUN, WP_MACHINEGUN, WP_SHOTGUN, WP_ROCKET_LAUNCHER, WP_RAILGUN, WP_BFG, WP_ERA_FOUR, WP_ERA_SHOTGUN };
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
	for ( i = 0 ; i < 12 ; i++ ) {
		count += ( ps->stats[STAT_WEAPONS] & ( 1 << slots[i] ) ) != 0;
	}
	for ( i = 0 ; i < 12 ; i++ ) {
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

// Turok 2: alles in einer Zeile unten links, gelbgrünes Kreuz mit der Gesundheit, daneben die Waffe mit ihrer Munition.
// Rüstung zeigte das Original nicht, hier steht sie klein darüber
static void TurokHud( playerState_t *ps ) {
	static const vec4_t	cross = { 0.78f, 0.78f, 0.2f, 1 }, khaki = { 0.8f, 0.75f, 0.52f, 1 }, red = { 1, 0.2f, 0.12f, 1 }, blue = { 0.45f, 0.7f, 1, 1 }, gold = { 1, 0.8f, 0.35f, 1 };
	const float			u = cgs.glconfig.vidHeight / 900.0f, right = cgs.glconfig.vidWidth;
	const int			health = MAX( 0, ps->stats[STAT_HEALTH] ), armor = ps->stats[STAT_ARMOR], ammo = PoolAmmo( ps );
	const genPic_t		*g = ps->weapon < ARSENAL && looks[ERA_TUROK][ps->weapon].view ? Pic( va( "tk/i_%s", looks[ERA_TUROK][ps->weapon].view + 2 ) ) : NULL;

	trap_R_SetColor( health <= 25 ? red : cross );
	trap_R_DrawStretchPic( 64 * u, 789 * u, 73 * u, 26 * u, 0, 0, 0, 0, cgs.media.whiteShader );
	trap_R_DrawStretchPic( 87 * u, 765 * u, 27 * u, 73 * u, 0, 0, 0, 0, cgs.media.whiteShader );
	trap_R_SetColor( NULL );
	Write( ERA_TUROK, va( "%i", health ), 169 * u, 780 * u, 1.8f * u, 1.8f * u, LEFT, health <= 25 ? red : khaki );
	if ( armor > 0 ) {
		Write( ERA_TUROK, va( "%i", armor ), 169 * u, 728 * u, 1.1f * u, 1.1f * u, LEFT, blue );
	}
	Write( ERA_TUROK, va( "%i", ps->persistant[PERS_SCORE] ), right - 30 * u, 24 * u, 1.3f * u, 1.3f * u, RIGHT, gold );
	if ( g ) {
		trap_R_DrawStretchPic( 330 * u, 772 * u, 120 * u, 60 * u, 0, 0, g->s, g->t, g->shader );
	}
	if ( ammo >= 0 ) {
		Write( ERA_TUROK, va( "%i", ammo ), 470 * u, 780 * u, 1.8f * u, 1.8f * u, LEFT, ammo <= 5 ? red : khaki );
	}
}

// Hexen II: graue Leiste mit Leben, Rüstung, zwei Flaschen Mana und dem roten Stein, der auf der Kette wandert.
// Die Punkte standen dort nur auf der Tafel, hier stehen sie wie bei den anderen oben rechts
static void HexenHud( playerState_t *ps ) {
	const int	health = MAX( 0, ps->stats[STAT_HEALTH] ), p = MIN( health, 100 ) * 195 / 100, y = 194;
	float		x;
	int			right, i, cost, pool = BG_EraPool( ps->weapon, ERA_HEXEN, &cost ), mana[2] = { ps->ammo[WP_PLASMAGUN], ps->ammo[WP_SHOTGUN] };

	Canvas( 240 );
	right = 320 + ox / sx;
	if ( !bg_arsenal ) {	// jede Waffe hat ihren eigenen Vorrat: Er füllt die Flasche ihrer Farbe
		mana[0] = pool == WP_PLASMAGUN || pool == WP_MACHINEGUN || pool == WP_RAILGUN ? ps->ammo[pool] : 0;
		mana[1] = pool == WP_SHOTGUN || pool == WP_ROCKET_LAUNCHER || pool == WP_MACHINEGUN ? ps->ammo[pool] : 0;
	}
	PutPic( "h2/topbumpl", 0, y - 23 );
	PutPic( "h2/topbumpm", 138, y - 8 );
	PutPic( "h2/topbumpr", 269, y - 23 );
	PutPic( "h2/topbar1", 0, y );
	PutPic( "h2/topbar2", 160, y );
	PutNum( "h2/NUM_", health, 97, y + 14, 13, 3 );
	PutNum( "h2/NUM_", ps->stats[STAT_ARMOR], 144, y + 14, 13, 3 );
	for ( i = 0 ; i < 2 ; i++ ) {
		const int	x = 190 + 42 * i, full = Com_Clamp( 0, 100, mana[i] );
		PutPic( i ? "h2/gmana" : "h2/bmana", x, y + 26 - full * 18 / 100 );
		PutPic( i ? "h2/gmanacov" : "h2/bmanacov", x, y + 27 );
		PutNum( "h2/t", mana[i], x + 35, y + 22, 8, 3 );
	}
	PutPic( "h2/hpchain", 45 + ( p & 7 ), y + 38 );
	PutPic( "h2/hpgem", 45 + p, y + 36 );
	PutPic( "h2/chnlcov", 43, y + 36 );
	PutPic( "h2/chnrcov", 267, y + 36 );
	x = PutScore( "h2/NUM_", ps->persistant[PERS_SCORE], right - 3, 3, 13, 3 );
	if ( ps->persistant[PERS_SCORE] < 0 ) {
		PutMinus( x - 9, 9, 8, 3, 0.62f, 0.48f, 0.31f );
	}
	if ( ps->powerups[PW_QUAD] > cg.time ) {
		PutPic( va( "h2/pwrbook%i", 1 + cg.time * 16 / 1000 % 16 ), right - 36, 24 );
	}
}

// Enemy Territory: Ausdauer und Leben als Balken, der Kopf, darunter Leben und Punkte, rechts die Waffe. Orte aus cg_newDraw.c für 640 x 480.
// Rüstung kannte das Original nicht, hier steht sie über den Punkten; der rechte Balken zeigt die Restzeit des Verstärkers
static struct { int time; float x, y, size; int pic; } splats[6];

static void EtBar( float x, float fill, float r, float g, float b, const char *icon ) {	// 12 x 72 ab Zeile 388
	const float		u = cgs.glconfig.vidHeight / 480.0f;
	const genPic_t	*p = Pic( icon );

	fill = Com_Clamp( 0, 1, fill );
	Plate( x * u, 388 * u, 12 * u, 72 * u, 0, 0, 0, 0.35f );
	Plate( ( x + 1 ) * u, ( 389 + 70 * ( 1 - fill ) ) * u, 10 * u, 70 * fill * u, r, g, b, 0.6f );
	if ( p ) {
		trap_R_DrawStretchPic( x * u, 463 * u, 12 * u, 12 * u, 0, 0, p->s, p->t, p->shader );
	}
}

// Zahl mit Einheit dahinter, x ist ihre Grenze
static void EtNumber( int value, const char *unit, float x, float y, const float *color ) {
	const float	u = cgs.glconfig.vidHeight / 480.0f, k = 0.45f * u;
	char		text[16];
	int			i, pass;

	Com_sprintf( text, sizeof( text ), "%i", value );
	for ( pass = 0 ; pass < 2 ; pass++ ) {
		const char	*s = pass ? unit : text;
		float		w = 0, size = pass ? k * 0.8f : k;

		for ( i = 0 ; s[i] ; i++ ) {
			const genPic_t	*g = Pic( va( "et/t%i", s[i] ) );
			w += g ? g->w * size : s[i] == '-' ? 20 * size : 0;
		}
		w = pass ? x * u : x * u - w;
		trap_R_SetColor( color );
		for ( i = 0 ; s[i] ; i++ ) {
			const genPic_t	*g = Pic( va( "et/t%i", s[i] ) );
			if ( g ) {
				trap_R_DrawStretchPic( w, y * u + ( pass ? 0.2f * g->h * k : 0 ), g->w * size, g->h * size, 0, 0, g->s, g->t, g->shader );
				w += g->w * size;
			} else if ( s[i] == '-' ) {	// fehlt in dieser Schrift
				trap_R_DrawStretchPic( w + 2 * size, y * u + 15 * size, 14 * size, 4 * size, 0, 0, 0, 0, cgs.media.whiteShader );
				w += 20 * size;
			}
		}
	}
	trap_R_SetColor( NULL );
}

static void EtHud( playerState_t *ps ) {
	static const vec4_t	white = { 1, 1, 1, 0.9f }, red = { 1, 0.25f, 0.2f, 0.9f }, yellow = { 1, 1, 0.3f, 0.9f };
	const float			u = cgs.glconfig.vidHeight / 480.0f, right = cgs.glconfig.vidWidth / u;
	const int			health = MAX( 0, ps->stats[STAT_HEALTH] ), ammo = PoolAmmo( ps ), quad = ps->powerups[PW_QUAD] - cg.time;
	const float			breath = cgs.eraReal ? 1 - ps->grapplePoint[1] / 4000.0f : 1;
	const char			*gun = ps->weapon < ARSENAL && looks[ERA_ET][ps->weapon].view ? looks[ERA_ET][ps->weapon].view + 2 : NULL;
	const genPic_t		*g;
	int					i;

	for ( i = 0 ; i < ARRAY_LEN( splats ) ; i++ ) {	// Blutspritzer auf dem Bild
		const float	age = ( cg.time - splats[i].time ) / 1500.0f;
		if ( splats[i].time && age >= 0 && age < 1 && ( g = Pic( va( "et/blut%i", splats[i].pic ) ) ) != NULL ) {
			vec4_t	c = { 1, 1, 1, 0.8f * ( 1 - age ) };
			trap_R_SetColor( c );
			trap_R_DrawStretchPic( splats[i].x * right * u, splats[i].y * 480 * u, splats[i].size * u, splats[i].size * u, 0, 0, g->s, g->t, g->shader );
			trap_R_SetColor( NULL );
		}
	}
	EtBar( 4, breath, breath < 0.25f ? 1 : 0.1f, breath < 0.25f ? 0.1f : 1, 0.1f, "et/stamina" );
	EtBar( 24, health / 100.0f, 1, health <= 25 ? 0.2f : 1, health <= 25 ? 0.2f : 1, "et/health" );
	CG_EraFace( ( 44 * u - cgs.screenXBias ) / cgs.screenXScale, 388 * u / cgs.screenYScale, 62 * u / cgs.screenXScale, 72 * u / cgs.screenYScale, ps->clientNum );
	EtNumber( health, "HP", 76, 460, health <= 25 ? red : white );
	EtNumber( ps->persistant[PERS_SCORE], "XP", 132, 460, white );
	if ( ps->stats[STAT_ARMOR] > 0 ) {
		EtNumber( ps->stats[STAT_ARMOR], "AP", 132, 444, white );
	}
	if ( quad > 0 ) {
		EtBar( right - 16, quad / 30000.0f, 0.3f, 0.5f, 1, "et/power" );
	}
	if ( gun ) {
		g = Second( &cg.predictedPlayerEntity.currentState ) ? Pic( va( "et/i2_%s", gun ) ) : NULL;
		if ( !g ) {
			g = Pic( va( "et/i_%s", gun ) );
		}
		if ( g ) {
			trap_R_DrawStretchPic( ( right - 86 ) * u, 424 * u, 60 * u, 30 * u, 0, 0, g->s, g->t, g->shader );
		}
	}
	if ( ammo >= 0 ) {
		EtNumber( ammo, "", right - 26, 456, ammo <= 5 ? yellow : white );
	}
}

// Elite Force II: links unten Leben und Schild, rechts unten Schüsse und Energie, rechts oben der Scanner. Orte aus den Menüs des Spiels für 640 x 480
static void EfPic( const char *name, float x, float y, float w, float h, float from, float to, const float *color ) {	// from, to: gezeigter Teil der Breite
	const float		u = cgs.glconfig.vidHeight / 480.0f;
	const genPic_t	*p = Pic( name );

	if ( p && to > from ) {
		trap_R_SetColor( color );
		trap_R_DrawStretchPic( ( x + w * from ) * u, y * u, w * ( to - from ) * u, h * u, from * p->s, 0, to * p->s, p->t, p->shader );
		trap_R_SetColor( NULL );
	}
}

static void EfNumber( int value, float x, float y, float h, const float *color ) {	// x: rechter Rand
	const float	k = cgs.glconfig.vidHeight / 480.0f;

	Write( ERA_EF, va( "%i", value ), x * k, y * k, h / 16 * k, h / 16 * k, RIGHT, color );
}

// shortcut: Der Scanner zeigt nur, wen man auch sehen kann. Im Original zeigt er jeden, das wäre gegen die anderen Ären ein Vorteil
static void EfRadar( const playerState_t *ps, float x, float y, float size ) {
	static const vec4_t	net = { 0.6f, 0.6f, 0.6f, 0.6f };
	const float			mid = x + size / 2, yaw = ps->viewangles[YAW] * M_PI / 180;
	int					i;

	EfPic( "ef/netz", x + size * 0.08f, y + size * 0.08f, size * 0.84f, size * 0.84f, 0, 1, net );
	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		const centity_t	*p = &cg_entities[i];
		vec3_t			d;
		trace_t			tr;

		if ( i == ps->clientNum || !p->currentValid || ( p->currentState.eFlags & EF_DEAD ) ) {
			continue;
		}
		VectorSubtract( p->lerpOrigin, cg.refdef.vieworg, d );
		if ( d[0] * d[0] + d[1] * d[1] > 1000 * 1000 ) {
			continue;
		}
		CG_Trace( &tr, cg.refdef.vieworg, NULL, NULL, p->lerpOrigin, ps->clientNum, CONTENTS_SOLID );
		if ( tr.fraction == 1 ) {
			EfPic( "ef/punkt", mid + ( d[0] * sin( yaw ) - d[1] * cos( yaw ) ) * size * 0.00042f - 4, y + size / 2 - ( d[0] * cos( yaw ) + d[1] * sin( yaw ) ) * size * 0.00042f - 4, 8, 8, 0, 1, TagColor( i ) );
		}
	}
	EfPic( "ef/radar", x, y, size, size, 0, 1, NULL );
}

static void EfHud( playerState_t *ps ) {
	static const vec4_t	orange = { 0.87f, 0.58f, 0.17f, 1 }, green = { 0, 0.6f, 0.235f, 1 }, blue = { 0.41f, 0.57f, 0.76f, 1 }, red = { 1, 0.2f, 0.1f, 1 };
	static const vec4_t	energy[4] = { { 0.565f, 0.125f, 1, 1 }, { 0.2f, 0.3f, 0.95f, 1 }, { 0.2f, 1, 0.8f, 1 }, { 0.85f, 0.65f, 0.35f, 1 } };	// Plasma, Föderation, Idryll, Phaser
	const float			right = cgs.glconfig.vidWidth / ( cgs.glconfig.vidHeight / 480.0f ), x = right - 256, y = 352;
	const int			health = MAX( 0, ps->stats[STAT_HEALTH] ), armor = ps->stats[STAT_ARMOR], ammo = PoolAmmo( ps );
	const char			*gun = ps->weapon < ARSENAL && looks[ERA_EF][ps->weapon].view ? looks[ERA_EF][ps->weapon].view + 2 : NULL;
	int					cost, pool, shots, clip, limit;

	EfRadar( ps, right - 100, 4, 96 );
	EfNumber( ps->persistant[PERS_SCORE], right - 8, 104, 14, orange );
	if ( ps->powerups[PW_QUAD] > cg.time ) {
		EfPic( "ef/strength", right - 72, 122, 64, 32, 0, 1, NULL );
	}
	EfPic( "ef/hudh", 0, 416, 256, 64, 0, 1, NULL );
	EfPic( "ef/barh", 78, 448, 73, 18, 0, Com_Clamp( 0, 1, health / 100.0f ), NULL );
	EfPic( "ef/barr", 78, 468, 73, 12, 0, Com_Clamp( 0, 1, armor / ( BG_EraItems( ERA_EF ) ? 100.0f : 200.0f ) ), NULL );
	EfNumber( health, 66, 449, 16, health <= 25 ? red : orange );
	EfNumber( armor, 66, 469, 10, green );
	if ( gun ) {
		EfPic( va( "ef/i_%s", gun ), right - 80, 402, 72, 36, 0, 1, NULL );
	}
	if ( ammo < 0 || !ps->weapon ) {
		return;
	}
	pool = BG_EraPool( ps->weapon, ERA_EF, &cost );
	limit = BG_EraMaxAmmo( pool, ERA_EF );
	clip = BG_EraOrig( ps->weapon, ERA_EF ) ? BG_EraOrig( ps->weapon, ERA_EF )->clip : 0;
	clip = clip ? clip : MAX( 1, limit / cost );
	shots = ammo / cost;
	shots = shots ? ( shots - 1 ) % clip + 1 : 0;	// was noch im Magazin steckt
	pool = pool == WP_GRENADE_LAUNCHER ? 1 : pool == WP_ERA_SHOTGUN ? 2 : pool == WP_LIGHTNING ? 3 : 0;
	EfPic( "ef/huda", x, y + 64, 256, 64, 0, 1, NULL );
	EfPic( "ef/hudb", x, y + 64, 256, 64, 0, 1, energy[pool] );
	EfPic( "ef/bara", x + 105, y + 96, 73, 18, 1 - Com_Clamp( 0, 1, (float)shots / clip ), 1, NULL );
	EfPic( "ef/barb", x + 105, y + 116, 73, 12, 1 - Com_Clamp( 0, 1, ammo / (float)MAX( 1, limit ) ), 1, energy[pool] );
	EfNumber( ammo / cost, x + 232, y + 97, 15, ammo / cost <= 5 ? red : blue );
	EfNumber( ammo, x + 224, y + 117, 10, energy[pool] );
}

// Half-Life: bernsteinfarbene Zeichen, die sich zum Bild addieren. Orte aus dem Client für 640 x 480
static struct { char icon[24]; int count, time; } hlPicks[5];	// rechts, was man gerade aufhob
static struct { char killer[36], victim[36], icon[16]; int time; } hlDeaths[4];
static const vec4_t	hlAmber = { 1, 0.63f, 0, 1 }, hlRed = { 0.98f, 0.03f, 0.03f, 1 };

static void HlPic( const char *name, float x, float y, float from, const float *color, float shine ) {	// from: so viel fehlt oben
	const float		u = cgs.glconfig.vidHeight / 480.0f;
	const genPic_t	*p = Pic( name );
	vec4_t			c = { color[0] * shine, color[1] * shine, color[2] * shine, 1 };

	if ( p && from < 1 ) {
		trap_R_SetColor( c );
		trap_R_DrawStretchPic( x * u, ( y + p->h * from ) * u, p->w * u, p->h * ( 1 - from ) * u, 0, from * p->t, p->s, p->t, p->shader );
		trap_R_SetColor( NULL );
	}
}

static float HlNumber( int value, float right, float y, const float *color, float shine ) {	// gibt den linken Rand zurück
	char		s[12];	// va() hat nur zwei Puffer
	int			i;

	Com_sprintf( s, sizeof( s ), "%i", MAX( 0, value ) );
	for ( i = strlen( s ) - 1 ; i >= 0 ; i-- ) {
		right -= 20;
		HlPic( va( "hl/t%i", s[i] ), right, y, 0, color, shine );
	}
	return right;
}

static void HlPick( const char *icon, int count ) {
	memmove( hlPicks + 1, hlPicks, sizeof( hlPicks ) - sizeof( hlPicks[0] ) );
	Q_strncpyz( hlPicks[0].icon, icon, sizeof( hlPicks[0].icon ) );
	hlPicks[0].count = count;
	hlPicks[0].time = cg.time;
}

static void HlHud( playerState_t *ps ) {
	static int			last[3], glow[3];	// Leben, Anzug, Munition: Was sich ändert, leuchtet kurz auf
	const float			u = cgs.glconfig.vidHeight / 480.0f, wide = cgs.glconfig.vidWidth / u, y = 444;
	const int			health = MAX( 0, ps->stats[STAT_HEALTH] ), ammo = PoolAmmo( ps ), now[3] = { health, ps->stats[STAT_ARMOR], ammo };
	const char			*gun = ps->weapon > WP_NONE && ps->weapon < ARSENAL && looks[ERA_HL][ps->weapon].view ? looks[ERA_HL][ps->weapon].view + 2 : NULL;
	const eraOrig_t		*o = ps->weapon ? BG_EraOrig( ps->weapon, ERA_HL ) : NULL;
	float				shine[3], x, k;
	int					i, cost = 1, shots;

	for ( i = 0 ; i < 3 ; i++ ) {
		if ( now[i] != last[i] ) {
			last[i] = now[i];
			glow[i] = cg.time;
		}
		shine[i] = 0.5f + 0.5f * Com_Clamp( 0, 1, 1 - ( cg.time - glow[i] ) / 2000.0f );
	}
	HlPic( "hl/health", 10, y - 4, 0, health <= 15 ? hlRed : hlAmber, shine[0] );
	HlNumber( health, 104, y, health <= 15 ? hlRed : hlAmber, shine[0] );
	HlPic( "hl/strich", 118, y - 8, 0, hlAmber, shine[1] );
	k = 1 - Com_Clamp( 0, 1, ps->stats[STAT_ARMOR] / ( BG_EraItems( ERA_HL ) ? 100.0f : 200.0f ) );
	HlPic( "hl/suitleer", 132, y - 8, 0, hlAmber, shine[1] );
	HlPic( "hl/suit", 132, y - 8, k, hlAmber, shine[1] );
	HlNumber( ps->stats[STAT_ARMOR], 236, y, hlAmber, shine[1] );
	if ( gun && ammo >= 0 ) {
		BG_EraPool( ps->weapon, ERA_HL, &cost );
		shots = ammo / MAX( 1, cost );
		HlPic( va( "hl/m_%s", gun ), wide - 34, y, 0, hlAmber, shine[2] );
		if ( o && o->clip > 1 ) {	// Schüsse im Magazin, Strich, Vorrat
			const int	clip = shots ? ( shots - 1 ) % o->clip + 1 : 0;
			HlNumber( shots - clip, wide - 40, y, hlAmber, shine[2] );
			HlPic( "hl/strich", wide - 112, y - 8, 0, hlAmber, shine[2] );
			HlNumber( clip, wide - 122, y, hlAmber, shine[2] );
		} else {
			HlNumber( shots, wide - 40, y, hlAmber, shine[2] );
		}
	}
	for ( i = 0 ; i < ARRAY_LEN( hlPicks ) ; i++ ) {
		const genPic_t	*g = Pic( hlPicks[i].icon );
		if ( !g || !hlPicks[i].time || cg.time < hlPicks[i].time || cg.time - hlPicks[i].time > 5000 ) {
			continue;
		}
		k = Com_Clamp( 0, 0.75f, ( 5000 - cg.time + hlPicks[i].time ) / 1500.0f );
		HlPic( hlPicks[i].icon, wide - 10 - g->w, 380 - 48 * i - g->h / 2, 0, hlAmber, k );
		if ( hlPicks[i].count ) {
			HlNumber( hlPicks[i].count, wide - 14 - g->w, 368 - 48 * i, hlAmber, k );
		}
	}
	for ( i = 0 ; i < ARRAY_LEN( hlDeaths ) ; i++ ) {	// rechts oben: wer, womit, wen
		const genPic_t	*g = Pic( va( "hl/d_%s", hlDeaths[i].icon ) );
		const float		*white = colorWhite;
		int				n;

		if ( !hlDeaths[i].time || cg.time < hlDeaths[i].time || cg.time - hlDeaths[i].time > 6000 ) {
			continue;
		}
		x = wide - 12;
		Write( ERA_HL, hlDeaths[i].victim, x * u, ( 62 + 20 * i ) * u, u, u, RIGHT, hlAmber );
		for ( n = 0 ; hlDeaths[i].victim[n] ; n++ ) {
			const genPic_t	*f = glyphs[ERA_HL][hlDeaths[i].victim[n] & 127];
			x -= f ? f->w : 12;
		}
		if ( g ) {
			HlPic( g->name, x - 6 - g->w, 62 + 20 * i, 0, hlAmber, 0.9f );
			x -= 12 + g->w;
		} else {
			Write( ERA_HL, hlDeaths[i].killer[0] ? "killed" : "died", ( x - 6 ) * u, ( 62 + 20 * i ) * u, u, u, RIGHT, white );
			x -= 62;
		}
		Write( ERA_HL, hlDeaths[i].killer, x * u, ( 62 + 20 * i ) * u, u, u, RIGHT, hlAmber );
	}
}

// Statt Quake 3s Blutnebel in der Welt: das ganze Bild wird rot, wie früher über die Palette.
// Werte aus p_user.c, view.c, p_view.c und GAME.CON; Deckkraft gedeckelt, damit man noch etwas sieht
// Unreal: Bild und Zahl in den Ecken, Maße für 480 Zeilen. Die Bilder sind so groß wie im Original
static void UnrealIcon( const char *pic, float x, float y, int value, qboolean left ) {
	const genPic_t	*g = Pic( va( "u1/%s", pic ) );
	const float		u = cgs.glconfig.vidHeight / 480.0f;

	if ( g ) {
		trap_R_DrawStretchPic( x * u, y * u, 32 * u, 32 * u, 0, 0, g->s, g->t, g->shader );
	}
	if ( value >= 0 ) {
		Write( ERA_U1, va( "%i", value ), ( left ? x - 4 : x + 36 ) * u, ( y + 4 ) * u, 0.75f * u, 0.75f * u, left ? RIGHT : LEFT, NULL );
	}
}

static void UnrealHud( playerState_t *ps ) {
	const float	wide = 480.0f * cgs.glconfig.vidWidth / cgs.glconfig.vidHeight;
	const char	*gun = ps->weapon > WP_NONE && ps->weapon < ARSENAL && looks[ERA_U1][ps->weapon].view ? looks[ERA_U1][ps->weapon].view + 2 : NULL;
	const int	ammo = PoolAmmo( ps );
	const int	kind = ps->stats[STAT_ARMOR_KIND];

	if ( ps->stats[STAT_ARMOR] > 0 ) {
		UnrealIcon( kind & 1 << TIER_BELT ? "belt" : "armor", 2, 2, ps->stats[STAT_ARMOR], qfalse );
	}
	if ( ps->powerups[PW_QUAD] > cg.time ) {
		UnrealIcon( "amp", wide - 34, 2, ( ps->powerups[PW_QUAD] - cg.time ) / 1000, qtrue );
	}
	UnrealIcon( "health", 2, 446, MAX( 0, ps->stats[STAT_HEALTH] ), qfalse );
	UnrealIcon( "skull", wide - 34, 410, abs( ps->persistant[PERS_SCORE] ), qtrue );
	if ( gun ) {
		UnrealIcon( va( "m_%s", !strcmp( gun, "enforcer" ) ? "mini" : gun ), wide - 34, 446, ammo, qtrue );	// AutoMag und Minigun teilen sich die Patronen
	}
}

// Blood II: Hand, Käfer und Waffe im verzierten Rahmen, Bilder und Maße für 480 Zeilen
static void Blood2Pic( const char *name, float x, float y ) {
	const genPic_t	*g = Pic( name );
	const float		u = cgs.glconfig.vidHeight / 480.0f;

	if ( g ) {
		trap_R_DrawStretchPic( x * u, y * u, g->w * u, g->h * u, 0, 0, g->s, g->t, g->shader );
	}
}

static void Blood2Number( int value, float x, float y ) {
	char	s[12];
	int		i;

	Com_sprintf( s, sizeof( s ), "%i", MAX( 0, value ) );
	for ( i = 0 ; s[i] ; i++ ) {
		Blood2Pic( va( "b2/d%c", s[i] ), x + 15 * i, y );
	}
}

static void Blood2Hud( playerState_t *ps ) {
	const float		wide = 480.0f * cgs.glconfig.vidWidth / cgs.glconfig.vidHeight;
	const char		*gun = ps->weapon > WP_NONE && ps->weapon < ARSENAL && looks[ERA_B2][ps->weapon].view ? looks[ERA_B2][ps->weapon].view + 2 : NULL;
	const genPic_t	*g = gun ? Pic( va( "b2/m_%s", gun ) ) : NULL;
	const int		ammo = PoolAmmo( ps );

	Blood2Pic( "b2/randl", 6, 432 );
	Blood2Pic( "b2/health", 24, 438 );
	Blood2Number( ps->stats[STAT_HEALTH], 56, 441 );
	if ( ps->stats[STAT_ARMOR] > 0 ) {
		Blood2Pic( "b2/randr", 134, 432 );
		Blood2Pic( "b2/ruest", 154, 438 );
		Blood2Number( ps->stats[STAT_ARMOR], 186, 441 );
	}
	if ( gun && ammo >= 0 ) {
		Blood2Pic( "b2/randm", wide - 114, 433 );
		Blood2Number( ammo, wide - 60 - ( ammo > 99 ? 22 : ammo > 9 ? 15 : 7 ), 441 );
	}
	if ( g ) {
		Blood2Pic( g->name, wide - 60 - g->w / 2, 408 );
	}
}

// Aliens versus Predator: links das Leben, rechts die Energie als roter Balken, darunter die Zahl, einmal in den Ziffern des Predators und einmal lesbar
static void AvpBar( float x, float part, int value, const char *name, qboolean marine ) {	// Mitte, Maße für 480 Zeilen
	static const vec4_t	tint[2] = { { 1, 0.16f, 0.1f, 1 }, { 0.35f, 1, 0.45f, 1 } };
	const float			*red = tint[marine];
	const float			u = cgs.glconfig.vidHeight / 480.0f;
	char				s[12];
	int					i;

	Plate( ( x - 9 ) * u, 268 * u, 18 * u, 124 * u, 0.25f * red[0], 0.25f * red[1] * marine, 0, 0.35f );
	part = 120 * Com_Clamp( 0, 1, part );
	Plate( ( x - 7 ) * u, ( 390 - part ) * u, 14 * u, part * u, red[0], red[1], red[2], 0.75f );
	Com_sprintf( s, sizeof( s ), "%i", MAX( 0, value ) );
	for ( i = 0 ; s[i] && !marine ; i++ ) {
		const genPic_t	*g = Pic( va( "av/z%c", s[i] ) );
		if ( g ) {	// 51 x 64 Bildpunkte, hier 16 breit
			trap_R_SetColor( red );
			trap_R_DrawStretchPic( ( x + 17 * ( i - strlen( s ) * 0.5f ) ) * u, 396 * u, 16 * u, 20 * u, 0, 0, g->s, g->t, g->shader );
		}
	}
	Write( ERA_AVP, s, x * u, ( marine ? 402 : 419 ) * u, 1.9f * u, 1.9f * u, MIDDLE, colorWhite );
	Write( ERA_AVP, name, x * u, ( marine ? 433 : 450 ) * u, 1.1f * u, 1.1f * u, MIDDLE, red );
}

static void AvpHud( playerState_t *ps ) {
	const qboolean	marine = IS_MARINE( ps->generic1 );
	const float	wide = 480.0f * cgs.glconfig.vidWidth / cgs.glconfig.vidHeight;
	const int	ammo = PoolAmmo( ps );

	AvpBar( 40, ps->stats[STAT_HEALTH] / 100.0f, ps->stats[STAT_HEALTH], "Health", marine );
	if ( ps->stats[STAT_ARMOR] > 0 ) {
		AvpBar( 104, ps->stats[STAT_ARMOR] / 100.0f, ps->stats[STAT_ARMOR], "Armour", marine );
	}
	if ( ammo >= 0 && ps->weapon < ARSENAL && looks[BG_EraArms( ps->generic1 )][ps->weapon].view && ps->weapon != WP_GAUNTLET && ps->weapon != WP_ERA_FIVE ) {
		AvpBar( wide - 40, ammo / 100.0f, ammo, marine ? "Ammo" : ps->weapon == WP_SHOTGUN ? "Spears" : ps->weapon == WP_ROCKET_LAUNCHER ? "Discs" : "Energy", marine );
	}
}

// SiN: Titel, Ziffern und Waffenbild wie im Original in den unteren Ecken, Maße für 480 Zeilen. Unter 25 werden die Ziffern rot
static void SinField( const char *title, int value, float x ) {
	char	s[12];
	int		i;

	Com_sprintf( s, sizeof( s ), "%i", MAX( 0, value ) );
	Blood2Pic( va( "si/%s", title ), x, 432 );
	for ( i = 0 ; s[i] ; i++ ) {
		Blood2Pic( va( "si/%c%c", value < 25 && strcmp( title, "ruest" ) ? 'r' : 'd', s[i] ), x + 15 * i, 450 );
	}
}

static void SinHud( playerState_t *ps ) {
	const float	wide = 480.0f * cgs.glconfig.vidWidth / cgs.glconfig.vidHeight;
	const char	*gun = ps->weapon > WP_NONE && ps->weapon < ARSENAL && looks[ERA_SIN][ps->weapon].view ? looks[ERA_SIN][ps->weapon].view + 2 : NULL;
	const int	ammo = PoolAmmo( ps );

	Blood2Pic( "si/koerper", 8, 410 );
	SinField( "health", ps->stats[STAT_HEALTH], 80 );
	if ( ps->stats[STAT_ARMOR] > 0 ) {
		SinField( "ruest", ps->stats[STAT_ARMOR], 148 );
	}
	if ( gun && ps->weapon != WP_GAUNTLET ) {
		Blood2Pic( va( "si/m_%s", gun ), wide - 72, 440 );
		if ( ammo >= 0 ) {
			SinField( "muni", ammo, wide - 136 );
		}
	}
}

// Deus Ex: links oben der Körper, links unten Waffe und Munition, Maße für 480 Zeilen wie HUDHitDisplay und HUDAmmoDisplay. shortcut: Alle Teile zeigen dieselbe Gesundheit, das Spiel kennt nur eine
static void DxHud( playerState_t *ps ) {
	static const struct { const char *name; float x, y; } parts[] = { { "head", 39, 17 }, { "torso", 36, 25 }, { "armleft", 46, 27 }, { "armright", 26, 27 }, { "legleft", 41, 44 }, { "legright", 33, 44 } };
	const float	u = cgs.glconfig.vidHeight / 480.0f, h = Com_Clamp( 0, 1, ps->stats[STAT_HEALTH] / 100.0f );
	const vec4_t	color = { MIN( 1, 2 - 2 * h ), MIN( 1, 2 * h ), 0, 1 }, grey = { 0.75f, 0.75f, 0.65f, 1 };
	const char	*gun = ps->weapon > WP_NONE && ps->weapon < ARSENAL && looks[ERA_DX][ps->weapon].view ? looks[ERA_DX][ps->weapon].view + 2 : NULL;
	const eraOrig_t	*o = BG_EraOrig( ps->weapon, ERA_DX );
	const int	ammo = PoolAmmo( ps );
	const int	top = 64;	// darüber stehen die Meldungen der Engine, im Original beginnt die Anzeige ganz oben
	int			i;

	Blood2Pic( "dx/treffer_grund", 11, top + 11 );
	Blood2Pic( "dx/treffer_rand", 0, top );
	Blood2Pic( "dx/t_body", 24, top + 15 );
	trap_R_SetColor( color );
	for ( i = 0 ; i < ARRAY_LEN( parts ) ; i++ ) {
		Blood2Pic( va( "dx/t_%s", parts[i].name ), parts[i].x, top + parts[i].y );
	}
	trap_R_SetColor( NULL );
	Write( ERA_DX, va( "%i", MAX( 0, ps->stats[STAT_HEALTH] ) ), 90 * u, ( top + 14 ) * u, 0.5f * u, 0.5f * u, LEFT, color );
	if ( ps->stats[STAT_ARMOR] > 0 ) {
		Blood2Pic( "dx/m_armor", 88, top + 34 );
		Write( ERA_DX, va( "%i", ps->stats[STAT_ARMOR] ), 134 * u, ( top + 40 ) * u, 0.5f * u, 0.5f * u, LEFT, grey );
	}
	if ( !gun ) {
		return;
	}
	Blood2Pic( "dx/muni_grund", 13, 416 );
	Blood2Pic( "dx/muni_rand", 0, 403 );
	Blood2Pic( va( "dx/m_%s", gun ), 21, 423 );
	if ( ammo >= 0 && ps->weapon != WP_GAUNTLET ) {
		const int	clip = o && o->clip > 1 ? o->clip : 0, loaded = clip && ammo ? ( ammo - 1 ) % clip + 1 : ammo;

		Write( ERA_DX, va( "%i", loaded ), 78 * u, 424 * u, 0.5f * u, 0.5f * u, MIDDLE, loaded < 3 ? color : grey );
		if ( clip ) {
			Write( ERA_DX, va( "%i", ( ammo - loaded + clip - 1 ) / clip ), 78 * u, 440 * u, 0.5f * u, 0.5f * u, MIDDLE, grey );
		}
	}
}

static const struct { float perDamage, min, max, fade; } painLook[ERA_COUNT] = {
	[ERA_DOOM] = { 1 / 72.0f, 0.11f, 0.6f, 0.49f }, [ERA_Q1] = { 1.5f / 255, 30 / 255.0f, 0.59f, 0.59f }, [ERA_Q2] = { 0.01f, 0.2f, 0.6f, 0.6f },
	[ERA_UT] = { 0.004f, 0.12f, 0.35f, 0.6f }, [ERA_DUKE] = { 0.01f, 0.22f, 0.6f, 0.47f }, [ERA_TUROK] = { 0.006f, 0.15f, 0.45f, 0.6f }, [ERA_HEXEN] = { 1.5f / 255, 30 / 255.0f, 0.59f, 0.59f }, [ERA_ET] = { 0.006f, 0.1f, 0.6f, 1 }, [ERA_EF] = { 0.005f, 0.1f, 0.4f, 0.8f },
	[ERA_BLOOD] = { 0.008f, 0.15f, 0.55f, 0.55f }, [ERA_HL] = { 0.004f, 0.08f, 0.35f, 0.7f }, [ERA_U1] = { 0.004f, 0.12f, 0.35f, 0.6f }, [ERA_B2] = { 0.006f, 0.12f, 0.45f, 0.6f }, [ERA_AVP] = { 0.006f, 0.12f, 0.45f, 0.6f }, [ERA_SIN] = { 0.01f, 0.2f, 0.6f, 0.6f }, [ERA_DX] = { 0.006f, 0.12f, 0.45f, 0.6f } };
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
	if ( era == ERA_ET ) {
		static int	next;

		i = next++ % ARRAY_LEN( splats );
		splats[i].time = cg.time;
		splats[i].x = random() * 0.75f;
		splats[i].y = random() * 0.6f;
		splats[i].size = 60 + 2 * Com_Clamp( 5, 60, damage );
		splats[i].pic = 1 + rand() % 5;
	}
	if ( !cg_eraBob.integer ) {
		return;
	}
	if ( QUAKE1( era ) || era == ERA_Q2 ) {	// V_ParseDamage, P_DamageFeedback. Quake 1 nickt nach unten, bis 30 Grad: gedeckelt bei 15
		k = era != ERA_Q2 ? MIN( 15, 0.6f * MAX( 10, damage / 2 ) ) : 0.3f * Com_Clamp( damage * 0.5f, 50, damage * 100.0f / MAX( 1, cg.snap->ps.stats[STAT_HEALTH] ) );
		cg.v_dmg_pitch = era != ERA_Q2 ? k * hitFront : -k * hitFront;
		cg.v_dmg_roll = -k * hitLeft;
	} else if ( era == ERA_UT || era == ERA_U1 ) {	// PlayHit rollt nur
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
		[ERA_Q2] = { 0.85f, 0.7f, 0.3f, 0.25f, 250 }, [ERA_DUKE] = { 0, 0.5f, 0, 0.18f, 533 }, [ERA_HEXEN] = { 0.84f, 0.73f, 0.27f, 0.2f, 500 }, [ERA_BLOOD] = { 0.6f, 0.5f, 0.1f, 0.15f, 250 } };
	static int	lastTime;
	const float	w = cgs.glconfig.vidWidth, h = cgs.glconfig.vidHeight;
	int			era = CG_ViewEra(), t = cg.time - cg.itemPickupBlendTime, contents, left;
	float		k = 1;

	if ( QUAKE1( era ) || era == ERA_Q2 ) {
		contents = CG_PointContents( cg.refdef.vieworg, -1 );
		if ( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
			const float	*c = liquid[era == ERA_Q2][contents & CONTENTS_LAVA ? 2 : contents & CONTENTS_SLIME ? 1 : 0];
			Plate( 0, 0, w, h, c[0], c[1], c[2], c[3] );
		}
		left = cg.predictedPlayerState.powerups[PW_QUAD] - cg.time;
		if ( era != ERA_HEXEN && ( left > 3000 || ( left > 0 && left & 512 ) ) ) {	// zum Ende blinkt es
			Plate( 0, 0, w, h, 0, 0, 1, era == ERA_Q1 ? 0.12f : 0.08f );
		}
	}
	pain -= painLook[era].fade * Com_Clamp( 0, 0.2f, ( cg.time - lastTime ) * 0.001f );
	lastTime = cg.time;
	if ( pain > 0 && cg_blood.integer ) {
		Plate( 0, 0, w, h, era == ERA_DUKE ? 0.75f : era == ERA_ET ? 0.2f : 1, 0, 0, pain );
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
	float	u = cgs.glconfig.vidHeight / 900.0f, t = TextScale( era ), mid = cgs.glconfig.vidWidth / 2.0f, top = ( era == ERA_U4 ? 125 : 60 ) * u;	// unter der Rundenanzeige, bei UT2004 auch unter den Punkten

	if ( boardTime && cg.time >= boardTime && cg.time - boardTime < 100 ) {
		return;
	}
	Canvas( FLAT( era ) ? 200 : 240 );
	for ( i = n - 1 ; i >= 0 ; i-- ) {
		if ( !notes[i].time || cg.time - notes[i].time > ( era == ERA_DOOM ? 4000 : 3000 ) || notes[i].time > cg.time ) {
			continue;
		}
		if ( MESH( era ) ) {
			Write( era, notes[i].text, 12 * u, top + 26 * u * y++, t, t, LEFT, white );
		} else if ( era == ERA_DUKE ) {
			Write( era, notes[i].text, mid, top + 9 * sy * y++, sx, sy, MIDDLE, white );
		} else if ( era == ERA_BLOOD ) {
			Write( era, notes[i].text, 4 * sx, top + 11 * sy * y++, sx, sy, LEFT, white );
		} else {
			Write( era, notes[i].text, 4 * sx, top + 8 * sy * y++, sx, sy, LEFT, white );
		}
	}
	if ( pickupNote.time && cg.time >= pickupNote.time && cg.time - pickupNote.time < 3000 ) {
		if ( MESH( era ) ) {
			Write( era, pickupNote.text, mid, 730 * u, t, t, MIDDLE, white );
		} else if ( era == ERA_Q2 ) {	// über der Statuszeile
			PutPic( pickupIcon, 0, 190 );
			Write( era, pickupNote.text, ox + 26 * sx, 198 * sy, sx, sy, LEFT, white );
		}
	}
	if ( era == ERA_DUKE && killNote.time && cg.time >= killNote.time && cg.time - killNote.time < 3300 ) {	// dicht über der Statusleiste
		Write( era, killNote.text, mid, 151 * sy, sx, sy, MIDDLE, white );
	}
	if ( MESH( era ) ) {
		if ( killNote.time && cg.time >= killNote.time && cg.time - killNote.time < ( killedMe && era == ERA_U4 ? 6000 : 3000 ) ) {
			Write( era, killNote.text, mid, 230 * u, t, t, MIDDLE, killedMe ? red : blue );
		}
		if ( praiseNote.time && cg.time >= praiseNote.time && cg.time - praiseNote.time < 3000 ) {
			Write( era, praiseNote.text, mid, 270 * u, 1.4f * t, 1.4f * t, MIDDLE, red );
		}
	}
}

void CG_EraPickup( const entityState_t *es ) {
	const gitem_t	*item = &bg_itemlist[es->modelindex];
	int			era = CG_ViewEra(), cost, w = 0, q = item->quantity, n = BG_EraAmount( era, item - bg_itemlist ), type = item->giType;
	const char	*name = item->pickup_name, *s = NULL;

	if ( item->giType == IT_WEAPON || item->giType == IT_AMMO ) {
		w = BG_ItemGun( es, cg.snap->ps.generic1, cg.snap->ps.stats[STAT_WEAPONS] );
		if ( w ) {
			type = IT_WEAPON;
		} else {
			w = BG_ItemWeapon( es, cg.snap->ps.generic1 );
		}
		name = looks[ViewArms()][w].name ? looks[ViewArms()][w].name : name;
	}
	switch ( era ) {
	case ERA_Q3:
		return;
	case ERA_DOOM:
		switch ( type ) {
		case IT_WEAPON:		s = w == WP_BFG ? "You got the BFG9000!  Oh, yes." : va( "You got the %s!", name ); break;
		case IT_AMMO:
			if ( DOOM_PACK( IT_AMMO, item->giTag ) ) {
				s = "Picked up a backpack full of ammo!";
				break;
			}
			switch ( BG_EraPool( w, era, &cost ) ) {
			case WP_MACHINEGUN:			s = "Picked up a box of bullets."; break;
			case WP_SHOTGUN:			s = "Picked up a box of shotgun shells."; break;
			case WP_ROCKET_LAUNCHER:
			case WP_GRENADE_LAUNCHER:	s = "Picked up a box of rockets."; break;
			case WP_RAILGUN:			s = "Picked up a box of slugs."; break;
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
		switch ( type ) {
		case IT_AMMO:
			switch ( BG_EraPool( w, era, &cost ) ) {
			case WP_SHOTGUN:			s = "You got the shells"; break;
			case WP_ROCKET_LAUNCHER:
			case WP_GRENADE_LAUNCHER:	s = "You got the rockets"; break;
			case WP_LIGHTNING:			s = "You got the cells"; break;
			case WP_RAILGUN:			s = "You got the slugs"; break;
			default:					s = "You got the nails"; break;
			}
			break;
		case IT_ARMOR:		s = "You got armor"; break;
		case IT_HEALTH:		s = va( "You receive %i health", n ); break;
		default:			s = va( "You got the %s", name ); break;
		}
		break;
	case ERA_Q2:
		switch ( type ) {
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
		switch ( type ) {
		case IT_WEAPON:		s = va( "%s!", name ); break;
		case IT_AMMO:		s = va( "Ammo for %s!", name ); break;
		case IT_ARMOR:		s = "Armor"; break;
		case IT_HEALTH:		s = q >= 100 ? "Atomic Health!" : q >= 25 ? va( "%s Medkit: +%i", q >= 50 ? "Large" : "Small", n ) : NULL; break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Steroids" : name; break;
		default:			break;
		}
		break;
	case ERA_BLOOD: {	// Namen aus dem Spiel
		switch ( type ) {
		case IT_WEAPON:		s = va( "Picked up %s", name ); break;
		case IT_AMMO:
			switch ( BG_EraPool( w, era, &cost ) ) {
			case WP_MACHINEGUN:			s = "Picked up Full drum of bullets"; break;
			case WP_SHOTGUN:			s = "Picked up Box of shotgun shells"; break;
			case WP_ROCKET_LAUNCHER:	s = "Picked up Gasoline Can"; break;
			case WP_GRENADE_LAUNCHER:	s = "Picked up Case of TNT"; break;
			case WP_LIGHTNING:			s = "Picked up Spray can"; break;
			case WP_RAILGUN:			s = "Picked up Voodoo Doll"; break;
			case WP_BFG:				s = "Picked up Trapped Soul"; break;
			case WP_ERA_SIDEARM:		s = "Picked up Flares"; break;
			default:					s = "Picked up Tesla Charge"; break;
			}
			break;
		case IT_ARMOR:		s = va( "Picked up %s", q >= 100 ? "Fire Armor" : "Basic Armor" ); break;
		case IT_HEALTH:		s = va( "Picked up %s", q >= 100 ? "Life Seed" : q >= 50 ? "Doctor's Bag" : q >= 25 ? "Life Essence" : "Medicine Pouch" ); break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Picked up Guns Akimbo" : va( "Picked up %s", name ); break;
		default:			break;
		}
		break;
	}
	case ERA_HL:	// keine Worte, nur Zeichen am rechten Rand
		if ( w && looks[era][w].view ) {
			HlPick( va( type == IT_WEAPON ? "hl/i_%s" : "hl/m_%s", looks[era][w].view + 2 ), type == IT_WEAPON ? 0 : n );
		} else if ( type == IT_ARMOR || type == IT_HEALTH ) {
			HlPick( type == IT_ARMOR ? "hl/battery" : "hl/kit", 0 );
		} else {
			CG_EraPrint( name );
		}
		return;
	case ERA_HEXEN:
		switch ( type ) {
		case IT_AMMO:		s = va( "You got the %s Mana", BG_EraPool2( w, era ) ? "Combined" : BG_EraPool( w, era, &cost ) == WP_PLASMAGUN ? "Blue" : "Green" ); break;
		case IT_ARMOR:		s = va( "You have the %s", q >= 100 ? "Breastplate" : q >= 50 ? "Helmet" : "Bracers" ); break;
		case IT_HEALTH:		s = q >= 100 ? "You possess the Mystic Urn" : q >= 25 ? "You possess the Quartz Flask" : "You got the Health"; break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "You possess the Tome of Power" : va( "You possess the %s", name ); break;
		default:			s = va( "You got the %s", name ); break;
		}
		break;
	case ERA_TUROK:
		switch ( type ) {
		case IT_WEAPON:		s = name; break;
		case IT_AMMO:		s = va( "%s ammo", name ); break;
		case IT_ARMOR:		s = va( "Armor +%i", q ); break;
		case IT_HEALTH:		s = q >= 100 ? va( "Ultra Health +%i", q ) : va( "Health +%i", q ); break;
		default:			s = name; break;
		}
		break;
	case ERA_ET:
		switch ( type ) {
		case IT_AMMO:		s = va( "Picked up %s Ammo", name ); break;
		case IT_ARMOR:		s = va( "Picked up %s", q >= 100 ? "the Gold Crate" : q >= 50 ? "a Backpack" : "a Helmet" ); break;
		case IT_HEALTH:		s = va( "Picked up %s", q >= 100 ? "Adrenaline" : q >= 50 ? "Hot Meal" : q >= 25 ? "Med Health" : "Small Health" ); break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Picked up the Secret War Documents" : va( "Picked up %s", name ); break;
		default:			s = va( "Picked up %s", name ); break;
		}
		break;
	case ERA_EF:
		switch ( type ) {
		case IT_AMMO:		s = BG_EraPool( w, era, &cost ) == WP_GRENADE_LAUNCHER ? "Federation Energy" : BG_EraPool( w, era, &cost ) == WP_ERA_SHOTGUN ? "Idryllium Energy" : "Plasma Energy"; break;
		case IT_ARMOR:		s = va( "%s Shield +%i", q >= 100 ? "Large" : q >= 50 ? "Medium" : "Small", n ); break;
		case IT_HEALTH:		s = va( "%s +%i", q >= 100 ? "Regeneration" : q >= 25 ? "Large Hypospray" : "Small Hypospray", n ); break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Strength" : name; break;
		default:			s = name; break;
		}
		break;
	case ERA_U1:
		switch ( type ) {
		case IT_WEAPON:		s = va( "You got the %s", name ); break;
		case IT_AMMO:		s = va( "You picked up ammo for the %s", name ); break;
		case IT_ARMOR:		s = q >= 100 ? "You got the Assault Vest" : "You picked up the Kevlar Suit"; break;
		case IT_HEALTH:		s = q >= 100 ? "You picked up the Super Health Pack" : va( q >= 25 ? "You picked up a Health Pack +%i" : "You picked up some Nali Fruit +%i", n ); break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "You got the Energy Amplifier" : va( "You got the %s", name ); break;
		default:			break;
		}
		break;
	case ERA_B2:
		switch ( type ) {
		case IT_WEAPON:		s = name; break;
		case IT_AMMO:		s = va( "%s Ammo", name ); break;
		case IT_ARMOR:		s = q >= 100 ? "Necro-Ward" : q >= 50 ? "Ward" : va( "Ward +%i", n ); break;
		case IT_HEALTH:		s = va( "%s +%i", q >= 100 ? "Super Health" : "Life Essence", n ); break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Anger" : name; break;
		default:			break;
		}
		break;
	case ERA_AVP:
		switch ( type ) {
		case IT_WEAPON:		s = name; break;
		case IT_AMMO:		s = va( "%s Ammo", name ); break;
		case IT_ARMOR:		s = va( "Armour +%i", n ); break;
		case IT_HEALTH:		s = va( "Health +%i", n ); break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Power Boost" : name; break;
		default:			break;
		}
		break;
	case ERA_SIN:
		switch ( type ) {
		case IT_WEAPON:		s = va( "Picked up %s", name ); break;
		case IT_AMMO:		s = va( "Picked up %s Ammo", name ); break;
		case IT_ARMOR:		s = va( "Picked up %s", q >= 100 ? "Body Armor" : q >= 50 ? "Flak Jacket" : "Riot Helmet" ); break;
		case IT_HEALTH:		s = va( "Health +%i", n ); break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "Picked up Adrenaline" : va( "Picked up %s", name ); break;
		default:			break;
		}
		break;
	case ERA_DX:
		switch ( type ) {
		case IT_WEAPON:		s = va( "You found %s %s", strchr( "AEIOU", name[0] ) ? "an" : "a", name ); break;
		case IT_AMMO:		s = va( "You found %s ammo", name ); break;
		case IT_ARMOR:		s = va( "You found %s", q >= 25 ? "Ballistic Armor" : "a Bioelectric Cell" ); break;
		case IT_HEALTH:		s = va( "You found %s (+%i)", n >= 25 ? "a Medkit" : "Soy Food", n ); break;
		case IT_POWERUP:	s = item->giTag == PW_QUAD ? "You found an Augmentation Upgrade Canister" : va( "You found %s", name ); break;
		default:			break;
		}
		break;
	default:	// Unreal Tournament
		switch ( type ) {
		case IT_WEAPON:		s = va( "You got the %s.", name ); break;
		case IT_AMMO:		s = va( "You picked up ammo for the %s.", name ); break;
		case IT_ARMOR:		s = era == ERA_U4 ? va( "You picked up a Shield Pack +%i.", n ) : q >= 100 ? "You got the Body Armor." : "You got the Thigh Pads."; break;
		case IT_HEALTH:		s = q >= 100 ? "You picked up the Big Keg O' Health." : va( "You picked up a Health %s +%i.", q >= 25 ? "Pack" : "Vial", n ); break;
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
		const char			*icon = type == IT_WEAPON ? guns[w] : type == IT_AMMO ? ammo[BG_EraPool( w, era, &cost )] : type == IT_HEALTH ? "i_health" :
			type == IT_ARMOR ? q >= 100 ? "i_bodyarmor" : q >= 50 ? "i_combatarmor" : "i_jacketarmor" : item->giTag == PW_QUAD ? "p_quad" : NULL;
		Com_sprintf( pickupIcon, sizeof( pickupIcon ), "q2/%s", icon ? icon : "none" );
	}
	if ( era == ERA_Q2 || MESH( era ) ) {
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
	if ( era == ERA_HL ) {
		w = world ? 0 : attacker == me ? cg.snap->ps.weapon : cg_entities[attacker].currentState.weapon;
		memmove( hlDeaths + 1, hlDeaths, sizeof( hlDeaths ) - sizeof( hlDeaths[0] ) );
		Q_strncpyz( hlDeaths[0].victim, victim, sizeof( hlDeaths[0].victim ) );
		Q_strncpyz( hlDeaths[0].killer, world ? "" : cgs.clientinfo[attacker].name, sizeof( hlDeaths[0].killer ) );
		Q_strncpyz( hlDeaths[0].icon, w > WP_NONE && w < ARSENAL && w != SLIP_GUN && looks[era][w].view ? looks[era][w].view + 2 : "", sizeof( hlDeaths[0].icon ) );	// Waffen fremder Ären: das Zeichen der eigenen an ihrer Stelle
		hlDeaths[0].time = cg.time;
		if ( target == me ) {
			Q_strncpyz( cg.killerName, hlDeaths[0].killer, sizeof( cg.killerName ) );
			Q_strncpyz( killNote.text, world ? "" : va( "Killed by %s", hlDeaths[0].killer ), sizeof( killNote.text ) );
		}
		return qtrue;
	}
	if ( world ) {
		if ( era == ERA_BLOOD ) {
			CG_Printf( mod == MOD_FALLING || mod == MOD_CRUSH ? "%s is hamburger\n" : attacker == target ? "%s volunteered for population control\n" : "%s has suicided\n", victim );
			return qtrue;
		}
		if ( FLAT( era ) ) {
			return qtrue;	// Doom und Duke meldeten Unfälle nicht
		}
		if ( era == ERA_HEXEN && attacker == target ) {
			CG_Printf( mod == MOD_SUICIDE ? "%s becomes bored with life...\n" : "%s must be a masochist!\n", victim );
			return qtrue;
		}
		if ( era == ERA_ET ) {
			switch ( mod ) {
			case MOD_WATER:				s = "drowned"; break;
			case MOD_SLIME:				s = "died by toxic materials"; break;
			case MOD_LAVA:				s = "was incinerated"; break;
			case MOD_FALLING:			s = "fell to his death"; break;
			case MOD_CRUSH:				s = "was crushed"; break;
			case MOD_ROCKET_SPLASH:		s = "vaporized himself"; break;
			case MOD_GRENADE_SPLASH:	s = "dove on his own grenade"; break;
			case MOD_BFG_SPLASH:		s = "never saw his own mortar round coming"; break;
			default:					s = attacker == target ? "killed himself" : "was killed"; break;
			}
			CG_Printf( "%s %s.\n", victim, s );
			return qtrue;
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
	if ( w == SLIP_GUN ) {	// sie tötet nicht, also war es eine andere Waffe oder ein Sturz
		w = WP_NONE;
	}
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
	case ERA_BLOOD: {	// die Stimme aus BloodBath ruft das Wort dazu
		static const struct { int voice; const char *text; } deeds[] = { { 1, "%s boned %s like a fish\n" }, { 2, "%s creamed %s\n" }, { 3, "%s decimated %s\n" }, { 4, "%s destroyed %s\n" }, { 5, "%s diced %s\n" }, { 6, "%s disemboweled %s\n" },
			{ 7, "%s flattened %s\n" }, { 9, "%s killed %s\n" }, { 11, "%s massacred %s\n" }, { 12, "%s made mincemeat out of %s\n" }, { 13, "%s mutilated %s\n" }, { 16, "%s slaughtered %s\n" }, { 17, "%s sliced %s\n" },
			{ 18, "%s smashed %s\n" }, { 19, "%s splattered %s\n" }, { 20, "%s squashed %s\n" }, { 21, "%s throttled %s\n" }, { 22, "%s wasted %s\n" } };
		int	i = rand() % ARRAY_LEN( deeds );

		CG_Printf( deeds[i].text, killer, victim );
		if ( attacker == me ) {
			trap_S_StartLocalSound( Snd( va( "bl/snd/kill%i", deeds[i].voice ) ), CHAN_ANNOUNCER );
		} else if ( target == me ) {
			Q_strncpyz( killNote.text, va( "Killed by %s", killer ), sizeof( killNote.text ) );
			trap_S_StartLocalSound( Snd( "bl/snd/laugh" ), CHAN_ANNOUNCER );
		}
		return qtrue;
	}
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
	case ERA_HEXEN: {	// strings.txt und progs.dat; eine Waffe aus einer anderen Ära hat dort keinen Satz
		static const char	*texts[ARSENAL] = { [WP_GAUNTLET] = "%s got KO'd by %s's fists of fury!\n", [WP_MACHINEGUN] = "%s's evil ways were purified by %s!\n",
			[WP_PLASMAGUN] = "%s was mowed down by %s's Magic Missiles!\n", [WP_ROCKET_LAUNCHER] = "%s took a nice hot meteor shower courtesy of %s!\n", [WP_GRENADE_LAUNCHER] = "%s sucked down %s's grenade!\n",
			[WP_LIGHTNING] = "%s smells like fried chicken thanks to %s's Sunstaff!\n", [WP_RAILGUN] = "%s got cored by %s's Scarab Staff!\n", [WP_BFG] = "%s befell the black magic of %s's Ravenstaff!\n",
			[WP_ERA_SHOTGUN] = "%s took one of %s's arrows to the heart!\n", [WP_ERA_SIDEARM] = "%s gets the cold shoulder from %s!\n", [WP_ERA_EXTRA] = "%s got a nasty papercut from %s's axeblade!\n",
			[WP_ERA_FOUR] = "%s was killed by %s\n", [WP_ERA_FIVE] = "%s was killed by %s\n" };

		if ( mod == MOD_TELEFRAG ) {
			s = "%s was telefragged by %s\n";
		} else if ( EntEra( attacker ) != ERA_HEXEN || w <= WP_NONE || w >= ARSENAL ) {
			s = "%s was killed by %s\n";
		} else if ( cg_entities[target].currentState.frame == 100 ) {
			s = "%s lost their head over %s!\n";
		} else if ( w == WP_SHOTGUN ) {
			CG_Printf( "%s broke %s's bones with the bone shard spell!\n", killer, victim );
			return qtrue;
		} else {
			s = texts[w];
		}
		break;
	}
	default: {	// Unreal nennt die Waffe beim Namen
		int				from = EntEra( attacker );
		const gitem_t	*item = w > WP_NONE && w <= WP_GRAPPLING_HOOK ? BG_FindItemForWeapon( w ) : NULL;
		const char		*name = w >= 0 && w < ARSENAL && looks[Arms( from, &cg_entities[attacker].currentState )][w].name ? WeaponName( from, w, &cg_entities[attacker].currentState ) : item ? item->pickup_name : NULL;

		if ( era == ERA_TUROK ) {	// Meldungen aus dem Mehrspielerprogramm
			switch ( mod ) {
			case MOD_GAUNTLET:			s = "%s was sliced and diced by %s.\n"; break;
			case MOD_MACHINEGUN:		s = "%s took a fatal slug from %s.\n"; break;
			case MOD_SHOTGUN:			s = "%s couldn't dodge %s's buckshot.\n"; break;
			case MOD_PLASMA:
			case MOD_PLASMA_SPLASH:		s = w == WP_ERA_EXTRA ? "%s was sliced and diced by %s.\n" : "%s got seared by %s.\n"; break;
			case MOD_ROCKET:			s = "%s was vaporized by %s's rocket.\n"; break;
			case MOD_GRENADE:			s = "%s tried to run from %s's grenade.\n"; break;
			case MOD_GRENADE_SPLASH:
			case MOD_ROCKET_SPLASH:		s = "%s got caught in %s's blast zone.\n"; break;
			case MOD_RAILGUN:			s = from == ERA_TUROK ? "%s got a noogie from %s.\n" : "%s took a fatal slug from %s.\n"; break;
			case MOD_BFG:
			case MOD_BFG_SPLASH:		s = "%s saw %s's mushroom cloud.\n"; break;
			case MOD_TELEFRAG:			s = "%s was telefragged by %s.\n"; break;
			default:					s = "%s was killed by %s.\n"; break;
			}
			CG_Printf( s, victim, killer );
		} else if ( era == ERA_ET && name && mod != MOD_TELEFRAG ) {	// Meldungen aus cg_event.c, die der Waffen fremder Ären sind schlicht
			static const char	*texts[ARSENAL] = { [WP_GAUNTLET] = "stabbed by", [WP_ROCKET_LAUNCHER] = "blasted by", [WP_GRENADE_LAUNCHER] = "exploded by", [WP_LIGHTNING] = "cooked by", [WP_RAILGUN] = "silenced by", [WP_ERA_EXTRA] = "mown down by" };

			if ( from == ERA_ET && w == WP_BFG ) {
				CG_Printf( "%s never saw %s's mortar round coming.\n", victim, killer );
			} else {
				CG_Printf( "%s was %s %s's %s.\n", victim, from == ERA_ET && texts[w] ? texts[w] : "killed by", killer, name );
			}
		} else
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
		Q_strncpyz( deathText, done && CG_ViewEra() != ERA_DOOM ? CG_ViewEra() == ERA_DUKE || CG_ViewEra() >= ERA_BLOOD ? killNote.text : notes[0].text : "", sizeof( deathText ) );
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
	memset( hlPicks, 0, sizeof( hlPicks ) );
	memset( hlDeaths, 0, sizeof( hlDeaths ) );
	memset( hitBar, 0, sizeof( hitBar ) );
	deathText[0] = 0;
}

// qfalse: Quake 3 zeichnet sein eigenes HUD
qboolean CG_EraHud( void ) {
	if ( CG_ViewEra() == ERA_Q2 || MESH( CG_ViewEra() ) ) {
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
	case ERA_TUROK:	TurokHud( &cg.predictedPlayerState );	return qtrue;
	case ERA_HEXEN:	HexenHud( &cg.predictedPlayerState );	return qtrue;
	case ERA_ET:	EtHud( &cg.predictedPlayerState );		return qtrue;
	case ERA_EF:	EfHud( &cg.predictedPlayerState );		return qtrue;
	case ERA_BLOOD:	BloodHud( &cg.predictedPlayerState );	Tints();	return qtrue;
	case ERA_HL:	HlHud( &cg.predictedPlayerState );		return qtrue;
	case ERA_U1:	UnrealHud( &cg.predictedPlayerState );	return qtrue;
	case ERA_B2:	Blood2Hud( &cg.predictedPlayerState );	return qtrue;
	case ERA_AVP:	AvpHud( &cg.predictedPlayerState );		return qtrue;
	case ERA_SIN:	SinHud( &cg.predictedPlayerState );		return qtrue;
	case ERA_DX:	DxHud( &cg.predictedPlayerState );		return qtrue;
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
	fightEnd = roundNum = roundMax = chaosTime = bg_pureDoom = bg_mapGuns = 0;
	bg_mapEra = -1;
	sscanf( s, "%i %i %i %i %i %64s %i %i %i %i", &p, &fightEnd, &roundNum, &roundMax, &roundWinner, eraDigits, &chaosTime, &bg_pureDoom, &bg_mapEra, &bg_mapGuns );
	phase = p;
	memset( countEra, 0, sizeof( countEra ) );
	for ( i = 0 ; eraDigits[i] ; i++ ) {
		if ( eraDigits[i] >= 'a' && eraDigits[i] < 'a' + ERA_COUNT ) {
			countEra[eraDigits[i] - 'a']++;
		}
	}
}

// Punkte der Teams und wo ihre Flaggen sind: zu Hause, unterwegs oder verloren. Die Zeichen kommen aus der eigenen Ära, wenn sie welche hatte
static void DrawFlags( void ) {
	static const char	*state[3] = { "home", "away", "down" };
	const playerState_t	*ps = &cg.predictedPlayerState;
	int					team, side, era = CG_ViewEra();

	if ( era == ERA_Q3 ) {	// zeigt das unten rechts
		return;
	}
	for ( team = TEAM_RED ; team <= TEAM_BLUE ; team++ ) {
		int				is = Com_Clamp( 0, 2, team == TEAM_RED ? cgs.redflag : cgs.blueflag );
		float			x = team == TEAM_RED ? 208 : 368, w = 26, h = 26, y = 3;
		const genPic_t	*g = Pic( va( "%s/ctf%c_%s", dirs[era], team == TEAM_RED ? 'r' : 'b', state[is] ) );
		vec4_t			c;

		side = team == TEAM_RED ? 0 : 1;
		Vector4Copy( teamColor[team], c );
		c[3] = 0.5f;
		CG_FillRect( x, 2, 64, 28, c );
		if ( TeamOf( cg.snap->ps.clientNum ) == team ) {
			CG_DrawRect( x, 2, 64, 28, 1, colorWhite );
		}
		CG_DrawStringExt( x + ( side ? 34 : 6 ), 6, va( "%2i", TeamScore( team ) ), colorWhite, qtrue, qtrue, 12, 20, 0 );
		if ( TeamOf( cg.snap->ps.clientNum ) == team && !cg.showScores ) {	// Quake 3 färbt seine Leiste, die der anderen Spiele kennen keine Teams
			c[3] = 0.85f;
			CG_FillRect( x, 31, 64, 12, c );
			CG_DrawStringExt( x + 8, 32, "YOU", colorWhite, qtrue, qfalse, 16, 10, 0 );
		}
		x += side ? 3 : 35;
		if ( is != 0 && ( cg.time >> 9 ) & 1 ) {	// blinkt, solange sie nicht zu Hause ist
			c[0] = c[1] = c[2] = 1;
			c[3] = 0.35f;
			CG_FillRect( x, y, w, h, c );
		}
		if ( g ) {
			float	k = g->w > g->h ? w / g->w : h / g->h;

			w = g->w * k;
			h = g->h * k;
			x += ( 26 - w ) / 2;
			y += ( 26 - h ) / 2;
			CG_AdjustFrom640( &x, &y, &w, &h );
			trap_R_DrawStretchPic( x, y, w, h, 0, 0, g->s, g->t, g->shader );
		} else {
			CG_DrawPic( x, y, w, h, team == TEAM_RED ? cgs.media.redFlagShader[is] : cgs.media.blueFlagShader[is] );
		}
	}
	if ( ( ps->powerups[PW_REDFLAG] || ps->powerups[PW_BLUEFLAG] ) && !cg.showScores ) {
		team = ps->powerups[PW_REDFLAG] ? TEAM_RED : TEAM_BLUE;
		CG_DrawStringExt( 320 - 17 * 6, 46, "You have the flag", teamColor[team], qtrue, qtrue, 12, 16, 0 );
	}
}

// Name der Taste für Haken und Translocator
static const char *ToolKey( void ) {
	static char	name[32];
	const int	key = trap_Key_GetKey( "+button13" );

	if ( key < 0 ) {
		return "+button13";
	}
	if ( key > ' ' && key < 127 ) {
		Com_sprintf( name, sizeof( name ), "%c", toupper( key ) );
	} else {
		Com_sprintf( name, sizeof( name ), key >= 178 && key <= 182 ? "Mouse %i" : "Your tool key", key - 177 );
	}
	return name;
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
	if ( cgs.gametype == GT_CTF ) {
		DrawFlags();
	}
	for ( i = 0 ; i < ERA_COUNT ; i++ ) {
		vec4_t	c;
		if ( !countEra[i] || cgs.gametype == GT_CTF ) {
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
		if ( cgs.gametype != GT_CTF )
		Q_strcat( buf, sizeof( buf ), va( cgs.eraDuel && ( cg.snap->ps.pm_flags & PMF_FOLLOW ) ? "%i  Best %i" : "You %i  Best %i", cg.snap->ps.persistant[PERS_SCORE], cgs.scores1 == SCORE_NOT_PRESENT ? 0 : cgs.scores1 ) );
	} else if ( phase == ROUND_FIGHT && fightEnd ) {
		left = left < 0 ? 0 : left / 1000;
		Com_sprintf( buf, sizeof( buf ), "Round %i/%i  %i:%02i", roundNum, roundMax, left / 60, left % 60 );
	} else {
		Com_sprintf( buf, sizeof( buf ), "Round %i/%i", roundNum, roundMax );
	}
	CG_DrawStringExt( 320 - strlen( buf ) * 4, cgs.gametype == GT_CTF ? 7 : 21, buf, colorWhite, qtrue, qtrue, 8, 10, 0 );

	if ( phase == ROUND_FIGHT && chaosTime > cg.time ) {
		Com_sprintf( buf, sizeof( buf ), "Chaos in %i", ( chaosTime - cg.time ) / 1000 + 1 );
		CG_DrawStringExt( 320 - strlen( buf ) * 6, 36, buf, colorYellow, qtrue, qtrue, 12, 16, 0 );
	}
	left = cg.predictedPlayerState.powerups[PW_SLIP] - cg.time;		// die Slipstream lädt auch nach, während man eine andere Waffe hält
	if ( left > 0 ) {
		CG_FillRect( 300, 272, 40.0f * ( SLIP_RELOAD - left ) / SLIP_RELOAD, 3, colorCyan );
	}
	left = cg.snap->ps.powerups[PW_EXILE] - cg.time;
	if ( left > 0 && cg.snap->ps.stats[STAT_HEALTH] > 0 && !( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {	// beim Zuschauen steht dort der Name
		Com_sprintf( buf, sizeof( buf ), "Home in %i or with a frag", left / 1000 + 1 );
		CG_DrawStringExt( 320 - strlen( buf ) * 6, 36, buf, colorYellow, qtrue, qtrue, 12, 16, 0 );
	}
	if ( cgs.gametype == GT_CTF && cg.snap->ps.stats[STAT_TOOL] && BG_EraPorter( cg.snap->ps.generic1 ) && !( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
		Com_sprintf( buf, sizeof( buf ), "Disc out. %s: jump to it, hold: recall", ToolKey() );
		CG_DrawStringExt( 320 - strlen( buf ) * 4, 36, buf, colorYellow, qtrue, qtrue, 8, 10, 0 );
	}
	if ( phase == ROUND_COUNTDOWN && fightEnd > cg.time ) {
		Com_sprintf( buf, sizeof( buf ), "%i", ( fightEnd - cg.time ) / 1000 + 1 );
		CG_DrawStringExt( 320 - strlen( buf ) * 16, 130, buf, colorWhite, qtrue, qtrue, 32, 40, 0 );
		Com_sprintf( buf, sizeof( buf ), cg.snap->ps.pm_flags & PMF_FOLLOW ? "%s" : "You are %s", eraName[CG_ViewEra()] );
		CG_DrawStringExt( 320 - strlen( buf ) * 6, 108, buf, eraColor[CG_ViewEra()], qtrue, qtrue, 12, 16, 0 );
		if ( cgs.gametype == GT_CTF && TeamOf( cg.snap->ps.clientNum ) != TEAM_FREE ) {
			i = TeamOf( cg.snap->ps.clientNum );
			Com_sprintf( buf, sizeof( buf ), "You play for team %s", i == TEAM_RED ? "Red" : "Blue" );
			CG_DrawStringExt( 320 - strlen( buf ) * 6, 88, buf, teamColor[i], qtrue, qtrue, 12, 16, 0 );
			CG_DrawStringExt( 320 - 48 * 4, 176, "Carry their flag to yours. Yours has to be home", colorWhite, qtrue, qtrue, 8, 10, 0 );
			Com_sprintf( buf, sizeof( buf ), BG_EraPorter( CG_ViewEra() ) ? "%s throws your translocator. Press again to jump" : "Hold %s for the grappling hook", ToolKey() );
			CG_DrawStringExt( 320 - strlen( buf ) * 4, 190, buf, colorWhite, qtrue, qtrue, 8, 10, 0 );
		} else if ( cgs.eraMode == 2 ) {
			CG_DrawStringExt( 320 - 24 * 4, 176, "Q and E change your era", colorWhite, qtrue, qtrue, 8, 10, 0 );
		} else if ( cgs.eraMode == 3 ) {
			CG_DrawStringExt( 320 - 37 * 4, 176, "Expect to swap era and gear mid-fight", colorWhite, qtrue, qtrue, 8, 10, 0 );
		} else if ( cgs.eraMode == 4 ) {
			CG_DrawStringExt( 320 - 32 * 4, 176, "Every zone of the map has its era", colorWhite, qtrue, qtrue, 8, 10, 0 );
		} else if ( cgs.eraMode == 5 ) {
			CG_DrawStringExt( 320 - 28 * 4, 176, "Dying takes you to a new era", colorWhite, qtrue, qtrue, 8, 10, 0 );
		} else if ( cgs.eraMode == 6 ) {
			CG_DrawStringExt( 320 - 46 * 4, 176, "Q or E draws the Slipstream. One hit is enough", colorWhite, qtrue, qtrue, 8, 10, 0 );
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
	if ( era != ERA_DUKE ) {	// P_DeathThink: sinkt zu Boden und dreht sich mit 5 Grad je Tic zum Täter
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
	static qboolean	scope, held;
	static int		gun;			// Spieler, Ära und Waffe zum Zielfernrohr
	static float	zoom;			// Unreal: 0 bis 1, wächst, solange man beim Öffnen gedrückt hält
	int				era = CG_ViewEra(), now;
	const playerState_t	*ps = &cg.predictedPlayerState;
	qboolean		down = ( ps->eFlags & EF_ALTFIRE ) && SCOPED( ps->weapon, era );

	Watch( ps );
	now = ( ps->clientNum * ERA_COUNT + era ) * WP_NUM_WEAPONS + ps->weapon;
	if ( scope && ( gun != now || ps->stats[STAT_HEALTH] <= 0 || !cg.zoomed || ( down && !held ) ) ) {	// noch ein Druck beendet es, auch Waffenwechsel, Tod und Ärawechsel
		if ( cg.zoomed ) {
			cg.zoomTime = cg.scopeFov ? 0 : cg.time;	// in Unreal springt das Bild sofort zurück
			if ( era == ERA_U4 && gun == now ) {
				trap_S_StartLocalSound( Snd( "u4/snd/zoomout" ), CHAN_LOCAL_SOUND );
			}
		}
		scope = cg.zoomed = qfalse;
		cg.scopeFov = 0;
	} else if ( !scope && down && !held && gun == now && ps->stats[STAT_HEALTH] > 0 ) {
		scope = cg.zoomed = qtrue;
		cg.zoomTime = cg.time;
		zoom = 0;
		if ( era == ERA_U4 ) {
			trap_S_StartLocalSound( Snd( "u4/snd/zoomin" ), CHAN_LOCAL_SOUND );
		}
	} else if ( !down ) {
		zoom = -fabs( zoom );	// losgelassen: Die Vergrößerung bleibt
	}
	if ( scope && era == ERA_HL && ps->weapon == WP_ERA_EXTRA ) {	// die Magnum zoomte nur halb so weit wie die Armbrust, von 90 auf 40 Grad
		cg.scopeFov = cg_fov.value * 4 / 9;
	}
	if ( scope && UNREAL( era ) ) {
		if ( down && zoom >= 0 ) {
			zoom = MIN( 1, zoom + cg.frametime / 900.0f );
		}
		cg.scopeFov = cg_fov.value * ( 1 - 0.88f * MAX( 0.02f, fabs( zoom ) ) );	// 90 bis 10,8 Grad, gut achtfach
	}
	held = down;
	gun = now;

	// shortcut: Wechsel in einem einzigen Bild; aufteilen, falls 86 Remaps messbar haken
	if ( era != worldEra ) {
		SetWorld( era );
	}
	if ( QUAKE1( era ) ) {
		cg.landChange = 0;	// Quake 1 federt bei der Landung nicht
	}
	if ( era != lastEra ) {
		if ( lastEra >= 0 && phase == ROUND_FIGHT && cgs.eraMode != 3 && !( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
			CG_CenterPrint( va( cgs.eraMode == 6 ? cg.snap->ps.powerups[PW_EXILE] ? "Exiled to %s" : "Back in %s" : cgs.eraMode ? "%s" : "Taken over: you are now %s", eraName[era] ), 120, 12 );
		}
		// Slipstream: diese Waffe gibt es hier nicht. Absolute Chaos und Exile: es gilt die Waffe, die der Server zieht
		if ( cgs.eraMode == 3 || cgs.eraMode == 6 || !( cg.snap->ps.stats[STAT_WEAPONS] & ( 1 << cg.weaponSelect ) ) ) {
			cg.weaponSelect = cg.snap->ps.weapon;
		}
		trap_Cvar_Set( "r_eraLook", era == ERA_DOOM ? "1" : era == ERA_Q1 ? "2" : BUILD( era ) ? "3" : "0" );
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
	static const byte	keys[ARMS_COUNT][10][4] = {
		{ { WP_GAUNTLET, WP_ERA_EXTRA }, { WP_ERA_SIDEARM }, { WP_SHOTGUN, WP_ERA_SHOTGUN }, { WP_MACHINEGUN }, { WP_ROCKET_LAUNCHER }, { WP_PLASMAGUN }, { WP_BFG } },
		{ { WP_GAUNTLET }, { WP_ERA_SHOTGUN }, { WP_SHOTGUN }, { WP_MACHINEGUN }, { WP_PLASMAGUN }, { WP_GRENADE_LAUNCHER }, { WP_ROCKET_LAUNCHER }, { WP_LIGHTNING } },
		{ { WP_GAUNTLET }, { WP_ERA_SHOTGUN }, { WP_SHOTGUN }, { WP_MACHINEGUN }, { WP_ERA_SIDEARM }, { WP_GRENADE_LAUNCHER, WP_ERA_EXTRA }, { WP_ROCKET_LAUNCHER }, { WP_PLASMAGUN }, { WP_RAILGUN }, { WP_BFG } },
		[ERA_DUKE] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_SHOTGUN }, { WP_MACHINEGUN }, { WP_ROCKET_LAUNCHER }, { WP_GRENADE_LAUNCHER }, { WP_ERA_FOUR, WP_ERA_FIVE }, { WP_BFG }, { WP_ERA_EXTRA }, { WP_PLASMAGUN } },
		[ERA_TUROK] = { { WP_GAUNTLET, WP_ERA_EXTRA }, { WP_MACHINEGUN }, { WP_SHOTGUN, WP_ERA_FOUR }, { WP_ERA_SIDEARM, WP_PLASMAGUN }, { WP_GRENADE_LAUNCHER, WP_ERA_SHOTGUN }, { WP_ROCKET_LAUNCHER }, { WP_RAILGUN }, { WP_BFG }, { WP_LIGHTNING } },
		[ERA_HEXEN] = { { WP_GAUNTLET, WP_ERA_FIVE, WP_ERA_FOUR, WP_ERA_EXTRA }, { WP_ERA_SHOTGUN }, { WP_SHOTGUN }, { WP_MACHINEGUN, WP_ERA_SIDEARM }, { WP_PLASMAGUN }, { WP_GRENADE_LAUNCHER }, { WP_ROCKET_LAUNCHER }, { WP_LIGHTNING }, { WP_RAILGUN }, { WP_BFG } },
		[ERA_ET] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_MACHINEGUN }, { WP_SHOTGUN, WP_RAILGUN }, { WP_PLASMAGUN }, { WP_GRENADE_LAUNCHER, WP_ERA_SHOTGUN }, { WP_ROCKET_LAUNCHER }, { WP_LIGHTNING }, { WP_ERA_EXTRA }, { WP_BFG } },
		[ERA_EF] = { { WP_GAUNTLET, WP_ERA_FIVE }, { WP_LIGHTNING }, { WP_PLASMAGUN, WP_MACHINEGUN }, { WP_ERA_EXTRA, WP_ERA_FOUR }, { WP_SHOTGUN }, { WP_GRENADE_LAUNCHER }, { WP_RAILGUN }, { WP_ERA_SHOTGUN, WP_ERA_SIDEARM }, { WP_ROCKET_LAUNCHER }, { WP_BFG } },
		[ERA_BLOOD] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_SHOTGUN }, { WP_MACHINEGUN }, { WP_ROCKET_LAUNCHER }, { WP_GRENADE_LAUNCHER, WP_ERA_FOUR, WP_ERA_FIVE }, { WP_LIGHTNING }, { WP_PLASMAGUN }, { WP_BFG }, { WP_RAILGUN } },
		[ERA_U4] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM, WP_ERA_FOUR }, { WP_GRENADE_LAUNCHER }, { WP_ERA_EXTRA }, { WP_PLASMAGUN }, { WP_ERA_SHOTGUN }, { WP_MACHINEGUN }, { WP_SHOTGUN }, { WP_ROCKET_LAUNCHER }, { WP_RAILGUN, WP_BFG } },
		[ERA_U1] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_PLASMAGUN }, { WP_ERA_EXTRA }, { WP_ROCKET_LAUNCHER }, { WP_SHOTGUN }, { WP_ERA_SHOTGUN }, { WP_GRENADE_LAUNCHER }, { WP_RAILGUN }, { WP_MACHINEGUN } },
		[ERA_B2] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_SHOTGUN, WP_ERA_SHOTGUN }, { WP_MACHINEGUN }, { WP_RAILGUN }, { WP_GRENADE_LAUNCHER, WP_ERA_FOUR, WP_ERA_FIVE }, { WP_ROCKET_LAUNCHER }, { WP_LIGHTNING }, { WP_PLASMAGUN, WP_ERA_EXTRA }, { WP_BFG } },
		[ERA_SIN] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_SHOTGUN }, { WP_MACHINEGUN }, { WP_ERA_EXTRA, WP_GRENADE_LAUNCHER }, { WP_PLASMAGUN }, { WP_ROCKET_LAUNCHER }, { WP_ERA_SHOTGUN, WP_ERA_FOUR }, { WP_RAILGUN }, { WP_BFG } },
		[ERA_DX] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM }, { WP_SHOTGUN, WP_ERA_SHOTGUN }, { WP_MACHINEGUN, WP_GRENADE_LAUNCHER }, { WP_ERA_EXTRA }, { WP_RAILGUN }, { WP_PLASMAGUN }, { WP_ROCKET_LAUNCHER, WP_BFG }, { WP_LIGHTNING }, { WP_ERA_FOUR } },
		[ERA_AVP] = { { WP_GAUNTLET }, { WP_MACHINEGUN }, { WP_SHOTGUN }, { WP_PLASMAGUN }, { WP_ROCKET_LAUNCHER }, { WP_ERA_FIVE } },	// wie im Original, der Stab stand dort an zweiter Stelle
		[ERA_COUNT] = { { WP_GAUNTLET }, { WP_SHOTGUN, WP_ERA_SIDEARM }, { WP_MACHINEGUN }, { WP_PLASMAGUN }, { WP_LIGHTNING }, { WP_GRENADE_LAUNCHER }, { WP_ROCKET_LAUNCHER }, { WP_ERA_EXTRA }, { WP_BFG } },	// der Marine
		[ERA_HL] = { { WP_GAUNTLET }, { WP_ERA_SIDEARM, WP_ERA_EXTRA }, { WP_MACHINEGUN, WP_SHOTGUN }, { WP_ROCKET_LAUNCHER, WP_BFG }, { WP_GRENADE_LAUNCHER, WP_ERA_FOUR, WP_ERA_FIVE, WP_ERA_SHOTGUN }, { WP_RAILGUN }, { WP_LIGHTNING, WP_PLASMAGUN } },
	};
	const byte	*k;
	int			i, start = 0;

	if ( !bg_arsenal ) {
		return key == 4 ? WP_PLASMAGUN : key == 6 ? WP_RAILGUN : key;	// fünf Waffen auf 1 bis 5
	}
	if ( key < 1 || key > 10 || CG_ViewEra() == ERA_Q3 ) {
		return key;
	}
	k = CG_ViewEra() == ERA_UT ? utKeys[key - 1] : keys[ViewArms()][key - 1];
	for ( i = 0 ; i < 4 ; i++ ) {
		if ( k[i] && k[i] == cg.weaponSelect ) {
			start = i + 1;
		}
	}
	for ( i = 0 ; i < 4 ; i++ ) {	// die nächste, die man hat
		const int	w = k[( start + i ) & 3];
		if ( w && ( cg.snap->ps.stats[STAT_WEAPONS] & ( 1 << w ) ) ) {
			return w;
		}
	}
	return k[0];
}

// Q und E: im Modus Slipstream die nächste Ära, in Exile die Slipstream ziehen und wieder wegstecken
void CG_EraSlip_f( void ) {
	static int	before = WP_MACHINEGUN;
	int			next;

	if ( cgs.eraMode != 6 ) {
		trap_SendClientCommand( va( "slip %s", CG_Argv( 1 ) ) );
		return;
	}
	if ( !cg.snap || ( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
		return;
	}
	next = cg.weaponSelect == SLIP_GUN ? before : SLIP_GUN;
	if ( cg.snap->ps.stats[STAT_WEAPONS] & ( 1 << next ) ) {
		before = cg.weaponSelect;
		cg.weaponSelect = next;
		cg.weaponSelectTime = cg.time;
	}
}

// Quake 3 zeigt Bilder seiner Waffen, die alten Welten nennen den Namen.
qboolean CG_EraWeaponSelect( const float *color ) {
	const char	*name = WeaponName( CG_ViewEra(), cg.weaponSelect, &cg.predictedPlayerEntity.currentState );

	if ( CG_ViewEra() == ERA_Q3 ) {
		return qfalse;
	}
	if ( name ) {
		CG_DrawStringExt( 320 - strlen( name ) * 6, 360, name, color, qfalse, qtrue, 12, 16, 0 );
	}
	return qtrue;
}

// Blitz aus Quake 1: ein Modell von 30 Einheiten Länge, immer wieder aneinandergesetzt und zufällig gedreht
static qboolean	strong;		// der nächste Strahl kommt aus dem Zweitfeuer des Phasers

qboolean CG_EraIsBeam( const entityState_t *es ) {	// Donnerkeil oder das Zweitfeuer von Pulse und Link Gun
	strong = es->weapon == WP_LIGHTNING && ( es->eFlags & EF_ALTFIRE );
	return es->weapon == WP_LIGHTNING || ( es->weapon == WP_PLASMAGUN && ( es->eFlags & EF_ALTFIRE ) && UNREAL( BG_Era( es->generic1 ) ) && BG_Era( es->generic1 ) != ERA_U1 );
}

qboolean CG_EraBolt( const vec3_t from, const vec3_t to, int weapon ) {
	refEntity_t	re;
	vec3_t		d;
	float		len;
	int			seed = cg.time / 40;	// öfter gedreht verschwimmen die Zacken zu einem geraden Strahl

	if ( CG_ViewEra() == ERA_UT && weapon == WP_PLASMAGUN ) {	// PBolt: gezackte Stücke von 81 Einheiten aus vier gekreuzten Flächen, 20 Bilder je Sekunde. Am Anfang laufen sie spitz zu
		static const byte	white[4] = { 255, 255, 255, 255 };
		const int	frame = cg.time / 50;
		vec3_t		p[4], at;
		int			i, k, pieces;

		VectorSubtract( to, from, d );
		len = VectorNormalize( d );
		PerpendicularVector( p[0], d );
		CrossProduct( d, p[0], p[2] );
		for ( i = 0 ; i < 3 ; i++ ) {
			p[1][i] = ( p[0][i] + p[2][i] ) * M_SQRT1_2;
			p[3][i] = ( p[0][i] - p[2][i] ) * M_SQRT1_2;
		}
		pieces = len < 24 ? 0 : MAX( 1, (int)( len / 65 + 0.5f ) );	// gestaucht oder gestreckt, damit der Strahl genau am Ziel endet. Dicht vor der Wand liegt die Mündung schon dahinter
		len = pieces ? len / pieces : 0;
		for ( i = 0 ; i < pieces ; i++ ) {
			const genPic_t	*g = Pic( va( "ut/%s%i", i ? "ubolt" : "ustart", frame % 5 ) );
			VectorMA( from, i * len, d, at );
			for ( k = 0 ; g && k < 4 ; k++ ) {
				Quad( g->shader, at, p[k], d, -7.7f, 7.7f, 0, len, 0, g->s, g->t, white );
			}
		}
		VectorMA( to, -4, d, at );
		Card( va( "ut/%s%i", pieces * len > LIGHTNING_RANGE - 30 ? "ucap" : "uhit", frame % 4 ), at, MIN( 33, 0.5f * Distance( at, cg.refdef.vieworg ) ), 0, 1, 1, 1 );
		trap_R_AddLightToScene( to, 120, 0.3f, 1, 0.3f );
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_U4 && weapon == WP_PLASMAGUN && Pic( "u4/link" ) ) {	// Link Gun: ein grünes Band, das in sich schwingt
		const genPic_t		*g = Pic( "u4/link" );
		static const byte	white[4] = { 255, 255, 255, 255 };
		vec3_t				side, up, eye, a, b, step;
		int					i, pieces;

		VectorSubtract( to, from, d );
		len = VectorNormalize( d );
		VectorSubtract( cg.refdef.vieworg, from, eye );
		CrossProduct( d, eye, side );
		if ( len < 1 || !VectorNormalize( side ) ) {
			return qtrue;
		}
		CrossProduct( d, side, up );
		pieces = 1 + len / 20;
		VectorCopy( from, a );
		for ( i = 1 ; i <= pieces ; i++ ) {
			const float	at = (float)i / pieces, swing = MIN( 4, len * 0.02f ) * sin( at * M_PI ), turn = cg.time * 0.012f - i * 0.55f, wide = MIN( 7, 1 + i * 1.5f );	// dicht vor dem Auge schmal
			float		l;

			VectorMA( from, at * len, d, b );
			VectorMA( b, swing * sin( turn ), side, b );
			VectorMA( b, swing * cos( turn * 0.7f ), up, b );
			VectorSubtract( b, a, step );
			l = VectorNormalize( step );
			Quad( g->shader, a, side, step, -wide, wide, 0, l, 0, g->s, g->t, white );
			Quad( g->shader, a, side, step, -wide / 2, wide / 2, 0, l, 0, g->s, g->t, white );
			VectorCopy( b, a );
		}
		Card( va( "u4/uplasm%i", 1 + ( cg.time / 60 ) % 4 ), to, MIN( 20, 0.4f * Distance( to, cg.refdef.vieworg ) ), cg.time * 0.01f, 1, 1, 1 );
		trap_R_AddLightToScene( to, 120, 0.3f, 1, 0.3f );
		return qtrue;
	}
	if ( UNREAL( CG_ViewEra() ) && weapon == WP_PLASMAGUN ) {
		Beam( from, to, dotShader, 6 + sin( cg.time * 0.03f ), 40, 200, 40 );
		Beam( from, to, dotShader, 2.5f, 220, 255, 200 );
		trap_R_AddLightToScene( to, 120, 0.3f, 1, 0.3f );
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_HEXEN ) {	// Lightbringer: ein goldener Strahl
		Beam( from, to, dotShader, 7 + sin( cg.time * 0.03f ), 255, 170, 30 );
		Beam( from, to, dotShader, 3, 255, 250, 200 );
		trap_R_AddLightToScene( to, 160, 1, 0.8f, 0.3f );
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_EF ) {	// Phaser
		Beam( from, to, trap_R_RegisterShader( "gen/ef/beam/phaser" ), strong ? 5 + sin( cg.time * 0.03f ) : 2.6f, 255, strong ? 200 : 255, strong ? 160 : 255 );
		Beam( from, to, dotShader, strong ? 1.6f : 0.8f, 255, 200, 120 );
		if ( strong ) {
			Beam( from, to, trap_R_RegisterShader( "gen/ef/beam/phaser2" ), 7, 255, 255, 255 );
		}
		trap_R_AddLightToScene( to, strong ? 180 : 110, 1, 0.6f, 0.25f );
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_HL ) {	// Gluon Gun: ein blauer Strahl, um den sich ein zweiter windet
		vec3_t	side, up, last, at;
		const qhandle_t	blur = trap_R_RegisterShader( "gen/hl/spr/strahl0" );	// die Lichtperle verblasst an den Enden, hier darf nichts verblassen
		float	i;

		Beam( from, to, blur, 7 + sin( cg.time * 0.04f ), 50, 60, 255 );
		Beam( from, to, blur, 3, 190, 200, 255 );
		VectorSubtract( to, from, d );
		len = VectorNormalize( d );
		PerpendicularVector( side, d );
		CrossProduct( d, side, up );
		VectorCopy( from, last );
		for ( i = 12 ; i < len ; i += 12 ) {
			VectorMA( from, i, d, at );
			VectorMA( at, MIN( 5, i * 0.1f ) * cos( i * 0.12f - cg.time * 0.02f ), side, at );
			VectorMA( at, MIN( 5, i * 0.1f ) * sin( i * 0.12f - cg.time * 0.02f ), up, at );
			Beam( last, at, blur, 1.6f, 150, 90, 255 );
			VectorCopy( at, last );
		}
		Card( "hl/glut0", to, 22, cg.time * 0.01f, 0.5f, 0.6f, 1 );
		trap_R_AddLightToScene( to, 180, 0.4f, 0.5f, 1 );
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_B2 ) {	// Insektenspray: grüner Nebel, der sich zum Ende hin ausbreitet
		vec3_t	at;
		float	i, k;

		VectorSubtract( to, from, d );
		len = VectorNormalize( d );
		for ( i = fmod( cg.time * 0.5f, 12 ) ; i < len ; i += 12 ) {
			k = Com_Clamp( 0.1f, 0.6f, 0.65f - 0.55f * i / FLAME_RANGE );
			VectorMA( from, i, d, at );
			at[2] += crandom() * ( 1 + i * 0.02f );
			Card( "b2/rauch0", at, 3 + i * 0.09f, i, 0.7f * k, k, 0.3f * k );
		}
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_DX ) {	// einzelne Flammen, die nach der Formel aus Fireball.uc wachsen und verblassen, auf die Reichweite hier gestreckt
		const float	way = cg.time % 72000 * 0.9f;
		float		i, t, size, glow;
		int			n = way / 18;
		vec3_t		at;

		VectorSubtract( to, from, d );
		len = VectorNormalize( d );
		for ( i = way - n * 18 ; i < len ; i += 18, n-- ) {
			t = 1 + 0.5f * i / FLAME_RANGE;
			size = 72 * 0.01f * ( 51 - 50 / ( t * t ) );
			glow = 1 / ( t * t * t );
			VectorMA( from, i, d, at );
			VectorMA( at, i * 0.03f * sin( n * 2.4f ), cg.refdef.viewaxis[1], at );
			VectorMA( at, i * 0.03f * sin( n * 5.1f ), cg.refdef.viewaxis[2], at );
			Card( va( "dx/flamme%i", ( cg.time / 80 + n ) & 3 ), at, MAX( 2, size ), 0, glow, glow, glow );
		}
		VectorMA( from, len * 0.6f, d, at );
		trap_R_AddLightToScene( at, 220 + ( rand() & 31 ), 1, 0.6f, 0.2f );
		return qtrue;
	}
	if ( FLAMES( CG_ViewEra() ) ) {	// Flammenwerfer: Feuerbälle, die zum Ende hin wachsen
		vec3_t	right, at;
		float	i, size;
		byte	c[4] = { 255, 255, 255, 255 };

		VectorSubtract( to, from, d );
		len = VectorNormalize( d );
		VectorNegate( cg.refdef.viewaxis[1], right );
		for ( i = fmod( cg.time * 0.6f, 14 ) ; i < len ; i += 14 ) {
			const genPic_t	*g = Pic( CG_ViewEra() == ERA_BLOOD ? va( "bl/FLAM%c0", 'A' + MIN( 13, (int)( 12 * i / FLAME_RANGE ) ) ) : CG_ViewEra() == ERA_TUROK ? va( "tk/uboom%c%i", ( cg.time / 80 ) & 1 ? 'A' : 'B', MIN( 7, (int)( 8 * i / FLAME_RANGE ) ) ) : CG_ViewEra() == ERA_AVP ? va( "av/flamme%i", (int)( i / 14 ) % 3 ) : va( "et/feuer%i", 1 + (int)( 9 * i / FLAME_RANGE ) ) );	// dieselben Bilder wie die Explosion, sie verglühen auf dem Weg. Das erste ist fast leer

			size = 3 + i * 0.1f;
			c[0] = c[1] = c[2] = ( CG_ViewEra() == ERA_TUROK ? 90 : 255 ) *
				 Com_Clamp( 0.25f, 1, 1.1f - i / FLAME_RANGE );
			if ( CG_ViewEra() == ERA_AVP ) {	// die Bilder sind grau, siehe Importer.avp
				c[0] *= 0.6f;
				c[1] *= 0.3f;
				c[2] *= 0.1f;
			}
			VectorMA( from, i, d, at );
			at[2] += i * i * 0.00006f + crandom() * size * 0.15f;	// Hitze steigt
			if ( g ) {
				Quad( g->shader, at, right, cg.refdef.viewaxis[2], -size, size, -size, size, 0, g->s, g->t, c );
			}
		}
		VectorMA( from, len * 0.6f, d, at );
		trap_R_AddLightToScene( at, 220 + ( rand() & 31 ), 1, 0.6f, 0.2f );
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

// Ein gezackter Blitz aus Stücken, die an den Knicken zusammenhängen
static void Bolt( const vec3_t from, const vec3_t to, int parts, float jitter, float width, qhandle_t shader ) {
	vec3_t	last, at;
	int		i, k;

	parts = Com_Clamp( 1, parts, Distance( from, to ) / ( 10 * width ) );	// kürzer gestaucht wird das Zackenbild ein Kamm, vor allem vom Schützen aus gesehen
	VectorCopy( from, last );
	for ( i = 1 ; i <= parts ; i++ ) {
		for ( k = 0 ; k < 3 ; k++ ) {
			at[k] = from[k] + ( to[k] - from[k] ) * i / parts + ( i < parts ? jitter * crandom() : 0 );
		}
		Ray( last, at, shader, i == 1 ? width * 0.4f : width, 500, 255, 255, 255 );	// vorn schmal, sonst steht am Lauf eine harte Kante
		VectorCopy( at, last );
	}
}

// Railgun: Quake 2 zieht eine blaue Spirale um einen grauen Strahl, Doom und Quake 1 sehen nur den Strahl, Unreal den violetten der Shock Rifle.
qboolean CG_EraRail( const vec3_t from, const vec3_t to, int weapon ) {
	vec3_t	d, side, up, at, p;
	float	len, i, a;
	qhandle_t	core;

	if ( weapon == SLIP_GUN && bg_instagib ) {
		core = trap_R_RegisterShader( "railCore" );
		if ( CG_ViewEra() == ERA_HEXEN ) {		// eine Feuerspur
			Ray( from, to, core, 9, 700, 255, 80, 10 );
			Ray( from, to, core, 3, 600, 255, 200, 90 );
			VectorSubtract( to, from, d );
			len = MIN( VectorNormalize( d ), 1400 );
			for ( i = 24 ; i < len ; i += 14 ) {
				VectorMA( from, i, d, at );
				Dots( at, NULL, 1, 20, 25, -60, 2.5f, 800, 255, 110, 20 );
			}
		} else {
			Ray( from, to, core, 4, 600, 255, 130, 50 );
			Ray( from, to, core, 1.4f, 500, 255, 245, 210 );
		}
		return qtrue;
	}
	if ( weapon == SLIP_GUN ) {		// in jeder Ära gleich: ein heller Strahl, um den Ringe aufgehen
		core = trap_R_RegisterShader( "railCore" );	// dotShader wird zum Auge hin blass
		Ray( from, to, core, 5, 700, 60, 170, 255 );
		Ray( from, to, core, 1.5f, 500, 230, 250, 255 );
		VectorSubtract( to, from, d );
		len = VectorNormalize( d );
		len = MIN( len, 1400 );
		PerpendicularVector( side, d );
		CrossProduct( d, side, up );
		for ( i = 24 ; i < len ; i += 56 ) {
			for ( a = 0 ; a < 2 * M_PI ; a += M_PI / 6 ) {
				VectorScale( side, cos( a ), p );
				VectorMA( p, sin( a ), up, p );
				VectorMA( from, i, d, at );
				VectorMA( at, 4, p, at );
				Dots( at, p, 1, 0, 14, 0, 2, 800, 170, 110, 255 );
			}
		}
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_EF ) {
		EfShot( from, to, weapon );
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_B2 && weapon == WP_ERA_EXTRA ) {	// Death-Ray
		core = trap_R_RegisterShader( "railCore" );
		Ray( from, to, core, 3, 260, 70, 255, 30 );
		Ray( from, to, core, 1, 260, 230, 255, 210 );
		return qtrue;
	}
	if ( weapon == WP_PLASMAGUN || weapon == WP_ERA_SHOTGUN ) {	// Strahlenwaffen aus Elite Force II, gesehen aus einer anderen Ära
		Ray( from, to, dotShader, 1.2f, 140, 140, 190, 255 );
		return qtrue;
	}
	if ( weapon == WP_BFG ) {	// Tau Cannon aus Half-Life
		Ray( from, to, CG_ViewEra() == ERA_HL ? trap_R_RegisterShader( "gen/hl/spr/strahl0" ) : dotShader, 1.6f, 160, 255, 200, 60 );
		Glow( CG_ViewEra() == ERA_HL ? "hl/glut0" : "q2/s_bfg3_0", to, 12, 10, 300, 1, 0.8f, 0.3f );
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_Q3 ) {
		return qfalse;
	}
	VectorSubtract( to, from, d );
	len = VectorNormalize( d );
	PerpendicularVector( side, d );
	CrossProduct( d, side, up );
	if ( CG_ViewEra() == ERA_U4 && weapon == WP_RAILGUN ) {	// Lightning Gun: NewLightningBolt und drei ChildLightningBolt, UT2004-Längen mal 0,72
		const genPic_t	*g = Pic( "u4/ublitz0" );
		trace_t			tr;
		ray_t			*first;

		if ( !g ) {
			return qfalse;
		}
		first = &rays[nextRay % ARRAY_LEN( rays )];
		Bolt( from, to, 30, 3.6f, 11, g->shader );
		first->gun = !cg.renderingThirdPerson && Distance( from, cg.refdef.vieworg ) < 48;
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorSet( p, crandom(), crandom(), crandom() );
			VectorNormalize( p );
			VectorMA( to, -4, d, at );
			VectorMA( at, 60 + 156 * random(), p, p );
			CG_Trace( &tr, at, NULL, NULL, p, cg.snap->ps.clientNum, MASK_SOLID );
			Bolt( at, tr.endpos, 10, 10.8f, 5.5f, g->shader );
		}
		return qtrue;
	}
	if ( CG_ViewEra() == ERA_HEXEN ) {	// Set Staff: Der Treffer zählt sofort, der Skarabäus fliegt fürs Auge hinterher
		fx_t	*f = NewFx( from, 1, len / 4 );
		f->model = Model( ERA_HEXEN, "bore" );
		VectorCopy( d, f->axis[0] );
		VectorCopy( side, f->axis[1] );
		VectorCopy( up, f->axis[2] );
		VectorScale( d, 4000, f->velocity );
	}
	if ( CG_ViewEra() == ERA_ET ) {	// Kugeln zogen keine Spur, nur ab und zu leuchtet eine
		VectorMA( from, MIN( len, 60 ), d, at );
		Beam( at, to, dotShader, 0.7f, 200, 180, 130 );
		return qtrue;
	}
	// Punkte reichen für 1400 Einheiten, dahinter führt ein Strahl weiter. In Hexen II leuchtet er ganz, seine kleinen grünen Punkte gingen im Stein unter
	a = CG_ViewEra() == ERA_HEXEN ? 0 : 1400;
	if ( len > a ) {
		VectorMA( from, a, d, at );
		if ( UNREAL( CG_ViewEra() ) ) {
			Ray( at, to, trap_R_RegisterShader( "railCore" ), 2, 500, 150, 90, 255 );
		} else if ( CG_ViewEra() == ERA_HEXEN ) {
			Ray( at, to, trap_R_RegisterShader( "railCore" ), 2, 700, 70, 255, 50 );
		} else {
			Ray( at, to, trap_R_RegisterShader( "railCore" ), 1.2f, 600, 170, 170, 180 );
		}
	}
	len = MIN( len, 1400 );
	for ( i = 0 ; i < len ; i += 7 ) {
		VectorMA( from, i, d, at );
		if ( UNREAL( CG_ViewEra() ) ) {
			Dots( at, NULL, 1, 5, 0, 0, 5, 500, 150, 90, 255 );
			continue;
		}
		if ( CG_ViewEra() == ERA_HEXEN ) {
			Dots( at, NULL, 1, 6, 0, 0, 1.6f, 600, 120, 230, 90 );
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

// Kugeln treffen sofort. Damit man jeden Schuss sieht, auch den ersten, fliegt fürs Auge etwas hinterher: in Quake 1 und
// Hexen II ihr Geschoss, sonst eine Leuchtspur. Elite Force II zeichnet Lichtstrahlen.
void CG_EraTracer( const vec3_t from, const vec3_t to, int num ) {
	int			era = CG_ViewEra(), weapon = num == cg.snap->ps.clientNum ? cg.snap->ps.weapon : cg_entities[num].currentState.weapon;
	qboolean	mine = num == cg.snap->ps.clientNum && !cg.renderingThirdPerson, bolt = era == ERA_HL && weapon == WP_RAILGUN && EntEra( num ) == ERA_HL, spear = era == ERA_AVP && weapon == WP_SHOTGUN && ( num == cg.snap->ps.clientNum ? cg.snap->ps.generic1 : cg_entities[num].currentState.generic1 ) == ERA_AVP;
	vec3_t		start, d, right, up;
	float		len, time;
	fx_t		*f;

	if ( era == ERA_EF ) {
		EfShot( from, to, weapon );
		return;
	}
	if ( weapon == WP_RAILGUN && EntEra( num ) == ERA_BLOOD ) {
		return;	// die Voodoo-Puppe schießt nichts
	}
	if ( era == ERA_DUKE && weapon == WP_ERA_FIVE && EntEra( num ) == ERA_DUKE ) {	// der Expander zeigt nur seinen Funken am Ziel
		SpriteFx( era, "GROWA", to, 5, 0 );
		return;
	}
	VectorCopy( to, shotAt );
	shotAtTime = cg.time;
	shotSpear = spear;
	VectorSubtract( to, from, d );
	VectorNormalize( d );
	BG_ShotgunAxis( d, right, up );
	VectorMA( from, QUAKE1( era ) ? 40 : 10, d, start );
	if ( mine ) {
		VectorMA( start, MuzzleSide( era, weapon, LeftBarrel( cg.snap->serverTime - 50 ) ), right, start );
		VectorMA( start, -8, up, start );
	}
	VectorSubtract( to, start, d );
	len = VectorNormalize( d );
	if ( len < 16 ) {
		return;
	}
	time = MAX( len / ( QUAKE1( era ) ? 3 : 5 ), 50 );	// 3000 und 5000 Einheiten je Sekunde, aber mindestens drei Bilder lang
	f = NewFx( start, 1, time );
	VectorScale( d, len * 1000 / time, f->velocity );
	VectorCopy( d, f->axis[0] );
	VectorCopy( right, f->axis[1] );
	VectorCopy( up, f->axis[2] );
	if ( QUAKE1( era ) ) {
		f->model = Model( era, era == ERA_Q1 ? "s_spike" : "fire" );
	} else if ( bolt ) {	// der Bolzen der Armbrust
		f->model = Model( era, "chunk" );
	} else if ( spear ) {
		f->model = Model( era, "spear" );
	} else {
		f->chunk = qtrue;
	}
	if ( !mine && random() < cg_tracerChance.value ) {
		trap_S_StartSound( (float *)to, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.tracerSound );
	}
}

qboolean CG_EraBounce( int num ) {
	const entityState_t	*es = &cg_entities[num].currentState;
	int					era = CG_ViewEra(), weapon = es->weapon;

	if ( es->eventParm && BG_EraBomb( weapon, es->generic1 ) ) {	// ein Snark beißt, eine Mine klickt
		trap_S_StartSound( NULL, num, CHAN_AUTO, Snd( es->generic1 == ERA_HL ? "hl/snd/snarkbite" : es->generic1 == ERA_B2 ? "b2/snd/det" : es->generic1 == ERA_SIN ? "si/snd/detonate" : es->generic1 == ERA_DX ? "dx/snd/arm" : es->generic1 == ERA_BLOOD ? "bl/snd/det" : "tk/snd/bounce" ) );
		return qtrue;
	}
	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	trap_S_StartSound( NULL, num, CHAN_AUTO, Snd( era == ERA_EF ? weapon == WP_GRENADE_LAUNCHER ? "ef/snd/bounce" : "ef/snd/ballbounce" : era == ERA_ET ? "et/snd/bounce" : era == ERA_HEXEN ? weapon == WP_ERA_SIDEARM ? "h2/snd/icehit" : weapon == WP_ERA_EXTRA ? "h2/snd/bladehit" : "h2/snd/bounce" : era == ERA_BLOOD ? "bl/snd/bounce" : era == ERA_AVP ? "av/snd/bounce" : era == ERA_SIN ? "si/snd/bounce" : era == ERA_DX ? "dx/snd/bounce" : era == ERA_B2 ? "b2/snd/bounce" : era == ERA_HL ? "hl/snd/bounce" : era == ERA_DUKE ? "duke/snd/bounce" : era == ERA_TUROK ? "tk/snd/bounce" : UNREAL( era ) ? va( era == ERA_U1 && weapon != WP_ERA_SHOTGUN ? "%s/snd/bounce" : "%s/snd/bladehit", dirs[era] ) : era == ERA_Q2 ? "q2/snd/weapons_grenlb1b" : "q1/snd/weapons_bounce" ) );
	return qtrue;
}
