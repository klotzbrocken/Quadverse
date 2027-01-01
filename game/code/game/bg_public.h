/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
// bg_public.h -- definitions shared by both the server game and client game modules

// because games can change separately from the main system version, we need a
// second version that must match between game and cgame

#define	GAME_VERSION		BASEGAME "-1"

#define	DEFAULT_GRAVITY		800
#define	ARMOR_PROTECTION	0.66

#define	MAX_ITEMS			256

#define	RANK_TIED_FLAG		0x4000

#define DEFAULT_SHOTGUN_SPREAD	700
#define DEFAULT_SHOTGUN_COUNT	11

#define	ITEM_RADIUS			15		// item sizes are needed for client side pickup detection

#define	LIGHTNING_RANGE		768
#define	FLAME_RANGE			450		// flamethrower of Enemy Territory

#define	SCORE_NOT_PRESENT	-9999	// for the CS_SCORES[12] when only one player is present

#define	VOTE_TIME			30000	// 30 seconds before vote times out

#define PLAYER_WIDTH		15
#define	MINS_Z				-24
#define DEFAULT_HEIGHT		32
#define	DEFAULT_VIEWHEIGHT	26
#define CROUCH_HEIGHT		16
#define CROUCH_VIEWHEIGHT	12
#define DEAD_HEIGHT			-8
#define	DEAD_VIEWHEIGHT		-16
#define INVUL_RADIUS		42

//
// config strings are a general means of communicating variable length strings
// from the server to all connected clients.
//

// CS_SERVERINFO and CS_SYSTEMINFO are defined in q_shared.h
#define	CS_MUSIC				2
#define	CS_MESSAGE				3		// from the map worldspawn's message field
#define	CS_MOTD					4		// g_motd string for server message of the day
#define	CS_WARMUP				5		// server time when the match will be restarted
#define	CS_SCORES1				6
#define	CS_SCORES2				7
#define CS_VOTE_TIME			8
#define CS_VOTE_STRING			9
#define	CS_VOTE_YES				10
#define	CS_VOTE_NO				11

#define CS_TEAMVOTE_TIME		12
#define CS_TEAMVOTE_STRING		14
#define	CS_TEAMVOTE_YES			16
#define	CS_TEAMVOTE_NO			18

#define	CS_GAME_VERSION			20
#define	CS_LEVEL_START_TIME		21		// so the timer only shows the current level
#define	CS_INTERMISSION			22		// when 1, fraglimit/timelimit has been hit and intermission will start in a second or two
#define CS_FLAGSTATUS			23		// string indicating flag status in CTF
#define CS_SHADERSTATE			24
#define CS_BOTINFO				25

#define	CS_ERA					26		// Quadverse: Rundenstand, siehe g_era.c
#define	CS_ITEMS				27		// string of 0's and 1's that tell which items are present

#define	CS_MODELS				32
#define	CS_SOUNDS				(CS_MODELS+MAX_MODELS)
#define	CS_PLAYERS				(CS_SOUNDS+MAX_SOUNDS)
#define CS_LOCATIONS			(CS_PLAYERS+MAX_CLIENTS)
#define CS_PARTICLES			(CS_LOCATIONS+MAX_LOCATIONS) 

#define CS_MAX					(CS_PARTICLES+MAX_LOCATIONS)

#if (CS_MAX) > MAX_CONFIGSTRINGS
#error overflow: (CS_MAX) > MAX_CONFIGSTRINGS
#endif

typedef enum {
	GT_FFA,				// free for all
	GT_TOURNAMENT,		// one on one tournament
	GT_SINGLE_PLAYER,	// single player ffa

	//-- team games go after this --

	GT_TEAM,			// team deathmatch
	GT_CTF,				// capture the flag
	GT_1FCTF,
	GT_OBELISK,
	GT_HARVESTER,
	GT_MAX_GAME_TYPE
} gametype_t;

typedef enum { GENDER_MALE, GENDER_FEMALE, GENDER_NEUTER } gender_t;

/*
===================================================================================

PMOVE MODULE

The pmove code takes a player_state_t and a usercmd_t and generates a new player_state_t
and some other output data.  Used for local prediction on the client game and true
movement on the server game.
===================================================================================
*/

typedef enum {
	PM_NORMAL,		// can accelerate and turn
	PM_NOCLIP,		// noclip movement
	PM_SPECTATOR,	// still run into walls
	PM_DEAD,		// no acceleration or turning, but free falling
	PM_FREEZE,		// stuck in place with no control
	PM_INTERMISSION,	// no movement or status bar
	PM_SPINTERMISSION	// no movement or status bar
} pmtype_t;

typedef enum {
	WEAPON_READY, 
	WEAPON_RAISING,
	WEAPON_DROPPING,
	WEAPON_FIRING
} weaponstate_t;

