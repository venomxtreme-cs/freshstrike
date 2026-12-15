/*
 * Minimal SDL_clipboard.h for Android.
 *
 * The public SDK's vgui2/src/System.cpp includes <SDL_clipboard.h> on non-Windows
 * builds and calls SDL_GetClipboardText / SDL_SetClipboardText / SDL_free.
 * Android's clipboard is owned by the Java/launcher side; until the host exposes
 * clipboard hooks these calls return "no clipboard data" and ignore writes.
 * SDL_free is paired with SDL_GetClipboardText returning nullptr, so it is a no-op
 * on our side (we never allocate clipboard buffers).
 */
#ifndef FRESHSTRIKE_SDL_CLIPBOARD_SHIM_H
#define FRESHSTRIKE_SDL_CLIPBOARD_SHIM_H

#ifdef __cplusplus
extern "C" {
#endif

static inline char *SDL_GetClipboardText(void)
{
    return 0;
}

static inline int SDL_SetClipboardText(const char *text)
{
    (void)text;
    return 0;
}

static inline void SDL_free(void *mem)
{
    (void)mem;
}

#ifdef __cplusplus
}
#endif

#endif
