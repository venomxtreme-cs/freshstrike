/*
 * Minimal SDL_video.h for Android.
 *
 * NextClient GameUI's OptionsSubVideo.cpp includes <SDL_video.h> only for
 * CheckBorderlessScalingSupport(), which probes desktop-GL extension entry points
 * that do not exist on GLES. Report "not supported" so the borderless option stays
 * unavailable on Android (matching the shipped engine, whose renderer is GLES).
 */
#ifndef FRESHSTRIKE_SDL_VIDEO_SHIM_H
#define FRESHSTRIKE_SDL_VIDEO_SHIM_H

#ifdef __cplusplus
extern "C" {
#endif

typedef int SDL_bool;
#define SDL_FALSE 0
#define SDL_TRUE 1

static inline SDL_bool SDL_GL_ExtensionSupported(const char *extension)
{
    (void)extension;
    return SDL_FALSE;
}

static inline void *SDL_GL_GetProcAddress(const char *proc)
{
    (void)proc;
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif
