/* Starter für Windows. Die Oberfläche ist starter.html in einem Edge-Fenster ohne Adresszeile, dieses Programm ist ihr kleiner
   Webserver: nur auf 127.0.0.1, nur mit dem Schlüssel aus der Adresse. Prüfen, Umwandeln und die Befehle für die Engine kommen
   aus demselben Swift-Code wie auf dem Mac (app/, als WebAssembly mit wasmtime). */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <msacm.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>

#define LANG 1024
#define SPIELPORT 27960
static wchar_t app[LANG], ordner[LANG], profil[LANG];	// Programmordner, Daten und Einstellungen, Profil des Browserfensters
static BOOL tragbar;						// portable Kopie: `ordner` ist „portable“ neben dem Programm, sonst %LOCALAPPDATA%\Quadverse
static char schluessel[33];
static int port;
static HANDLE gruppe;						// Umwandeln und bspc enden mit dem Starter, das Spiel nicht
static CRITICAL_SECTION sperre;				// schützt alles in dieser Zeile und in `lage`
static struct { int prozent, arbeitet, laeuft; char text[256], meldung[600]; } lage;
static volatile LONGLONG zuletzt;			// letzte Anfrage der Oberfläche

// ---- Texte und Pfade

static char *utf8( const wchar_t *w, char *z, int n ) { if ( !WideCharToMultiByte( CP_UTF8, 0, w, -1, z, n, NULL, NULL ) ) z[0] = 0; return z; }
static wchar_t *weit( const char *s, wchar_t *z, int n ) { if ( !MultiByteToWideChar( CP_UTF8, 0, s, -1, z, n ) ) z[0] = 0; return z; }
static wchar_t *pfad( wchar_t *z, const wchar_t *a, const wchar_t *b ) { _snwprintf( z, LANG, L"%ls\\%ls", a, b ); z[LANG - 1] = 0; return z; }
static BOOL da( const wchar_t *p ) { return GetFileAttributesW( p ) != INVALID_FILE_ATTRIBUTES; }

// C:\Spiele wird in WebAssembly zu /C/Spiele
static char *hinein( const wchar_t *w, char *z, int n ) {
	char	t[LANG * 3];
	utf8( w, t, sizeof( t ) );
	z[0] = 0;
	if ( t[0] && t[1] == ':' ) {
		snprintf( z, n, "/%c%s", t[0] & ~32, t + 2 );
		for ( char *c = z; *c; c++ ) if ( *c == '\\' ) *c = '/';
	}
	return z;
}
static wchar_t *heraus( const char *s, wchar_t *z, int n ) {
	weit( s, z, n );
	if ( z[0] == '/' && z[1] && z[2] == '/' ) {
		z[0] = z[1]; z[1] = ':';
		for ( wchar_t *c = z; *c; c++ ) if ( *c == '/' ) *c = '\\';
	}
	return z;
}

static void melde( const char *text ) { EnterCriticalSection( &sperre ); snprintf( lage.meldung, sizeof( lage.meldung ), "%s", text ); LeaveCriticalSection( &sperre ); }
static void fortschritt( int prozent, const char *text ) { EnterCriticalSection( &sperre ); lage.prozent = prozent; snprintf( lage.text, sizeof( lage.text ), "%s", text ); LeaveCriticalSection( &sperre ); }

// ---- Dateien

static void loesche( const wchar_t *p ) {	// ganzer Ordner, folgt keinen Verknüpfungen
	wchar_t			q[LANG];
	WIN32_FIND_DATAW	d;
	HANDLE			h = FindFirstFileW( pfad( q, p, L"*" ), &d );
	if ( h == INVALID_HANDLE_VALUE ) return;
	do {
		if ( !wcscmp( d.cFileName, L"." ) || !wcscmp( d.cFileName, L".." ) ) continue;
		pfad( q, p, d.cFileName );
		if ( !( d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) ) DeleteFileW( q );
		else if ( d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) RemoveDirectoryW( q );
		else loesche( q );
	} while ( FindNextFileW( h, &d ) );
	FindClose( h );
	RemoveDirectoryW( p );
}
static char *lies( const wchar_t *p, DWORD *n ) {	// mit Null am Ende, der Aufrufer gibt frei
	HANDLE	h = CreateFileW( p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL );
	DWORD	l, k = 0;
	char	*b;
	*n = 0;
	if ( h == INVALID_HANDLE_VALUE ) return NULL;
	l = GetFileSize( h, NULL );
	b = l < 64u << 20 ? malloc( l + 1 ) : NULL;
	if ( b ) { ReadFile( h, b, l, &k, NULL ); b[k] = 0; *n = k; }
	CloseHandle( h );
	return b;
}
static BOOL schreib( const wchar_t *p, const char *b, DWORD n ) {	// erst daneben, dann tauschen
	wchar_t	q[LANG];
	DWORD	k = 0;
	HANDLE	h;
	_snwprintf( q, LANG, L"%ls.neu", p );
	h = CreateFileW( q, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL );
	if ( h == INVALID_HANDLE_VALUE ) return FALSE;
	WriteFile( h, b, n, &k, NULL );
	CloseHandle( h );
	return k == n && MoveFileExW( q, p, MOVEFILE_REPLACE_EXISTING );
}

// ---- Programme

static HANDLE starte( wchar_t *zeile, const wchar_t *hier, HANDLE aus, BOOL gebunden ) {
	STARTUPINFOW		s = { sizeof( s ) };
	PROCESS_INFORMATION	p;
	HANDLE				nul = NULL;
	if ( gebunden ) {
		SECURITY_ATTRIBUTES a = { sizeof( a ), NULL, TRUE };
		nul = CreateFileW( L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &a, OPEN_EXISTING, 0, NULL );
		s.dwFlags = STARTF_USESTDHANDLES; s.hStdInput = nul; s.hStdOutput = s.hStdError = aus ? aus : nul;
	}
	BOOL ok = CreateProcessW( NULL, zeile, NULL, NULL, gebunden, gebunden ? CREATE_NO_WINDOW | CREATE_SUSPENDED : 0, NULL, hier, &s, &p );
	if ( nul ) CloseHandle( nul );
	if ( !ok ) return NULL;
	if ( gebunden ) { AssignProcessToJobObject( gruppe, p.hProcess ); ResumeThread( p.hThread ); }
	CloseHandle( p.hThread );
	return p.hProcess;
}