// pmove->pm_flags
#define	PMF_DUCKED			1
#define	PMF_JUMP_HELD		2
#define	PMF_BACKWARDS_JUMP	8		// go into backwards land
#define	PMF_BACKWARDS_RUN	16		// coast down to backwards run
#define	PMF_TIME_LAND		32		// pm_time is time before rejump
#define	PMF_TIME_KNOCKBACK	64		// pm_time is an air-accelerate only time
#define	PMF_TIME_WATERJUMP	256		// pm_time is waterjump
#define	PMF_RESPAWNED		512		// clear after attack and jump buttons come up
#define	PMF_USE_ITEM_HELD	1024
#define PMF_GRAPPLE_PULL	2048	// pull towards grapple location
#define PMF_FOLLOW			4096	// spectate following another player
#define PMF_SCOREBOARD		8192	// spectate as a scoreboard
#define PMF_INVULEXPAND		16384	// invulnerability sphere set to full size

#define	PMF_ALL_TIMES	(PMF_TIME_WATERJUMP|PMF_TIME_LAND|PMF_TIME_KNOCKBACK)

#define	MAXTOUCH	32
// Quadverse: �ra eines Spielers oder Projektils, �bertragen in generic1
typedef enum {
	ERA_DOOM,
	ERA_Q1,
	ERA_Q2,
	ERA_Q3,
	ERA_UT,
	ERA_DUKE,
	ERA_U4,			// Unreal Tournament 2004
	ERA_TUROK,		// Turok 2: Seeds of Evil
	ERA_HEXEN,		// Hexen II
	ERA_ET,			// Wolfenstein: Enemy Territory
	ERA_EF,			// Star Trek: Elite Force II
	ERA_BLOOD,
	ERA_HL,			// Half-Life
	ERA_U1,			// Unreal
	ERA_B2,			// Blood II: The Chosen
	ERA_AVP,		// Aliens versus Predator
	ERA_SIN,
	ERA_DX,			// Deus Ex
	ERA_COUNT
} era_t;

// Der Marine aus Aliens versus Predator trägt andere Waffen als der Predator, sonst ist alles dieselbe Ära. Dieses Bit steht in generic1 neben der Ära:
// BG_Era() streicht es, BG_EraArms() nennt die Zeile seiner Waffen in allen Tabellen, die danach unterscheiden
#define MARINE			64
#define IS_MARINE( g )	( ( g ) == ( ERA_AVP | MARINE ) )
#define ARMS_COUNT		( ERA_COUNT + 1 )

#define UNREAL( era )	( ( era ) == ERA_UT || ( era ) == ERA_U4 || ( era ) == ERA_U1 )
#define MESH( era )		( UNREAL( era ) || ( era ) == ERA_TUROK || ( era ) == ERA_HEXEN || ( era ) == ERA_ET || ( era ) == ERA_EF || ( era ) == ERA_HL || ( era ) == ERA_B2 || ( era ) == ERA_AVP || ( era ) == ERA_SIN || ( era ) == ERA_DX )	// gleich aufgebaute Modelle und Dateinamen, siehe Importer.turok
#define BUILD( era )	( ( era ) == ERA_DUKE || ( era ) == ERA_BLOOD )	// Build-Engine: Figuren und Waffen sind Bilder
#define SNIPER( era )	( ( era ) == ERA_UT || ( era ) == ERA_ET || ( era ) == ERA_EF || ( era ) == ERA_BLOOD || ( era ) == ERA_HL || ( era ) == ERA_U1 || ( era ) == ERA_B2 || ( era ) == ERA_SIN || ( era ) == ERA_DX )	// die sechste Waffe schießt eine Kugel statt einer Schiene: schwächer, dafür öfter
#define FLAMES( era )	( ( era ) == ERA_ET || ( era ) == ERA_BLOOD || ( era ) == ERA_TUROK || ( era ) == ERA_B2 || ( era ) == ERA_AVP || ( era ) == ERA_DX )	// WP_LIGHTNING ist ein Flammenwerfer: kürzer
#define BLASTER( era )	( ( era ) == ERA_Q2 || ( era ) == ERA_U1 )		// die erste Waffe schießt, statt zuzuschlagen
#define QUAKE1( era )	( ( era ) == ERA_Q1 || ( era ) == ERA_HEXEN )	// Hexen II läuft mit der Engine von Quake 1

typedef enum {
	ROUND_IDLE,
	ROUND_COUNTDOWN,
	ROUND_FIGHT,
	ROUND_RESULT
} roundPhase_t;

typedef struct {
	float	speed, side;
	float	friction, accelerate;
	float	gravity, jump;
	float	step;
	int		viewheight;
	float	jumpCap;		// H�chsttempo beim Absprung, 0 = keins
} eraPhysics_t;

