/*
 * nk_gameui_log.h - header-only diagnostics logger for libvgui2/libGameUI.
 *
 * Both libraries are loaded by the typed libvgui2_support.so host, which
 * exports NkLog with C linkage. Resolving it through dlsym keeps the linker
 * contract loose (old nk_export.h stays untouched) while still landing the
 * scheme/settings diagnostics in nextclient_gameui.log and logcat.
 *
 * If NkLog cannot be resolved, the message is appended directly to
 * <XASH3D_BASEDIR>/nextclient_gameui.log (fallback /sdcard/xash/) and mirrored
 * to logcat, so scheme loading never fails silently.
 */

#ifndef FRESHSTRIKE_NK_GAMEUI_LOG_H
#define FRESHSTRIKE_NK_GAMEUI_LOG_H

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <dlfcn.h>

#if defined(__ANDROID__)
#include <android/log.h>
#endif

typedef void (*NkGameUiLogFn)( const char *fmt, ... );

static inline NkGameUiLogFn NkGameUiResolveLog( void )
{
    static NkGameUiLogFn fn = NULL;

    if( !fn )
        fn = (NkGameUiLogFn)dlsym( RTLD_DEFAULT, "NkLog" );

    return fn;
}

static inline void NkGameUiLog( const char *fmt, ... )
{
    char buf[1024];
    va_list ap;
    NkGameUiLogFn fn;

    va_start( ap, fmt );
    vsnprintf( buf, sizeof( buf ), fmt, ap );
    va_end( ap );

    fn = NkGameUiResolveLog();
    if( fn )
    {
        fn( "%s", buf );
        return;
    }

#if defined(__ANDROID__)
    __android_log_print( ANDROID_LOG_INFO, "NextClientGameUI", "%s", buf );
#endif

    {
        static FILE *g_fallback = NULL;
        static int g_fallbackOpened = 0;

        if( !g_fallbackOpened )
        {
            const char *basedir = getenv( "XASH3D_BASEDIR" );
            char path[1024];

            g_fallbackOpened = 1;

            if( basedir && *basedir )
                snprintf( path, sizeof( path ), "%s/nextclient_gameui.log", basedir );
            else
                snprintf( path, sizeof( path ), "/sdcard/xash/nextclient_gameui.log" );

            g_fallback = fopen( path, "a" );
            if( !g_fallback )
            {
                snprintf( path, sizeof( path ), "/sdcard/xash/nextclient_gameui.log" );
                g_fallback = fopen( path, "a" );
            }
        }

        if( g_fallback )
        {
            fprintf( g_fallback, "%s\n", buf );
            fflush( g_fallback );
        }
    }
}

#endif /* FRESHSTRIKE_NK_GAMEUI_LOG_H */
