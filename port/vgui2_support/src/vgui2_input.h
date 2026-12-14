/*
 * vgui2_input.h - engine input -> VGUI2 dispatch
 *
 * Reconstructed from the shipped host (libvgui2_support.so):
 *   VGui2_Mouse      @ 0x6a728   VGui2_MouseMove @ 0x6a81c
 *   VGui2_Key        @ 0x69f58   VGui2_TextInput @ 0x69d60
 *   VGui2_IsActive   @ 0x6a894   VGui2_NeedKeyboard @ 0x6a860
 *   NkKeyCodeToChar  @ 0x6a55c   (jump table decoded byte-for-byte)
 *
 * The frame counter the reference keeps at 0xa74 is written by the engine; call
 * VGui2InputSetFrameTime() once per frame so the repeat/quote guards behave.
 */

#ifndef FRESHSTRIKE_VGUI2_INPUT_H
#define FRESHSTRIKE_VGUI2_INPUT_H

#include <stdint.h>

void VGui2InputSetFrameTime( uint32_t ticks );
void VGui2InputSetSuppressText( bool suppress );

int  VGui2IsActive( void );
int  VGui2NeedKeyboard( void );

void VGui2MouseMove( int x, int y );
void VGui2Mouse( int action, int code );
void VGui2Key( int action, int code );
void VGui2TextInput( const char *text );

/* exposed for tests: vgui2::KeyCode -> character, with US shift mapping */
uint32_t NkKeyCodeToChar( int code, bool shift );

#endif /* FRESHSTRIKE_VGUI2_INPUT_H */
