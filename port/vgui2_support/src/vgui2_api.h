/*
 * vgui2_api.h - the slice of VGUI2 the host actually calls
 *
 * We do NOT compile vgui2 here. libvgui2.so owns the interface singletons
 * (VGUI_Surface026, VGUI_Panel007, VGUI_Input004, ...); the host only needs to
 * call a handful of their virtuals. Declaring 90+ virtuals per interface just to
 * reach one slot is error-prone, so every call below goes through the object's
 * vtable at a byte offset, and the name of the target is in a comment.
 *
 * OFFSET RULE (this is where it is easy to be wrong):
 *   A vtable symbol in the ELF starts with [offset-to-top][typeinfo], so
 *   object-relative offset = slot_index * 8 (the vptr points past the header).
 *   REVERSED/tools/vtable_map.py prints vtable-memory offsets (+0x010, +0x018, ...),
 *   which are 16 bytes larger than the object-relative value. Every offset below
 *   is object-relative and was cross-checked against both the mapped vtable and
 *   the reference host's disassembly (which loads [x0] then [x8, #offset]).
 *
 * Verified from libvgui2.so (CS16Client_1.35-bb60674) and from the shipped host
 * libvgui2_support.so (Xash3D_FWGS_0.21-a4d4155):
 *
 *   CVGui         slot 2 Init, 3 Shutdown, 4 Start, 5 Stop, 6 IsRunning,
 *                 7 RunFrame, 16 MarkPanelForDeletion, 19 PostMessage
 *   SurfaceNext   slot 2 Shutdown, 3 RunFrame, 4 GetEmbeddedPanel,
 *                 5 SetEmbeddedPanel, 10 DrawFilledRect, 12 DrawLine,
 *                 33 GetScreenSize, 47 IsCursorVisible, 84 CalculateMouseVisible,
 *                 85 NeedKBInput, 87 SurfaceGetCursorPos, 92 SetLanguage
 *   CInputWin32   slot 5 GetFocus, 6 GetMouseOver, 16 IsKeyDown,
 *                 26..34 InternalCursorMoved/MousePressed/MouseDouble/
 *                 MouseReleased/MouseWheeled/KeyCodePressed/KeyCodeTyped/
 *                 KeyTyped/KeyCodeReleased
 *   VPanelWrapper slot 16 IsVisible, 18 GetChildCount, 19 GetChild, 38 GetClassName
 *
 * Interface layout facts used here:
 *   - the interface objects come from CreateInterface() of libvgui2.so
 *   - vgui2::KeyCode is one greater than Xash's VGUI_KeyCode for every key
 *     (verified from the shipped host: it passes `code + 1` to inputinternal)
 *   - each module (libGameUI.so, and the host) carries its own copy of vgui2's
 *     panel.cpp/panel controls, so no vgui2::Panel symbols are exported anywhere
 */

#ifndef FRESHSTRIKE_VGUI2_API_H
#define FRESHSTRIKE_VGUI2_API_H

#include <stddef.h>

typedef unsigned long VPANEL;
typedef int HKeySymbol;

/* vgui_api.h VGUI_KeyAction (DWARF: VGUI_KeyAction) */
enum VGui2KeyAction
{
	KA_TYPED = 0,
	KA_PRESSED = 1,
	KA_RELEASED = 2
};

/* vgui_api.h VGUI_KeyCode - values from the reference host's DWARF */
enum VGui2XashKeyCode
{
	VK_SPACE = 0x40,
	VK_BACKSPACE = 0x41,
	VK_TAB = 0x42,
	VK_CAPSLOCK = 0x43,
	VK_NUMLOCK = 0x44,
	VK_ESCAPE = 0x45,
	VK_INSERT = 0x47,
	VK_DELETE = 0x48,
	VK_HOME = 0x49,
	VK_END = 0x4A,
	VK_PAGEUP = 0x4B,
	VK_PAGEDOWN = 0x4C,
	VK_LSHIFT = 0x4E,
	VK_RSHIFT = 0x4F,
	VK_LALT = 0x50,
	VK_RALT = 0x51,
	VK_LCONTROL = 0x52,
	VK_RCONTROL = 0x53,
	VK_UP = 0x57,
	VK_LEFT = 0x58,
	VK_DOWN = 0x59,
	VK_RIGHT = 0x5A,
	VK_F1 = 0x5B,
	VK_F12 = 0x66,
	VK_XBUTTON_A = 0x72,
	VK_XBUTTON_B = 0x73,
	VK_XBUTTON_X = 0x74,
	VK_XBUTTON_Y = 0x75,
	VK_XBUTTON_BLACK = 0x76,
	VK_XBUTTON_WHITE = 0x77
};

/* vgui2::KeyCode - only the values the host passes to IsKeyDown() */
enum VGui2KeyCode
{
	KC_LSHIFT = 0x4F,
	KC_RSHIFT = 0x50,
	KC_LALT = 0x51,
	KC_RALT = 0x52,
	KC_LCONTROL = 0x53,
	KC_RCONTROL = 0x54
};

/* vgui_api.h VGUI_MouseAction (the order the shipped host switches on) */
enum VGui2MouseAction
{
	MA_PRESSED = 0,
	MA_RELEASED = 1,
	MA_DOUBLE = 2,
	MA_WHEEL = 3
};

/* vgui_api.h VGUI_MouseCode */
enum VGui2MouseCode
{
	MOUSE_LEFT = 0,
	MOUSE_RIGHT = 1,
	MOUSE_MIDDLE = 2,
	MOUSE_WHEEL_UP = 3,
	MOUSE_WHEEL_DOWN = 4
};

/* ---------------------------------------------------------------------- */
/* vtable dispatch                                                        */
/* ---------------------------------------------------------------------- */

