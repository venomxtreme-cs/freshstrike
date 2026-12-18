#include "host_runtime.h"
#include "vgui2_log.h"

#include <math.h>
#include <string.h>

static uint32_t g_inputFrameTime;

void HostInputSetFrameTime( uint32_t ticks )
{
	g_inputFrameTime = ticks;
}

static inline vgui2::KeyCode MapEngineKey( int code )
{
	return (vgui2::KeyCode)( code + 1 );
}

static wchar_t HostKeyCodeToChar( vgui2::KeyCode code, bool shift )
{
	if( code >= vgui2::KEY_A && code <= vgui2::KEY_Z )
	{
		char c = ( char )( 'a' + ( code - vgui2::KEY_A ));
		if( shift )
			c = ( char )( c - 'a' + 'A' );
		return ( wchar_t )c;
	}
	if( code >= vgui2::KEY_0 && code <= vgui2::KEY_9 )
		return ( wchar_t )( '0' + ( code - vgui2::KEY_0 ));
	switch( code )
	{
	case vgui2::KEY_SPACE: return L' ';
	case vgui2::KEY_ENTER: return L'\r';
	case vgui2::KEY_TAB: return L'\t';
	case vgui2::KEY_BACKSPACE: return L'\b';
	case vgui2::KEY_MINUS: return shift ? L'_' : L'-';
	case vgui2::KEY_EQUAL: return shift ? L'+' : L'=';
	case vgui2::KEY_LBRACKET: return shift ? L'{' : L'[';
	case vgui2::KEY_RBRACKET: return shift ? L'}' : L']';
	case vgui2::KEY_BACKSLASH: return shift ? L'|' : L'\\';
	case vgui2::KEY_SEMICOLON: return shift ? L':' : L';';
	case vgui2::KEY_APOSTROPHE: return shift ? L'"' : L'\'';
	case vgui2::KEY_COMMA: return shift ? L'<' : L',';
	case vgui2::KEY_PERIOD: return shift ? L'>' : L'.';
	case vgui2::KEY_SLASH: return shift ? L'?' : L'/';
	case vgui2::KEY_BACKQUOTE: return shift ? L'~' : L'`';
	case vgui2::KEY_PAD_0: return L'0';
	case vgui2::KEY_PAD_1: return L'1';
	case vgui2::KEY_PAD_2: return L'2';
	case vgui2::KEY_PAD_3: return L'3';
	case vgui2::KEY_PAD_4: return L'4';
	case vgui2::KEY_PAD_5: return L'5';
	case vgui2::KEY_PAD_6: return L'6';
	case vgui2::KEY_PAD_7: return L'7';
	case vgui2::KEY_PAD_8: return L'8';
	case vgui2::KEY_PAD_9: return L'9';
	case vgui2::KEY_PAD_DIVIDE: return L'/';
	case vgui2::KEY_PAD_MULTIPLY: return L'*';
	case vgui2::KEY_PAD_MINUS: return L'-';
	case vgui2::KEY_PAD_PLUS: return L'+';
	case vgui2::KEY_PAD_ENTER: return L'\r';
	case vgui2::KEY_PAD_DECIMAL: return L'.';
	default:
		break;
	}
	return 0;
}

void HostMouse( int action, int code )
{
	if( !g_host.inputInternal )
		return;
	switch( action )
	{
	case MA_PRESSED:
		g_host.inputInternal->InternalMousePressed((vgui2::MouseCode)code );
		break;
	case MA_RELEASED:
		g_host.inputInternal->InternalMouseReleased((vgui2::MouseCode)code );
		break;
	case MA_DOUBLE:
		g_host.inputInternal->InternalMouseDoublePressed((vgui2::MouseCode)code );
		break;
	case MA_WHEEL:
		g_host.inputInternal->InternalMouseWheeled( code );
		break;
	default:
		break;
	}
}

void HostKey( int action, int code )
{
	if( !g_host.inputInternal )
		return;

	vgui2::KeyCode vcode = MapEngineKey( code );

	switch( action )
	{
	case KA_PRESSED: /* 1 */
		g_host.inputInternal->InternalKeyCodePressed( vcode );
		break;
	case KA_TYPED: /* 0 */
	{
		g_host.inputInternal->InternalKeyCodeTyped( vcode );
		bool shift = false;
		if( g_host.input )
		{
			shift = g_host.input->IsKeyDown( vgui2::KEY_LSHIFT ) || g_host.input->IsKeyDown( vgui2::KEY_RSHIFT );
		}
		wchar_t ch = HostKeyCodeToChar( vcode, shift );
		if( ch )
			g_host.inputInternal->InternalKeyTyped( ch );
		break;
	}
	case KA_RELEASED: /* 2 */
		g_host.inputInternal->InternalKeyCodeReleased( vcode );
		break;
	default:
		break;
	}
}

void HostMouseMove( int x, int y )
{
	if( !g_host.inputInternal )
		return;
	float scale = g_host.uiScale > 0.0001f ? g_host.uiScale : 1.0f;
	int lx = (int)lround((double)x / (double)scale );
	int ly = (int)lround((double)y / (double)scale );
	g_host.inputInternal->InternalCursorMoved( lx, ly );
}

void HostTextInput( const char *text )
{
	if( !text || !g_host.inputInternal )
		return;
	const unsigned char *p = ( const unsigned char * )text;
	while( *p )
	{
		unsigned int c = *p++;
		unsigned int cp = 0;
		if( c < 0x80 )
		{
			cp = c;
		}
		else if(( c & 0xE0 ) == 0xC0 && p[0] )
		{
			cp = (( c & 0x1F ) << 6 ) | ( p[0] & 0x3F );
			p += 1;
		}
		else if(( c & 0xF0 ) == 0xE0 && p[0] && p[1] )
		{
			cp = (( c & 0x0F ) << 12 ) | (( p[0] & 0x3F ) << 6 ) | ( p[1] & 0x3F );
			p += 2;
		}
		else if(( c & 0xF8 ) == 0xF0 && p[0] && p[1] && p[2] )
		{
			cp = (( c & 0x07 ) << 18 ) | (( p[0] & 0x3F ) << 12 ) | (( p[1] & 0x3F ) << 6 ) | ( p[2] & 0x3F );
			p += 3;
		}
		if( cp )
			g_host.inputInternal->InternalKeyTyped((wchar_t)cp );
	}
}
