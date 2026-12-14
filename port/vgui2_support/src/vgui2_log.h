/*
 * vgui2_log.h - the one logger every host translation unit shares
 *
 * The shipped host writes to <XASH3D_BASEDIR>/nextclient_gameui.log (fallback
 * /sdcard/xash/). Keeping the same file and the same step strings makes a port
 * log directly comparable with the reference build's log.
 */

#ifndef FRESHSTRIKE_VGUI2_LOG_H
#define FRESHSTRIKE_VGUI2_LOG_H

void NkLogOpen( void );
void NkLog( const char *fmt, ... );

#endif /* FRESHSTRIKE_VGUI2_LOG_H */
