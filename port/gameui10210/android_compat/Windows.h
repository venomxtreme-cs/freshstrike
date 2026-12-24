/*
 * Minimal Windows type surface for GoldSrc shared headers that include
 * <Windows.h> unconditionally even on the POSIX build.
 */
#ifndef FRESHSTRIKE_GAMEUI10210_WINDOWS_H
#define FRESHSTRIKE_GAMEUI10210_WINDOWS_H

#include <stddef.h>
#include <stdint.h>

typedef void *HWND;
typedef void *HANDLE;
typedef void *HMODULE;
typedef void *HDC;
typedef void *HKEY;
typedef unsigned long DWORD;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef int BOOL;
typedef long LONG;
typedef unsigned int UINT;
typedef const char *LPCSTR;
typedef char *LPSTR;
typedef const wchar_t *LPCWSTR;
typedef wchar_t *LPWSTR;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef MAX_PATH
#define MAX_PATH 260
#endif

#endif