#define	ZONE_TIME	180000		// Multiverse: nach so vielen ms liegt jeder Ort in einer anderen Ära
int BG_ZoneBand( float at, int msec, int zones );
int BG_Era( int era );
int BG_EraArms( int era );		// ERA_COUNT für den Marine, sonst die Ära
qboolean BG_EraPorter( int era );
const eraPhysics_t *BG_EraPhysics( int era, int real );
int BG_EraFall( int era, float speed );		// Schaden beim Aufprall
int BG_EraFireTime( int weapon, int era, int ssg );
// Zweitfeuer: Abstand der Schüsse (0: wird nur gehalten, wie Schild und Zielfernrohr), Kosten, wie viele Schüsse sich laden lassen und wie lange einer dauert
#define	EF_LOOK		torsoAnim	// entityState_t: Geschoss aus Elite Force II, 1 Plasmakugel, 2 Kompressionsbolzen, 3 Tetryonkugel, 4 Gaskanister. COMBO_LOOK: Shock Combo
#define	COMBO_LOOK	7
#define	ERA_SHELL	255		// entityState_t.frame eines Geschosses: Flak-Schale oder Granate, kein Bio-Gel. Sonst zählt es geladenes Gel.
typedef struct { int time, cost, load, loadTime; } eraAlt_t;
const eraAlt_t *BG_EraAlt( int weapon, int era );
void BG_EraSwitchTime( int era, int real, int *drop, int *raise );
float BG_EraMissileSpeed( int weapon, int era, int real );
void BG_EraShotgunSpread( int weapon, int era, int real, float *r, float *u );
int BG_EraPellets( int weapon, int era );
int BG_EraGibHealth( int era );
// Gelegtes und Geworfenes, siehe g_bomb.c: Annäherung, Fernzünder, Stolperdraht, Snark. entityState_t.frame: 0 fliegt, 1 liegt, 2 scharf
typedef enum { BOMB_NONE, BOMB_PROX, BOMB_REMOTE, BOMB_WIRE, BOMB_SNARK } bomb_t;
#define	LAM_FUSE	1500	// Deus Ex: fuseLength im Mehrspieler
#define	BOMB_REACH	72		// so nah muss die Wand für einen Stolperdraht sein
#define	DETONATE	100		// Parameter von EV_FIRE_WEAPON: der Fernzünder
bomb_t BG_EraBomb( int weapon, int era );
#define SCOPED( weapon, era )	( ( weapon ) == WP_RAILGUN ? UNREAL( era ) || ( SNIPER( era ) && ( era ) != ERA_BLOOD ) : \
	( ( weapon ) == WP_ERA_SHOTGUN && ( era ) == ERA_U4 ) || ( ( weapon ) == WP_ERA_EXTRA && ( era ) == ERA_HL ) || ( ( weapon ) == WP_PLASMAGUN && ( era ) == ERA_ET ) )	// Zweitfeuer ist ein Zielfernrohr
#define WINDUP( weapon, era )	( bg_arsenal == ORIGINAL && ( ( ( weapon ) == WP_BFG && ( ( era ) == ERA_DOOM || ( era ) == ERA_ET ) ) || ( ( weapon ) == WP_ROCKET_LAUNCHER && ( era ) == ERA_ET ) ) )	// BFG, Mörser, Panzerfaust: der Schuss fällt erst nach dem Aufladen, siehe G_Windup
extern int bg_weaponStay;	// g_weaponStay: weapons on the map stay for the others, each player takes one once per life. Off in the full arsenal, where they are only ammo
extern int bg_arsenal;		// g_arsenal, set by game and cgame: 0 five fair weapons, 1 every weapon from the start, 2 "Original", see eraOrig_t
#define ORIGINAL	2
extern int bg_pureDoom;	// CS_ERA, set by both: original weapons, a Doom map, everyone is Doom. Then things count as in Doom, see Era_DoomItems. 2 with g_doomStrict: no jump, no look up or down either
#define DOOM_PACK( type, tag )	( bg_pureDoom && ( type ) == IT_AMMO && ( tag ) == WP_LIGHTNING )	// der Rucksack
extern int bg_instagib;	// g_rocketArena 2, set by both as well: everyone has only the Slipstream, and it kills
extern int bg_eraHealth;	// g_eraHealth, set by both as well: health and armour as in each game, independent of the weapons
/*
Regel „Original“: Jeder startet wie in seinem Spiel und findet den Rest auf der Map, Schaden und Takt sind die des Originals.
Werte aus Quelltext, Skripten und Programmen der Spiele, Längen im Maßstab der Maps (Duke / 16, UT mal 0,8, UT2004 mal 0,72, Turok 2 mal 0,52).
*/
typedef struct {
	short	min, max, step;			// Schaden eines Treffers, gewürfelt in Schritten. 0: Quake 3 behält seine Werte
	short	pellets;				// Kugeln einer Schrotflinte
	short	splash, radius;
	short	time, clip, pause;		// Abstand der Schüsse, nach je „clip“ Schüssen kommt eine Pause dazu
	short	give, box, limit;		// Munition: mit der Waffe, in einer Packung, höchstens
	short	start;					// so viel Munition hat man damit beim Start, -1: Waffe ohne Munition, 0: wird gefunden
} eraOrig_t;
const eraOrig_t *BG_EraOrig( int weapon, int era );		// NULL, wenn die Regel nicht gilt
int BG_EraStart( int era );								// Waffen, mit denen man startet
int BG_EraItemGun( int type, int tag, int era, int owned );
extern int bg_mapEra, bg_mapGuns;	// CS_ERA, set by both. Era der Map (-1: unbekannt) und die Waffen, die dort selbst liegen, siehe Era_MapItems
// Dasselbe für ein bestimmtes Fundstück: In der Ära der Map gilt mit Originalwaffen, was dort im Original lag. Der Import schreibt es in "gun", hier steht es in time2
int BG_ItemGun( const entityState_t *es, int era, int owned );
int BG_ItemWeapon( const entityState_t *es, int era );	// wie BG_EraItemWeapon
int BG_ItemPools( const entityState_t *es, int era );	// wie BG_EraAmmoPools
int BG_EraPause( int weapon, int era, int ammo );
// Rüstung und Heilung bei der Regel „Health and armour: Original“. entityState_t.generic1 eines Gegenstands nennt das Teil, 0: aus seiner Menge
typedef enum { TIER_NONE, TIER_SHARD, TIER_LIGHT, TIER_COMBAT, TIER_BODY, TIER_BELT, TIER_COUNT } armorTier_t;
qboolean BG_EraItems( int era );						// qfalse: Es gelten die Regeln von Quake 3
int BG_EraPickArmor( const playerState_t *ps, int item, int tier, int *kind );	// Rüstung danach, -1: bleibt liegen
int BG_EraAbsorb( playerState_t *ps, int damage, qboolean energy, int roll );	// was die Rüstung abfängt, roll: Zufallszahl
int BG_EraHeal( const playerState_t *ps, int item, int count );				// Leben danach
int BG_EraAmount( int era, int item );					// was der Gegenstand in dieser Ära gibt
qboolean BG_EraFades( int era );						// Leben über 100 schwindet
extern const char *const eraName[ERA_COUNT];
extern const byte bg_eraWeakest[ERA_COUNT];
int BG_EraWeapons( int era );
int BG_EraPool( int weapon, int era, int *cost );
int BG_EraPool2( int weapon, int era );
int BG_EraShots( const playerState_t *ps, int weapon );
int BG_EraItemWeapon( int weapon, int era );
int BG_EraMaxAmmo( int pool, int era );
int BG_EraLimit( const playerState_t *ps, int pool );	// dasselbe mit Dooms Rucksack
int BG_EraAmmoPools( int tag, int era );	// Vorräte, die eine Munitionspackung füllt, ein Bit je Vorrat
qboolean BG_EraSilent( int event, int era );	// dieses Geräusch gibt es in der Ära nicht
float BG_EraScatter( int era, int *seed );	// -1 bis 1, für eine Schrotkugel
void BG_ShotgunAxis( const vec3_t forward, vec3_t right, vec3_t up );
void BG_DoomMove( vec3_t velocity, const vec3_t target, float k, float dt );
void BG_UnrealMove( vec3_t velocity, const vec3_t dir, float maxSpeed, float accel, float friction, float dt );
void BG_TurokMove( vec3_t velocity, const vec3_t forward, const vec3_t right, float fmove, float smove, float scale, qboolean air, float dt );

