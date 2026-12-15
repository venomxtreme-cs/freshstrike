#include "vgui2_input.h"
#include "vgui2_api.h"
#include "vgui2_glue.h"
#include "vgui2_log.h"

/* Reference globals live at d3000+0xa70..0xa90:
 *   0xa70 byte  suppress text input
 *   0xa74 dword frame/now counter
 *   0xa7c dword last text char
 *   0xa80 dword last text char time
 *   0xa84 dword last key char
 *   0xa88 dword last key char time
 *   0xa90 ptr   last mouse-over panel (set on mouse release)
 *   0x3c8 dword time of the last backquote press
 */
namespace
{
struct InputState
{
	uint32_t now;
	uint32_t lastBackquote;
	uint32_t lastChar;
	uint32_t lastCharTime;
	uint32_t lastKeyChar;
	uint32_t lastKeyCharTime;
	VPANEL lastMouseOver;
	bool suppressText;
};

InputState g_input;
}

void VGui2InputSetFrameTime( uint32_t ticks )
{
	g_input.now = ticks;
}

void VGui2InputSetSuppressText( bool suppress )
{
	g_input.suppressText = suppress;
}

int VGui2IsActive( void )
{
	return g_vgui2Ready ? 1 : 0;
}

int VGui2NeedKeyboard( void )
{
	if( !g_vgui2.surface )
		return 0;

	ISurface::CalculateMouseVisible( g_vgui2.surface );
	return ISurface::NeedKBInput( g_vgui2.surface ) ? 1 : 0;
}

void VGui2MouseMove( int x, int y )
{
	if( !g_vgui2Ready || !g_vgui2.inputInternal )
		return;

	IInputInternal::InternalCursorMoved( g_vgui2.inputInternal, x, y );
}

void VGui2Mouse( int action, int code )
{
	if( !g_vgui2Ready || !g_vgui2.inputInternal )
		return;

	/* The reference refuses to dispatch while the cursor is hidden. */
	if( !g_vgui2.surface || !ISurface::IsCursorVisible( g_vgui2.surface ) )
		return;

	switch( action )
	{
	case MA_PRESSED:
		IInputInternal::InternalMousePressed( g_vgui2.inputInternal, code );
		break;

	case MA_RELEASED:
		IInputInternal::InternalMouseReleased( g_vgui2.inputInternal, code );
		/* reference: remember mouse-over panel and enter pad mode 6 */
		if( g_vgui2.input )
			g_input.lastMouseOver = IInput::GetMouseOver( g_vgui2.input );
		break;

	case MA_DOUBLE:
		IInputInternal::InternalMouseDoublePressed( g_vgui2.inputInternal, code );
		break;

	case MA_WHEEL:
		IInputInternal::InternalMouseWheeled( g_vgui2.inputInternal, code );
		break;

	default:
		break;
	}
}

/* NextClient's engine extends the VGUI key code range past KEY_LAST with the
 * gamepad buttons (values recovered from libvgui2_support.so's DWARF enum).
 * Stock engine/vgui_api.h stops at KEY_LAST, so the extras are declared here. */
enum NkGamepadKeyCode
{
	NN_VK_XBUTTON_A     = 0x72,
	NN_VK_XBUTTON_B     = 0x73,
	NN_VK_XBUTTON_X     = 0x74,
	NN_VK_XBUTTON_Y     = 0x75,
	NN_VK_XBUTTON_BLACK = 0x76,
	NN_VK_XBUTTON_WHITE = 0x77
};

/* The reference gamepad branch (VGui2_Key+0x2c): only press events of
 * XBUTTON_B / XBUTTON_BLACK / XBUTTON_WHITE enter the NK pad window machine,
 * which walks the panel tree (NkPad_JanelaDeCima/ NkPad_AchaAbas) and posts
 * "PressButton"/"PageTab"/"CloseFrameButtonPressed" KeyValues. That machine needs
 * the vendored vgui::App + panel layer, so it is not reimplemented here yet. */
static bool IsPadWindowKey( int code )
{
	return code == NN_VK_XBUTTON_B || code == NN_VK_XBUTTON_BLACK || code == NN_VK_XBUTTON_WHITE;
}

void VGui2Key( int action, int code )
{
	if( !g_vgui2Ready || !g_vgui2.surface || !g_vgui2.inputInternal )
		return;

	if( IsPadWindowKey( code ) )
	{
		if( action == KA_PRESSED )
			NkLog( "VGui2_Key: pad window key 0x%02x (NK pad machine not ported yet)", code );
		return;
	}

	/* Runs on every key, before any dispatch. */
	ISurface::CalculateMouseVisible( g_vgui2.surface );

	bool consoleVisible = false; /* VGui2_IsConsoleVisible(): set by the console API */
	bool focused = g_vgui2.input && IInput::GetFocus( g_vgui2.input ) != 0;
	bool needKb = ISurface::NeedKBInput( g_vgui2.surface ) != 0;

	/* The reference calls App::keyEvent(pressed, code+1, "") at App vtable +0x28
	 * when the console has no focus, no panel has focus and the surface does not
	 * want raw keyboard. A non-zero return means "handled, don't dispatch".
	 * vgui::App is not compiled into the host yet, so the hook is a no-op and we
	 * always dispatch - identical to "App returned 0". */
	bool appHandled = false;
	if( !consoleVisible && !focused && !needKb )
		appHandled = false;

	/* KA_TYPED is ignored: text arrives through VGui2TextInput(). */
	if( action == KA_RELEASED )
	{
		IInputInternal::InternalKeyCodeReleased( g_vgui2.inputInternal, code + 1 );
		return;
	}

	if( action != KA_PRESSED )
		return;

	/* vgui2::KeyCode 0x39 (backquote) timestamps the console double-tap detector. */
	if( code + 1 == 0x39 )
		g_input.lastBackquote = g_input.now;

	IInputInternal::InternalKeyCodePressed( g_vgui2.inputInternal, code + 1 );
	IInputInternal::InternalKeyCodeTyped( g_vgui2.inputInternal, code + 1 );

	/* No text while Ctrl is held (checked with vgui2 codes 0x53/0x54). */
	if( g_vgui2.input && ( IInput::IsKeyDown( g_vgui2.input, KC_LCONTROL ) ||
	                       IInput::IsKeyDown( g_vgui2.input, KC_RCONTROL ) ) )
		return;

	if( g_input.suppressText || appHandled )
		return;

	bool shift = false;
	if( g_vgui2.input )
		shift = IInput::IsKeyDown( g_vgui2.input, KC_LSHIFT ) != 0 ||
		        IInput::IsKeyDown( g_vgui2.input, KC_RSHIFT ) != 0;

	uint32_t ch = NkKeyCodeToChar( code + 1, shift );
	if( !ch )
		return;

	/* Drop the second half of a same-frame repeat pair (reference +0x560). */
	if( ch == g_input.lastKeyChar && ( g_input.now - g_input.lastKeyCharTime ) <= 1u )
		return;

	IInputInternal::InternalKeyTyped( g_vgui2.inputInternal, ch );
	g_input.lastKeyChar = ch;
	g_input.lastKeyCharTime = g_input.now;
}