template <typename Fn>
inline Fn VGui2Vt( void *object, size_t byteOffset ) noexcept
{
	void **vtable = *(void ***)object;
	return (Fn)vtable[byteOffset / sizeof( void * )];
}

/* IVGui - "vtable for CVGui" in libvgui2.so */
struct IVGui
{
	static void Init( void *self, void **factories, int count ) { VGui2Vt<void (*)( void *, void **, int )>( self, 0x10 )( self, factories, count ); }
	static void Shutdown( void *self ) { VGui2Vt<void (*)( void * )>( self, 0x18 )( self ); }
	static void Start( void *self ) { VGui2Vt<void (*)( void * )>( self, 0x20 )( self ); }
	static void Stop( void *self ) { VGui2Vt<void (*)( void * )>( self, 0x28 )( self ); }
	static bool IsRunning( void *self ) { return VGui2Vt<bool (*)( void * )>( self, 0x30 )( self ); }
	static void RunFrame( void *self ) { VGui2Vt<void (*)( void * )>( self, 0x38 )( self ); }
	static void MarkPanelForDeletion( void *self, VPANEL panel ) { VGui2Vt<void (*)( void *, VPANEL )>( self, 0x80 )( self, panel ); }
};

/* ISurface - "vtable for SurfaceNext" in libvgui2.so */
struct ISurface
{
	static void Shutdown( void *self ) { VGui2Vt<void (*)( void * )>( self, 0x10 )( self ); }
	static void RunFrame( void *self ) { VGui2Vt<void (*)( void * )>( self, 0x18 )( self ); }
	static VPANEL GetEmbeddedPanel( void *self ) { return VGui2Vt<VPANEL (*)( void * )>( self, 0x20 )( self ); }
	static void SetEmbeddedPanel( void *self, VPANEL panel ) { VGui2Vt<void (*)( void *, VPANEL )>( self, 0x28 )( self, panel ); }
	static void GetScreenSize( void *self, int &w, int &h ) { VGui2Vt<void (*)( void *, int *, int * )>( self, 0x108 )( self, &w, &h ); }
	static bool IsCursorVisible( void *self ) { return VGui2Vt<bool (*)( void * )>( self, 0x178 )( self ); }
	static bool CalculateMouseVisible( void *self ) { return VGui2Vt<bool (*)( void * )>( self, 0x2A0 )( self ); }
	static bool NeedKBInput( void *self ) { return VGui2Vt<bool (*)( void * )>( self, 0x2A8 )( self ); }
	static void SetLanguage( void *self, const char *language ) { VGui2Vt<void (*)( void *, const char * )>( self, 0x2E0 )( self, language ); }
};

/* IInput - the IInput part of "vtable for CInputWin32" */
struct IInput
{
	static VPANEL GetFocus( void *self ) { return VGui2Vt<VPANEL (*)( void * )>( self, 0x28 )( self ); }
	static VPANEL GetMouseOver( void *self ) { return VGui2Vt<VPANEL (*)( void * )>( self, 0x30 )( self ); }
	static bool IsKeyDown( void *self, int code ) { return VGui2Vt<bool (*)( void *, int )>( self, 0x80 )( self, code ); }
};

/* IInputInternal - the IInputInternal part of the same CInputWin32 object */
struct IInputInternal
{
	static void InternalCursorMoved( void *self, int x, int y ) { VGui2Vt<void (*)( void *, int, int )>( self, 0xD0 )( self, x, y ); }
	static void InternalMousePressed( void *self, int code ) { VGui2Vt<void (*)( void *, int )>( self, 0xD8 )( self, code ); }
	static void InternalMouseDoublePressed( void *self, int code ) { VGui2Vt<void (*)( void *, int )>( self, 0xE0 )( self, code ); }
	static void InternalMouseReleased( void *self, int code ) { VGui2Vt<void (*)( void *, int )>( self, 0xE8 )( self, code ); }
	static void InternalMouseWheeled( void *self, int delta ) { VGui2Vt<void (*)( void *, int )>( self, 0xF0 )( self, delta ); }
	static void InternalKeyCodePressed( void *self, int code ) { VGui2Vt<void (*)( void *, int )>( self, 0xF8 )( self, code ); }
	static void InternalKeyCodeTyped( void *self, int code ) { VGui2Vt<void (*)( void *, int )>( self, 0x100 )( self, code ); }
	static void InternalKeyTyped( void *self, unsigned int ch ) { VGui2Vt<void (*)( void *, unsigned int )>( self, 0x108 )( self, ch ); }
	static void InternalKeyCodeReleased( void *self, int code ) { VGui2Vt<void (*)( void *, int )>( self, 0x110 )( self, code ); }
};

/* IPanel - "vtable for VPanelWrapper" */
struct IPanel
{
	static bool IsVisible( void *self, VPANEL panel ) { return VGui2Vt<bool (*)( void *, VPANEL )>( self, 0x80 )( self, panel ); }
	static int GetChildCount( void *self, VPANEL panel ) { return VGui2Vt<int (*)( void *, VPANEL )>( self, 0x90 )( self, panel ); }
	static VPANEL GetChild( void *self, VPANEL panel, int index ) { return VGui2Vt<VPANEL (*)( void *, VPANEL, int )>( self, 0x98 )( self, panel, index ); }
	static const char *GetClassName( void *self, VPANEL panel ) { return VGui2Vt<const char *(*)( void *, VPANEL )>( self, 0x130 )( self, panel ); }
	static void PaintTraverse( void *self, VPANEL panel, bool forceRepaint, bool allowForce ) { VGui2Vt<void (*)( void *, VPANEL, bool, bool )>( self, 0x150 )( self, panel, forceRepaint, allowForce ); }
};

#endif /* FRESHSTRIKE_VGUI2_API_H */
