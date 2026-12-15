/*
 * vgui2_startup.cpp - NextClient GameUI host for Xash3D (Android)
 *
 * Reconstructed from libvgui2_support.so (Xash3D FWGS 0.21-a4d4155):
 *   VGui2_Startup(const char*, vgui_support::CEngineSurface*, void*) @ 0x688a8
 *   InitAPI(vgui2_host_api_t*)                                      @ 0x6de20
 *   VGui2_Shutdown()                                                @ 0x698b8
 *   VGui2_Paint()                                                   @ 0x69900
 *   VGui2_Key/Mouse/MouseMove/TextInput/IsActive/NeedKeyboard       @ 0x69f58..
 *
 * Verified facts used here (arm64 disassembly):
 *   - GameUI007 vtable: ActivateGameUI = +0x28, HideGameUI = +0x58,
 *                       IsGameUIActive = +0x60
 *   - GameUI::Initialize/Start are slots 2 and 6 (object-relative 0x10 / 0x30)
 *   - GameUI carries its own VGUI2 panel layer and resolves its own interfaces
 *     from the factory list (0 undefined vgui2 symbols, interface strings in its
 *     rodata) - the host does not have to inject anything.
 *   - preload list: tier0, vstdlib, vgui2, steam_api (RTLD_GLOBAL)
 *   - filesystem: libfilesystem_stdio.so -> CreateInterface("VFileSystem009")
 *
 * Everything engine-specific is in ../engine/vgui2_host.h (the contract).
 */

#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../engine/vgui2_host.h"

/*
 * The engine really passes the *stock* Xash3D VGUI support structure
 * (engine/vgui_api.h, `legacy_vguiapi_t`): vgui_draw.c fills it from
 * gLegacyEngfuncs, calls InitAPI( &vgui.legacy ) and then reads
 * legacy.Startup/Shutdown/GetPanel/Paint/Mouse/Key/MouseMove/TextInput.
 * So InitAPI() must speak that layout -- see the bottom of this file.
 */
#include <vgui_api.h>

#include "nk_export.h"
#include "vgui2_api.h"
#include "vgui2_glue.h"
#include "vgui2_input.h"
#include "vgui2_log.h"

/* ABI guard: the engine reads these fields right after InitAPI() returns, so a
 * layout change on either side must fail the build, not crash at runtime.
 *
 * The offsets are pointer-sized slots: 8 bytes on arm64/x86_64 (Startup at 192),
 * 4 bytes on armv7/x86 (Startup at 96). Asserting only the 64-bit numbers would
 * break every 32-bit ABI, so the expected values are derived from the slot size,
 * which still catches a reordered or inserted field at either width. */
static constexpr size_t kSlot = sizeof( void * );

static_assert( offsetof( legacy_vguiapi_t, Startup )   == 24 * kSlot, "legacy_vguiapi_t::Startup moved" );
static_assert( offsetof( legacy_vguiapi_t, Shutdown )  == 25 * kSlot, "legacy_vguiapi_t::Shutdown moved" );
static_assert( offsetof( legacy_vguiapi_t, GetPanel )  == 26 * kSlot, "legacy_vguiapi_t::GetPanel moved" );
static_assert( offsetof( legacy_vguiapi_t, Paint )     == 27 * kSlot, "legacy_vguiapi_t::Paint moved" );
static_assert( offsetof( legacy_vguiapi_t, Mouse )     == 28 * kSlot, "legacy_vguiapi_t::Mouse moved" );
static_assert( offsetof( legacy_vguiapi_t, Key )       == 29 * kSlot, "legacy_vguiapi_t::Key moved" );
static_assert( offsetof( legacy_vguiapi_t, MouseMove ) == 30 * kSlot, "legacy_vguiapi_t::MouseMove moved" );
static_assert( offsetof( legacy_vguiapi_t, TextInput ) == 31 * kSlot, "legacy_vguiapi_t::TextInput moved" );

/* --------------------------------------------------------------------- */
/* modules                                                               */
/* --------------------------------------------------------------------- */

