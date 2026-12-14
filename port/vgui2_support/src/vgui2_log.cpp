#include "vgui2_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static FILE *g_log;

void NkLogOpen( void )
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

void NkLog( const char *fmt, ... )
{
	if( !g_log )
		return;

	va_list ap;
	va_start( ap, fmt );
	vfprintf( g_log, fmt, ap );
	va_end( ap );
	fputc( '\n', g_log );
	fflush( g_log );
}
