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
 */

#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vgui2_host.h"

typedef void (*InitAPIFn)( vgui2_host_api_t *api );

static void *g_module = NULL;
static vgui2_host_api_t g_api;
static int g_loaded = 0;

/* Xash VGUI key codes are the same enum order as vgui_api.h VGUI_KeyCode, so a
 * direct cast is enough; the helper is here to keep that assumption in one place. */
static int MapKey( int xashKey ) { return xashKey; }

int VGui2_LoadHost( const char *moduleName, const char *gamelibdir,
	const char *clientlib, void *engfuncs, int width, int height )
{
	InitAPIFn initAPI;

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

	initAPI = (InitAPIFn)dlsym( g_module, "InitAPI" );
	if( !initAPI )
	{
		Con_Printf( S_ERROR "Failed to find InitAPI entry point in vgui2_support module\n" );
		dlclose( g_module );
		g_module = NULL;
		return -2;
	}

	memset( &g_api, 0, sizeof( g_api ));
	initAPI( &g_api );

	if( !g_api.Startup )
	{
		Con_Printf( S_ERROR "vgui2_support: InitAPI did not provide Startup()\n" );
		return -3;
	}

	g_loaded = 1;
	g_api.Startup( clientlib, width, height, engfuncs );

	return 0;
}

void VGui2_UnloadHost( void )
{
	if( !g_loaded )
		return;

	if( g_api.Shutdown )
		g_api.Shutdown( );

	memset( &g_api, 0, sizeof( g_api ));
	g_loaded = 0;

	if( g_module )
	{
		dlclose( g_module );
		g_module = NULL;
	}
}

const vgui2_host_api_t *VGui2_Host( void )
{
	return g_loaded ? &g_api : NULL;
}

int VGui2_IsActive( void )
{
	return ( g_loaded && g_api.IsGameUIActive ) ? g_api.IsGameUIActive( ) : 0;
}

void VGui2_Frame( void )
{
	if( g_loaded && g_api.Paint )
		g_api.Paint( );
}

int VGui2_HandleKey( int down, int keynum, int unicode )
{
	(void)unicode;

	if( !g_loaded || !g_api.Key )
		return 0;

	/* VGUI_KeyAction: KA_TYPED=0, KA_PRESSED=1, KA_RELEASED=2 */
	g_api.Key( down ? 1 : 2, MapKey( keynum ));
	return 1;
}

int VGui2_HandleMouse( int down, int button, int x, int y )
{
	if( !g_loaded )
		return 0;

	if( g_api.MouseMove )
		g_api.MouseMove( x, y );

	if( g_api.Mouse )
		g_api.Mouse( down ? 0 : 1, button );	/* MA_PRESSED=0, MA_RELEASED=1 */

	return 1;
}