static void *g_fsModule;
static void *g_vgui2Module;
static void *g_gameUIModule;
static void *g_steamModule;
static VGui2CreateInterfaceFn g_gameUIFactory;
static void *g_gameUI;              /* GameUI007 object */

/* Set by InitAPIEx (our richer entry point). The stock InitAPI has no place for
 * these, so they stay NULL on the reference path -- see NkStartup(). */
static const char *g_clientlib;
static void *g_engfuncs;

static void *NkLoadFromGameDir( const char *name )
{
	const char *dir = getenv( "XASH3D_GAMELIBDIR" );
	char path[1024];

	if( dir && *dir )
	{
		snprintf( path, sizeof( path ), "%s/%s", dir, name );
		NkLog( "Sys_LoadModule: tentando \"%s\" via XASH3D_GAMELIBDIR", path );

		void *h = dlopen( path, RTLD_NOW | RTLD_GLOBAL );
		if( h )
			return h;

		NkLog( "Sys_LoadModule: falhou \"%s\": %s", path, dlerror() );
	}

	return dlopen( name, RTLD_NOW | RTLD_GLOBAL );
}

static void NkPreload( const char *soname )
{
	const char *dir = getenv( "XASH3D_GAMELIBDIR" );
	if( !dir || !*dir )
	{
		NkLog( "VGui2_Startup: XASH3D_GAMELIBDIR nao definida, nao deu pra pre-carregar as "
		      "dependencias do GameUI.so" );
		return;
	}

	char path[1024];
	snprintf( path, sizeof( path ), "%s/%s", dir, soname );

	if( dlopen( path, RTLD_NOW | RTLD_GLOBAL ) )
		NkLog( "VGui2_Startup: pre-carregou \"%s\" (RTLD_GLOBAL)", path );
	else
		NkLog( "VGui2_Startup: pre-carga de \"%s\" falhou: %s", path, dlerror() );
}

/* --------------------------------------------------------------------- */
/* GameUI calls (vtable slots verified from the binary)                  */
/* --------------------------------------------------------------------- */

typedef void (*VoidFn)( void * );
typedef int ( *BoolFn )( void * );

static void CallGameUI( void *obj, size_t slot )
{
	if( !obj )
		return;

	void **vtbl = *(void ***)obj;
	VoidFn fn = (VoidFn)vtbl[slot / sizeof( void * )];
	if( fn )
		fn( obj );
}

static int CallGameUIBool( void *obj, size_t slot )
{
	if( !obj )
		return 0;

	void **vtbl = *(void ***)obj;
	BoolFn fn = (BoolFn)vtbl[slot / sizeof( void * )];
	return fn ? fn( obj ) : 0;
}

static void GameUIActivate( void ) { CallGameUI( g_gameUI, 0x28 ); }
static void GameUIHide( void ) { CallGameUI( g_gameUI, 0x58 ); }
static int IsGameUIActive( void ) { return CallGameUIBool( g_gameUI, 0x60 ); }

/* --------------------------------------------------------------------- */
/* Steam handshake                                                       */
/* --------------------------------------------------------------------- */

static void NkTrySteamApiInit( void )
{
	NkLog( "NkTrySteamApiInit: antes de Sys_LoadModule(steam_api)" );
	g_steamModule = NkLoadFromGameDir( "libsteam_api.so" );

	if( !g_steamModule )
	{
		NkLog( "VGui2_Startup: steam_api nao carregada, SteamAPI_Init pulado" );
		return;
	}

	void *initSym = dlsym( g_steamModule, "SteamAPI_Init" );
	if( !initSym )
	{
		NkLog( "VGui2_Startup: SteamAPI_Init nao exportada por steam_api" );
		return;
	}

	NkLog( "NkTrySteamApiInit: antes de chamar initFn() -- se travar aqui, o problema esta "
	      "DENTRO de SteamAPI_Init()/Initialize()" );

	int ok = ( (int ( * )( void ))initSym )();
	if( ok )
		NkLog( "VGui2_Startup: SteamAPI_Init() ok" );
	else
		NkLog( "VGui2_Startup: SteamAPI_Init() devolveu false (Steam fechada, deslogada, "
		      "ou steam_appid.txt sem o game dessa conta)" );
}

