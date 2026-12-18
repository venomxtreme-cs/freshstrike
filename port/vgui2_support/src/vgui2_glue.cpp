#include "vgui2_glue.h"
#include "host_surface.h"

#include <dlfcn.h>
#include <link.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <KeyValues.h>

#include "vgui2_log.h"
#include "nk_export.h"

#ifndef FRESHSTRIKE_BUILD_COMMIT
#define FRESHSTRIKE_BUILD_COMMIT "unknown"
#endif

HostRuntime g_host;

static HostSurface *g_hostSurface;
static bool g_drawInitialized;
static CreateInterfaceFn g_factories[4];
static int g_factoryCount;
static void (*g_kvDeleteThis)( KeyValues * );

void HostDeleteKeyValues( KeyValues *kv )
{
	if( kv && g_kvDeleteThis )
		g_kvDeleteThis( kv );
}

/* provided by host_interfaces.cpp */
void *HostSurface_GetSingleton( void )
{
	if( !g_hostSurface )
		g_hostSurface = HostSurface_Create();
	return g_hostSurface;
}

struct LoadedLookup
{
	const char *soname;
	char path[1024];
};

static int FindLoadedLibraryCb( struct dl_phdr_info *info, size_t size, void *data )
{
	LoadedLookup *lookup = (LoadedLookup *)data;
	(void)size;

	if( !info->dlpi_name || !*info->dlpi_name )
		return 0;
	const char *base = strrchr( info->dlpi_name, '/' );
	base = base ? base + 1 : info->dlpi_name;
	if( strcmp( base, lookup->soname ) == 0 )
	{
		snprintf( lookup->path, sizeof( lookup->path ), "%s", info->dlpi_name );
		return 1;
	}
	return 0;
}

static const char *HostModulePath( void )
{
	static char s_path[1024];
	if( !s_path[0] )
	{
		LoadedLookup lookup;
		lookup.soname = "libvgui2_support.so";
		lookup.path[0] = '\0';
		dl_iterate_phdr( FindLoadedLibraryCb, &lookup );
		snprintf( s_path, sizeof( s_path ), "%s", lookup.path[0] ? lookup.path : "(unknown)" );
	}
	return s_path;
}

/* dlopen a library that the engine (or another module) already mapped, using
 * the full path reported by the dynamic linker.  Needed on Android for
 * libfilesystem_stdio.so, which lives in the engine APK's lib dir rather than
 * the game APK's lib dir where XASH3D_GAMELIBDIR points. */
static void *LoadAlreadyLoaded( const char *soname, bool global )
{
	LoadedLookup lookup;
	lookup.soname = soname;
	lookup.path[0] = '\0';
	dl_iterate_phdr( FindLoadedLibraryCb, &lookup );
	if( !lookup.path[0] )
		return nullptr;

	int flags = RTLD_NOW | ( global ? RTLD_GLOBAL : RTLD_LOCAL );
	void *h = dlopen( lookup.path, flags );
	if( h )
		NkLog( "dlopen ok (loaded): %s", lookup.path );
	else
		NkLog( "dlopen failed (loaded): %s: %s", lookup.path, dlerror() );
	return h;
}

static const char *GetEngineLibDir( void )
{
	const char *dir = getenv( "XASH3D_ENGINELIBDIR" );
	return ( dir && *dir ) ? dir : nullptr;
}

static void *LoadFromDir( const char *label, const char *dir, const char *soname, int flags )
{
	char path[1024];
	snprintf( path, sizeof( path ), "%s/%s", dir, soname );
	void *h = dlopen( path, flags );
	if( h )
		NkLog( "dlopen ok (%s): %s", label, path );
	else
		NkLog( "dlopen failed (%s): %s: %s", label, path, dlerror() );
	return h;
}