void VGui2TextInput( const char *text )
{
	if( !text || !g_vgui2Ready || !g_vgui2.inputInternal )
		return;

	const unsigned char *p = (const unsigned char *)text;

	while( *p )
	{
		uint32_t cp;
		int extra;

		if( !( *p & 0x80 ) )
		{
			cp = *p;
			extra = 0;
		}
		else if( ( *p & 0xE0 ) == 0xC0 )
		{
			cp = *p & 0x1Fu;
			extra = 1;
		}
		else if( ( *p & 0xF0 ) == 0xE0 )
		{
			cp = *p & 0x0Fu;
			extra = 2;
		}
		else if( ( *p & 0xF8 ) == 0xF0 )
		{
			cp = *p & 0x07u;
			extra = 3;
		}
		else
		{
			p++; /* invalid lead byte */
			continue;
		}

		const unsigned char *q = p + 1;
		bool valid = true;

		for( int i = 0; i < extra; i++, q++ )
		{
			if( ( *q & 0xC0 ) != 0x80 )
			{
				valid = false;
				break;
			}
			cp = ( cp << 6 ) | ( *q & 0x3Fu );
		}

		if( !valid )
		{
			p++;
			continue;
		}

		p = q;

		/* Filters verified at VGui2_TextInput+0x190: dead keys and controls. */
		if( cp == 0x7E || cp == 0x60 || cp < 0x20 || cp == 0x7F )
			continue;

		/* A quote right after a backquote press is part of the console gesture. */
		if( cp == 0x27 && ( g_input.now - g_input.lastBackquote ) < 3u )
			continue;

		/* Same-frame duplicate suppression (reference +0x1c0). */
		if( cp == g_input.lastChar && ( g_input.now - g_input.lastCharTime ) <= 1u )
		{
			g_input.lastChar = 0;
			continue;
		}

		IInputInternal::InternalKeyTyped( g_vgui2.inputInternal, cp );
		g_input.lastChar = cp;
		g_input.lastCharTime = g_input.now;
	}
}

/* vgui2::KeyCode -> US character.
 *
 * Decoded from NkKeyCodeToChar @ 0x6a55c:
 *   0x0B..0x24  letters a..z / A..Z
 *   0x01..0x0A  digits 0..9, shifted table {')','!','@','#','$','%','^','&','*','('}
 *   0x25..0x41  keypad + punctuation jump table (read from 0x4e880)
 * Anything else is 0 (no character).
 */
uint32_t NkKeyCodeToChar( int code, bool shift )
{
	static const uint32_t digitsShifted[10] = { ')', '!', '@', '#', '$', '%', '^', '&', '*', '(' };

	int i = code - 0x0B;
	if( i >= 0 && i <= 0x19 )
		return (uint32_t)( ( shift ? 'A' : 'a' ) + i );

	i = code - 0x01;
	if( i >= 0 && i <= 9 )
		return shift ? digitsShifted[i] : (uint32_t)( code + 0x2F );

	switch( code )
	{
	case 0x25: return '0';                          /* KEY_PAD_0 */
	case 0x26: return '1';
	case 0x27: return '2';
	case 0x28: return '3';
	case 0x29: return '4';
	case 0x2A: return '5';
	case 0x2B: return '6';
	case 0x2C: return '7';
	case 0x2D: return '8';
	case 0x2E: return '9';
	case 0x2F: return '/';
	case 0x30: return '*';
	case 0x31: return '-';
	case 0x32: return '+';
	case 0x33: return 0;                            /* KEY_PAD_ENTER */
	case 0x34: return '.';
	case 0x35: return shift ? '{' : '[';
	case 0x36: return shift ? '}' : ']';
	case 0x37: return shift ? ':' : ';';
	case 0x38: return shift ? '"' : '\'';
	case 0x39: return shift ? '~' : '`';
	case 0x3A: return shift ? '<' : ',';
	case 0x3B: return shift ? '>' : '.';
	case 0x3C: return shift ? '?' : '/';
	case 0x3D: return shift ? '|' : '\\';
	case 0x3E: return shift ? '_' : '-';
	case 0x3F: return shift ? '+' : '=';
	default:   return 0;
	}
}