typedef struct {
	// state (in / out)
	playerState_t	*ps;

	// command (in)
	usercmd_t	cmd;
	int			tracemask;			// collide against these types of surfaces
	int			debugLevel;			// if set, diagnostic output will be printed
	qboolean	noFootsteps;		// if the game is setup for no footsteps by the server
	qboolean	gauntletHit;		// true if a gauntlet attack would actually hit something

	int			framecount;

	// results (out)
	int			numtouch;
	int			touchents[MAXTOUCH];

	vec3_t		mins, maxs;			// bounding box size

	int			watertype;
	int			waterlevel;

	float		xyspeed;

	// for fixed msec Pmove
	int			pmove_fixed;
	int			pmove_msec;

	int			eraReal;			// g_eraPhysics
	int			eraSSG;				// g_doomSSG
	int			eraStep;			// g_eraStep, highest step of the map

	// callbacks to test the world
	// these will be different functions during game and cgame
	void		(*trace)( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentMask );
	int			(*pointcontents)( const vec3_t point, int passEntityNum );
} pmove_t;

// if a full pmove isn't done on the client, you can just update the angles
void PM_UpdateViewAngles( playerState_t *ps, const usercmd_t *cmd );
void Pmove (pmove_t *pmove);

//===================================================================================


// player_state->stats[] indexes
// NOTE: may not have more than 16
typedef enum {
	STAT_HEALTH,
	STAT_HOLDABLE_ITEM,
#ifdef MISSIONPACK
	STAT_PERSISTANT_POWERUP,
#endif
	STAT_WEAPONS,					// 16 bit fields
	STAT_ARMOR,				
	STAT_DEAD_YAW,					// look this direction when dead (FIXME: get rid of?)
	STAT_CLIENTS_READY,				// bit mask of clients wishing to exit the intermission (FIXME: configstring?)
	STAT_LOAD,						// rockets, grenades or gel loaded with secondary fire
	STAT_MAX_HEALTH,				// health / armor limit, changeable by handicap
	STAT_TOOL,						// Capture the Flag: Haken oder Scheibe ist unterwegs
	STAT_ARMOR_KIND,				// rule "Original": armour pieces worn, 1 << armorTier_t
	STAT_PACK,						// Dooms Rucksack: doppelt so viel Munition
	STAT_SPIN,						// Quake 2, Original: die Chaingun läuft an, siehe PM_Chaingun
	STAT_BOMB						// Ladungen mit Fernzünder, die draußen liegen: Dann zündet das erste Feuer
} statIndex_t;


