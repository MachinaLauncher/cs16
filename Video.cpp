/*
Vanguard Strike - CS:Source tarzı Video / Gelişmiş menüleri.
3rdparty/mainui_cpp/menus/Video.cpp dosyasının yerine konur.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Framework.h"
#include "Action.h"
#include "Slider.h"

#define VS_MAX_ROWS  5
#define VS_MAX_OPTS  24
#define VS_CFG       "userconfig.cfg"
#define VS_ARRAY(a)  (int)(sizeof(a) / sizeof((a)[0]))

void UI_AdvVideo_Menu( void );

static void VS_Cmd( const char *name, const char *value )
{
	char cmd[128];
	snprintf( cmd, sizeof( cmd ), "%s \"%s\"\n", name, value );
	EngFuncs::ClientCmd( FALSE, cmd );
}

// userconfig.cfg içindeki yalnızca verilen anahtarları değiştirir, diğer satırları korur.
static void VS_SaveConfig( const char *const *keys, const char *const *values, int count )
{
	int len = 0;
	char *old = (char *)EngFuncs::COM_LoadFile( VS_CFG, &len );
	const size_t cap = (size_t)( old ? len : 0 ) + count * 96 + 4;
	char *out = (char *)malloc( cap );
	size_t used = 0;

	if( !out )
	{
		if( old ) EngFuncs::COM_FreeFile( old );
		return;
	}

	for( int pos = 0; old && pos < len; )
	{
		int end = pos;
		while( end < len && old[end] != '\n' ) end++;
		if( end < len ) end++;

		char line[64], a[32] = "", b[32] = "";
		int n = end - pos < 63 ? end - pos : 63;
		memcpy( line, old + pos, n );
		line[n] = 0;
		sscanf( line, "%31s %31s", a, b );
		const char *key = ( !strcmp( a, "set" ) || !strcmp( a, "seta" )) ? b : a;

		bool replaced = false;
		for( int i = 0; i < count; i++ )
			if( !strcmp( key, keys[i] )) replaced = true;

		if( !replaced )
		{
			memcpy( out + used, old + pos, end - pos );
			used += end - pos;
		}
		pos = end;
	}

	if( used && out[used - 1] != '\n' )
		out[used++] = '\n';

	for( int i = 0; i < count; i++ )
	{
		// FWGS'de olmayabilecek cvar'lar "set" ile yazılır: açılışta "unknown command" uyarısı çıkmaz
		bool legacy = !strcmp( keys[i], "gl_picmip" ) || !strcmp( keys[i], "gl_texturemode" ) || !strcmp( keys[i], "r_shadows" );
		used += snprintf( out + used, cap - used, "%s%s \"%s\"\n", legacy ? "set " : "", keys[i], values[i] );
	}

	EngFuncs::COM_SaveFile( VS_CFG, out, (int)used );
	if( old ) EngFuncs::COM_FreeFile( old );
	free( out );
}

/*
Açılır liste destekli pencere. Liste açıkken alttaki satırlar gizlenir,
böylece tıklamalar üst üste binen öğelere gitmez.
*/
class CVSDropWindow : public CMenuFramework
{
public:
	CVSDropWindow( const char *name ) : CMenuFramework( name ), rowCount( 0 ), openRow( -1 ) {}

	void Reload() override
	{
		CMenuFramework::Reload();
		openRow = -1;
		ReadSettings();
		Refresh();
	}

protected:
	struct CItem : public CMenuAction
	{
		CVSDropWindow *owner;
		int row;    // >= 0: liste alanı, -1: seçenek, -2: buton
		int index;
	};

	struct Row
	{
		CItem label, field;
		const char *const *options;
		int count, sel, y;
		char text[64];
	};

	virtual void ReadSettings() = 0;
	virtual void OnAction( int id ) = 0;
	virtual void ShowExtras( bool visible ) = 0; // satır dışı öğeler

	void Setup( CItem &it, const char *text, int x, int y, int w, int row, int index )
	{
		it.owner = this;
		it.row = row;
		it.index = index;
		it.szName = text;
		it.SetRect( x, y, w, 32 );
		it.SetBackground( uiInputBgColor, uiPromptBgColor );
		it.onReleased = ClickCb;
		AddItem( it );
	}