static void *LoadFromGameDir( const char *soname, bool global )
{
	const char *enginedir = GetEngineLibDir();
	const char *dir = getenv( "XASH3D_GAMELIBDIR" );
	int flags = RTLD_NOW | ( global ? RTLD_GLOBAL : RTLD_LOCAL );

	/* The engine APK carries its own copies of the NextClient runtime and
	 * filesystem_stdio; prefer them over the launcher/game APK so the engine
	 * never depends on the CS16 client shipping a particular library. */
	if( enginedir && ( !dir || strcmp( enginedir, dir ) != 0 ))
	{
		void *h = LoadFromDir( "engine libdir", enginedir, soname, flags );
		if( h )
			return h;
	}

	if( dir && *dir )
	{
		void *h = LoadFromDir( "game libdir", dir, soname, flags );
		if( h )
			return h;
	}
	else
	{
		NkLog( "XASH3D_GAMELIBDIR is empty, cannot resolve %s from game dir", soname );
	}

	void *h = LoadAlreadyLoaded( soname, global );
	if( h )
		return h;

	h = dlopen( soname, flags );
	if( h )
		NkLog( "dlopen ok (soname): %s", soname );
	else
		NkLog( "dlopen failed: %s: %s", soname, dlerror() );
	return h;
}

static void *NkPreload( const char *soname )
{
	const char *enginedir = GetEngineLibDir();
	const char *dir = getenv( "XASH3D_GAMELIBDIR" );
	int flags = RTLD_NOW | RTLD_GLOBAL;

	if( enginedir && ( !dir || strcmp( enginedir, dir ) != 0 ))
	{
		void *h = LoadFromDir( "preload engine libdir", enginedir, soname, flags );
		if( h )
			return h;
	}

	if( !dir || !*dir )
	{
		NkLog( "preload skipped: XASH3D_GAMELIBDIR empty (%s)", soname );
		return nullptr;
	}
	return LoadFromDir( "preload game libdir", dir, soname, flags );
}

typedef int (*Tier0SpewOutputFn)( int type, const char *msg );
typedef void (*Tier0SetSpewOutputFn)( Tier0SpewOutputFn fn );
static thread_local bool g_inTier0Spew;

static int HostTier0Spew( int type, const char *msg )
{
	/* SPEW_CONTINUE = 1; keep the UI alive and mirror the message. */
	if( !msg || g_inTier0Spew )
		return 1;
	g_inTier0Spew = true;
	NkLog( "tier0[%d]: %s", type, msg );
	g_inTier0Spew = false;
	return 1;
}

static void HostInstallTier0Spew( void *tier0 )
{
	if( !tier0 )
		return;
	Tier0SetSpewOutputFn setSpew = (Tier0SetSpewOutputFn)dlsym( tier0, "SpewOutputFunc" );
	if( !setSpew )
	{
		NkLog( "tier0: SpewOutputFunc not found" );
		return;
	}
	setSpew( HostTier0Spew );
	NkLog( "tier0: spew bridge installed" );
}

static void LogSchemeStatus( const char *stage )
{
	if( !g_host.scheme )
	{
		NkLog( "scheme[%s]: no scheme manager", stage );
		return;
	}
	vgui2::HScheme def = g_host.scheme->GetDefaultScheme();
	vgui2::IScheme *s = g_host.scheme->GetIScheme( def );
	NkLog( "scheme[%s]: manager=%p default=%lu ischeme=%p", stage, (void *)g_host.scheme,
		(unsigned long)def, (void *)s );
	if( s )
	{
		vgui2::HFont fDef = s->GetFont( "Default", false );
		vgui2::HFont fBold = s->GetFont( "DefaultBold", false );
		vgui2::HFont fSmall = s->GetFont( "DefaultSmall", false );
		NkLog( "scheme[%s]: fonts Default=%lu DefaultBold=%lu DefaultSmall=%lu", stage,
			(unsigned long)fDef, (unsigned long)fBold, (unsigned long)fSmall );
	}
}

static void *TryFactories( const char *version )
{
	for( int i = 0; i < g_factoryCount; ++i )
	{
		if( !g_factories[i] )
			continue;
		int code = 0;
		void *iface = g_factories[i]( version, &code );
		if( iface )
			return iface;
	}
	return nullptr;
}

void *HostResolveInterface( const char *version )
{
	return TryFactories( version );
}