// player_state->persistant[] indexes
// these fields are the only part of player_state that isn't
// cleared on respawn
// NOTE: may not have more than 16
typedef enum {
	PERS_SCORE,						// !!! MUST NOT CHANGE, SERVER AND GAME BOTH REFERENCE !!!
	PERS_HITS,						// total points damage inflicted so damage beeps can sound on change
	PERS_RANK,						// player rank or team rank
	PERS_TEAM,						// player team
	PERS_SPAWN_COUNT,				// incremented every respawn
	PERS_PLAYEREVENTS,				// 16 bits that can be flipped for events
	PERS_ATTACKER,					// clientnum of last damage inflicter
	PERS_ATTACKEE_ARMOR,			// health/armor of last person we attacked
	PERS_KILLED,					// count of the number of times you died
	// player awards tracking
	PERS_IMPRESSIVE_COUNT,			// two railgun hits in a row
	PERS_EXCELLENT_COUNT,			// two successive kills in a short amount of time
	PERS_DEFEND_COUNT,				// defend awards
	PERS_ASSIST_COUNT,				// assist awards
	PERS_GAUNTLET_FRAG_COUNT,		// kills with the guantlet
	PERS_CAPTURES					// captures
} persEnum_t;


// entityState_t->eFlags
#define	EF_DEAD				0x00000001		// don't draw a foe marker over players with EF_DEAD
#ifdef MISSIONPACK
#define EF_TICKING			0x00000002		// used to make players play the prox mine ticking sound
#endif
#define	EF_TELEPORT_BIT		0x00000004		// toggled every time the origin abruptly changes
#define	EF_AWARD_EXCELLENT	0x00000008		// draw an excellent sprite
#define EF_PLAYER_EVENT		0x00000010
#define	EF_BOUNCE			0x00000010		// for missiles
#define	EF_BOUNCE_HALF		0x00000020		// for missiles
#define	EF_ALTFIRE			EF_BOUNCE_HALF	// for players: holds secondary fire (beam, shield)
#define	EF_AWARD_GAUNTLET	0x00000040		// draw a gauntlet sprite
#define	EF_NODRAW			0x00000080		// may have an event, but no model (unspawned items)
#define	EF_FIRING			0x00000100		// for lightning gun
#define	EF_KAMIKAZE			0x00000200
#define	EF_MOVER_STOP		0x00000400		// will push otherwise
#define EF_AWARD_CAP		0x00000800		// draw the capture sprite
#define	EF_TALK				0x00001000		// draw a talk balloon
#define	EF_CONNECTION		0x00002000		// draw a connection trouble sprite
#define	EF_VOTED			0x00004000		// already cast a vote
#define	EF_AWARD_IMPRESSIVE	0x00008000		// draw an impressive sprite
#define	EF_AWARD_DEFEND		0x00010000		// draw a defend sprite
#define	EF_AWARD_ASSIST		0x00020000		// draw a assist sprite
#define EF_AWARD_DENIED		0x00040000		// denied
#define EF_TEAMVOTED		0x00080000		// already cast a team vote

// NOTE: may not have more than 16
typedef enum {
	PW_NONE,

	PW_QUAD,
	PW_BATTLESUIT,
	PW_HASTE,
	PW_INVIS,
	PW_REGEN,
	PW_FLIGHT,

	PW_REDFLAG,
	PW_BLUEFLAG,
	PW_NEUTRALFLAG,

	PW_SCOUT,
	PW_GUARD,
	PW_DOUBLER,
	PW_AMMOREGEN,
	PW_INVULNERABILITY,

	PW_NUM_POWERUPS

} powerup_t;

// Exile: drei Uhren auf Plätzen, die nur Team Arena braucht. So kennt sie auch der Client, und die anderen sehen, dass sie laufen.
#define	SLIP_GUN		WP_GRAPPLING_HOOK	// The Slipstream, der Haken kommt in Quadverse nicht vor
#define	PW_SLIP			PW_SCOUT			// so lange lädt sie nach
#define	PW_EXILE		PW_GUARD			// so lange ist man verbannt
#define	PW_SHELTER		PW_DOUBLER			// so lange kann einen niemand wieder verbannen
#define	SLIP_RELOAD		( bg_instagib ? 1500 : 5000 )	// Instagib nimmt denselben Platz mit eigenen Modellen (i_... in tools/slipstream.py)
#define	PW_SHRUNK		PW_AMMOREGEN		// Duke: so lange ist man geschrumpft
#define	SHRINK_TIME		10000

typedef enum {
	HI_NONE,

	HI_TELEPORTER,
	HI_MEDKIT,
	HI_KAMIKAZE,
	HI_PORTAL,
	HI_INVULNERABILITY,

	HI_NUM_HOLDABLE
} holdable_t;


