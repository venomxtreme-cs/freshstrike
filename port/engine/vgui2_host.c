/*
 * vgui2_host.c - engine-side loader for the NextClient GameUI host
 *
 * Engine usage:
 *
 *   // Host_Init(), after the filesystem and the game directory are ready:
 *   setenv( "XASH3D_BASEDIR",    engine_basedir, 1 );
 *   setenv( "XASH3D_GAMELIBDIR", gamelibdir, 1 );
 *   VGui2_LoadHost( "libvgui2_support.so", gamelibdir,
 *                   GameUI_path, &cl_engfuncs, vid_width, vid_height );
 *
 *   // each frame, after the 2D menu decided not to draw:
 *   VGui2_Frame();
 *
 *   // input path (before the 2D menu consumes the key):
 *   if( VGui2_IsActive( )) { VGui2_HandleKey(...); return; }
 *
 *   // shutdown:
 *   VGui2_UnloadHost();
 *
 * Two contracts are supported, because the shipped module only has the stock one:
 *
 *   1. InitAPIEx( vgui2_host_api_t * )  - ours, extra parameters + GameUI
 *                                         activation helpers (port/vgui2_support)
 *   2. InitAPI( legacy_vguiapi_t * )    - the stock Xash3D VGUI support struct
 *                                         (engine/vgui_api.h), which is what the
 *                                         reference libxash.so calls and what any
 *                                         third-party support library exports
 *
 * The loader prefers (1) when the module has it and falls back to (2), so the
 * same engine build can load both our host and the reference one.
 */

#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vgui_api.h"	// legacy_vguiapi_t (stock layout, Do not reorder)
#include "vgui2_host.h"

typedef void (*InitAPIFn)( vgui2_host_api_t *api );
typedef void (*LegacyInitAPIFn)( legacy_vguiapi_t *api );

static void *g_module = NULL;
static vgui2_host_api_t g_api;
static legacy_vguiapi_t g_legacy;
static int g_loaded = 0;
static int g_legacyMode = 0;

/* Xash VGUI key codes are the same enum order as vgui_api.h VGUI_KeyCode, so a
 * direct cast is enough; the helper keeps that assumption in one place. */
static int MapKey( int xashKey ) { return xashKey; }

int VGui2_LoadHost( const char *moduleName, const char *gamelibdir,
	const char *clientlib, void *engfuncs, int width, int height )
{
	InitAPIFn initAPIEx = NULL;
	LegacyInitAPIFn initAPI = NULL;

	if( g_loaded )
		return 0;

	if( gamelibdir && *gamelibdir )
		setenv( "XASH3D_GAMELIBDIR", gamelibdir, 1 );

	g_module = dlopen( moduleName, RTLD_NOW | RTLD_GLOBAL );
	if( !g_module )
	{
		Con_Printf( S_ERROR "Failed to load vgui2_support library: %s\n", dlerror( ));
		return -1;
	}

	initAPIEx = (InitAPIFn)dlsym( g_module, "InitAPIEx" );

	if( initAPIEx )
	{
		memset( &g_api, 0, sizeof( g_api ));
		initAPIEx( &g_api );

		if( !g_api.Startup )
		{
			Con_Printf( S_ERROR "vgui2_support: InitAPIEx did not provide Startup()\n" );
			dlclose( g_module );
			g_module = NULL;
			return -3;
		}

		g_legacyMode = 0;
		g_loaded = 1;
		g_api.Startup( clientlib, width, height, engfuncs );
		return 0;
	}

	/* stock path: exactly what vgui_draw.c does (VGui_ProbeLegacyAPI) */
	initAPI = (LegacyInitAPIFn)dlsym( g_module, "InitAPI" );
	if( !initAPI )
	{
		Con_Printf( S_ERROR "Failed to find InitAPI entry point in vgui2_support module\n" );
		dlclose( g_module );
		g_module = NULL;
		return -2;
	}

	memset( &g_legacy, 0, sizeof( g_legacy ));
	initAPI( &g_legacy );

	if( !g_legacy.Startup )
	{
		Con_Printf( S_ERROR "vgui2_support: InitAPI did not provide Startup()\n" );
		return -3;
	}

	g_legacy.initialized = 1;
	g_legacyMode = 1;
	g_loaded = 1;

	/* the legacy contract only carries width/height; the module reads the game
	 * directory from XASH3D_GAMELIBDIR and has no engine function table */
	g_legacy.Startup( width, height );

	return 0;
}

void VGui2_UnloadHost( void )
{
	if( !g_loaded )
		return;

	if( g_legacyMode )
	{
		if( g_legacy.Shutdown )
			g_legacy.Shutdown( );
		memset( &g_legacy, 0, sizeof( g_legacy ));
	}
	else
	{
		if( g_api.Shutdown )
			g_api.Shutdown( );
		memset( &g_api, 0, sizeof( g_api ));
	}

	g_loaded = 0;
	g_legacyMode = 0;

	if( g_module )
	{
		dlclose( g_module );
		g_module = NULL;
	}
}

const vgui2_host_api_t *VGui2_Host( void )
{
	return ( g_loaded && !g_legacyMode ) ? &g_api : NULL;
}

int VGui2_IsLegacy( void )
{
	return g_loaded && g_legacyMode;
}

int VGui2_IsActive( void )
{
	if( !g_loaded )
		return 0;

	/* the legacy struct has no "is GameUI active" entry: the engine keeps that
	 * state itself (see VGui_ActivateGameUI2 in the patch set) */
	if( g_legacyMode )
		return 0;

	return g_api.IsGameUIActive ? g_api.IsGameUIActive( ) : 0;
}

void VGui2_Frame( void )
{
	if( !g_loaded )
		return;

	if( g_legacyMode )
	{
		if( g_legacy.Paint )
			g_legacy.Paint( );
	}
	else if( g_api.Paint )
	{
		g_api.Paint( );
	}
}

int VGui2_HandleKey( int down, int keynum, int unicode )
{
	(void)unicode;

	if( !g_loaded )
		return 0;

	/* VGUI_KeyAction: KA_TYPED=0, KA_PRESSED=1, KA_RELEASED=2 */
	if( g_legacyMode )
	{
		if( !g_legacy.Key )
			return 0;
		g_legacy.Key( down ? KA_PRESSED : KA_RELEASED, (enum VGUI_KeyCode)MapKey( keynum ));
		return 1;
	}

	if( !g_api.Key )
		return 0;

	g_api.Key( down ? 1 : 2, MapKey( keynum ));
	return 1;
}

int VGui2_HandleMouse( int down, int button, int x, int y )
{
	if( !g_loaded )
		return 0;

	if( g_legacyMode )
	{
		if( g_legacy.MouseMove )
			g_legacy.MouseMove( x, y );
		if( g_legacy.Mouse )
			g_legacy.Mouse( down ? MA_PRESSED : MA_RELEASED, button );
		return 1;
	}

	if( g_api.MouseMove )
		g_api.MouseMove( x, y );

	if( g_api.Mouse )
		g_api.Mouse( down ? 0 : 1, button );	/* MA_PRESSED=0, MA_RELEASED=1 */

	return 1;
}