void HostInitInterfaces( CreateInterfaceFn fsFactory, CreateInterfaceFn vgui2Factory, CreateInterfaceFn gameUIFactory )
{
	g_factories[0] = HostCreateInterface;
	g_factories[1] = vgui2Factory;
	g_factories[2] = fsFactory;
	g_factories[3] = gameUIFactory;
	g_factoryCount = 4;

	CreateInterfaceFn vf = vgui2Factory;

	/* libvgui2's SurfaceNext wrapper is what GameUI's vgui2::surface() uses */
	g_host.surface = (vgui2::ISurfaceNext *)vf( "VGUI_SurfaceNext001", nullptr );
	if( !g_host.surface )
		g_host.surface = (vgui2::ISurfaceNext *)HostSurface_GetSingleton();
	g_host.ivgui = (vgui2::IVGui *)vf( "VGUI_ivgui006", nullptr );
	g_host.ipanel = (vgui2::IPanel *)vf( "VGUI_Panel007", nullptr );
	g_host.input = (vgui2::IInput *)vf( "VGUI_Input004", nullptr );
	g_host.inputInternal = (vgui2::IInputInternal *)vf( "VGUI_InputInternal001", nullptr );
	g_host.localize = (vgui2::ILocalize *)vf( "VGUI_Localize003", nullptr );
	g_host.scheme = (vgui2::ISchemeManager *)vf( "VGUI_Scheme009", nullptr );
	if( !g_host.scheme )
		g_host.scheme = (vgui2::ISchemeManager *)vf( "VGUI_SchemeNext001", nullptr );
	g_host.system = (vgui2::ISystem *)vf( "VGUI_System009", nullptr );

	g_host.baseUI = (IBaseUI *)HostCreateInterface( "BaseUI001", nullptr );
	g_host.engineVGui = (IEngineVGui *)HostCreateInterface( "VEngineVGui001", nullptr );
	g_host.gameUIFuncs = (IGameUIFuncs *)HostCreateInterface( "VENGINE_GAMEUIFUNCS_VERSION001", nullptr );

	g_host.gameUI = gameUIFactory ? (IGameUI *)gameUIFactory( "GameUI007", nullptr ) : nullptr;
	if( !g_host.gameUI )
		g_host.gameUI = (IGameUI *)TryFactories( "GameUI007" );
	g_host.gameConsole = gameUIFactory ? (IGameConsole *)gameUIFactory( "GameConsole003", nullptr ) : nullptr;
	if( !g_host.gameConsole )
		g_host.gameConsole = (IGameConsole *)TryFactories( "GameConsole003" );

	NkLog( "interfaces: surface=%p ivgui=%p ipanel=%p input=%p inputInternal=%p localize=%p scheme=%p system=%p gameUI=%p gameConsole=%p",
		(void *)g_host.surface, (void *)g_host.ivgui, (void *)g_host.ipanel,
		(void *)g_host.input, (void *)g_host.inputInternal, (void *)g_host.localize,
		(void *)g_host.scheme, (void *)g_host.system, (void *)g_host.gameUI,
		(void *)g_host.gameConsole );
}

void HostUpdateScreenSize( int width, int height )
{
	if( width <= 0 || height <= 0 )
		return;
	g_host.width = width;
	g_host.height = height;

	if( g_hostSurface )
	{
		if( g_host.engfuncs && g_host.engfuncs->pfnGetScreenInfo )
		{
			goldsrc::SCREENINFO info;
			memset( &info, 0, sizeof( info ));
			info.iSize = sizeof( info );
			g_host.engfuncs->pfnGetScreenInfo( &info );
			if( info.iWidth > 0 && info.iHeight > 0 )
				g_hostSurface->SetScreenInfo( &info );
			else
				g_hostSurface->SetScreenInfo( nullptr );
		}
		else
		{
			g_hostSurface->SetScreenInfo( nullptr );
		}
	}

	int logicalW = g_host.logicalWidth;
	int logicalH = g_host.logicalHeight;
	if( logicalW <= 0 || logicalH <= 0 )
	{
		float scale = (float)height / 660.0f;
		if( scale < 0.25f )
			scale = 1.0f;
		logicalW = (int)((float)width / scale + 0.5f );
		logicalH = (int)((float)height / scale + 0.5f );
		if( logicalW < 1 ) logicalW = 1;
		if( logicalH < 1 ) logicalH = 1;
		g_host.uiScale = scale;
		g_host.logicalWidth = logicalW;
		g_host.logicalHeight = logicalH;
	}

	if( g_hostSurface && g_host.started )
		g_hostSurface->SetScreenBounds( 0, 0, logicalW, logicalH );
	if( g_host.ipanel && g_host.rootPanel )
	{
		g_host.ipanel->SetSize( g_host.rootPanel, logicalW, logicalH );
		if( g_host.gameUIPanel )
			g_host.ipanel->SetSize( g_host.gameUIPanel, logicalW, logicalH );
		if( g_host.clientPanel )
			g_host.ipanel->SetSize( g_host.clientPanel, logicalW, logicalH );
	}
}

