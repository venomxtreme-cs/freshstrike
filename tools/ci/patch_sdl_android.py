#!/usr/bin/env python3
"""Make SDL's Android GLES swap recover after the EGL window surface changes.

Android's SDL backend destroys the EGL surface from the Java UI thread when the
activity orientation changes while the engine thread's EGL context is still
current, then creates a replacement surface on the next surfaceChanged. SDL
does not rebind the existing context to the new surface on the render thread,
so every later eglSwapBuffers fails with EGL_BAD_SURFACE and the game stays on
a black frame until the app is backgrounded and resumed (which runs SDL's
context backup/restore path).

The Android manifest/XashActivity overlay also starts the activity in
landscape so this path normally is not hit at launch. This patch keeps the
swap path resilient if the surface is still recreated later: when
SDL_EGL_SwapBuffers fails, rebind the current context to the window's current
egl_surface and retry once.

Usage: patch_sdl_android.py <path/to/SDL_androidgl.c>
"""
from __future__ import annotations

import sys

SENTINEL = "NextClient overlay: recover from a recreated Android EGL surface"

ORIGINAL = """int Android_GLES_SwapWindow(_THIS, SDL_Window *window)
{
    int retval;

    SDL_LockMutex(Android_ActivityMutex);

    /* The following two calls existed in the original Java code
     * If you happen to have a device that's affected by their removal,
     * please report to our bug tracker. -- Gabriel
     */

    /*_this->egl_data->eglWaitNative(EGL_CORE_NATIVE_ENGINE);
    _this->egl_data->eglWaitGL();*/
    retval = SDL_EGL_SwapBuffers(_this, ((SDL_WindowData *)window->driverdata)->egl_surface);

    SDL_UnlockMutex(Android_ActivityMutex);

    return retval;
}
"""

PATCHED = """int Android_GLES_SwapWindow(_THIS, SDL_Window *window)
{
    SDL_WindowData *data = (SDL_WindowData *)window->driverdata;
    SDL_EGL_VideoData *egl_data = _this->egl_data;
    int retval;

    SDL_LockMutex(Android_ActivityMutex);

    /* The following two calls existed in the original Java code
     * If you happen to have a device that's affected by their removal,
     * please report to our bug tracker. -- Gabriel
     */

    /*_this->egl_data->eglWaitNative(EGL_CORE_NATIVE_ENGINE);
    _this->egl_data->eglWaitGL();*/
    retval = SDL_EGL_SwapBuffers(_this, data->egl_surface);

    /* NextClient overlay: recover from a recreated Android EGL surface.
     * A hot orientation change can destroy the window surface while the
     * render thread's context is still current; SDL creates the replacement
     * egl_surface on the Java thread but never makes it current on the render
     * thread. Rebind the existing context to the current surface and retry
     * once so rendering recovers instead of failing with EGL_BAD_SURFACE. */
    if (retval < 0 && egl_data && data->egl_surface != EGL_NO_SURFACE) {
        typedef EGLContext (EGLAPIENTRY *SDL_AndroidEglGetCurrentContextProc)(void);
        SDL_AndroidEglGetCurrentContextProc getCurrentContext = NULL;
        EGLContext context = EGL_NO_CONTEXT;

        if (egl_data->eglGetProcAddress) {
            getCurrentContext = (SDL_AndroidEglGetCurrentContextProc)egl_data->eglGetProcAddress("eglGetCurrentContext");
        }
        if (getCurrentContext) {
            context = getCurrentContext();
        }
        if (context != EGL_NO_CONTEXT && egl_data->eglMakeCurrent &&
            egl_data->eglMakeCurrent(egl_data->egl_display, data->egl_surface, data->egl_surface, context)) {
            retval = SDL_EGL_SwapBuffers(_this, data->egl_surface);
        }
    }

    SDL_UnlockMutex(Android_ActivityMutex);

    return retval;
}
"""


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <SDL_androidgl.c>", file=sys.stderr)
        return 2

    path = sys.argv[1]
    with open(path, "r", encoding="utf-8", newline="") as f:
        text = f.read().replace("\r\n", "\n")

    if SENTINEL in text:
        print(f"{path}: SDL Android swap recovery already patched")
        return 0

    if ORIGINAL not in text:
        print(
            f"{path}: Android_GLES_SwapWindow does not match the expected "
            "SDL 2.32.8 source shape",
            file=sys.stderr,
        )
        return 1

    if text.count(ORIGINAL) != 1:
        print(
            f"{path}: expected exactly one Android_GLES_SwapWindow block",
            file=sys.stderr,
        )
        return 1

    text = text.replace(ORIGINAL, PATCHED, 1)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print(f"{path}: patched Android_GLES_SwapWindow surface recovery")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
