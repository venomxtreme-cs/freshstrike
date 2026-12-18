#include "vgui2_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__ANDROID__)
#include <android/log.h>
#endif

#include <goldsrc/client_api.h>

static FILE *g_log;
static goldsrc::cl_enginefunc_t *g_logEngfuncs;

extern "C" void NkLogSetEngine( void *engfuncs )
{
	g_logEngfuncs = (goldsrc::cl_enginefunc_t *)engfuncs;
}

extern "C" void NkLogOpen( void )
{
	if( g_log )
		return;

	const char *basedir = getenv( "XASH3D_BASEDIR" );
	char path[1024];

	if( basedir && *basedir )
		snprintf( path, sizeof( path ), "%s/nextclient_gameui.log", basedir );
	else
		snprintf( path, sizeof( path ), "/sdcard/xash/nextclient_gameui.log" );

	g_log = fopen( path, "a" );
	if( !g_log )
	{
		snprintf( path, sizeof( path ), "/sdcard/xash/nextclient_gameui.log" );
		g_log = fopen( path, "a" );
	}
}

extern "C" void NkLog( const char *fmt, ... )
{
	char buf[1024];
	va_list ap;

	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );

	if( g_log )
	{
		fprintf( g_log, "%s\n", buf );
		fflush( g_log );
	}

#if defined(__ANDROID__)
	__android_log_print( ANDROID_LOG_INFO, "NextClient", "%s", buf );
#endif

	if( g_logEngfuncs && g_logEngfuncs->Con_Printf )
		g_logEngfuncs->Con_Printf( "[GameUI] %s\n", buf );
}