typedef enum {
	WP_NONE,

	WP_GAUNTLET,
	WP_MACHINEGUN,
	WP_SHOTGUN,
	WP_GRENADE_LAUNCHER,
	WP_ROCKET_LAUNCHER,
	WP_LIGHTNING,
	WP_RAILGUN,
	WP_PLASMAGUN,
	WP_BFG,
	WP_GRAPPLING_HOOK,
#ifdef MISSIONPACK
	WP_NAILGUN,
	WP_PROX_LAUNCHER,
	WP_CHAINGUN,
#endif

	// Quadverse: weapons without a counterpart in Quake 3, only with g_arsenal
	WP_ERA_SHOTGUN,			// single shotgun of Doom, Quake 1 and Quake 2, UT ripper, Hexen II crossbow, Enemy Territory rifle grenade
	WP_ERA_SIDEARM,			// Doom pistol, Quake 2 chaingun, UT enforcer, Turok 2 plasma rifle, Hexen II ice mace, Enemy Territory pistol
	WP_ERA_EXTRA,			// Doom chainsaw, Quake 2 hand grenades, UT shock rifle, Hexen II axe, Enemy Territory MG 42

	WP_ERA_FOUR,			// Schrumpfer, Bolzensäge und was sonst noch fehlte: siehe BG_EraWeapons
	WP_ERA_FIVE,			// der 16. Platz, mehr passen nicht in STAT_WEAPONS und ps.ammo

	WP_NUM_WEAPONS
} weapon_t;


// reward sounds (stored in ps->persistant[PERS_PLAYEREVENTS])
#define	PLAYEREVENT_DENIEDREWARD		0x0001
#define	PLAYEREVENT_GAUNTLETREWARD		0x0002
#define PLAYEREVENT_HOLYSHIT			0x0004

// entityState_t->event values
// entity events are for effects that take place relative
// to an existing entities origin.  Very network efficient.

// two bits at the top of the entityState->event field
// will be incremented with each change in the event so
// that an identical event started twice in a row can
// be distinguished.  And off the value with ~EV_EVENT_BITS
// to retrieve the actual event number
#define	EV_EVENT_BIT1		0x00000100
#define	EV_EVENT_BIT2		0x00000200
#define	EV_EVENT_BITS		(EV_EVENT_BIT1|EV_EVENT_BIT2)

#define	EVENT_VALID_MSEC	300

typedef enum {
	EV_NONE,

	EV_FOOTSTEP,
	EV_FOOTSTEP_METAL,
	EV_FOOTSPLASH,
	EV_FOOTWADE,
	EV_SWIM,

	EV_STEP_4,
	EV_STEP_8,
	EV_STEP_12,
	EV_STEP_16,

	EV_FALL_SHORT,
	EV_FALL_MEDIUM,
	EV_FALL_FAR,

	EV_JUMP_PAD,			// boing sound at origin, jump sound on player

	EV_JUMP,
	EV_WATER_TOUCH,	// foot touches
	EV_WATER_LEAVE,	// foot leaves
	EV_WATER_UNDER,	// head touches
	EV_WATER_CLEAR,	// head leaves

	EV_ITEM_PICKUP,			// normal item pickups are predictable
	EV_GLOBAL_ITEM_PICKUP,	// powerup / team sounds are broadcast to everyone

	EV_NOAMMO,
	EV_CHANGE_WEAPON,
	EV_FIRE_WEAPON,

	EV_USE_ITEM0,
	EV_USE_ITEM1,
	EV_USE_ITEM2,
	EV_USE_ITEM3,
	EV_USE_ITEM4,
	EV_USE_ITEM5,
	EV_USE_ITEM6,
	EV_USE_ITEM7,
	EV_USE_ITEM8,
	EV_USE_ITEM9,
	EV_USE_ITEM10,
	EV_USE_ITEM11,
	EV_USE_ITEM12,
	EV_USE_ITEM13,
	EV_USE_ITEM14,
	EV_USE_ITEM15,

	EV_ITEM_RESPAWN,
	EV_ITEM_POP,
	EV_PLAYER_TELEPORT_IN,
	EV_PLAYER_TELEPORT_OUT,

	EV_GRENADE_BOUNCE,		// eventParm will be the soundindex

	EV_GENERAL_SOUND,
	EV_GLOBAL_SOUND,		// no attenuation
	EV_GLOBAL_TEAM_SOUND,

	EV_BULLET_HIT_FLESH,
	EV_BULLET_HIT_WALL,

	EV_MISSILE_HIT,
	EV_MISSILE_MISS,
	EV_MISSILE_MISS_METAL,
	EV_RAILTRAIL,
	EV_SHOTGUN,
	EV_BULLET,				// otherEntity is the shooter

	EV_PAIN,
	EV_DEATH1,
	EV_DEATH2,
	EV_DEATH3,
	EV_OBITUARY,

	EV_POWERUP_QUAD,
	EV_POWERUP_BATTLESUIT,
	EV_POWERUP_REGEN,

	EV_GIB_PLAYER,			// gib a previously living player
	EV_SCOREPLUM,			// score plum

//#ifdef MISSIONPACK
	EV_PROXIMITY_MINE_STICK,
	EV_PROXIMITY_MINE_TRIGGER,
	EV_KAMIKAZE,			// kamikaze explodes
	EV_OBELISKEXPLODE,		// obelisk explodes
	EV_OBELISKPAIN,			// obelisk is in pain
	EV_INVUL_IMPACT,		// invulnerability sphere impact
	EV_JUICED,				// invulnerability juiced effect
	EV_LIGHTNINGBOLT,		// lightning bolt bounced of invulnerability sphere
//#endif

	EV_DEBUG_LINE,
	EV_STOPLOOPINGSOUND,
	EV_TAUNT,
	EV_TAUNT_YES,
	EV_TAUNT_NO,
	EV_TAUNT_FOLLOWME,
	EV_TAUNT_GETFLAG,
	EV_TAUNT_GUARDBASE,
	EV_TAUNT_PATROL,

	EV_ERA_LOAD,			// one more shot loaded with secondary fire
	EV_TOOL					// Haken und Translocator, eventParm: TOOL_...

} entity_event_t;


