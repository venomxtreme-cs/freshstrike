/*
 * Minimal GL compatibility header for Android.
 *
 * vgui2/src/SurfaceNext.cpp pulls in <GL/gl.h> on non-Windows builds and calls
 * glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE) before delegating to
 * the engine surface. On Android the concrete engine surface owns all GL state, so
 * the call is a no-op here. It is only a legacy fixed-function texture-env call;
 * nothing else from GL is used by vgui2.
 */
#ifndef FRESHSTRIKE_VGUI2_GL_SHIM_H
#define FRESHSTRIKE_VGUI2_GL_SHIM_H

#define GL_TEXTURE_ENV 0x2300
#define GL_TEXTURE_ENV_MODE 0x2200
#define GL_MODULATE 0x2100

static inline void glTexEnvf(int target, int pname, float param)
{
    (void)target;
    (void)pname;
    (void)param;
}

#endif