void HostRunFrame( void )
{
	if( !g_host.started )
		return;
	if( g_host.gameUI && g_host.gameUIStarted )
		g_host.gameUI->RunFrame();
	if( g_host.ivgui )
		g_host.ivgui->RunFrame();
}

void HostPaint( void )
{
	static int s_paintCalls = 0;

	if( !g_host.started || !g_host.surface || !g_host.rootPanel )
		return;
	s_paintCalls++;
	if( g_host.gameUI && g_host.gameUIStarted )
		g_host.gameUI->RunFrame();
	if( g_host.ivgui )
		g_host.ivgui->RunFrame();
	if( g_host.ipanel )
		g_host.ipanel->Solve( g_host.rootPanel );
	g_host.surface->PaintTraverse( g_host.rootPanel );
	if( g_hostSurface )
		g_hostSurface->LogPaintDiag( s_paintCalls );
}

void HostActivateGameUI( void )
{
	if( !g_host.started )
		return;
	if( g_host.gameUI && g_host.gameUIStarted )
		g_host.gameUI->ActivateGameUI();
	else if( g_host.baseUI )
		g_host.baseUI->ActivateGameUI();
}

void HostHideGameUI( void )
{
	if( !g_host.started )
		return;
	if( g_host.gameUI && g_host.gameUIStarted )
		g_host.gameUI->HideGameUI();
	else if( g_host.baseUI )
		g_host.baseUI->HideGameUI();
}

int HostIsGameUIActive( void )
{
	if( !g_host.started )
		return 0;
	if( g_host.gameUI && g_host.gameUIStarted )
		return g_host.gameUI->IsGameUIActive() ? 1 : 0;
	return 0;
}

void HostShutdown( void )
{
	if( !g_host.started && !g_host.startupTried )
		return;
	NkLog( "HostShutdown: stopping GameUI" );
	if( g_host.gameUI && g_host.gameUIStarted )
	{
		g_host.gameUI->Shutdown();
		g_host.gameUIStarted = false;
	}
	if( g_host.ivgui )
	{
		g_host.ivgui->Stop();
		g_host.ivgui->Shutdown();
	}
	if( g_drawInitialized && g_host.haveDrawApi && g_host.drawApi.DrawShutdown )
	{
		g_host.drawApi.DrawShutdown();
		g_drawInitialized = false;
	}
	g_host.started = false;
	g_host.gameUI = nullptr;
	g_host.gameConsole = nullptr;
}