	void AddTitle( const char *text )
	{
		Setup( title, text, 72, 90, 500, -2, -1 );
		title.iFlags |= QMF_INACTIVE;
	}

	void AddRow( const char *name, int y, const char *const *options, int count )
	{
		Row &r = rows[rowCount];
		r.options = options;
		r.count = count;
		r.sel = 0;
		r.y = y;
		r.text[0] = 0;
		Setup( r.label, name, 72, y, 260, -2, -1 );
		r.label.iFlags |= QMF_INACTIVE;
		Setup( r.field, r.text, 344, y, 360, rowCount, 0 );
		rowCount++;
	}

	// her şeyden sonra çağrılmalı
	void AddOptionPool()
	{
		for( int i = 0; i < VS_MAX_OPTS; i++ )
			Setup( opts[i], "", 344, 0, 180, -1, i );
	}

	void SetSel( int row, int sel ) { rows[row].sel = sel; }
	int  Sel( int row ) const { return rows[row].sel; }
	void SetFallbackText( int row, const char *s ) { snprintf( fallback[row], sizeof( fallback[row] ), "%s", s ); }

	void Refresh()
	{
		for( int i = 0; i < rowCount; i++ )
		{
			Row &r = rows[i];
			const char *value = ( r.sel >= 0 && r.sel < r.count ) ? r.options[r.sel] : fallback[i];
			snprintf( r.text, sizeof( r.text ), "%s   %s", value, openRow == i ? "▲" : "▼" );

			bool visible = openRow < 0 || i <= openRow;
			r.label.SetVisibility( visible );
			r.field.SetVisibility( visible );
		}

		for( int i = 0; i < VS_MAX_OPTS; i++ )
		{
			bool used = openRow >= 0 && i < rows[openRow].count;
			opts[i].SetVisibility( used );
			if( !used ) continue;

			const Row &r = rows[openRow];
			bool two = r.count > 10;
			int perCol = two ? ( r.count + 1 ) / 2 : r.count;
			opts[i].szName = r.options[i];
			opts[i].SetRect( 344 + ( i / perCol ) * 180, r.y + 34 + ( i % perCol ) * 32, two ? 180 : 360, 32 );
			opts[i].VidInit();
		}

		ShowExtras( openRow < 0 );
	}

private:
	static void ClickCb( CMenuBaseItem *pSelf, void * )
	{
		CItem *it = static_cast<CItem *>( pSelf );
		CVSDropWindow *w = it->owner;

		if( it->row >= 0 )
			w->openRow = ( w->openRow == it->row ) ? -1 : it->row;
		else if( it->row == -1 && w->openRow >= 0 )
		{
			w->rows[w->openRow].sel = it->index;
			w->openRow = -1;
		}
		else
		{
			w->OnAction( it->index );
			return;
		}
		w->Refresh();
	}

	CItem title;
	Row rows[VS_MAX_ROWS];
	CItem opts[VS_MAX_OPTS];
	char fallback[VS_MAX_ROWS][32] = {};
	int rowCount, openRow;
};

// ---------------------------------------------------------------- Video
static const char *const vsScreen[] = { "Tam Ekran", "Pencereli" };

class CMenuVSVideo : public CVSDropWindow
{
public:
	CMenuVSVideo() : CVSDropWindow( "CMenuVSVideo" ), modeCount( 0 ) {}

private:
	enum { APPLY, BACK, ADVANCED };

