/*
 * vgui2_log.h - the one logger every host translation unit shares
 *
 * The shipped host writes to <XASH3D_BASEDIR>/nextclient_gameui.log (fallback
 * /sdcard/xash/). Keeping the same file and the same step strings makes a port
 * log directly comparable with the reference build's log.  Once the engine
 * callback table is known, lines are also mirrored to the engine console/log
 * so failures show up in engine.log even when the file cannot be pulled.
 *
 * NkLog is exported with C linkage so the dynamically loaded GameUI/vgui2
 * libraries can find it through dlsym(RTLD_DEFAULT, "NkLog") even though the
 * rest of libvgui2_support.so is hidden.
 */

#ifndef FRESHSTRIKE_VGUI2_LOG_H
#define FRESHSTRIKE_VGUI2_LOG_H

#if defined(__GNUC__)
#define NK_LOG_EXPORT __attribute__((visibility("default")))
#else
#define NK_LOG_EXPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

NK_LOG_EXPORT void NkLogOpen( void );
NK_LOG_EXPORT void NkLogSetEngine( void *engfuncs );
NK_LOG_EXPORT void NkLog( const char *fmt, ... );

#ifdef __cplusplus
}
#endif

#endif /* FRESHSTRIKE_VGUI2_LOG_H */