// Ruft einen Schritt des Swift-Teils auf und gibt jede Zeile weiter. false: Er hat sich nicht ordentlich beendet.
typedef void ( *zeile_t )( char *name, char *wert, void *mit );
static BOOL swift( const char *schritt, zeile_t tu, void *mit ) {
	wchar_t				z[8192], t[LANG];
	char				o[LANG * 3], puffer[4096];
	SECURITY_ATTRIBUTES	a = { sizeof( a ), NULL, TRUE };
	HANDLE				lesen, schreiben, p;
	DWORD				n, ende = 1;
	int					voll = 0, l;

	if ( !CreatePipe( &lesen, &schreiben, &a, 0 ) ) return FALSE;
	SetHandleInformation( lesen, HANDLE_FLAG_INHERIT, 0 );
	l = _snwprintf( z, 8000, L"\"%ls\\wasmtime.exe\" run --allow-precompiled --dir \"%ls\\daten::/app\"", app, app );
	for ( int i = 0; i < 26; i++ ) {	// jedes Laufwerk, das gerade etwas enthält
		wchar_t w[4] = { 'A' + i, ':', '\\', 0 };
		if ( GetLogicalDrives() >> i & 1 && GetVolumeInformationW( w, NULL, 0, NULL, NULL, NULL, NULL, 0 ) ) l += _snwprintf( z + l, 8000 - l, L" --dir \"%ls::/%lc\"", w, w[0] );
	}
	_snwprintf( z + l, 8000 - l, L" \"%ls\\quadverse.cwasm\" %hs \"%ls\"", app, schritt, weit( hinein( ordner, o, sizeof( o ) ), t, LANG ) );
	p = starte( z, app, schreiben, TRUE );
	CloseHandle( schreiben );
	if ( !p ) { CloseHandle( lesen ); return FALSE; }
	while ( ReadFile( lesen, puffer + voll, sizeof( puffer ) - 1 - voll, &n, NULL ) && n ) {
		char *s = puffer, *e;
		puffer[voll += n] = 0;
		while ( ( e = strchr( s, '\n' ) ) != NULL ) {
			char *w = strchr( s, '\t' );
			*e = 0;
			if ( w && w < e ) { *w++ = 0; tu( s, w, mit ); }
			s = e + 1;
		}
		voll -= s - puffer; memmove( puffer, s, voll + 1 );
		if ( voll == sizeof( puffer ) - 1 ) voll = 0;
	}
	CloseHandle( lesen );
	WaitForSingleObject( p, INFINITE ); GetExitCodeProcess( p, &ende ); CloseHandle( p );
	return ende == 0;
}

// ---- Spielen

typedef struct { int import, paks; char fehler[600], pak[9][40]; wchar_t q3[LANG], zeile[16384]; } plan_t;

static void planZeile( char *name, char *wert, void *mit ) {
	plan_t	*p = mit;
	wchar_t	w[LANG], k[LANG];
	if ( !strcmp( name, "fehler" ) ) snprintf( p->fehler, sizeof( p->fehler ), "%s", wert );
	else if ( !strcmp( name, "import" ) ) p->import = atoi( wert );
	else if ( !strcmp( name, "q3" ) ) heraus( wert, p->q3, LANG );
	else if ( !strcmp( name, "pak" ) && p->paks < 9 ) snprintf( p->pak[p->paks++], 40, "%s", wert );
	else if ( !strcmp( name, "arg" ) ) {
		heraus( wert, w, LANG );
		for ( wchar_t *c = w; *c; c++ ) if ( *c > 126 ) {	// die Engine liest ihre Pfade nicht als Unicode
			if ( GetShortPathNameW( w, k, LANG ) ) wcscpy( w, k );
			break;
		}
		int l = wcslen( p->zeile );
		_snwprintf( p->zeile + l, 16000 - l, *w == '+' ? L" %ls" : L" \"%ls\"", w );	// die Engine trennt nur an einem + außerhalb von Anführungszeichen
	}
}
static void importZeile( char *name, char *wert, void *mit ) {
	if ( !strcmp( name, "fehler" ) ) snprintf( mit, 600, "%s", wert ); else fortschritt( atoi( name ) * 9 / 10, wert );
}

// bspc rechnet die Wege der Bots. WebAssembly kann es nicht selbst starten. Jeder Lauf belegt 300 bis 400 MB, darum höchstens acht zugleich.
static BOOL botwege( const wchar_t *neu, char *fehler, int lang ) {
	WIN32_FIND_DATAW	d;
	SYSTEM_INFO			info;
	wchar_t				q[LANG], von[LANG], nach[LANG], z[LANG * 2], name[128][64];
	HANDLE				h = FindFirstFileW( pfad( q, neu, L"aas-*" ), &d ), p[128];
	int					n = 0, los = 0, zugleich;
	BOOL				ok = TRUE;
	if ( h == INVALID_HANDLE_VALUE ) return TRUE;
	do _snwprintf( name[n++], 64, L"%ls", d.cFileName + 4 ); while ( n < 128 && FindNextFileW( h, &d ) );
	FindClose( h );
	GetSystemInfo( &info ); zugleich = max( 1, min( 8, (int)info.dwNumberOfProcessors ) );
	for ( int i = 0; i < n; i++ ) {
		for ( ; los < n && los < i + zugleich; los++ ) {
			_snwprintf( q, LANG, L"%ls\\aas-%ls", neu, name[los] );
			_snwprintf( z, LANG * 2, L"\"%ls\\bspc.exe\" -forcesidesvisible -bsp2aas \"%ls.bsp\" -output .", app, name[los] );
			p[los] = starte( z, q, NULL, TRUE );
		}
		if ( p[i] ) { WaitForSingleObject( p[i], INFINITE ); CloseHandle( p[i] ); }
		_snwprintf( von, LANG, L"%ls\\aas-%ls\\%ls.aas", neu, name[i], name[i] );
		_snwprintf( nach, LANG, L"%ls\\maps\\%ls.aas", neu, name[i] );
		if ( !MoveFileExW( von, nach, MOVEFILE_REPLACE_EXISTING ) && ok ) { ok = FALSE; snprintf( fehler, lang, "The bot paths for %ls could not be computed.", name[i] ); }
		_snwprintf( q, LANG, L"%ls\\aas-%ls", neu, name[i] ); loesche( q );
		fortschritt( 90 + 9 * ( i + 1 ) / n, "Computing bot paths" );
	}
	return ok;
}

