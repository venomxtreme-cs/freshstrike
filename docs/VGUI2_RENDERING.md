# Who actually draws the VGUI2 frames

This is the question that decides how big the "GLES2 port" really is, so it is worth
answering from the sources rather than assuming.

## The chain

```
Panel::Paint()            (vgui2 panel layer, compiled into EVERY module)
   -> vgui2::surface()    the ISurfaceNext object
   -> SurfaceNext         vgui2/src/SurfaceNext.cpp  (thin wrapper: alpha multiplier)
   -> g_pSurface          ISurface resolved from the factory list
   -> engine surface      vgui_support::CEngineSurface / Xash 2D layer
   -> ref_gles / ref_gl    actual GLES2 draw calls
```

Evidence:

- `vgui2/src/vgui_internal.cpp:30` — `ISurface* g_pSurface = nullptr;`
- `vgui2/src/vgui_internal.cpp:45` — `g_pSurface = (ISurface*)InitializeInterface(
  VGUI_SURFACE_INTERFACE_VERSION_GS, factoryList, numFactories);`
  → the concrete surface comes from **outside** libvgui2, through the factory list the host
  passes into `Initialize`.
- `vgui2/src/SurfaceNext.cpp` — every `ISurfaceNext` method is a one-line forward to
  `g_pSurface` (plus alpha), including `GetScreenSize`, `CalculateMouseVisible`,
  `NeedKBInput`, `SetLanguage`.
- `libvgui2.so` maps exactly this class (`vtable for SurfaceNext`, slots 2..92).
- `libvgui2_support.so` contains `vgui_support::CEngineSurface` and its font/text methods
  (`CEngineSurface::CreateFont`, `GetFontTall`, `GetTextSize`, ...), and `VGui_Paint()`
  asks the **engine** surface for the screen size first (`vtable slot 0`), then calls
  `App::paint(0,0,w,h)`.

## What that means for the port

1. **Do not rewrite libvgui2 for GLES2.** It has no rasterizer; its surface is the engine's.
   Building it for Android only needs the SDK sources plus hooks for `g_pSurface`.
2. The GL rasterization lives in the **host** (`vgui_support::CEngineSurface`) and/or in
   Xash's 2D layer (`engine/client/vgui/vgui_draw.c`, `ref_gles*`). That is where a
   `glTexSubImage2D`/`glDrawArrays` port would happen.
3. Text: the Windows build links `vgui2_surfacelib` (StbFont), the Linux build deliberately
   leaves text to the engine surface (`vgui2/src/CMakeLists.txt`, "Text on Linux is left to
   the engine's own surface"). The shipped **Android** `libvgui2.so` *does* contain
   `vgui2/surfacelib/{FontAmalgam,FontManager,StbFont}` (DWARF), so the dev compiled the
   stb font path on Android. That part is therefore a plain source build, not a rewrite.
4. `VGUI_SurfaceNext001` is a separate optional interface (GameUI's rodata references it);
   it is `SurfaceNext` itself, served under that name.

## Practical conclusion

The port's rendering work is:

- compile `ncl-hl1-source-sdk/vgui2` + `surfacelib` + `tier1/tier2` for arm64 (no GLES code
  of our own),
- implement the host-side engine surface (`CEngineSurface`) over Xash's 2D API — this is
  the piece the dev kept private (`3rdparty/vgui2_support/vgui2_surf.cpp`),
- keep `libvgui2.so`'s interface set identical (`VGUI_Surface026`/`Next001`,
  `Scheme009`/`Next001`, `Panel007`, `ivgui006`, `Input004`, `InputInternal001`,
  `Localize003`, `System009`).

That is much smaller than porting a full software rasterizer, which is why the reference
build stays crisp at any resolution: it draws through the engine, at engine resolution.
