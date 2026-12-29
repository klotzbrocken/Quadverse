// Nur im Prüfbau (-DSPUR), mit make OUT=build/spur ZIEL="-arch arm64 -DSPUR": meldet einmal je Partie, was an den Plätzen und Wegen einer Map nicht stimmt.
#ifdef SPUR
#include "g_local.h"
#include "../botlib/botlib.h"
#include "../botlib/be_aas.h"

#define MAX_SPOTS	1024

static int Areas( const vec3_t at, float side, float down, float up, int *list, int max ) {	// Botflächen an einem Ort, nur solche mit Wegen
	vec3_t	mins, maxs;
	int		i, n, k = 0;

	VectorSet( mins, at[0] - side, at[1] - side, at[2] - down );
	VectorSet( maxs, at[0] + side, at[1] + side, at[2] + up );
	n = trap_AAS_BBoxAreas( mins, maxs, list, max );
	for ( i = 0 ; i < n ; i++ ) {
		if ( trap_AAS_AreaReachability( list[i] ) ) {
			list[k++] = list[i];
		}
	}
	return k;
}

static int Travel( const vec3_t from, const int *a, int na, const int *b, int nb ) {
	int		i, j, t, best = 0;
	vec3_t	org;

	VectorCopy( from, org );
	for ( i = 0 ; i < na ; i++ ) {
		for ( j = 0 ; j < nb ; j++ ) {
			t = a[i] == b[j] ? 1 : trap_AAS_AreaTravelTimeToGoalArea( a[i], org, b[j], TFL_DEFAULT );
			if ( t && ( !best || t < best ) ) {
				best = t;
			}
		}
	}
	return best;
}

void G_CheckMap( void ) {
	static qboolean	done;
	static int		spots[MAX_SPOTS][16], num[MAX_SPOTS];
	static vec3_t	at[MAX_SPOTS];
	gentity_t		*ent;
	trace_t			tr;
	vec3_t			mins = { -15, -15, -24 }, maxs = { 15, 15, 32 }, end, p;
	int				i, n = 0, areas[16], na, to, back, sum;

	if ( done || !trap_AAS_Initialized() || level.time < level.startTime + 3000 ) {
		return;
	}
	done = qtrue;
	for ( ent = g_entities, i = 0 ; i < level.num_entities ; i++, ent++ ) {
		if ( !ent->inuse || !ent->classname || n >= MAX_SPOTS || ( Q_stricmp( ent->classname, "info_player_deathmatch" ) && Q_stricmpn( ent->classname, "team_CTF_red", 12 ) && Q_stricmpn( ent->classname, "team_CTF_blue", 13 ) ) || ent->item ) {
			continue;
		}
		VectorCopy( ent->s.origin, p );
		p[2] += 9;
		trap_Trace( &tr, p, mins, maxs, p, -1, MASK_PLAYERSOLID & ~CONTENTS_BODY );
		to = tr.startsolid;
		VectorCopy( p, end );
		end[2] -= 4096;
		trap_Trace( &tr, p, mins, maxs, end, -1, MASK_PLAYERSOLID & ~CONTENTS_BODY );
		VectorCopy( to ? p : tr.endpos, at[n] );
		num[n] = Areas( at[n], 8, 24, 16, spots[n], 16 );
		G_LogPrintf( "MapSpot: %s %i %i %i solid %i drop %i content %i areas %i\n", ent->classname, (int)p[0], (int)p[1], (int)p[2], to, tr.fraction == 1 ? 9999 : (int)( p[2] - tr.endpos[2] ), trap_PointContents( at[n], -1 ), num[n] );
		n++;
	}
	for ( ent = g_entities, i = 0 ; i < level.num_entities ; i++, ent++ ) {
		if ( !ent->inuse || !ent->item || ( ent->flags & FL_DROPPED_ITEM ) ) {
			continue;
		}
		VectorCopy( ent->r.currentOrigin, p );
		na = Areas( p, 24, 24, 24, areas, 16 );
		{	// von wie vielen Startplätzen erreichbar, zu wie vielen zurück
			int	s, von = 0, nach = 0;

			sum = 0;
			for ( s = 0 ; s < n ; s++ ) {
				to = Travel( at[s], spots[s], num[s], areas, na );
				back = Travel( p, areas, na, spots[s], num[s] );
				von += to > 0;
				nach += back > 0;
				sum += to;
			}
			VectorCopy( p, end );
			end[2] -= 64;
			trap_Trace( &tr, p, NULL, NULL, end, ent->s.number, MASK_SOLID );
			G_LogPrintf( "MapItem: %s %i %i %i from %i of %i back %i time %i drop %i susp %i content %i under %i areas %i\n", ent->classname, (int)p[0], (int)p[1], (int)p[2], von, n, nach, von ? sum / von : 0,
				(int)( ent->s.origin[2] - p[2] ), ent->spawnflags & 1, trap_PointContents( p, ent->s.number ), tr.fraction == 1, na );
		}
	}
	for ( i = 0 ; i < n ; i++ ) {	// Startplätze untereinander
		int	s, von = 0;

		for ( s = 0 ; s < n ; s++ ) {
			von += s != i && Travel( at[s], spots[s], num[s], spots[i], num[i] ) > 0;
		}
		G_LogPrintf( "MapReach: %i %i %i from %i of %i\n", (int)at[i][0], (int)at[i][1], (int)at[i][2], von, n - 1 );
	}
	G_LogPrintf( "MapDone: %i\n", n );
}
#endif
