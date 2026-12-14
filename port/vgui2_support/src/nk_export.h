/*
 * nk_export.h - export only what the engine contract needs
 *
 * The reference libvgui2_support.so exports exactly one project symbol, InitAPI;
 * everything else is hidden (only libc++/libc symbols leak out because they are
 * statically linked there). Build the host with -fvisibility=hidden and mark the
 * entry points with NK_EXPORT so the same holds.
 */

#ifndef FRESHSTRIKE_NK_EXPORT_H
#define FRESHSTRIKE_NK_EXPORT_H

#if defined(__GNUC__)
#define NK_EXPORT __attribute__((visibility("default")))
#else
#define NK_EXPORT
#endif

#endif /* FRESHSTRIKE_NK_EXPORT_H */