static void HostStartupImpl( const char *clientlib, int width, int height )
{
	NkLogOpen();
	if( g_host.started )
	{
		HostUpdateScreenSize( width, height );
		return;
	}
	if( g_host.startupTried )
		return;
	g_host.startupTried = true;
	g_host.width = width;
	g_host.height = height;
	g_host.clientlib = clientlib;

	NkLog( "HostStartupImpl: clientlib=%s %dx%d engfuncs=%p", clientlib ? clientlib : "(null)", width, height,
		(void *)g_host.engfuncs );
	NkLog( "HostStartupImpl: FreshStrike build=%s host=%s", FRESHSTRIKE_BUILD_COMMIT, HostModulePath() );
	NkLog( "HostStartupImpl: XASH3D_GAMELIBDIR=%s", getenv( "XASH3D_GAMELIBDIR" ) ? getenv( "XASH3D_GAMELIBDIR" ) : "(unset)" );
	NkLog( "HostStartupImpl: XASH3D_ENGINELIBDIR=%s", getenv( "XASH3D_ENGINELIBDIR" ) ? getenv( "XASH3D_ENGINELIBDIR" ) : "(unset)" );
	NkLog( "HostStartupImpl: haveDrawApi=%d", g_host.haveDrawApi ? 1 : 0 );

	// Stock vgui2_support calls g_api->DrawInit() before creating panels.
	// The typed host bypasses that path, so initialize the engine's VGUI
	// texture pool here or VGUI_GenerateTexture() hits a NULL pool.
	if( g_host.haveDrawApi && g_host.drawApi.DrawInit )
	{
		g_host.drawApi.DrawInit();
		g_drawInitialized = true;
		NkLog( "HostStartupImpl: draw API initialized" );
	}

	void *tier0 = NkPreload( "libtier0.so" );
	HostInstallTier0Spew( tier0 );
	NkPreload( "libvstdlib.so" );
	NkPreload( "libvgui2.so" );

	g_host.modFilesystem = LoadFromGameDir( "libfilesystem_stdio.so", true );
	if( !g_host.modFilesystem )
	{
		NkLog( "HostStartupImpl: missing libfilesystem_stdio.so" );
		return;
	}
	CreateInterfaceFn fsFactory = (CreateInterfaceFn)dlsym( g_host.modFilesystem, "CreateInterface" );
	if( !fsFactory )
	{
		NkLog( "HostStartupImpl: filesystem has no CreateInterface" );
		return;
	}
	NkLog( "HostStartupImpl: filesystem handle=%p factory=%p", g_host.modFilesystem, (void *)fsFactory );

	g_host.modVgui2 = LoadFromGameDir( "libvgui2.so", true );
	if( !g_host.modVgui2 )
	{
		NkLog( "HostStartupImpl: missing libvgui2.so" );
		return;
	}
	g_kvDeleteThis = ( void (*)( KeyValues * ))dlsym( g_host.modVgui2, "_ZN9KeyValues10deleteThisEv" );
	if( !g_kvDeleteThis )
		g_kvDeleteThis = ( void (*)( KeyValues * ))dlsym( RTLD_DEFAULT, "_ZN9KeyValues10deleteThisEv" );
	NkLog( "HostStartupImpl: vgui2 handle=%p KeyValues::deleteThis=%p", g_host.modVgui2, (void *)g_kvDeleteThis );
	CreateInterfaceFn vgui2Factory = (CreateInterfaceFn)dlsym( g_host.modVgui2, "CreateInterface" );
	if( !vgui2Factory )
	{
		NkLog( "HostStartupImpl: libvgui2 has no CreateInterface" );
		return;
	}
	NkLog( "HostStartupImpl: vgui2 factory=%p", (void *)vgui2Factory );

	g_host.modGameUI = LoadFromGameDir( "libGameUI.so", true );
	if( !g_host.modGameUI )
	{
		NkLog( "HostStartupImpl: missing libGameUI.so" );
		return;
	}
	CreateInterfaceFn gameUIFactory = (CreateInterfaceFn)dlsym( g_host.modGameUI, "CreateInterface" );
	NkLog( "HostStartupImpl: gameUI handle=%p local factory=%p", g_host.modGameUI, (void *)gameUIFactory );
	if( !gameUIFactory )
	{
		/*
		 * libGameUI is linked with libvgui2 as a dependency and both carry the
		 * tier1 interface registry.  When the linker binds GameUI's
		 * InterfaceReg/CreateInterface references to libvgui2's copies (which is
		 * what happens in our build), the GameUI interfaces are registered in
		 * libvgui2's list and libGameUI itself has no local CreateInterface.
		 * Fall back to libvgui2's factory instead of treating that as fatal.
		 */
		NkLog( "HostStartupImpl: libGameUI has no local CreateInterface, using libvgui2 registry" );
		gameUIFactory = vgui2Factory;
	}

	/* create host surface before interface table is consumed by CVGui::Init */
	HostSurface_GetSingleton();
	HostInitInterfaces( fsFactory, vgui2Factory, gameUIFactory );

	if( !g_host.ivgui || !g_host.ipanel || !g_host.surface || !g_hostSurface )
	{
		NkLog( "HostStartupImpl: essential interfaces missing (ivgui=%p ipanel=%p surface=%p hostSurface=%p)",
			(void *)g_host.ivgui, (void *)g_host.ipanel, (void *)g_host.surface, (void *)g_hostSurface );
		return;
	}

	g_factories[0] = HostCreateInterface;
	g_factories[1] = vgui2Factory;
	g_factories[2] = fsFactory;
	g_factories[3] = gameUIFactory;
	g_factoryCount = 4;

	NkLog( "HostStartupImpl: calling IVGui::Init" );
	if( !g_host.ivgui->Init( g_factories, g_factoryCount ))
		NkLog( "HostStartupImpl: IVGui::Init returned false" );
	NkLog( "HostStartupImpl: IVGui::Init done" );

	g_host.rootPanel = HostCreateRootPanel( "RootPanel" );
	g_host.gameUIPanel = HostCreateRootPanel( "GameUIPanel" );
	g_host.clientPanel = HostCreateRootPanel( "ClientPanel" );
	NkLog( "HostStartupImpl: panels root=%u gameUI=%u client=%u", (unsigned)g_host.rootPanel,
		(unsigned)g_host.gameUIPanel, (unsigned)g_host.clientPanel );

	g_host.ipanel->SetParent( g_host.gameUIPanel, g_host.rootPanel );
	g_host.ipanel->SetParent( g_host.clientPanel, g_host.rootPanel );
	g_host.ipanel->SetVisible( g_host.rootPanel, true );
	g_host.ipanel->SetVisible( g_host.gameUIPanel, true );
	g_host.ipanel->SetVisible( g_host.clientPanel, true );

	g_hostSurface->Init( g_host.rootPanel );
	g_hostSurface->SetLanguage( "english" );
	g_hostSurface->CalculateMouseVisible();
	HostUpdateScreenSize( width, height );
	NkLog( "HostStartupImpl: surface initialized logical=%dx%d scale=%.4f",
		g_host.logicalWidth, g_host.logicalHeight, g_host.uiScale );

	g_host.ivgui->Start();
	g_host.ivgui->SetSleep( false );
	NkLog( "HostStartupImpl: ivgui started" );

	if( g_host.gameUI )
	{
		NkLog( "HostStartupImpl: GameUI::Initialize" );
		g_host.gameUI->Initialize( g_factories, g_factoryCount );
		NkLog( "HostStartupImpl: GameUI::Initialize done, engfuncs=%p", (void *)g_host.engfuncs );
		LogSchemeStatus( "after-Initialize" );
		if( g_host.engfuncs )
		{
			NkLog( "HostStartupImpl: GameUI::Start" );
			g_host.gameUI->Start( g_host.engfuncs, 0, nullptr );
			g_host.gameUIStarted = true;
			NkLog( "HostStartupImpl: GameUI::Start done" );
			LogSchemeStatus( "after-Start" );
		}
	}
	else
	{
		NkLog( "HostStartupImpl: no GameUI interface" );
	}

	g_host.gameConsole = gameUIFactory ? (IGameConsole *)gameUIFactory( "GameConsole003", nullptr ) : nullptr;
	if( !g_host.gameConsole )
		g_host.gameConsole = (IGameConsole *)TryFactories( "GameConsole003" );
	if( g_host.gameConsole && g_host.engfuncs )
	{
		g_host.gameConsole->Initialize();
		g_host.gameConsoleInitialized = true;
		NkLog( "HostStartupImpl: game console initialized" );
	}

	g_host.started = true;
	HostUpdateScreenSize( width, height );

	if( g_host.gameUIStarted )
		HostActivateGameUI();

	LogSchemeStatus( "after-Activate" );
	NkLog( "HostStartupImpl: started ok (gameUI=%p gameConsole=%p active=%d)",
		(void *)g_host.gameUI, (void *)g_host.gameConsole, HostIsGameUIActive( ));
}