enum { TOOL_SHOOT, TOOL_GRAB, TOOL_LETGO, TOOL_THROW, TOOL_RECALL, TOOL_FAIL };

typedef enum {
	GTS_RED_CAPTURE,
	GTS_BLUE_CAPTURE,
	GTS_RED_RETURN,
	GTS_BLUE_RETURN,
	GTS_RED_TAKEN,
	GTS_BLUE_TAKEN,
	GTS_REDOBELISK_ATTACKED,
	GTS_BLUEOBELISK_ATTACKED,
	GTS_REDTEAM_SCORED,
	GTS_BLUETEAM_SCORED,
	GTS_REDTEAM_TOOK_LEAD,
	GTS_BLUETEAM_TOOK_LEAD,
	GTS_TEAMS_ARE_TIED,
	GTS_KAMIKAZE
} global_team_sound_t;

// animations
typedef enum {
	BOTH_DEATH1,
	BOTH_DEAD1,
	BOTH_DEATH2,
	BOTH_DEAD2,
	BOTH_DEATH3,
	BOTH_DEAD3,

	TORSO_GESTURE,

	TORSO_ATTACK,
	TORSO_ATTACK2,

	TORSO_DROP,
	TORSO_RAISE,

	TORSO_STAND,
	TORSO_STAND2,

	LEGS_WALKCR,
	LEGS_WALK,
	LEGS_RUN,
	LEGS_BACK,
	LEGS_SWIM,

	LEGS_JUMP,
	LEGS_LAND,

	LEGS_JUMPB,
	LEGS_LANDB,

	LEGS_IDLE,
	LEGS_IDLECR,

	LEGS_TURN,

	TORSO_GETFLAG,
	TORSO_GUARDBASE,
	TORSO_PATROL,
	TORSO_FOLLOWME,
	TORSO_AFFIRMATIVE,
	TORSO_NEGATIVE,

	MAX_ANIMATIONS,

	LEGS_BACKCR,
	LEGS_BACKWALK,
	FLAG_RUN,
	FLAG_STAND,
	FLAG_STAND2RUN,

	MAX_TOTALANIMATIONS
} animNumber_t;


typedef struct animation_s {
	int		firstFrame;
	int		numFrames;
	int		loopFrames;			// 0 to numFrames
	int		frameLerp;			// msec between frames
	int		initialLerp;		// msec to get to first frame
	int		reversed;			// true if animation is reversed
	int		flipflop;			// true if animation should flipflop back to base
} animation_t;


// flip the togglebit every time an animation
// changes so a restart of the same anim can be detected
#define	ANIM_TOGGLEBIT		128


typedef enum {
	TEAM_FREE,
	TEAM_RED,
	TEAM_BLUE,
	TEAM_SPECTATOR,

	TEAM_NUM_TEAMS
} team_t;

// Time between location updates
#define TEAM_LOCATION_UPDATE_TIME		1000

// How many players on the overlay
#define TEAM_MAXOVERLAY		32

//team task
typedef enum {
	TEAMTASK_NONE,
	TEAMTASK_OFFENSE, 
	TEAMTASK_DEFENSE,
	TEAMTASK_PATROL,
	TEAMTASK_FOLLOW,
	TEAMTASK_RETRIEVE,
	TEAMTASK_ESCORT,
	TEAMTASK_CAMP
} teamtask_t;

// means of death
typedef enum {
	MOD_UNKNOWN,
	MOD_SHOTGUN,
	MOD_GAUNTLET,
	MOD_MACHINEGUN,
	MOD_GRENADE,
	MOD_GRENADE_SPLASH,
	MOD_ROCKET,
	MOD_ROCKET_SPLASH,
	MOD_PLASMA,
	MOD_PLASMA_SPLASH,
	MOD_RAILGUN,
	MOD_LIGHTNING,
	MOD_BFG,
	MOD_BFG_SPLASH,
	MOD_WATER,
	MOD_SLIME,
	MOD_LAVA,
	MOD_CRUSH,
	MOD_TELEFRAG,
	MOD_FALLING,
	MOD_SUICIDE,
	MOD_TARGET_LASER,
	MOD_TRIGGER_HURT,
#ifdef MISSIONPACK
	MOD_NAIL,
	MOD_CHAINGUN,
	MOD_PROXIMITY_MINE,
	MOD_KAMIKAZE,
	MOD_JUICED,
#endif
	MOD_GRAPPLE
} meansOfDeath_t;


//---------------------------------------------------------

