/*
 * Forced-include compatibility layer for compiling the GoldSrc GameUI
 * 10210 sources with the Android NDK (LP64, wchar_t is 4 bytes).
 *
 * Upstream targets 32-bit Windows MSVC; these are the only C runtime names
 * the shared headers call without providing a portable fallback.
 */
#ifndef FRESHSTRIKE_GAMEUI10210_ANDROID_COMPAT_H
#define FRESHSTRIKE_GAMEUI10210_ANDROID_COMPAT_H

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>

#ifndef stricmp
#define stricmp strcasecmp
#endif
#ifndef strnicmp
#define strnicmp strncasecmp
#endif
#ifndef _stricmp
#define _stricmp strcasecmp
#endif
#ifndef _strnicmp
#define _strnicmp strncasecmp
#endif
#ifndef _strdup
#define _strdup strdup
#endif
#ifndef _snprintf
#define _snprintf snprintf
#endif
#ifndef _vsnprintf
#define _vsnprintf vsnprintf
#endif
#ifndef _wtoi
#define _wtoi(s) ((int)wcstol((s), NULL, 10))
#endif

struct edict_s;
typedef struct edict_s edict_t;

#endif