// Stimmen und Musik aus Elite Force II sind MP3, die Engine spielt nur WAV. Der Swift-Teil hat hier keinen Dekoder, Windows schon.
static BOOL mp3( const char *b, DWORD n, const wchar_t *nach ) {
	static const int		bits[2][16] = { { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 }, { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 } }, takt[4] = { 44100, 48000, 32000 };
	const BYTE				*u = (const BYTE *)b;
	MPEGLAYER3WAVEFORMAT	ein = { 0 };
	WAVEFORMATEX			aus = { 0 };
	ACMSTREAMHEADER			k = { .cbStruct = sizeof( k ) };
	HACMSTREAM				s;
	HANDLE					h;
	DWORD					l, o = n > 10 && !memcmp( b, "ID3", 3 ) ? 10 + ( u[6] << 21 | u[7] << 14 | u[8] << 7 | u[9] ) : 0, daten = 0, kopf[11];
	BOOL					ok = FALSE, ende = FALSE;

	while ( o + 4 < n && !( u[o] == 0xff && ( u[o + 1] & 0xe6 ) == 0xe2 && u[o + 2] >> 4 != 15 && u[o + 2] >> 4 && ( u[o + 2] >> 2 & 3 ) != 3 ) ) o++;	// erster Rahmen, Layer 3
	if ( o + 4 >= n ) return FALSE;
	int neu = u[o + 1] >> 3 & 3, rate = takt[u[o + 2] >> 2 & 3] >> ( neu == 3 ? 0 : neu == 2 ? 1 : 2 ), kbit = bits[neu != 3][u[o + 2] >> 4] * 1000;	// 3: MPEG 1, 2: MPEG 2, 0: MPEG 2.5
	ein.wfx.wFormatTag = WAVE_FORMAT_MPEGLAYER3; ein.wfx.cbSize = MPEGLAYER3_WFX_EXTRA_BYTES;
	ein.wfx.nChannels = aus.nChannels = u[o + 3] >> 6 == 3 ? 1 : 2;
	ein.wfx.nSamplesPerSec = aus.nSamplesPerSec = rate;
	ein.wfx.nAvgBytesPerSec = kbit / 8; ein.wfx.nBlockAlign = 1;
	ein.wID = MPEGLAYER3_ID_MPEG; ein.fdwFlags = MPEGLAYER3_FLAG_PADDING_OFF; ein.nFramesPerBlock = 1;
	ein.nBlockSize = ( neu == 3 ? 144 : 72 ) * kbit / rate;
	aus.wFormatTag = WAVE_FORMAT_PCM; aus.wBitsPerSample = 16; aus.nBlockAlign = 2 * aus.nChannels; aus.nAvgBytesPerSec = rate * aus.nBlockAlign;
	if ( acmStreamOpen( &s, NULL, &ein.wfx, &aus, NULL, 0, 0, ACM_STREAMOPENF_NONREALTIME ) ) return FALSE;	// Windows N bringt keinen Dekoder mit
	k.cbSrcLength = 16384; k.cbDstLength = 1 << 20;
	k.pbSrc = malloc( k.cbSrcLength ); k.pbDst = malloc( k.cbDstLength );
	h = CreateFileW( nach, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL );
	if ( h != INVALID_HANDLE_VALUE && k.pbSrc && k.pbDst && !acmStreamPrepareHeader( s, &k, 0 ) ) {
		DWORD platz = k.cbSrcLength;
		ok = WriteFile( h, kopf, 44, &l, NULL );
		while ( ok && !ende ) {
			DWORD teil = n - o < platz ? n - o : platz;
			ende = o + teil >= n;
			memcpy( k.pbSrc, b + o, teil ); k.cbSrcLength = teil; k.cbSrcLengthUsed = k.cbDstLengthUsed = 0;
			if ( acmStreamConvert( s, &k, ende ? ACM_STREAMCONVERTF_END : ACM_STREAMCONVERTF_BLOCKALIGN ) ) { ok = FALSE; break; }
			if ( k.cbDstLengthUsed ) ok = WriteFile( h, k.pbDst, k.cbDstLengthUsed, &l, NULL ) && l == k.cbDstLengthUsed;
			daten += k.cbDstLengthUsed; o += k.cbSrcLengthUsed;
			if ( !k.cbSrcLengthUsed && !k.cbDstLengthUsed ) break;	// der Rest ist kein ganzer Rahmen
		}
		k.cbSrcLength = platz; acmStreamUnprepareHeader( s, &k, 0 );
		memcpy( kopf, "RIFF", 4 ); kopf[1] = 36 + daten; memcpy( kopf + 2, "WAVEfmt ", 8 ); kopf[4] = 16; memcpy( kopf + 5, &aus, 16 ); memcpy( kopf + 9, "data", 4 ); kopf[10] = daten;
		SetFilePointer( h, 0, NULL, FILE_BEGIN ); ok = WriteFile( h, kopf, 44, &l, NULL ) && ok && daten;
	}
	if ( h != INVALID_HANDLE_VALUE ) CloseHandle( h );
	free( k.pbSrc ); free( k.pbDst ); acmStreamClose( s, 0 );
	if ( !ok ) DeleteFileW( nach );
	return ok;
}
// Was sich nicht wandeln lässt, bleibt stumm, das Spiel läuft auch so
static void toene( const wchar_t *neu ) {
	static const wchar_t	*orte[] = { L"gen\\ef\\snd", L"gen\\ef\\music" };
	for ( int i = 0; i < 2; i++ ) {
		WIN32_FIND_DATAW	d;
		wchar_t				o[LANG], q[LANG], z[LANG];
		HANDLE				h = FindFirstFileW( pfad( q, pfad( o, neu, orte[i] ), L"*.mp3" ), &d );
		if ( h == INVALID_HANDLE_VALUE ) continue;
		do {
			DWORD	n;
			char	*b = lies( pfad( q, o, d.cFileName ), &n );
			wcscpy( z, q ); wcscpy( z + wcslen( z ) - 3, L"wav" );
			if ( b ) mp3( b, n, z );
			free( b ); DeleteFileW( q );
		} while ( FindNextFileW( h, &d ) );
		FindClose( h );
	}
}

// Letzte Fehlerzeile der Engine, falls sie sich selbst beendet hat
static void fehlerzeile( char *z, int n ) {
	wchar_t	p[LANG];
	DWORD	l;
	char	*b = lies( pfad( p, ordner, L"settings\\quadverse\\qconsole.log" ), &l ), *s, *gut = NULL;
	z[0] = 0;
	if ( !b ) return;
	for ( s = strstr( b, "ERROR:" ); s; s = strstr( s + 1, "ERROR:" ) ) gut = s;
	if ( gut ) {
		gut[strcspn( gut, "\r\n" )] = 0;
		snprintf( z, n, "%s", strstr( gut, "Server disconnected" ) ? "The host ended the game." : strstr( gut, "timed out" ) ? "The host stopped answering." : gut );
	}
	free( b );
}

