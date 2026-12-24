/*
 * SDL2 key-name helpers used by OptionsSubKeyboard (GameUI build 10210).
 *
 * The Android APK already loads the stock libSDL2.so; libGameUI.so does not
 * link it directly so the UI library has no extra DT_NEEDED dependency and
 * still loads in a host that has not opened SDL yet. The real functions are
 * resolved lazily with dlsym; if SDL is unavailable, a small built-in table
 * covers the keys the options dialog binds.
 *
 * All symbols are hidden so the fallbacks never interpose the real libSDL2
 * exports in the APK process; they are only called from inside this library.
 */
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>

#if defined(__GNUC__)
#pragma GCC visibility push(hidden)
#endif

namespace
{
typedef int (*GetKeyFromScancodeFn)( int );
typedef const char *(*GetKeyNameFn)( int );
typedef int (*GetScancodeFromKeyFn)( int );

void *g_sdlHandle;
GetKeyFromScancodeFn g_getKeyFromScancode;
GetKeyNameFn g_getKeyName;
GetScancodeFromKeyFn g_getScancodeFromKey;

void ResolveSDL()
{
    if( g_getKeyName && g_getKeyFromScancode && g_getScancodeFromKey )
        return;
    if( !g_sdlHandle )
    {
        g_sdlHandle = dlopen( "libSDL2.so", RTLD_LAZY | RTLD_NOLOAD );
        if( !g_sdlHandle )
            g_sdlHandle = dlopen( "libSDL2.so", RTLD_LAZY );
    }
    if( g_sdlHandle )
    {
        if( !g_getKeyFromScancode )
            g_getKeyFromScancode = reinterpret_cast<GetKeyFromScancodeFn>( dlsym( g_sdlHandle, "SDL_GetKeyFromScancode" ) );
        if( !g_getKeyName )
            g_getKeyName = reinterpret_cast<GetKeyNameFn>( dlsym( g_sdlHandle, "SDL_GetKeyName" ) );
        if( !g_getScancodeFromKey )
            g_getScancodeFromKey = reinterpret_cast<GetScancodeFromKeyFn>( dlsym( g_sdlHandle, "SDL_GetScancodeFromKey" ) );
    }
}

const char *FallbackKeyName( int key )
{
    static char ascii[2] = { 0, 0 };
    if( key >= 32 && key < 127 )
    {
        ascii[0] = static_cast<char>( key );
        return ascii;
    }
    switch( key )
    {
        case 0x40000039: return "Caps Lock";
        case 0x4000003A: return "F1";
        case 0x4000003B: return "F2";
        case 0x4000003C: return "F3";
        case 0x4000003D: return "F4";
        case 0x4000003E: return "F5";
        case 0x4000003F: return "F6";
        case 0x40000040: return "F7";
        case 0x40000041: return "F8";
        case 0x40000042: return "F9";
        case 0x40000043: return "F10";
        case 0x40000044: return "F11";
        case 0x40000045: return "F12";
        case 0x40000049: return "Insert";
        case 0x4000004A: return "Home";
        case 0x4000004B: return "Page Up";
        case 0x4000004C: return "Delete";
        case 0x4000004D: return "End";
        case 0x4000004E: return "Page Down";
        case 0x4000004F: return "Right";
        case 0x40000050: return "Left";
        case 0x40000051: return "Down";
        case 0x40000052: return "Up";
        case 0x400000E1: return "Left Shift";
        case 0x400000E0: return "Left Ctrl";
        case 0x400000E2: return "Left Alt";
        case 0x400000E3: return "Left GUI";
        case 0x400000E5: return "Right Shift";
        case 0x400000E4: return "Right Ctrl";
        case 0x400000E6: return "Right Alt";
        case 0x400000E7: return "Right GUI";
        default: return "";
    }
}

int FallbackKeyFromScancode( int scancode )
{
    if( scancode >= 4 && scancode <= 29 )
        return 'a' + ( scancode - 4 );
    if( scancode >= 30 && scancode <= 38 )
        return '1' + ( scancode - 30 );
    if( scancode == 39 )
        return '0';
    if( scancode >= 58 && scancode <= 69 )
        return 0x4000003A + ( scancode - 58 );
    if( scancode == 40 )
        return '\r';
    if( scancode == 41 )
        return 27;
    if( scancode == 42 )
        return '\b';
    if( scancode == 43 )
        return '\t';
    if( scancode == 44 )
        return ' ';
    if( scancode == 76 )
        return 0x4000004C;
    if( scancode == 79 )
        return 0x4000004E;
    if( scancode == 80 )
        return 0x4000004B;
    if( scancode == 81 )
        return 0x40000051;
    if( scancode == 82 )
        return 0x40000052;
    if( scancode == 74 )
        return 0x40000050;
    if( scancode == 75 )
        return 0x4000004F;
    if( scancode == 77 )
        return 0x4000004A;
    if( scancode == 78 )
        return 0x4000004D;
    return 0;
}

int FallbackScancodeFromKey( int key )
{
    if( key >= 'a' && key <= 'z' )
        return 4 + ( key - 'a' );
    if( key >= 'A' && key <= 'Z' )
        return 4 + ( key - 'A' );
    if( key >= '1' && key <= '9' )
        return 30 + ( key - '1' );
    if( key == '0' )
        return 39;
    if( key >= 0x4000003A && key <= 0x40000045 )
        return 58 + ( key - 0x4000003A );
    if( key == '\r' ) return 40;
    if( key == 27 ) return 41;
    if( key == '\b' ) return 42;
    if( key == '\t' ) return 43;
    if( key == ' ' ) return 44;
    return 0;
}
} // namespace

extern "C" int SDL_GetKeyFromScancode( int scancode )
{
    ResolveSDL();
    return g_getKeyFromScancode ? g_getKeyFromScancode( scancode ) : FallbackKeyFromScancode( scancode );
}

extern "C" const char *SDL_GetKeyName( int key )
{
    ResolveSDL();
    return g_getKeyName ? g_getKeyName( key ) : FallbackKeyName( key );
}

extern "C" int SDL_GetScancodeFromKey( int key )
{
    ResolveSDL();
    return g_getScancodeFromKey ? g_getScancodeFromKey( key ) : FallbackScancodeFromKey( key );
}

#if defined(__GNUC__)
#pragma GCC visibility pop
#endif