	void _Init() override
	{
		while( modeCount < VS_MAX_OPTS )
		{
			const char *s = EngFuncs::GetModeString( modeCount );
			if( !s ) break;
			snprintf( modeNames[modeCount], sizeof( modeNames[0] ), "%s", s );
			modes[modeCount] = modeNames[modeCount];
			modeCount++;
		}

		AddTitle( "VIDEO" );
		AddRow( "Çözünürlük", 170, modes, modeCount );
		AddRow( "Ekran Modu", 220, vsScreen, VS_ARRAY( vsScreen ));

		brightness.SetNameAndStatus( "Parlaklık", "Ekran parlaklığı" );
		brightness.SetCoord( 344, 310 );
		brightness.Setup( 0.0, 1.0, 0.05 );
		brightness.LinkCvar( "brightness" );
		brightness.onChanged = CMenuEditable::WriteCvarCb; // canlı önizleme
		AddItem( brightness );

		Setup( apply, "Uygula", 72, 660, 160, -2, APPLY );
		Setup( back, "Geri", 244, 660, 160, -2, BACK );
		Setup( advanced, "Gelişmiş (Advanced)", 704, 660, 250, -2, ADVANCED );
		AddOptionPool();
	}

	void ReadSettings() override
	{
		int w = (int)EngFuncs::GetCvarFloat( "width" );
		int h = (int)EngFuncs::GetCvarFloat( "height" );
		char cur[32];
		snprintf( cur, sizeof( cur ), "%dx%d", w, h );
		SetFallbackText( 0, cur );

		startMode = -1;
		for( int i = 0; i < modeCount; i++ )
		{
			int mw, mh;
			if( sscanf( modes[i], "%dx%d", &mw, &mh ) == 2 && mw == w && mh == h )
			{
				startMode = i;
				break;
			}
		}
		SetSel( 0, startMode );

		startScreen = EngFuncs::GetCvarFloat( "fullscreen" ) != 0.0f ? 0 : 1;
		SetSel( 1, startScreen );
		startBrightness = EngFuncs::GetCvarFloat( "brightness" );
	}

	void ShowExtras( bool visible ) override
	{
		brightness.SetVisibility( visible );
		apply.SetVisibility( visible );
		back.SetVisibility( visible );
		advanced.SetVisibility( visible );
	}

	void OnAction( int id ) override
	{
		if( id == ADVANCED )
		{
			UI_AdvVideo_Menu();
			return;
		}

		if( id == BACK )
		{
			EngFuncs::CvarSetValue( "brightness", startBrightness );
			Hide();
			return;
		}

		if( Sel( 1 ) != startScreen )
			VS_Cmd( "fullscreen", Sel( 1 ) == 0 ? "1" : "0" );

		if( Sel( 0 ) >= 0 && Sel( 0 ) != startMode )
		{
			char cmd[32];
			snprintf( cmd, sizeof( cmd ), "vid_setmode %d\n", Sel( 0 ));
			EngFuncs::ClientCmd( FALSE, cmd );
		}

		// çözünürlük ve ekran modunu motor kendi video ayarlarında saklar
		char value[16];
		snprintf( value, sizeof( value ), "%.2f", brightness.GetCurrentValue());
		const char *key = "brightness", *val = value;
		VS_SaveConfig( &key, &val, 1 );

		startMode = Sel( 0 );
		startScreen = Sel( 1 );
		startBrightness = brightness.GetCurrentValue();
	}

	char modeNames[VS_MAX_OPTS][32];
	const char *modes[VS_MAX_OPTS];
	int modeCount, startMode, startScreen;
	float startBrightness;
	CMenuSlider brightness;
	CItem apply, back, advanced;
};

// ---------------------------------------------------------------- Gelişmiş
static const char *const vsModel[]  = { "Düşük", "Orta", "Yüksek" };
static const char *const vsTex[]    = { "Düşük", "Orta", "Yüksek" };
static const char *const vsShadow[] = { "Kapalı", "Açık" };
static const char *const vsFilter[] = { "Keskin (Nearest)", "Trilinear", "Anisotropic 2x", "Anisotropic 4x", "Anisotropic 8x", "Anisotropic 16x" };
static const char *const vsMsaa[]   = { "Kapalı", "2x MSAA", "4x MSAA", "8x MSAA" };

static const char *const vsAniso[]   = { "1", "1", "2", "4", "8", "16" };
static const char *const vsSamples[] = { "0", "2", "4", "8" };

class CMenuVSAdvanced : public CVSDropWindow
{
public:
	CMenuVSAdvanced() : CVSDropWindow( "CMenuVSAdvanced" ) {}

private:
	enum { APPLY, BACK };
	enum { MODEL, TEXTURE, SHADOW, FILTER, MSAA };