static BOOL CALLBACK fensterVon( HWND w, LPARAM mit ) {
	DWORD	p;
	HWND	*z = (HWND *)mit;
	GetWindowThreadProcessId( w, &p );
	if ( p == (DWORD)(ULONG_PTR)z[0] && IsWindowVisible( w ) ) { z[1] = w; return FALSE; }
	return TRUE;
}
static HWND starterFenster( void ) { HWND w = FindWindowW( L"Chrome_WidgetWin_1", L"Quadverse" ); return w; }

static plan_t p;							// für `spielen` und `packen`, `lage.arbeitet` lässt nur eines zu
static BOOL bereite( void ) {				// danach liegt in `ordner` alles, was das Spiel braucht
	wchar_t			a[LANG], b[LANG], neu[LANG], fertig[LANG], alt[LANG];
	char			f[600] = "";

	memset( &p, 0, sizeof( p ) );
	_snwprintf( p.zeile, 2000, L"\"%ls\\quake3e.x64.exe\"", app );
	if ( !swift( "--plan", planZeile, &p ) || p.fehler[0] ) { melde( p.fehler[0] ? p.fehler : "The importer did not start. Is wasmtime.exe blocked by your virus scanner?" ); return FALSE; }

	pfad( neu, ordner, L"data\\import" ); pfad( fertig, ordner, L"data\\quadverse" ); pfad( alt, ordner, L"data\\alt" );
	SHCreateDirectoryExW( NULL, pfad( a, ordner, L"data\\baseq3" ), NULL );
	if ( p.import ) {
		loesche( neu ); loesche( alt );
		if ( !swift( "--umwandeln", importZeile, f ) || f[0] ) { loesche( neu ); melde( f[0] ? f : "Converting your game data failed. Is there enough memory (4 GB) and disk space (7 GB) free?" ); return FALSE; }
		toene( neu );
		if ( !botwege( neu, f, sizeof( f ) ) ) { loesche( neu ); melde( f ); return FALSE; }
		MoveFileExW( fertig, alt, 0 );
		if ( !MoveFileExW( neu, fertig, 0 ) ) { MoveFileExW( alt, fertig, 0 ); melde( "The converted data could not be saved. Is a file of Quadverse still open?" ); return FALSE; }
		loesche( alt );
	}
	// Nur die Original-Paks: fremde Paks im selben Ordner könnten Texturen und Spiellogik verändern. Die von OpenArena heißen hier oa-…, denn eine
	// fremde Datei namens pak0 bis pak8 lehnt die Engine ab. Siehe OpenArena.swift, von dort kommt auch die Liste.
	if ( !tragbar ) {
		BOOL				oa = p.paks != 9;
		WIN32_FIND_DATAW	d;
		HANDLE				h;
		for ( int i = 0; i < 9 && oa; i++ ) { _snwprintf( b, LANG, L"%ls\\data\\baseq3\\pak%d.pk3", ordner, i ); DeleteFileW( b ); }	// die des anderen Spiels
		if ( !oa && ( h = FindFirstFileW( pfad( b, ordner, L"data\\baseq3\\oa-*.pk3" ), &d ) ) != INVALID_HANDLE_VALUE ) {
			do { _snwprintf( b, LANG, L"%ls\\data\\baseq3\\%ls", ordner, d.cFileName ); DeleteFileW( b ); } while ( FindNextFileW( h, &d ) );
			FindClose( h );
		}
		for ( int i = 0; i < p.paks; i++ ) {
			WIN32_FILE_ATTRIBUTE_DATA q, z;
			_snwprintf( a, LANG, L"%ls\\%hs", p.q3, p.pak[i] ); _snwprintf( b, LANG, L"%ls\\data\\baseq3\\%ls%hs", ordner, oa ? L"oa-" : L"", p.pak[i] );
			if ( GetFileAttributesExW( a, 0, &q ) && GetFileAttributesExW( b, 0, &z ) && q.nFileSizeLow == z.nFileSizeLow && !CompareFileTime( &q.ftLastWriteTime, &z.ftLastWriteTime ) ) continue;
			DeleteFileW( b );
			if ( !CreateHardLinkW( b, a, NULL ) ) { fortschritt( 99, "Copying the game data" ); if ( !CopyFileW( a, b, FALSE ) ) { melde( "The game data could not be copied. Is the disk full?" ); return FALSE; } }
		}
	}
	for ( int i = 0; i < 3; i++ ) {
		static const wchar_t *teile[] = { L"qagamex86_64.dll", L"cgamex86_64.dll", L"slipstream.pk3" };
		const wchar_t *n = teile[i];
		if ( !CopyFileW( pfad( a, app, n ), pfad( b, fertig, n ), FALSE ) ) { melde( "The game could not be prepared. Is it still running?" ); return FALSE; }
	}
	return TRUE;
}

static DWORD WINAPI spielen( LPVOID x ) {
	wchar_t			a[LANG];
	char			f[600] = "";
	HANDLE			h;
	DWORD			ende = 0;

	if ( !bereite() ) goto aus;
	DeleteFileW( pfad( a, ordner, L"settings\\quadverse\\qconsole.log" ) );
	wcscat( p.zeile, L" +set logfile 2 +exec start.cfg" );
	h = starte( p.zeile, app, NULL, FALSE );
	if ( !h ) { melde( "The game did not start. Is quake3e.x64.exe blocked by your virus scanner?" ); goto aus; }
	EnterCriticalSection( &sperre ); lage.laeuft = 1; lage.arbeitet = 0; LeaveCriticalSection( &sperre );

	HWND w[2] = { (HWND)(ULONG_PTR)GetProcessId( h ), NULL };	// Windows lässt ein Programm sonst nur blinken, wenn ein anderes vorne liegt
	if ( starterFenster() ) ShowWindow( starterFenster(), SW_MINIMIZE );
	for ( int i = 0; i < 100 && !w[1] && WaitForSingleObject( h, 100 ) == WAIT_TIMEOUT; i++ ) EnumWindows( fensterVon, (LPARAM)w );
	if ( w[1] ) { INPUT t = { INPUT_MOUSE }; t.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput( 1, &t, sizeof( t ) ); SetForegroundWindow( w[1] ); }

	WaitForSingleObject( h, INFINITE ); GetExitCodeProcess( h, &ende ); CloseHandle( h );
	fehlerzeile( f, sizeof( f ) );
	if ( f[0] || ende ) melde( f[0] ? f : "The game quit unexpectedly. Quadverse needs a graphics card with Vulkan and a current driver." );
	if ( starterFenster() ) ShowWindow( starterFenster(), SW_RESTORE );
aus:
	EnterCriticalSection( &sperre ); lage.arbeitet = lage.laeuft = 0; LeaveCriticalSection( &sperre );
	return 0;
}

