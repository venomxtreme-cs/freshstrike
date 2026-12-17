/*
 * vgui2_startup.cpp - exported entry points of the typed VGUI2/GameUI host
 *
 * Exports:
 *   GetVGUISupportAPI              (vgui_support_api_t draw callbacks)
 *   InitAPI                        (stock legacy_vguiapi_t support half)
 *   InitAPIEx                      (extended vgui2_host_api_t)
 *   Vgui2_NextEngineMiniFactory    (stubbed NextClient engine_mini factory)
 *
 * Everything else stays hidden (-fvisibility=hidden).
 */
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "host_runtime.h"
#include "vgui2_glue.h"
#include "vgui2_input.h"
#include "vgui2_log.h"
#include "nk_export.h"
#include "vgui2_host.h"

extern "C" NK_EXPORT int GetVGUISupportAPI( int version, vgui_support_interface_t *pFunctionTable, const vgui_support_api_t *engfuncs )
{
	NkLogOpen();
	if( version < 1 )
		return 0;
	HostSetDrawApi( version, pFunctionTable, engfuncs );
	NkLog( "GetVGUISupportAPI: version=%d table=%p engfuncs=%p", version, (void *)pFunctionTable, (const void *)engfuncs );
	return VGUI_SUPPORT_API_VERSION;
}

extern "C" NK_EXPORT void InitAPI( legacy_vguiapi_t *api )
{
	NkLogOpen();
	if( !api )
		return;
	api->Startup = []( int width, int height ) { HostStartupLibrary( nullptr, width, height, g_host.engfuncs ); };
	api->Shutdown = []() { HostShutdown(); };
	api->GetPanel = []() -> void * { return (void *)(uintptr_t)g_host.rootPanel; };
	api->Paint = []() { HostPaint(); };
	api->Mouse = []( enum VGUI_MouseAction action, int code ) { HostMouse((int)action, code ); };
	api->Key = []( enum VGUI_KeyAction action, enum VGUI_KeyCode code ) { HostKey((int)action, (int)code ); };
	api->MouseMove = []( int x, int y ) { HostMouseMove( x, y ); };
	api->TextInput = []( const char *text ) { HostTextInput( text ); };
}

static void HostConsolePrintf( const char *fmt, ... )
{
	if( !g_host.gameConsole || !g_host.gameConsoleInitialized )
		return;
	if( !fmt )
		return;

	char buf[1024];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );
	g_host.gameConsole->Printf( "%s", buf );
}

extern "C" NK_EXPORT void InitAPIEx( vgui2_host_api_t *api )
{
	NkLogOpen();
	if( !api )
		return;
	memset( api, 0, sizeof( *api ));

	api->Startup = []( const char *clientlib, int width, int height, void *engfuncs ) {
		HostStartupLibrary( clientlib, width, height, engfuncs );
	};
	api->Shutdown = []() { HostShutdown(); };
	api->Paint = []() { HostPaint(); };
	api->GetPanel = []() -> void * { return (void *)(uintptr_t)g_host.rootPanel; };
	api->ActivateGameUI = []() { HostActivateGameUI(); };
	api->HideGameUI = []() { HostHideGameUI(); };
	api->IsGameUIActive = []() -> int { return HostIsGameUIActive(); };
	api->Mouse = []( int action, int code ) { HostMouse( action, code ); };
	api->Key = []( int action, int code ) { HostKey( action, code ); };
	api->MouseMove = []( int x, int y ) { HostMouseMove( x, y ); };
	api->TextInput = []( const char *text ) { HostTextInput( text ); };
	api->ShowConsole = []() {
		if( g_host.gameConsole )
			g_host.gameConsole->Activate();
	};
	api->HideConsole = []() {
		if( g_host.gameConsole )
			g_host.gameConsole->Hide();
	};
	api->ClearConsole = []() {
		if( g_host.gameConsole )
			g_host.gameConsole->Clear();
	};
	api->ConsolePrintf = HostConsolePrintf;
	api->LoadingStarted = []( const char *type, const char *name ) {
		if( g_host.gameUI && g_host.gameUIStarted )
			g_host.gameUI->LoadingStarted( type, name );
	};
	api->LoadingFinished = []( const char *type, const char *name ) {
		if( g_host.gameUI && g_host.gameUIStarted )
			g_host.gameUI->LoadingFinished( type, name );
	};
	api->IsStarted = []() -> int { return g_host.started ? 1 : 0; };
}

extern "C" NK_EXPORT void *Vgui2_NextEngineMiniFactory( const char *name, int *returnCode )
{
	(void)name;
	if( returnCode )
		*returnCode = 1;
	return nullptr;
}