	void _Init() override
	{
		AddTitle( "VIDEO - GELİŞMİŞ" );
		AddRow( "Model Detayı", 170, vsModel, VS_ARRAY( vsModel ));
		AddRow( "Doku Detayı", 220, vsTex, VS_ARRAY( vsTex ));
		AddRow( "Gölge Detayı", 270, vsShadow, VS_ARRAY( vsShadow ));
		AddRow( "Filtreleme", 320, vsFilter, VS_ARRAY( vsFilter ));
		AddRow( "Kenar Yumuşatma", 370, vsMsaa, VS_ARRAY( vsMsaa ));

		Setup( note, "MSAA değişikliği oyun yeniden başlatılınca uygulanır.", 72, 600, 700, -2, -1 );
		note.iFlags |= QMF_INACTIVE;
		Setup( apply, "Uygula", 624, 660, 160, -2, APPLY );
		Setup( back, "Geri", 796, 660, 160, -2, BACK );
		AddOptionPool();
	}

	void ReadSettings() override
	{
		bool hi = EngFuncs::GetCvarFloat( "cl_himodels" ) != 0.0f;
		bool min = EngFuncs::GetCvarFloat( "cl_minmodels" ) != 0.0f;
		SetSel( MODEL, min ? 0 : hi ? 2 : 1 );

		bool detail = EngFuncs::GetCvarFloat( "r_detailtextures" ) != 0.0f;
		int picmip = (int)EngFuncs::GetCvarFloat( "gl_picmip" );
		SetSel( TEXTURE, picmip >= 2 ? 0 : detail ? 2 : 1 );

		SetSel( SHADOW, EngFuncs::GetCvarFloat( "cl_shadows" ) != 0.0f ? 1 : 0 );

		int filter = 1;
		float aniso = EngFuncs::GetCvarFloat( "gl_anisotropy" );
		if( EngFuncs::GetCvarFloat( "gl_texture_nearest" ) != 0.0f ) filter = 0;
		else if( aniso >= 16 ) filter = 5;
		else if( aniso >= 8 ) filter = 4;
		else if( aniso >= 4 ) filter = 3;
		else if( aniso >= 2 ) filter = 2;
		SetSel( FILTER, filter );

		int s = (int)EngFuncs::GetCvarFloat( "gl_msaa_samples" );
		SetSel( MSAA, s >= 8 ? 3 : s >= 4 ? 2 : s >= 2 ? 1 : 0 );
	}

	void ShowExtras( bool visible ) override
	{
		note.SetVisibility( visible );
		apply.SetVisibility( visible );
		back.SetVisibility( visible );
	}

	void OnAction( int id ) override
	{
		if( id == BACK )
		{
			Hide();
			return;
		}

		const int m = Sel( MODEL ), t = Sel( TEXTURE ), f = Sel( FILTER );
		const char *shadow = Sel( SHADOW ) ? "1" : "0";
		const char *keys[] =
		{
			"cl_himodels", "cl_minmodels", "gl_picmip", "r_detailtextures",
			"r_shadows", "cl_shadows", "gl_texturemode", "gl_texture_nearest",
			"gl_anisotropy", "gl_msaa_samples"
		};
		const char *values[] =
		{
			m == 2 ? "1" : "0", m == 0 ? "1" : "0", t == 0 ? "2" : "0", t == 2 ? "1" : "0",
			shadow, shadow, f == 0 ? "GL_NEAREST_MIPMAP_NEAREST" : "GL_LINEAR_MIPMAP_LINEAR", f == 0 ? "1" : "0",
			vsAniso[f], vsSamples[Sel( MSAA )]
		};

		for( int i = 0; i < VS_ARRAY( keys ); i++ )
			VS_Cmd( keys[i], values[i] );
		VS_SaveConfig( keys, values, VS_ARRAY( keys ));
	}

	CItem note, apply, back;
};

ADD_MENU( menu_video, CMenuVSVideo, UI_Video_Menu );
ADD_MENU( menu_advvideo, CMenuVSAdvanced, UI_AdvVideo_Menu );