// ---- „Make portable“: ein Ordner, der die umgewandelten Spiele schon enthält. Gegenstück zu app/Sources/Quadverse/Koffer.swift

typedef struct { ULONGLONG voll, fertig, block; BOOL kopiere; } koffer_t;
static BOOL trage( const wchar_t *von, const wchar_t *nach, koffer_t *k ) {	// Datei oder ganzer Ordner. Erster Durchgang zählt, zweiter kopiert. Was fehlt, ist ein Fehler, auch wenn mittendrin ein Stick abgezogen wird
	WIN32_FILE_ATTRIBUTE_DATA	a;
	WIN32_FIND_DATAW			d;
	wchar_t						q[LANG], z[LANG];
	char						t[120];
	HANDLE						h;
	BOOL						ok = TRUE;
	if ( !GetFileAttributesExW( von, 0, &a ) ) return FALSE;
	if ( !( a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) ) {
		ULONGLONG n = (ULONGLONG)a.nFileSizeHigh << 32 | a.nFileSizeLow;
		if ( !k->kopiere ) { k->voll += ( n + k->block - 1 ) / k->block * k->block; return TRUE; }	// auf einem Stick belegt jede Datei ganze Blöcke
		if ( !CopyFileW( von, nach, FALSE ) ) return FALSE;
		k->fertig += ( n + k->block - 1 ) / k->block * k->block;
		snprintf( t, sizeof( t ), "Copying %.1f GB of %.1f GB", k->fertig / 1e9, k->voll / 1e9 ); fortschritt( k->fertig * 100 / k->voll, t );
		return TRUE;
	}
	if ( k->kopiere && !CreateDirectoryW( nach, NULL ) && GetLastError() != ERROR_ALREADY_EXISTS ) return FALSE;
	if ( ( h = FindFirstFileW( pfad( q, von, L"*" ), &d ) ) == INVALID_HANDLE_VALUE ) return FALSE;
	do {
		if ( !wcscmp( d.cFileName, L"." ) || !wcscmp( d.cFileName, L".." ) || !wcscmp( d.cFileName, L"import.json" ) ) continue;	// darin stehen die Pfade der Originale
		ok = trage( pfad( q, von, d.cFileName ), pfad( z, nach, d.cFileName ), k );
	} while ( ok && FindNextFileW( h, &d ) );
	FindClose( h );
	return ok;
}
static DWORD WINAPI packen( LPVOID wohin ) {
	// Einzeln genannt: Wer das Zip ohne eigenen Ordner entpackt hat, soll nicht seinen ganzen Desktop mitnehmen
	static const wchar_t	*teile[] = { L"Quadverse.exe", L"quake3e.x64.exe", L"quake3e_vulkan_x86_64.dll", L"qagamex86_64.dll", L"cgamex86_64.dll", L"slipstream.pk3", L"bspc.exe", L"wasmtime.exe", L"quadverse.cwasm", L"README.txt", L"daten", L"fenster", L"licenses" };
	static const wchar_t	*spiel[] = { L"data\\baseq3", L"data\\quadverse", L"covers", L"settings\\quadverse\\q3config.cfg" };
	wchar_t		ziel[LANG], neu[LANG], innen[LANG], a[LANG], b[LANG];
	char		t[200] = "";
	const int	programm = sizeof( teile ) / sizeof( *teile );
	koffer_t	k = { 0 };
	DWORD		sektoren, bytes, x, y;
	ULARGE_INTEGER	frei;

	pfad( ziel, wohin, L"Quadverse Portable" ); pfad( b, wohin, L"Quadverse Portable (copying" ); free( wohin );
	if ( da( ziel ) ) { melde( "There is already a Quadverse Portable in this folder. Please delete or rename it first." ); goto aus; }
	if ( !bereite() ) goto aus;
	for ( int n = 0; n < programm; n++ ) if ( !da( pfad( a, app, teile[n] ) ) ) {	// sonst entstünde eine Kopie, die nicht startet
		snprintf( t, sizeof( t ), "The file %ls is missing from this copy of Quadverse. Please unpack the download again.", teile[n] ); melde( t ); goto aus;
	}
	for ( int n = 1; ; n++ ) {	// immer ein neuer Ordner: Was schon da ist, gehört jemand anderem oder einer zweiten Kopie
		_snwprintf( neu, LANG, n > 1 ? L"%ls %i)" : L"%ls)", b, n );
		if ( CreateDirectoryW( neu, NULL ) ) break;
		if ( GetLastError() != ERROR_ALREADY_EXISTS || n == 99 ) { melde( "This folder cannot be written." ); goto aus; }
	}
	pfad( innen, neu, L"portable" );
	if ( !GetDiskFreeSpaceExW( neu, &frei, NULL, NULL ) ) { strcpy( t, "This folder cannot be written." ); goto weg; }
	k.block = GetDiskFreeSpaceW( neu, &sektoren, &bytes, &x, &y ) && sektoren && bytes ? (ULONGLONG)sektoren * bytes : 1 << 17;	// kennt nur Laufwerke und Einhängepunkte
	for ( int i = 0; i < 2; i++ ) {
		BOOL ok = TRUE;
		k.kopiere = i;
		if ( i ) for ( int o = 0; o < 4; o++ ) CreateDirectoryW( o ? pfad( a, innen, ( (const wchar_t *[]){ L"data", L"settings", L"settings\\quadverse" } )[o - 1] ) : innen, NULL );
		for ( int n = 0; ok && n < programm; n++ ) ok = trage( pfad( a, app, teile[n] ), pfad( b, neu, teile[n] ), &k );
		for ( int n = 0; ok && n < 4; n++ ) if ( da( pfad( a, ordner, spiel[n] ) ) || n < 2 ) ok = trage( a, pfad( b, innen, spiel[n] ), &k );	// Bilder und Tasten hat nicht jeder
		if ( !i && frei.QuadPart < k.voll + 20000000 ) { snprintf( t, sizeof( t ), "The portable folder needs %.1f GB, but only %.1f GB are free there.", k.voll / 1e9, frei.QuadPart / 1e9 ); goto weg; }
		if ( !ok ) { strcpy( t, "Copying stopped. Is the drive still connected?" ); goto weg; }
	}
	// Erst mit dieser Datei ist es eine portable Kopie, sie enthält keine Pfade dieses Rechners
	if ( !swift( "--koffer", planZeile, &p ) || !MoveFileExW( pfad( a, ordner, L"koffer.json" ), pfad( b, innen, L"starter.json" ), MOVEFILE_COPY_ALLOWED ) || !MoveFileExW( neu, ziel, 0 ) ) { strcpy( t, "The portable folder could not be finished." ); goto weg; }
	_snwprintf( a, LANG, L"/select,\"%ls\"", ziel ); ShellExecuteW( NULL, L"open", L"explorer.exe", a, NULL, SW_SHOWNORMAL );
	goto aus;
weg:
	loesche( neu ); melde( t );
aus:
	EnterCriticalSection( &sperre ); lage.arbeitet = 0; LeaveCriticalSection( &sperre );
	return 0;
}

