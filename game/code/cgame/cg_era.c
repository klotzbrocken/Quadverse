// Quadverse: alles, was der Client je Ära anders zeichnet oder abspielt.
// Quake 3 läuft über den Originalcode, hier stehen nur Doom, Quake 1 und Quake 2.
#include "cg_local.h"

#define TIC				(1000 / 35.0f)
#define MAX_GENPICS		512
#define MAX_FX			128
#define MAX_DOTS		1500
#define SLOTS			5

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
	int			baseFrame;
	qboolean	bounce, fade;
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
} entAnim_t;

static genPic_t		pics[MAX_GENPICS];
static int			numPics;
static fx_t			fx[MAX_FX];
static dot_t		dots[MAX_DOTS];
static int			nextFx, nextDot;
static entAnim_t	anims[MAX_GENTITIES];
static int			worldEra, lastEra, reloadStep;
static int			countEra[ERA_COUNT], fightEnd, roundNum, roundMax, roundWinner;
static roundPhase_t	phase;
static char			eraDigits[MAX_CLIENTS + 1];
static vmCvar_t		r_eraLook;
static qhandle_t	dotShader;

static const char *eraName[ERA_COUNT] = { "DOOM", "QUAKE", "QUAKE II", "QUAKE III" };
static const vec4_t eraColor[ERA_COUNT] = {	// wie im Starter
	{ 0.80f, 0.24f, 0.18f, 1 }, { 0.62f, 0.44f, 0.16f, 1 }, { 0.26f, 0.56f, 0.20f, 1 }, { 0.20f, 0.44f, 0.78f, 1 } };

int CG_ViewEra( void ) {
	return cg.snap ? BG_Era( cg.snap->ps.generic1 ) : ERA_Q3;
}

static int EntEra( int num ) {
	if ( cg.snap && num == cg.snap->ps.clientNum ) {
		return CG_ViewEra();
	}
	return num >= 0 && num < MAX_GENTITIES ? BG_Era( cg_entities[num].currentState.generic1 ) : ERA_Q3;
}

static int Slot( int weapon ) {
	switch ( weapon ) {
	case WP_GAUNTLET:			return 0;
	case WP_MACHINEGUN:			return 1;
	case WP_SHOTGUN:			return 2;
	case WP_PLASMAGUN:			return 3;
	case WP_ROCKET_LAUNCHER:	return 4;
	}
	return 1;
}

static sfxHandle_t Snd( const char *name ) {
	return trap_S_RegisterSound( va( "gen/%s.wav", name ), qfalse );
}