// gitem_t->type
typedef enum {
	IT_BAD,
	IT_WEAPON,				// EFX: rotate + upscale + minlight
	IT_AMMO,				// EFX: rotate
	IT_ARMOR,				// EFX: rotate + minlight
	IT_HEALTH,				// EFX: static external sphere + rotating internal
	IT_POWERUP,				// instant on, timer based
							// EFX: rotate + external ring that rotates
	IT_HOLDABLE,			// single use, holdable item
							// EFX: rotate + bob
	IT_PERSISTANT_POWERUP,
	IT_TEAM
} itemType_t;

#define MAX_ITEM_MODELS 4

typedef struct gitem_s {
	char		*classname;	// spawning name
	char		*pickup_sound;
	char		*world_model[MAX_ITEM_MODELS];

	char		*icon;
	char		*pickup_name;	// for printing on pickup

	int			quantity;		// for ammo how much, or duration of powerup
	itemType_t  giType;			// IT_* flags

	int			giTag;

	char		*precaches;		// string of all models and images this item will use
	char		*sounds;		// string of all sounds this item will use
} gitem_t;

// included in both the game dll and the client
extern	gitem_t	bg_itemlist[];
extern	int		bg_numItems;

gitem_t	*BG_FindItem( const char *pickupName );
gitem_t	*BG_FindItemForWeapon( weapon_t weapon );
gitem_t	*BG_FindItemForPowerup( powerup_t pw );
gitem_t	*BG_FindItemForHoldable( holdable_t pw );
#define	ITEM_INDEX(x) ((x)-bg_itemlist)

qboolean	BG_CanItemBeGrabbed( int gametype, const entityState_t *ent, const playerState_t *ps );


// g_dmflags->integer flags
#define	DF_NO_FALLING			8
#define DF_FIXED_FOV			16
#define	DF_NO_FOOTSTEPS			32

// content masks
#define	MASK_ALL				(-1)
#define	MASK_SOLID				(CONTENTS_SOLID)
#define	MASK_PLAYERSOLID		(CONTENTS_SOLID|CONTENTS_PLAYERCLIP|CONTENTS_BODY)
#define	MASK_DEADSOLID			(CONTENTS_SOLID|CONTENTS_PLAYERCLIP)
#define	MASK_WATER				(CONTENTS_WATER|CONTENTS_LAVA|CONTENTS_SLIME)
#define	MASK_OPAQUE				(CONTENTS_SOLID|CONTENTS_SLIME|CONTENTS_LAVA)
#define	MASK_SHOT				(CONTENTS_SOLID|CONTENTS_BODY|CONTENTS_CORPSE)


//
// entityState_t->eType
//
typedef enum {
	ET_GENERAL,
	ET_PLAYER,
	ET_ITEM,
	ET_MISSILE,
	ET_MOVER,
	ET_BEAM,
	ET_PORTAL,
	ET_SPEAKER,
	ET_PUSH_TRIGGER,
	ET_TELEPORT_TRIGGER,
	ET_INVISIBLE,
	ET_GRAPPLE,				// grapple hooked on wall
	ET_TEAM,

	ET_EVENTS				// any of the EV_* events can be added freestanding
							// by setting eType to ET_EVENTS + eventNum
							// this avoids having to set eFlags and eventNum
} entityType_t;



void	BG_EvaluateTrajectory( const trajectory_t *tr, int atTime, vec3_t result );
void	BG_EvaluateTrajectoryDelta( const trajectory_t *tr, int atTime, vec3_t result );

void	BG_AddPredictableEventToPlayerstate( int newEvent, int eventParm, playerState_t *ps );

void	BG_TouchJumpPad( playerState_t *ps, entityState_t *jumppad );

void	BG_PlayerStateToEntityState( playerState_t *ps, entityState_t *s, qboolean snap );
void	BG_PlayerStateToEntityStateExtraPolate( playerState_t *ps, entityState_t *s, int time, qboolean snap );

qboolean	BG_PlayerTouchesItem( playerState_t *ps, entityState_t *item, int atTime );


#define ARENAS_PER_TIER		4
#define MAX_ARENAS			1024
#define	MAX_ARENAS_TEXT		8192

#define MAX_BOTS			1024
#define MAX_BOTS_TEXT		8192


// Kamikaze

// 1st shockwave times
#define KAMI_SHOCKWAVE_STARTTIME		0
#define KAMI_SHOCKWAVEFADE_STARTTIME	1500
#define KAMI_SHOCKWAVE_ENDTIME			2000
// explosion/implosion times
#define KAMI_EXPLODE_STARTTIME			250
#define KAMI_IMPLODE_STARTTIME			2000
#define KAMI_IMPLODE_ENDTIME			2250
// 2nd shockwave times
#define KAMI_SHOCKWAVE2_STARTTIME		2000
#define KAMI_SHOCKWAVE2FADE_STARTTIME	2500
#define KAMI_SHOCKWAVE2_ENDTIME			3000
// radius of the models without scaling
#define KAMI_SHOCKWAVEMODEL_RADIUS		88
#define KAMI_BOOMSPHEREMODEL_RADIUS		72
// maximum radius of the models during the effect
#define KAMI_SHOCKWAVE_MAXRADIUS		1320
#define KAMI_BOOMSPHERE_MAXRADIUS		720
#define KAMI_SHOCKWAVE2_MAXRADIUS		704