// ---- Spiele im Netz

static void netz( const char *ziel, char *z, int n ) {	// leer: alle im Heimnetz. Eine Zeile je Spiel: Adresse, Tabulator, Angaben
	SOCKET				s = socket( AF_INET, SOCK_DGRAM, 0 );
	struct sockaddr_in	an[64], von;
	int					zahl = 0, l = 0, eins = 1;
	DWORD				kurz = 100, k;
	char				frage[64], b[4096], wort[17];
	ULONGLONG			ende = GetTickCount64() + ( *ziel ? 3000 : 1200 ), wieder = 0;

	z[0] = 0;
	memset( an, 0, sizeof( an ) );
	setsockopt( s, SOL_SOCKET, SO_BROADCAST, (char *)&eins, sizeof( eins ) ); setsockopt( s, SOL_SOCKET, SO_RCVTIMEO, (char *)&kurz, sizeof( kurz ) );
	if ( *ziel ) {
		struct addrinfo	w = { 0 }, *r;
		char			*p;
		snprintf( b, 256, "%s", ziel ); p = strchr( b, ':' ); if ( p ) *p++ = 0;
		w.ai_family = AF_INET;
		if ( !getaddrinfo( b, NULL, &w, &r ) ) { an[zahl++] = *(struct sockaddr_in *)r->ai_addr; an[0].sin_port = htons( p ? atoi( p ) : SPIELPORT ); freeaddrinfo( r ); }
	} else {
		INTERFACE_INFO f[15];
		if ( WSAIoctl( s, SIO_GET_INTERFACE_LIST, NULL, 0, f, sizeof( f ), &k, NULL, NULL ) ) k = 0;
		for ( int i = 0; i < (int)( k / sizeof( *f ) ); i++ ) for ( int q = 0; q < 4; q++ ) {
			ULONG ip = f[i].iiAddress.AddressIn.sin_addr.s_addr, m = f[i].iiNetmask.AddressIn.sin_addr.s_addr;
			an[zahl].sin_family = AF_INET; an[zahl].sin_port = htons( SPIELPORT + q ); an[zahl++].sin_addr.s_addr = f[i].iiFlags & IFF_LOOPBACK ? htonl( INADDR_LOOPBACK ) : ip | ~m;
		}
	}
	snprintf( wort, sizeof( wort ), "%llx", (unsigned long long)GetTickCount64() * 2654435761u ^ rand() );
	k = snprintf( frage, sizeof( frage ), "\xff\xff\xff\xffgetinfo %s", wort );
	while ( zahl && GetTickCount64() < ende ) {
		if ( GetTickCount64() >= wieder ) { wieder = GetTickCount64() + 400; for ( int i = 0; i < zahl; i++ ) sendto( s, frage, k, 0, (struct sockaddr *)&an[i], sizeof( *an ) ); }
		int vl = sizeof( von ), g = recvfrom( s, b, sizeof( b ) - 1, 0, (struct sockaddr *)&von, &vl );
		char wer[32], *t;
		if ( g < 18 || memcmp( b, "\xff\xff\xff\xffinfoResponse\n", 17 ) ) continue;
		b[g] = 0;
		if ( !strstr( b, wort ) ) continue;		// nur Antworten auf die eigene Frage
		for ( t = b + 17; *t; t++ ) if ( (unsigned char)*t < 32 ) *t = ' ';
		snprintf( wer, sizeof( wer ), "%s:%d\t", inet_ntoa( von.sin_addr ), ntohs( von.sin_port ) );
		if ( strstr( z, wer ) || l + g + 40 > n ) continue;
		l += snprintf( z + l, n - l, "%s%s\n", wer, b + 17 );
		if ( *ziel ) break;
	}
	closesocket( s );
}
static void eigene( char *z ) {	// Adresse im Heimnetz. connect auf UDP sendet nichts, es wählt nur den Weg.
	SOCKET				s = socket( AF_INET, SOCK_DGRAM, 0 );
	struct sockaddr_in	a = { AF_INET, htons( 9 ) };
	int					l = sizeof( a );
	a.sin_addr.s_addr = inet_addr( "192.0.2.1" ); z[0] = 0;
	if ( !connect( s, (struct sockaddr *)&a, sizeof( a ) ) && !getsockname( s, (struct sockaddr *)&a, &l ) ) strcpy( z, inet_ntoa( a.sin_addr ) );
	closesocket( s );
}

// ---- Oberfläche

static void waehle( BOOL datei, char *z, int n ) {
	IFileOpenDialog	*d;
	IShellItem		*i;
	DWORD			o;
	wchar_t			*w;
	z[0] = 0;
	CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );
	if ( SUCCEEDED( CoCreateInstance( &CLSID_FileOpenDialog, NULL, CLSCTX_ALL, &IID_IFileOpenDialog, (void **)&d ) ) ) {
		d->lpVtbl->GetOptions( d, &o ); d->lpVtbl->SetOptions( d, o | FOS_FORCEFILESYSTEM | ( datei ? 0 : FOS_PICKFOLDERS ) );
		if ( SUCCEEDED( d->lpVtbl->Show( d, starterFenster() ) ) && SUCCEEDED( d->lpVtbl->GetResult( d, &i ) ) ) {
			if ( SUCCEEDED( i->lpVtbl->GetDisplayName( i, SIGDN_FILESYSPATH, &w ) ) ) { if ( !*hinein( w, z, n ) ) strcpy( z, "!Please choose a folder on a drive with a letter." ); CoTaskMemFree( w ); }
			i->lpVtbl->Release( i );
		}
		d->lpVtbl->Release( d );
	}
	CoUninitialize();
}
static void sammle( char *name, char *wert, void *mit ) { int l = strlen( mit ); snprintf( (char *)mit + l, 8192 - l, "%s\t%s\n", name, wert ); }

static void sende( SOCKET s, const char *stand, const char *art, const char *b, int n ) {
	char	k[400];
	int		l = snprintf( k, sizeof( k ), "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n\r\n", stand, art, n );
	send( s, k, l, 0 );
	while ( n > 0 && ( l = send( s, b, n, 0 ) ) > 0 ) { b += l; n -= l; }
}