void HostStartupLibrary( const char *clientlib, int width, int height, void *engfuncs )
{
	g_host.engfuncs = (goldsrc::cl_enginefunc_t *)engfuncs;
	NkLogSetEngine( engfuncs );
	HostStartupImpl( clientlib, width, height );
}

void HostSetDrawApi( int version, vgui_support_interface_t *out, const vgui_support_api_t *engfuncs )
{
	(void)version;
	if( engfuncs )
	{
		g_host.drawApi = *engfuncs;
		g_host.haveDrawApi = true;
	}
	if( out )
	{
		out->Startup = []( int w, int h ) { HostStartupImpl( nullptr, w, h ); };
		out->Shutdown = []() { HostShutdown(); };
		out->GetPanel = []() -> void * { return (void *)(uintptr_t)g_host.rootPanel; };
		out->Paint = []() { HostPaint(); };
		out->Mouse = []( enum VGUI_MouseAction action, int code ) { HostMouse( (int)action, code ); };
		out->Key = []( enum VGUI_KeyAction action, enum VGUI_KeyCode code ) { HostKey( (int)action, (int)code ); };
		out->MouseMove = []( int x, int y ) { HostMouseMove( x, y ); };
		out->TextInput = []( const char *text ) { HostTextInput( text ); };
	}
}