/* --------------------------------------------------------------------- */
/* startup sequence                                                      */
/* --------------------------------------------------------------------- */

static void NkStartup( int width, int height )
{
	const char *clientlib = g_clientlib;

	(void)width;
	(void)height;

	NkLogOpen();
	NkLog( "VGui2_Startup: clientlib = %s", clientlib ? clientlib : "(null)" );

	/* 1. filesystem factory */
	g_fsModule = NkLoadFromGameDir( "libfilesystem_stdio.so" );
	if( !g_fsModule )
	{
		NkLog( "VGui2_Startup: Sys_LoadModule(filesystem_stdio) falhou" );
		return;
	}

	VGui2CreateInterfaceFn fsFactory =
		(VGui2CreateInterfaceFn)dlsym( g_fsModule, "CreateInterface" );
	if( !fsFactory )
	{
		NkLog( "VGui2_Startup: Sys_GetFactory(filesystem_stdio) falhou (sem CreateInterface?)" );
		return;
	}

	if( !fsFactory( "VFileSystem009", NULL ) )
		NkLog( "VGui2_Startup: factory nao resolveu FILESYSTEM_INTERFACE_VERSION (VFileSystem009)" );

	/* 2. preload deps so cross-APK DT_NEEDED resolves */
	NkPreload( "libtier0.so" );
	NkPreload( "libvstdlib.so" );
	NkPreload( "libvgui2.so" );
	NkPreload( "libsteam_api.so" );

	g_vgui2Module = NkLoadFromGameDir( "libvgui2.so" );
	if( !g_vgui2Module )
	{
		NkLog( "VGui2_Startup: Sys_LoadModule(vgui2) falhou" );
		return;
	}

	VGui2CreateInterfaceFn vgui2Factory =
		(VGui2CreateInterfaceFn)dlsym( g_vgui2Module, "CreateInterface" );
	if( !vgui2Factory )
	{
		NkLog( "VGui2_Startup: vgui2 sem CreateInterface" );
		return;
	}

	/* 3. GameUI itself */
	g_gameUIModule = NkLoadFromGameDir( "libGameUI.so" );
	if( !g_gameUIModule )
	{
		NkLog( "VGui2_Startup: Sys_LoadModule(GameUI) falhou" );
		return;
	}

	/* 4. Steam (non-fatal if it fails) */
	NkTrySteamApiInit();

	/* 5. factories + interface */
	g_gameUIFactory = (VGui2CreateInterfaceFn)dlsym( g_gameUIModule, "CreateInterface" );
	if( !g_gameUIFactory )
	{
		NkLog( "VGui2_Startup: um dos factories (this/GameUI) veio nulo" );
		return;
	}

	g_gameUI = g_gameUIFactory( "GameUI007", NULL );
	if( !g_gameUI )
	{
		NkLog( "VGui2_Startup: factory nao resolveu GameUI007" );
		return;
	}

	/* 6. host-side interface set (paint + input dispatch) */
	VGui2CreateInterfaceFn factories[3] = { vgui2Factory, fsFactory, g_gameUIFactory };
	int have = VGui2GlueInit( factories, 3, "nextclient" );
	NkLog( "VGui2_Startup: interfaces do host = %d/10", have );

	/* 7. BaseUI::Initialize(factories, 3) and BaseUI::Start(engfuncs, 0, ...)
	 * GameUI resolves its own VGUI2 interfaces from this same factory list. */
	typedef void (*InitializeFn)( void *, VGui2CreateInterfaceFn *, int );
	typedef void (*StartFn)( void *, void *, int, void * );

	void **vtbl = *(void ***)g_gameUI;

	NkLog( "VGui2_Startup: chegou ate Initialize/Start" );
	( (InitializeFn)vtbl[2] )( g_gameUI, factories, 3 ); /* slot 2: Initialize */
	( (StartFn)vtbl[6] )( g_gameUI, g_engfuncs, 0, NULL ); /* slot 6: Start */

	if( g_vgui2.surface )
		ISurface::SetLanguage( g_vgui2.surface, "english" );
}