// Nummer der Ära in „raum10.png“ oder „titel7“, -1 bei allem anderen
static int nummer( const char *wo, const char *wort, const char *ende ) {
	size_t	l = strlen( wort ), z;
	if ( strncmp( wo, wort, l ) ) return -1;
	z = strspn( wo + l, "0123456789" );
	return z < 1 || z > 2 || strcmp( wo + l + z, ende ) ? -1 : atoi( wo + l );
}

static DWORD WINAPI bediene( LPVOID mit ) {
	SOCKET	s = (SOCKET)mit;
	char	*b = calloc( 1, 70000 ), *z = calloc( 1, 65536 ), wo[64] = "", art[8] = "", soll[80], *rumpf = NULL, *t;
	int		n = 0, k, l = 0;
	DWORD	frist = 5000;
	wchar_t	p[LANG], w[80];

	setsockopt( s, SOL_SOCKET, SO_RCVTIMEO, (char *)&frist, sizeof( frist ) );
	while ( n < 69999 && ( k = recv( s, b + n, 69999 - n, 0 ) ) > 0 ) {
		n += k;
		if ( !rumpf && ( rumpf = strstr( b, "\r\n\r\n" ) ) != NULL ) { *rumpf = 0; rumpf += 4; t = strstr( b, "\r\nContent-Length: " ); l = t ? atoi( t + 18 ) : 0; }
		if ( rumpf && b + n - rumpf >= l ) break;
	}
	if ( !rumpf || l < 0 || b + n - rumpf < l || sscanf( b, "%7s /%63s", art, wo ) < 1 ) goto zu;
	snprintf( soll, sizeof( soll ), "\r\nHost: 127.0.0.1:%d", port );
	if ( !strstr( b, soll ) ) { sende( s, "403 Forbidden", "text/plain", "", 0 ); goto zu; }	// fremde Webseiten kommen unter anderem Namen

	if ( !strcmp( art, "GET" ) ) {
		if ( wo[0] && strchr( wo + 1, '?' ) ) *strchr( wo + 1, '?' ) = 0;	// „titel7?3“: die Zahl dahinter umgeht nur den Zwischenspeicher
		snprintf( soll, sizeof( soll ), "?t=%s", schluessel );
		const char *name = !strcmp( wo, soll ) ? "starter.html" : !strcmp( wo, "angaben.js" ) || !strcmp( wo, "icon.png" ) || nummer( wo, "raum", ".png" ) >= 0 ? wo : NULL;
		DWORD	g = 0;
		char	*d = NULL;
		if ( ( k = nummer( wo, "titel", "" ) ) >= 0 ) {	// ein eigenes Bild des Spielers geht vor
			_snwprintf( w, 80, L"covers\\%d", k ); name = wo; d = lies( pfad( p, ordner, w ), &g );
			if ( !d ) { _snwprintf( w, 80, L"data\\quadverse\\titel\\%d", k ); d = lies( pfad( p, ordner, w ), &g ); }
		}	// aus den Dateien des Spielers, fehlt es, bleibt der Gang
		else if ( name ) { _snwprintf( w, 80, L"fenster\\%hs", name ); d = lies( pfad( p, app, w ), &g ); }
		if ( d ) sende( s, "200 OK", strstr( name, ".html" ) ? "text/html; charset=utf-8" : strstr( name, ".js" ) ? "text/javascript; charset=utf-8" : "image/png", d, g );
		else sende( s, "404 Not Found", "text/plain", "", 0 );
		free( d );
		goto zu;
	}
	snprintf( soll, sizeof( soll ), "\r\nX-Token: %s\r\n", schluessel );
	if ( strcmp( art, "POST" ) || !strstr( b, soll ) ) { sende( s, "403 Forbidden", "text/plain", "", 0 ); goto zu; }
	InterlockedExchange64( &zuletzt, GetTickCount64() );

	if ( !strcmp( wo, "lade" ) ) { DWORD g; char *d = lies( pfad( p, ordner, L"starter.json" ), &g ); snprintf( z, 65536, "%s", d ? d : "{}" ); free( d ); }
	else if ( !strcmp( wo, "sichere" ) ) { if ( !schreib( pfad( p, ordner, L"starter.json" ), rumpf, l ) ) { sende( s, "500 Error", "text/plain", "", 0 ); goto zu; } }
	else if ( !strcmp( wo, "groesse" ) ) schreib( pfad( p, profil, L"groesse.txt" ), rumpf, l );	// zuletzt gewählte Fenstergröße
	else if ( ( k = nummer( wo, "cover", "" ) ) >= 0 ) {	// JPEG für eine Kachel, ohne Inhalt gilt wieder das Original
		_snwprintf( w, 80, L"covers\\%d", k ); CreateDirectoryW( pfad( p, ordner, L"covers" ), NULL ); pfad( p, ordner, w );
		if ( l ? l < 3 || memcmp( rumpf, "\xff\xd8\xff", 3 ) || !schreib( p, rumpf, l ) : !DeleteFileW( p ) && GetLastError() != ERROR_FILE_NOT_FOUND ) { sende( s, "500 Error", "text/plain", "", 0 ); goto zu; }
	}
	else if ( !strcmp( wo, "covers" ) ) for ( k = 0 ; k < 100 ; k++ ) { _snwprintf( w, 80, L"covers\\%d", k ); if ( da( pfad( p, ordner, w ) ) ) sprintf( z + strlen( z ), "%d\t1\n", k ); }
	else if ( !strcmp( wo, "pruefe" ) ) { if ( !swift( "--pruefe", sammle, z ) ) strcpy( z, "fehler\tThe importer did not start. Is wasmtime.exe blocked by your virus scanner?\n" ); }
	else if ( !strcmp( wo, "datei" ) || !strcmp( wo, "ordner" ) ) waehle( wo[0] == 'd', z, 65536 );
	else if ( !strcmp( wo, "suche" ) ) netz( rumpf, z, 65536 );
	else if ( !strcmp( wo, "spiele" ) || ( !strcmp( wo, "koffer" ) && !tragbar ) ) {
		wchar_t *ziel = wo[0] == 'k' ? heraus( rumpf, calloc( LANG, sizeof( wchar_t ) ), LANG ) : NULL;
		EnterCriticalSection( &sperre );
		k = !lage.arbeitet && !lage.laeuft;
		if ( k ) { memset( &lage, 0, sizeof( lage ) ); lage.arbeitet = 1; strcpy( lage.text, "Preparing" ); }
		LeaveCriticalSection( &sperre );
		if ( k ) CloseHandle( CreateThread( NULL, 0, ziel ? packen : spielen, ziel, 0, NULL ) ); else free( ziel );
	} else if ( !strcmp( wo, "stand" ) ) {
		char ip[32]; eigene( ip );
		EnterCriticalSection( &sperre );
		snprintf( z, 65536, "arbeitet\t%d\nlaeuft\t%d\nprozent\t%d\ntext\t%s\nmeldung\t%s\nip\t%s\ntragbar\t%d\n", lage.arbeitet, lage.laeuft, lage.prozent, lage.text, lage.meldung, ip, tragbar );
		LeaveCriticalSection( &sperre );
	} else { sende( s, "404 Not Found", "text/plain", "", 0 ); goto zu; }
	sende( s, "200 OK", "text/plain; charset=utf-8", z, strlen( z ) );
zu:
	shutdown( s, SD_BOTH ); closesocket( s ); free( b ); free( z );
	return 0;
}
static __attribute__(( noreturn )) DWORD WINAPI server( LPVOID s ) {
	for ( ;; ) {
		SOCKET c = accept( (SOCKET)s, NULL, NULL );
		if ( c == INVALID_SOCKET ) { Sleep( 50 ); continue; }
		CloseHandle( CreateThread( NULL, 0, bediene, (LPVOID)c, 0, NULL ) );
	}
}