static qhandle_t Model( int era, const char *name ) {
	return trap_R_RegisterModel( va( "gen/q%i/%s.md3", era, name ) );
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
	"q1/snd/player_udeath q1/snd/player_land2 q1/snd/misc_r_tele1 "
	"q2/snd/weapons_rocklf1a q2/snd/weapons_sshotf1b q2/snd/weapons_machgf1b q2/snd/weapons_hyprbf1a q2/snd/weapons_blastf1a q2/snd/weapons_rocklx1a "
	"q2/snd/weapons_lashit q2/snd/world_ric1 q2/snd/misc_w_pkup q2/snd/misc_ar1_pkup q2/snd/misc_am_pkup q2/snd/items_s_health q2/snd/items_n_health "
	"q2/snd/items_l_health q2/snd/items_m_health q2/snd/items_damage q2/snd/misc_tele1 q2/snd/misc_udeath q2/snd/player_male_death1 q2/snd/player_male_death2 "
	"q2/snd/player_male_death3 q2/snd/player_male_death4 q2/snd/player_male_fall2 q2/snd/player_male_jump1 q2/snd/player_male_pain25_1 "
	"q2/snd/player_male_pain50_1 q2/snd/player_male_pain75_1 q2/snd/player_male_pain100_1 null";

static const char *allModels[2] = {
	"player armor quaddama missile s_spike gib1 gib2 gib3 h_player v_axe v_nail v_shot2 v_nail2 v_rock2 g_nail g_shot g_nail2 g_rock2 "
	"b_bh10 b_bh25 b_bh100 b_nail0 b_nail1 b_rock1 b_shell1",
	"player body bullets cells chest combat explode large laser medium mega quaddama r_explode rocket rockets shard shells sm_meat stimpack "
	"v_blast v_machn v_shotg2 v_hyperb v_rocket g_machn g_shotg2 g_hyperb g_rocket w_blaster w_machinegun w_sshotgun w_hyperblaster w_rlauncher"
};

static char *ReadText( const char *path ) {
	static char	buffer[65536];
	fileHandle_t f;
	int			len = trap_FS_FOpenFile( path, &f, FS_READ );

	if ( len <= 0 || len >= sizeof( buffer ) ) {
		CG_Error( "%s is missing. Please check the game data in the launcher.", path );
	}
	trap_FS_Read( buffer, len, f );
	buffer[len] = 0;
	trap_FS_FCloseFile( f );
	return buffer;
}

// Tauscht alle Wandtexturen. "-" in der Liste heißt: Diese Ära sieht das Original der Map.
static void SetWorld( int era ) {
	char	map[MAX_QPATH], name[MAX_QPATH], to[ERA_COUNT][MAX_QPATH], *p;
	int		i;

	COM_StripExtension( cgs.mapname, map, sizeof( map ) );	// maps/q3dm1.bsp
	p = ReadText( va( "gen/%s.txt", COM_SkipPath( map ) ) );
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

void CG_EraInit( void ) {
	char	*p, *s;
	int		i;

	memset( fx, 0, sizeof( fx ) );
	memset( dots, 0, sizeof( dots ) );
	memset( anims, 0, sizeof( anims ) );
	numPics = nextFx = nextDot = reloadStep = 0;
	lastEra = -1;
	trap_Cvar_Register( &r_eraLook, "r_eraLook", "0", 0 );

	p = ReadText( "gen/pics.txt" );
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
	for ( i = 0 ; i < 2 ; i++ ) {
		p = (char *)allModels[i];
		while ( *( s = COM_Parse( &p ) ) ) {
			Model( i + 1, s );
		}
	}
	p = (char *)allSounds;
	while ( *( s = COM_Parse( &p ) ) ) {
		Snd( s );
	}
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

static void SpriteFx( const char *seq, const vec3_t origin, float tics, float rise ) {
	fx_t	*f = NewFx( origin, strlen( seq ) - 4, tics * TIC );
	f->sprite = seq;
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

void CG_EraAddEffects( void ) {
	int			i;
	float		t, age, px, size;
	qboolean	q2 = CG_ViewEra() == ERA_Q2;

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
			}
			f->velocity[2] -= 800 * dt;
			VectorCopy( f->origin, at );
		} else {
			VectorMA( f->origin, ( cg.time - f->start ) * 0.001f, f->velocity, at );
		}
		if ( f->light && frame < f->frames ) {
			trap_R_AddLightToScene( at, f->light * ( 1 - (float)frame / f->frames ), f->color[0], f->color[1], f->color[2] );
		}
		if ( f->sprite && !strncmp( f->sprite, "EXPLOD", 6 ) ) {
			const genPic_t	*g = Pic( va( "q1/EXPLOD%i", frame ) );
			byte			white[4] = { 255, 255, 255, 255 };
			vec3_t			right;
			if ( g ) {
				t = Pull( at, 32 ) / 2;
				VectorNegate( cg.refdef.viewaxis[1], right );
				Quad( g->shader, at, right, cg.refdef.viewaxis[2], -g->w * t, g->w * t, -g->h * t, g->h * t, 0, g->s, g->t, white );
			}
		} else if ( f->sprite ) {
			char name[16];
			Com_sprintf( name, sizeof( name ), "d/%.4s%c0", f->sprite, f->sprite[4 + frame] );
			Sprite( name, at, Q_strncmp( f->sprite, "BLUD", 4 ) && Q_strncmp( f->sprite, "PLAY", 4 ), NULL, f->hold ? 0 : 32 );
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

typedef struct { int first, last; } range_t;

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

qboolean CG_EraPlayer( centity_t *cent ) {
	static const range_t	q1death[5] = { { 50, 60 }, { 61, 69 }, { 70, 84 }, { 85, 93 }, { 94, 102 } };
	static const range_t	q1attack[SLOTS] = { { 119, 124 }, { 103, 104 }, { 113, 118 }, { 103, 104 }, { 107, 112 } };
	static const range_t	q2death[3] = { { 178, 183 }, { 184, 189 }, { 190, 197 } };
	static const char		*q2weapon[SLOTS] = { "w_blaster", "w_machinegun", "w_sshotgun", "w_hyperblaster", "w_rlauncher" };
	static const vec3_t		quadTint = { 0.5f, 0.6f, 1 };
	entityState_t	*es = &cent->currentState;
	int				era = EntEra( es->number ), num = es->number, slot = Slot( es->weapon );
	int				legs = es->legsAnim & ~ANIM_TOGGLEBIT, sinceFire, sincePain, sinceDeath, frame = -1;
	qboolean		dead = ( es->eFlags & EF_DEAD ) || legs <= BOTH_DEAD3, moving, air, quad = ( es->powerups & ( 1 << PW_QUAD ) ) != 0;
	refEntity_t		re;
	vec3_t			angles, feet;
	range_t			r;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( num == cg.snap->ps.clientNum && !cg.renderingThirdPerson && era == ERA_DOOM ) {
		return qtrue;	// Sprites kennen kein "nur im Spiegel"
	}
	if ( !dead ) {
		anims[num].deadTime = 0;
	} else if ( !anims[num].deadTime ) {
		// Leichen wandern beim Respawn in eine eigene Entity, die liegt dann schon
		anims[num].deadTime = num >= MAX_CLIENTS ? cg.time - 5000 : cg.time;
	}
	sinceDeath = cg.time - anims[num].deadTime;
	sinceFire = cent->muzzleFlashTime ? cg.time - cent->muzzleFlashTime : 99999;
	sincePain = cent->pe.painTime ? cg.time - cent->pe.painTime : 99999;
	moving = es->pos.trDelta[0] * es->pos.trDelta[0] + es->pos.trDelta[1] * es->pos.trDelta[1] > 40 * 40;
	air = es->groundEntityNum == ENTITYNUM_NONE;

	if ( era == ERA_DOOM ) {
		char	name[16];

		VectorCopy( cent->lerpOrigin, feet );
		feet[2] += MINS_Z;
		if ( dead ) {
			frame = sinceDeath / ( 10 * TIC );
			Com_sprintf( name, sizeof( name ), "d/PLAY%c0", 'H' + ( frame > 6 ? 6 : frame ) );
		} else {
			int c = moving ? 'A' + (int)( cg.time / ( 4 * TIC ) ) % 4 : 'A';
			if ( sincePain < 8 * TIC ) {
				c = 'G';
			} else if ( sinceFire < 6 * TIC ) {
				c = 'F';
			} else if ( sinceFire < 12 * TIC ) {
				c = 'E';
			}
			Com_sprintf( name, sizeof( name ), "d/PLAY%c%i", c, Rotation( cent->lerpOrigin, cent->lerpAngles[YAW] ) );
		}
		Sprite( name, feet, !dead && sinceFire < 6 * TIC, quad ? quadTint : NULL, 0 );
	} else {
		memset( &re, 0, sizeof( re ) );
		if ( era == ERA_Q1 ) {
			if ( dead ) {
				r = q1death[( es->clientNum + ( legs >> 1 ) ) % 5];
				frame = Once( r, sinceDeath, 10 );
				frame = frame < 0 ? r.last : frame;
			} else {
				if ( sincePain < 600 ) {
					r.first = slot ? 35 : 29; r.last = r.first + 5;
					frame = Once( r, sincePain, 10 );
				}
				if ( frame < 0 && ( slot == 1 || slot == 3 ) && sinceFire < 150 ) {
					frame = Loop( q1attack[slot], 10 );
				}
				if ( frame < 0 ) {
					frame = Once( q1attack[slot], sinceFire, 10 );
				}
				if ( frame < 0 ) {
					r = moving ? ( slot ? (range_t){ 6, 11 } : (range_t){ 0, 5 } ) : ( slot ? (range_t){ 12, 16 } : (range_t){ 17, 28 } );
					frame = Loop( r, 10 );
				}
			}
		} else {
			if ( dead ) {
				r = q2death[( es->clientNum + ( legs >> 1 ) ) % 3];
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
		re.hModel = Model( era, "player" );
		CG_AddRefEntityWithPowerups( &re, es, TEAM_FREE );
		if ( era == ERA_Q2 && !dead && es->weapon ) {
			re.hModel = Model( 2, q2weapon[slot] );
			CG_AddRefEntityWithPowerups( &re, es, TEAM_FREE );
		}
	}
	if ( !dead && sinceFire < 80 && slot ) {
		trap_R_AddLightToScene( cent->lerpOrigin, 200, 1, 0.8f, 0.4f );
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
	qboolean	spin;
	const char	*q2;
} items[] = {
	{ "item_armor_shard", "BON2ABCDCB", "armor", 0, 0.5f, qfalse, "shard" },
	{ "item_armor_combat", "ARM1AB", "armor", 1, 1, qfalse, "combat" },
	{ "item_armor_body", "ARM2AB", "armor", 2, 1, qfalse, "body" },
	{ "item_health_small", "BON1ABCDCB", "b_bh10", 0, 0.5f, qfalse, "stimpack" },
	{ "item_health", "STIMA", "b_bh10", 0, 1, qfalse, "medium" },
	{ "item_health_large", "MEDIA", "b_bh25", 0, 1, qfalse, "large" },
	{ "item_health_mega", "SOULABCDCB", "b_bh100", 0, 1, qfalse, "mega" },
	{ "item_quad", "PSTRA", "quaddama", 0, 1, qtrue, "quaddama" },
	{ "ammo_bullets", "AMMOA", "b_nail1", 0, 1, qfalse, "bullets" },
	{ "ammo_shells", "SBOXA", "b_shell1", 0, 1, qfalse, "shells" },
	{ "ammo_cells", "CELPA", "b_nail0", 0, 1, qfalse, "cells" },
	{ "ammo_rockets", "BROKA", "b_rock1", 0, 1, qfalse, "rockets" },
	{ "weapon_machinegun", "MGUNA", "g_nail", 0, 1, qtrue, "g_machn" },
	{ "weapon_shotgun", "SGN2A", "g_shot", 0, 1, qtrue, "g_shotg2" },
	{ "weapon_plasmagun", "PLASA", "g_nail2", 0, 1, qtrue, "g_hyperb" },
	{ "weapon_rocketlauncher", "LAUNA", "g_rock2", 0, 1, qtrue, "g_rocket" },
};

qboolean CG_EraItem( centity_t *cent ) {
	int			i, era = CG_ViewEra();
	const char	*classname = bg_itemlist[cent->currentState.modelindex].classname;
	refEntity_t	re;
	vec3_t		mins, maxs, feet;
	float		scale;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	for ( i = 0 ; i < ARRAY_LEN( items ) && strcmp( items[i].classname, classname ) ; i++ ) {
	}
	if ( i == ARRAY_LEN( items ) ) {
		return qfalse;
	}
	VectorCopy( cent->lerpOrigin, feet );
	feet[2] -= ITEM_RADIUS;
	if ( era == ERA_DOOM ) {
		const char	*seq = items[i].doom;
		char		name[16];
		Com_sprintf( name, sizeof( name ), "d/%.4s%c0", seq, seq[4 + (int)( cg.time / ( 6 * TIC ) ) % ( strlen( seq ) - 4 )] );
		Sprite( name, feet, seq[0] == 'S' && seq[1] == 'O', NULL, 0 );
		return qtrue;
	}
	memset( &re, 0, sizeof( re ) );
	re.hModel = Model( era, era == ERA_Q1 ? items[i].q1 : items[i].q2 );
	scale = era == ERA_Q1 ? items[i].scale : 1;
	if ( era == ERA_Q2 || items[i].spin ) {
		AxisCopy( cg.autoAxis, re.axis );
	} else {
		AxisClear( re.axis );
	}
	trap_R_ModelBounds( re.hModel, mins, maxs );
	feet[2] += -mins[2] * scale + ( items[i].spin || era == ERA_Q2 ? 6 : 0 );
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
	if ( era == ERA_Q1 && items[i].skin ) {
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

qboolean CG_EraMissile( centity_t *cent ) {
	entityState_t	*es = &cent->currentState;
	int				era = CG_ViewEra(), slot = Slot( es->weapon );
	refEntity_t		re;
	const char		*model;
	vec3_t			at, dir, right, up = { 0, 0, 1 };
	float			side;
	int				i;

	if ( era == ERA_Q3 && slot != 0 && slot != 1 ) {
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
		VectorMA( at, side * ( era == ERA_Q2 ? 8 : era == ERA_Q1 && slot == 1 ? ( es->number & 1 ? 4 : -4 ) : 0 ), right, at );
		VectorMA( at, side * ( era == ERA_DOOM ? -9 : era == ERA_Q1 ? -6 : -8 ), up, at );
	}
	if ( slot == 4 ) {
		trap_R_AddLightToScene( at, 200, 1, 0.75f, 0.3f );
	} else if ( slot != 1 && era != ERA_Q1 ) {
		trap_R_AddLightToScene( at, 110, era == ERA_Q2 ? 0.5f : 0.3f, era == ERA_Q2 ? 0.4f : 0.5f, era == ERA_Q2 ? 0.1f : 1 );
	}
	if ( era == ERA_DOOM ) {
		vec3_t	angles;
		if ( slot == 4 ) {
			vectoangles( es->pos.trDelta, angles );
			Sprite( va( "d/MISLA%i", Rotation( at, angles[YAW] ) ), at, qtrue, NULL, 0 );
		} else if ( slot == 1 ) {
			Sprite( "d/PUFFA0", at, qtrue, NULL, 0 );
		} else {
			Sprite( (int)( cg.time / ( 6 * TIC ) ) & 1 ? "d/PLSSB0" : "d/PLSSA0", at, qtrue, NULL, 0 );
		}
		return qtrue;
	}
	memset( &re, 0, sizeof( re ) );
	memset( re.shaderRGBA, 255, 4 );
	VectorCopy( at, re.origin );
	VectorCopy( at, re.oldorigin );
	if ( era == ERA_Q3 ) {	// Blaster und Nägel fremder Ären: kleine Plasmakugel
		re.reType = RT_SPRITE;
		re.radius = slot ? 4 : 9;
		re.customShader = cgs.media.plasmaBallShader;
		trap_R_AddRefEntityToScene( &re );
		return qtrue;
	}
	if ( slot == 4 ) {
		Trail( cent, at, era, qfalse );
		model = era == ERA_Q1 ? "missile" : "rocket";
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
	RotateAroundDirection( re.axis, 0 );
	if ( slot != 4 ) {	// die Originale sind nur 1,5 Einheiten dick und bei 1500 Einheiten/s kaum zu sehen
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorScale( re.axis[i], 1.6f, re.axis[i] );
		}
		re.nonNormalizedAxes = qtrue;
	}
	trap_R_AddRefEntityToScene( &re );
	if ( slot != 4 && era == ERA_Q2 ) {
		static const byte	glow[4] = { 255, 130, 20, 170 };
		re.reType = RT_SPRITE;
		re.radius = 6;
		re.customShader = dotShader;
		memcpy( re.shaderRGBA, glow, 4 );
		trap_R_AddRefEntityToScene( &re );
	}
	return qtrue;
}

/*
======================================================================
Einschläge, Blut, Fleisch, Teleport
======================================================================
*/

qboolean CG_EraHitWall( int weapon, vec3_t origin, vec3_t dir ) {
	int		era = CG_ViewEra(), slot = Slot( weapon ), i;
	vec3_t	at;
	fx_t	*f;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	VectorMA( origin, slot == 4 ? 12 : 3, dir, at );
	if ( slot == 4 ) {
		static const char *snd[3] = { "d/snd/dsbarexp", "q1/snd/weapons_r_exp3", "q2/snd/weapons_rocklx1a" };

		trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( snd[era] ) );
		if ( era == ERA_DOOM ) {
			SpriteFx( "MISLBCD", at, 6, 0 );
		} else if ( era == ERA_Q1 ) {
			f = NewFx( at, 6, 100 );
			f->sprite = "EXPLOD";
			Dots( at, NULL, 120, 220, 0, 100, 2.5f, 700, 255, 160, 50 );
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
			Dots( at, NULL, 90, 190, 0, 300, 2, 700, 255, 190, 80 );
		}
		f = &fx[( nextFx - 1 ) % MAX_FX];
		f->light = 300;
		VectorSet( f->color, 1, 0.7f, 0.3f );
		return qtrue;
	}
	if ( slot == 3 || slot == 0 ) {
		if ( era == ERA_DOOM ) {
			SpriteFx( "PLSEABCDE", at, 4, 0 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "d/snd/dsfirxpl" ) );
		} else if ( era == ERA_Q1 ) {
			Dots( at, dir, 14, 45, 30, 300, 1.5f, 400, 150, 130, 100 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( rand() % 5 ? "q1/snd/weapons_tink1" : "q1/snd/weapons_ric1" ) );
		} else {
			f = NewFx( at, 3, 100 );
			f->fade = qtrue;
			f->model = Model( 2, "explode" );
			f->light = 110;
			VectorSet( f->color, 0.5f, 0.4f, 0.1f );
			VectorCopy( dir, f->axis[2] );
			PerpendicularVector( f->axis[0], dir );
			CrossProduct( f->axis[2], f->axis[0], f->axis[1] );
			Dots( at, dir, 20, 40, 40, 300, 1.2f, 450, 255, 220, 60 );
			trap_S_StartSound( origin, ENTITYNUM_WORLD, CHAN_AUTO, Snd( "q2/snd/weapons_lashit" ) );
		}
		return qtrue;
	}
	if ( era == ERA_DOOM ) {
		SpriteFx( "PUFFABCD", at, 4, 35 );
	} else {
		Dots( at, dir, era == ERA_Q1 ? 10 : 8, 30, era == ERA_Q1 ? 15 : 40, 300, 1.3f, 450,
			era == ERA_Q1 ? 120 : 200, era == ERA_Q1 ? 110 : 180, era == ERA_Q1 ? 100 : 120 );
		if ( slot == 1 && rand() % 4 == 0 ) {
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
	if ( era == ERA_DOOM ) {
		SpriteFx( "BLUDCBA", origin, 8, -20 );
	} else {
		Dots( origin, NULL, 14, 45, 0, 350, 1.6f, 600, era == ERA_Q1 ? 130 : 190, 10, 5 );
	}
	return qtrue;
}

qboolean CG_EraGib( centity_t *cent ) {
	static const char	*parts[2][4] = { { "h_player", "gib1", "gib2", "gib3" }, { "chest", "sm_meat", "sm_meat", "sm_meat" } };
	static const char	*snd[3] = { "d/snd/dsslop", "q1/snd/player_udeath", "q2/snd/misc_udeath" };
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
		SpriteFx( "PLAYOPQRSTUVW", at, 5, 0 );
		fx[( nextFx - 1 ) % MAX_FX].hold = 6000;
		return qtrue;
	}
	for ( i = 0 ; i < 8 ; i++ ) {
		f = NewFx( at, 1, 3000 + rand() % 2000 );
		f->model = Model( era, parts[era - 1][i & 3] );
		f->bounce = qtrue;
		VectorSet( f->velocity, crandom() * 250, crandom() * 250, 250 + crandom() * 120 );
		RandomAxis( f );
	}
	Dots( at, NULL, 60, 120, 0, 400, 2, 900, 150, 10, 5 );
	return qtrue;
}

qboolean CG_EraTeleport( vec3_t origin ) {
	static const char	*snd[3] = { "d/snd/dstelept", "q1/snd/misc_r_tele1", "q2/snd/misc_tele1" };
	int					era = CG_ViewEra();
	vec3_t				at;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	VectorCopy( origin, at );
	if ( era == ERA_DOOM ) {
		at[2] += MINS_Z;
		SpriteFx( "TFOGABABCDEFGHIJ", at, 6, 0 );
	} else {
		Dots( at, NULL, 200, 140, 0, 60, 2, 600, 200, 200, 200 );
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
	static const char *snd[3][SLOTS] = {
		{ "d/snd/dspunch", "d/snd/dspistol", "d/snd/dsdshtgn", "d/snd/dsplasma", "d/snd/dsrlaunc" },
		{ "q1/snd/weapons_ax1", "q1/snd/weapons_rocket1i", "q1/snd/weapons_shotgn2", "q1/snd/weapons_spike2", "q1/snd/weapons_sgun1" },
		{ "q2/snd/weapons_blastf1a", "q2/snd/weapons_machgf1b", "q2/snd/weapons_sshotf1b", "q2/snd/weapons_hyprbf1a", "q2/snd/weapons_rocklf1a" },
	};
	int	era = EntEra( cent->currentState.number );

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	trap_S_StartSound( NULL, cent->currentState.number, CHAN_WEAPON, Snd( snd[era][Slot( cent->currentState.weapon )] ) );
	return qtrue;
}

// Schmerz, Tod, Sprung und Sturz in der Ära der Figur. 0 = Quake 3 ist zuständig.
sfxHandle_t CG_EraCustomSound( int num, const char *name ) {
	int			era = EntEra( num );
	const char	*n = name + 1;

	if ( era == ERA_Q3 || name[0] != '*' ) {
		return 0;
	}
	if ( !strncmp( n, "death", 5 ) ) {
		return Snd( era == ERA_DOOM ? "d/snd/dspldeth" : era == ERA_Q1 ? va( "q1/snd/player_death%i", 1 + rand() % 5 ) : va( "q2/snd/player_male_death%i", 1 + rand() % 4 ) );
	}
	if ( !strncmp( n, "pain", 4 ) ) {
		int	level = atoi( n + 4 );
		return Snd( era == ERA_DOOM ? "d/snd/dsplpain" : era == ERA_Q1 ? va( "q1/snd/player_pain%i", 1 + rand() % 6 ) : va( "q2/snd/player_male_pain%i_1", level ? level : 100 ) );
	}
	if ( !strncmp( n, "jump", 4 ) ) {
		return Snd( era == ERA_DOOM ? "null" : era == ERA_Q1 ? "q1/snd/player_plyrjmp8" : "q2/snd/player_male_jump1" );
	}
	if ( !strncmp( n, "fall1", 5 ) ) {
		return Snd( era == ERA_DOOM ? "d/snd/dsoof" : era == ERA_Q1 ? "q1/snd/player_land2" : "q2/snd/player_male_fall2" );
	}
	if ( !strncmp( n, "taunt", 5 ) || !strncmp( n, "falling", 7 ) ) {
		return Snd( "null" );
	}
	return 0;	// Tauchen: Quake 3
}

sfxHandle_t CG_EraPickupSound( const gitem_t *item ) {
	int	era = CG_ViewEra();

	if ( era == ERA_Q3 ) {
		return 0;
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

// 0 = oben, 1 = ganz unten. Gleiche Zeiten für alle Ären: 200 ms runter, 250 ms hoch.
static float WeaponDrop( const playerState_t *ps ) {
	if ( ps->weaponstate == WEAPON_DROPPING ) {
		return Com_Clamp( 0, 1, 1 - ps->weaponTime / 200.0f );
	}
	if ( ps->weaponstate == WEAPON_RAISING ) {
		return Com_Clamp( 0, 1, ps->weaponTime / 250.0f );
	}
	return 0;
}

qboolean CG_EraViewWeapon( playerState_t *ps ) {
	static const char	*models[2][SLOTS] = { { "v_axe", "v_nail", "v_shot2", "v_nail2", "v_rock2" }, { "v_blast", "v_machn", "v_shotg2", "v_hyperb", "v_rocket" } };
	static const range_t q2fire[SLOTS] = { { 5, 8 }, { 4, 5 }, { 7, 17 }, { 6, 20 }, { 5, 12 } };
	static const range_t q2idle[SLOTS] = { { 9, 52 }, { 6, 45 }, { 18, 57 }, { 21, 49 }, { 13, 50 } };
	static lerp_t	lerp;
	int			era = CG_ViewEra(), slot = Slot( ps->weapon ), since, frame = 0;
	refEntity_t	re;
	vec3_t		angles;

	if ( era == ERA_Q3 ) {
		return qfalse;
	}
	if ( era == ERA_DOOM || !ps->weapon ) {
		return qtrue;	// Doom zeichnet die Waffe als Bild im HUD
	}
	since = cg.predictedPlayerEntity.muzzleFlashTime ? cg.time - cg.predictedPlayerEntity.muzzleFlashTime : 99999;
	if ( era == ERA_Q1 ) {
		if ( slot == 1 || slot == 3 ) {
			frame = since < 150 ? 1 + ( cg.time / 100 ) % 8 : 0;
		} else {
			range_t r = { 1, slot ? 6 : 4 };
			frame = Once( r, since, 10 );
			frame = frame < 0 ? 0 : frame;
		}
	} else {
		range_t r = q2fire[slot];
		if ( slot == 1 || slot == 3 ) {		// Dauerfeuer kreist, solange geschossen wird
			frame = since < 150 ? r.first + ( cg.time / 100 ) % ( slot == 1 ? 2 : 6 ) : -1;
		} else {
			frame = Once( r, since, 10 );
		}
		if ( frame < 0 ) {
			frame = Loop( q2idle[slot], 10 );
		}
	}
	memset( &re, 0, sizeof( re ) );
	CG_CalculateWeaponPosition( re.origin, angles );
	VectorMA( re.origin, -24 * WeaponDrop( ps ) + ( cg_fov.integer > 90 ? -0.1f * ( cg_fov.integer - 90 ) : 0 ), cg.refdef.viewaxis[2], re.origin );
	VectorCopy( re.origin, re.oldorigin );
	AnglesToAxis( angles, re.axis );
	re.hModel = Model( era, models[era - 1][slot] );
	Lerp( &lerp, &re, era * SLOTS + slot, frame );
	if ( since < 100 ) {
		re.backlerp = 0;	// der Schuss ist sofort zu sehen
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
	int			slot = Slot( ps->weapon ), since, i;
	float		tic, x, y, bob;
	char		base = 'A', flash[16] = "";
	const char	*art[SLOTS] = { "PUNG", "CHGG", "SHT2", "PLSG", "MISG" };
	byte		rgba[4];
	vec4_t		color;

	if ( !ps->weapon || ps->stats[STAT_HEALTH] <= 0 || !cg_drawGun.integer || cg.renderingThirdPerson ) {
		return;
	}
	since = cg.predictedPlayerEntity.muzzleFlashTime ? cg.time - cg.predictedPlayerEntity.muzzleFlashTime : 99999;
	tic = since / TIC;
	switch ( slot ) {
	case 0:
		tic *= 22.0f / 14;	// Schlagfolge auf 0,4 s gestaucht
		for ( i = 0 ; i < ARRAY_LEN( fist ) && tic >= 0 ; i++ ) {
			if ( tic < fist[i].tics ) {
				base = fist[i].pic;
				break;
			}
			tic -= fist[i].tics;
		}
		break;
	case 1:
		if ( since < 130 ) {
			base = 'A' + (int)( cg.time / ( 4 * TIC ) ) % 2;
			Com_sprintf( flash, sizeof( flash ), "d/CHGF%c0", base );
		}
		break;
	case 2:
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
	case 3:
		if ( since < 110 ) {
			Com_sprintf( flash, sizeof( flash ), "d/PLSF%c0", 'A' + ( cg.time / 60 ) % 2 );
		} else if ( tic < 23 ) {
			base = 'B';
		}
		break;
	case 4:
		if ( tic < 20 ) {
			base = 'B';
		}
		if ( tic < 15 ) {
			Com_sprintf( flash, sizeof( flash ), "d/MISF%c0", tic < 3 ? 'A' : tic < 7 ? 'B' : tic < 11 ? 'C' : 'D' );
		}
		break;
	}
	if ( slot != 2 ) {
		lastTic = 99;
	}
	// Dooms Waffenpendeln: 16 Einheiten bei vollem Lauf, Pause beim Schießen
	bob = since < 300 ? 0 : Com_Clamp( 0, 16, cg.xyspeed / 24 );
	x = bob * cos( cg.time * 0.001f * 35 / 64 * 2 * M_PI );
	y = 16 + bob * fabs( sin( cg.time * 0.001f * 35 / 64 * 2 * M_PI ) ) + 100 * WeaponDrop( ps );
	LightAt( cg.refdef.vieworg, since < 110, rgba );
	color[0] = rgba[0] / 255.0f; color[1] = rgba[1] / 255.0f; color[2] = rgba[2] / 255.0f; color[3] = 1;
	trap_R_SetColor( color );
	PutPic( va( "d/%s%c0", art[slot], base ), x, y );
	trap_R_SetColor( NULL );
	if ( flash[0] ) {
		PutPic( flash, x, y );
	}
}

// Hintergrund neben der Leiste, Kachel für Kachel, weil HUD-Bilder nicht wiederholt werden
static void Backdrop( const char *name, float y, float h ) {
	const genPic_t	*p = Pic( name );
	int				i;

	for ( i = 0 ; p && i * 64 * sx < cgs.glconfig.vidWidth ; i++ ) {
		trap_R_DrawStretchPic( i * 64 * sx, y * sy, 64 * sx, h * sy, 0, 0, p->s, h / 64 * p->t, p->shader );
	}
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
	if ( ps->weapon > WP_GAUNTLET ) {
		PutNum( "d/STTNUM", ps->ammo[ps->weapon], 44, 171, 14, 3 );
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
	} else if ( cg.time - cg.damageTime < 700 && cg.damageTime ) {
		Com_sprintf( face, sizeof( face ), "d/STFKILL%i", level );
	} else if ( cg.time - cg.itemPickupTime < 1200 && cg.itemPickup && bg_itemlist[cg.itemPickup].giType == IT_WEAPON ) {
		Com_sprintf( face, sizeof( face ), "d/STFEVL%i", level );
	} else {
		Com_sprintf( face, sizeof( face ), "d/STFST%i%i", level, look );
	}
	PutPic( face, 143, 168 );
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
		{ "SSHOTGUN", WP_SHOTGUN, 24 }, { "NAILGUN", WP_MACHINEGUN, 48 }, { "SNAILGUN", WP_PLASMAGUN, 72 }, { "SRLAUNCH", WP_ROCKET_LAUNCHER, 120 } };
	static const int ammoWeapons[4] = { WP_SHOTGUN, WP_MACHINEGUN, WP_ROCKET_LAUNCHER, WP_PLASMAGUN };
	static const char *ammoPics[SLOTS] = { NULL, "q1/SB_NAILS", "q1/SB_SHELLS", "q1/SB_CELLS", "q1/SB_ROCKET" };
	int		i, health = ps->stats[STAT_HEALTH], armor = ps->stats[STAT_ARMOR], ammo = ps->weapon ? ps->ammo[ps->weapon] : -1;

	Canvas( 240 );
	Backdrop( "q1/BACKTILE", 192, 48 );
	PutPic( "q1/IBAR", 0, 192 );
	for ( i = 0 ; i < ARRAY_LEN( inv ) ; i++ ) {
		if ( ps->stats[STAT_WEAPONS] & ( 1 << inv[i].weapon ) ) {
			PutPic( va( "q1/INV%s_%s", ps->weapon == inv[i].weapon ? "2" : "", inv[i].pic ), inv[i].x, 200 );
		}
		ConDigits( ps->ammo[ammoWeapons[i]], 6 * 8 * i + 6, 192 );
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
	if ( ammo >= 0 && ammoPics[Slot( ps->weapon )] ) {
		PutPic( ammoPics[Slot( ps->weapon )], 224, 216 );
		PutNum( ammo <= 10 ? "q1/ANUM_" : "q1/NUM_", ammo, 320, 216, 24, 3 );
	}
}

static void Quake2Hud( playerState_t *ps ) {
	static const char *ammoPics[SLOTS] = { "q2/a_blaster", "q2/a_bullets", "q2/a_shells", "q2/a_cells", "q2/a_rockets" };
	int		health = ps->stats[STAT_HEALTH], armor = ps->stats[STAT_ARMOR], slot = Slot( ps->weapon ), ammo = ps->ammo[ps->weapon];

	Canvas( 240 );
	PutNum( health <= 25 ? "q2/anum_" : "q2/num_", health, 48, 216, 16, 3 );
	PutPic( "q2/i_health", 50, 216 );
	if ( slot && ps->weapon ) {
		PutNum( ammo <= 5 ? "q2/anum_" : "q2/num_", ammo, 148, 216, 16, 3 );
	}
	PutPic( ammoPics[slot], 150, 216 );
	if ( armor > 0 ) {
		PutNum( "q2/num_", armor, 248, 216, 16, 3 );
		PutPic( armor >= 100 ? "q2/i_bodyarmor" : armor >= 50 ? "q2/i_combatarmor" : "q2/i_jacketarmor", 250, 216 );
	}
}

// Statt Quake 3s Blutnebel in der Welt: das ganze Bild wird kurz rot, wie früher über die Palette
static void PainFlash( void ) {
	vec4_t	red = { 1, 0, 0, 0 };
	int		t = cg.time - cg.damageTime;

	if ( cg.damageValue && t > 0 && t < DAMAGE_TIME && cg_blood.integer ) {
		red[3] = 0.04f * cg.damageValue * ( 1 - (float)t / DAMAGE_TIME );
		CG_FillRect( 0, 0, 640, 480, red );
	}
}

// qfalse: Quake 3 zeichnet sein eigenes HUD
qboolean CG_EraHud( void ) {
	if ( CG_ViewEra() != ERA_Q3 ) {
		PainFlash();
	}
	switch ( CG_ViewEra() ) {
	case ERA_DOOM:	DoomHud( &cg.predictedPlayerState );	return qtrue;
	case ERA_Q1:	Quake1Hud( &cg.predictedPlayerState );	return qtrue;
	case ERA_Q2:	Quake2Hud( &cg.predictedPlayerState );	return qtrue;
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
	fightEnd = roundNum = roundMax = 0;
	sscanf( s, "%i %i %i %i %i %64s", &p, &fightEnd, &roundNum, &roundMax, &roundWinner, eraDigits );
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
	if ( phase == ROUND_FIGHT && fightEnd ) {
		left = left < 0 ? 0 : left / 1000;
		Com_sprintf( buf, sizeof( buf ), "Round %i/%i  %i:%02i", roundNum, roundMax, left / 60, left % 60 );
	} else {
		Com_sprintf( buf, sizeof( buf ), "Round %i/%i", roundNum, roundMax );
	}
	CG_DrawStringExt( 320 - strlen( buf ) * 4, 21, buf, colorWhite, qtrue, qtrue, 8, 10, 0 );

	if ( phase == ROUND_COUNTDOWN && fightEnd > cg.time ) {
		Com_sprintf( buf, sizeof( buf ), "%i", ( fightEnd - cg.time ) / 1000 + 1 );
		CG_DrawStringExt( 320 - strlen( buf ) * 16, 130, buf, colorWhite, qtrue, qtrue, 32, 40, 0 );
		Com_sprintf( buf, sizeof( buf ), "You are %s", eraName[CG_ViewEra()] );
		CG_DrawStringExt( 320 - strlen( buf ) * 6, 108, buf, eraColor[CG_ViewEra()], qtrue, qtrue, 12, 16, 0 );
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

void CG_EraFrame( void ) {
	int	era = CG_ViewEra();

	// shortcut: Wechsel in einem einzigen Bild; aufteilen, falls 86 Remaps messbar haken
	if ( era != worldEra ) {
		SetWorld( era );
	}
	if ( era != lastEra ) {
		if ( lastEra >= 0 && phase == ROUND_FIGHT && !( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
			CG_CenterPrint( va( "Taken over: you are now %s", eraName[era] ), 120, 12 );
		}
		trap_Cvar_Set( "r_eraLook", era == ERA_DOOM ? "1" : era == ERA_Q1 ? "2" : "0" );
		lastEra = era;
	}
}