/* --------------------------------------------------------------------- */
/* exported: InitAPI + the VGui2_* entry points the engine uses          */
/* --------------------------------------------------------------------- */

/* --------------------------------------------------------------------- */
/* exported entry points                                                 */
/*                                                                       */
/*   InitAPI( legacy_vguiapi_t * )   <- what the shipped engine calls    */
/*   InitAPIEx( vgui2_host_api_t * ) <- our extended contract (optional) */
/* --------------------------------------------------------------------- */

extern "C" NK_EXPORT void InitAPI( legacy_vguiapi_t *api )
{
	NkLogOpen();

	if( !api )
	{
		NkLog( "VGui2_Startup: InitAPI recebeu api nulo" );
		return;
	}

	/* The engine already zeroed the whole struct and filled the *engine* half
	 * (DrawInit .. GetKeyModifiers) from gLegacyEngfuncs. Only touch the
	 * support half, exactly like freevgui's platform/xash3d-fwgs/app.cpp. */
	api->Startup = NkStartup;
	api->Shutdown = []() { VGui2GlueShutdown(); };
	api->GetPanel = []() -> void * { return g_vgui2.panel; };
	api->Paint = []() { VGui2GluePaint(); };
	api->Mouse = []( enum VGUI_MouseAction action, int code ) { VGui2Mouse( (int)action, code ); };
	api->Key = []( enum VGUI_KeyAction action, enum VGUI_KeyCode code ) { VGui2Key( (int)action, (int)code ); };
	api->MouseMove = []( int x, int y ) { VGui2MouseMove( x, y ); };
	api->TextInput = []( const char *text ) { VGui2TextInput( text ); };
}

/*
 * Extended entry point for our own engine loader (port/engine/vgui2_host.c).
 * The reference host has no equivalent: it gets the client lib path and the
 * engine function table from its own build-time knowledge. Keeping this as a
 * *second* export means the stock contract above stays byte-identical, and a
 * loader can prefer InitAPIEx when the module provides it.
 */
extern "C" NK_EXPORT void InitAPIEx( vgui2_host_api_t *api )
{
	NkLogOpen();

	if( !api )
	{
		NkLog( "VGui2_Startup: InitAPIEx recebeu api nulo" );
		return;
	}

	memset( api, 0, sizeof( *api ));

	api->Startup = []( const char *clientlib, int width, int height, void *engfuncs ) {
		g_clientlib = clientlib;
		g_engfuncs = engfuncs;
		NkStartup( width, height );
	};
	api->Shutdown = []() { VGui2GlueShutdown(); };
	api->Paint = []() { VGui2GluePaint(); };
	api->GetPanel = []() -> void * { return g_vgui2.panel; };
	api->ActivateGameUI = GameUIActivate;
	api->HideGameUI = GameUIHide;
	api->IsGameUIActive = IsGameUIActive;

	api->Mouse = []( int action, int code ) { VGui2Mouse( action, code ); };
	api->Key = []( int action, int code ) { VGui2Key( action, code ); };
	api->MouseMove = []( int x, int y ) { VGui2MouseMove( x, y ); };
	api->TextInput = []( const char *text ) { VGui2TextInput( text ); };
}

extern "C" void VGui2_GameUIActivate( void ) { GameUIActivate(); }
extern "C" void VGui2_GameUIHide( void ) { GameUIHide(); }
extern "C" int  VGui2_IsGameUIActive( void ) { return IsGameUIActive(); }
extern "C" int  VGui2_IsActive( void ) { return VGui2IsActive(); }
extern "C" int  VGui2_NeedKeyboard( void ) { return VGui2NeedKeyboard(); }
extern "C" void VGui2_Mouse( int action, int code ) { VGui2Mouse( action, code ); }
extern "C" void VGui2_MouseMove( int x, int y ) { VGui2MouseMove( x, y ); }
extern "C" void VGui2_Key( int action, int code ) { VGui2Key( action, code ); }
extern "C" void VGui2_TextInput( const char *text ) { VGui2TextInput( text ); }
extern "C" void VGui2_Paint( void ) { VGui2GluePaint(); }
extern "C" void VGui2_Shutdown( void ) { VGui2GlueShutdown(); }