static BOOL browser( const wchar_t *exe, wchar_t *z ) {	// Edge gehört zu Windows, Chrome kann dasselbe
	wchar_t	k[200];
	DWORD	n = LANG * sizeof( *z );
	_snwprintf( k, 200, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\%ls", exe );
	if ( RegGetValueW( HKEY_LOCAL_MACHINE, k, NULL, RRF_RT_REG_SZ, NULL, z, &n ) == ERROR_SUCCESS && da( z ) ) return TRUE;
	n = LANG * sizeof( *z );
	return RegGetValueW( HKEY_CURRENT_USER, k, NULL, RRF_RT_REG_SZ, NULL, z, &n ) == ERROR_SUCCESS && da( z );
}

int WINAPI wWinMain( HINSTANCE i, HINSTANCE j, PWSTR befehl, int zeige ) {
	WSADATA								wsa;
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION	g = { 0 };
	struct sockaddr_in					a = { AF_INET };
	int									l = sizeof( a );
	BOOL								probe = !wcsncmp( befehl, L"--probe ", 8 );	// für Tests: fester Anschluss, fester Schlüssel, kein Fenster
	unsigned char						zufall[16];
	wchar_t								url[200], exe[LANG], z[LANG * 3];
	SOCKET								s;

	CreateMutexW( NULL, FALSE, L"Local\\QuadverseStarter" );
	if ( GetLastError() == ERROR_ALREADY_EXISTS ) { HWND w = starterFenster(); if ( w ) { ShowWindow( w, SW_RESTORE ); SetForegroundWindow( w ); } return 0; }
	GetModuleFileNameW( NULL, app, LANG ); *wcsrchr( app, '\\' ) = 0;
	if ( FAILED( SHGetFolderPathW( NULL, CSIDL_LOCAL_APPDATA, NULL, 0, exe ) ) ) return 1;
	pfad( profil, exe, L"Quadverse" ); CreateDirectoryW( profil, NULL );
	tragbar = da( pfad( z, app, L"portable\\starter.json" ) );
	if ( tragbar ) pfad( ordner, app, L"portable" ); else wcscpy( ordner, profil );
	InitializeCriticalSection( &sperre );
	gruppe = CreateJobObjectW( NULL, NULL ); g.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	SetInformationJobObject( gruppe, JobObjectExtendedLimitInformation, &g, sizeof( g ) );

	WSAStartup( MAKEWORD( 2, 2 ), &wsa );
	if ( BCryptGenRandom( NULL, zufall, sizeof( zufall ), BCRYPT_USE_SYSTEM_PREFERRED_RNG ) ) return 1;
	for ( int k = 0; k < 16; k++ ) sprintf( schluessel + 2 * k, "%02x", zufall[k] );
	if ( probe ) strcpy( schluessel, "probe" );
	s = socket( AF_INET, SOCK_STREAM, 0 );
	a.sin_addr.s_addr = htonl( INADDR_LOOPBACK ); a.sin_port = htons( probe ? _wtoi( befehl + 8 ) : 0 );
	if ( bind( s, (struct sockaddr *)&a, sizeof( a ) ) || listen( s, 16 ) || getsockname( s, (struct sockaddr *)&a, &l ) ) { MessageBoxW( NULL, L"Quadverse could not open its window.", L"Quadverse", MB_ICONERROR ); return 1; }
	port = ntohs( a.sin_port );
	SetHandleInformation( (HANDLE)s, HANDLE_FLAG_INHERIT, 0 );
	InterlockedExchange64( &zuletzt, GetTickCount64() );
	CloseHandle( CreateThread( NULL, 0, server, (LPVOID)s, 0, NULL ) );

	HANDLE h = NULL;
	_snwprintf( url, 200, L"http://127.0.0.1:%d/?t=%hs", port, schluessel );
	if ( !probe ) {
		if ( browser( L"msedge.exe", exe ) || browser( L"chrome.exe", exe ) ) {
			int		breit = 1200, hoch = 830;
			DWORD	n;
			char	*t = lies( pfad( z, profil, L"groesse.txt" ), &n );
			if ( t && sscanf( t, "%d %d", &breit, &hoch ) != 2 ) { breit = 1200; hoch = 830; }
			free( t );
			breit = breit < 980 ? 980 : breit > 1640 ? 1640 : breit; hoch = hoch < 750 ? 750 : hoch > 1080 ? 1080 : hoch;
			_snwprintf( z, LANG * 3, L"\"%ls\" --app=%ls --user-data-dir=\"%ls\\fenster\" --window-size=%d,%d --no-first-run --no-default-browser-check --disable-background-mode --disable-sync", exe, url, profil, breit, hoch );
			h = starte( z, app, NULL, FALSE );
		}
		if ( !h ) ShellExecuteW( NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL );
	}
	// Ende: Fenster zu, oder die Oberfläche fragt nicht mehr (Browser dürfen versteckte Seiten bis auf einmal je Minute bremsen). Nie während eines Spiels.
	for ( ;; ) {
		Sleep( 500 );
		EnterCriticalSection( &sperre ); l = lage.laeuft; LeaveCriticalSection( &sperre );
		if ( l ) { InterlockedExchange64( &zuletzt, GetTickCount64() ); continue; }
		ULONGLONG still = GetTickCount64() - InterlockedCompareExchange64( &zuletzt, 0, 0 );
		if ( still > 150000 || ( h && still > 3000 && WaitForSingleObject( h, 0 ) == WAIT_OBJECT_0 ) ) return 0;
	}
}
