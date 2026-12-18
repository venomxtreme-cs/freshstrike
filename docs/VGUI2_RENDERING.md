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

## Implemented host surface (`port/vgui2_support/src`)

The Android port keeps `libvgui2.so` as the unmodified SDK library and implements the
surface/text work in `libvgui2_support.so` (`host_surface.cpp`, `host_font.cpp`,
`vgui2_glue.cpp`, `vgui2_input.cpp`).

### Global logical UI scale

- The logical screen height is fixed at **660** units; `_uiScale = physicalHeight / 660`
  (for a 2340x1080 screen `_uiScale = 1.63636`, so the logical workspace is 1430x660).
- Panels are laid out and drawn in logical units. `HostSurface::EmitQuad` multiplies
  coordinates by `_uiScale` only at the final draw callback, and input events are divided
  by `_uiScale` in `vgui2_input.cpp` before reaching VGUI2.
- `DrawGetTextureSize` still returns raw engine texture dimensions, so image panels keep
  their intrinsic pixel size when the engine draws them through the scaled surface.
- `GetProportionalBase` reports 640x480; `GetProportionalScaledValue(v)` returns
  `v * 660 / 480` logical units, which becomes the stock `physicalHeight / 480` scale
  after the surface multiplies by `_uiScale`.
- Panels are not proportional by default: VGUI2's `IsProportional()` starts false and is
  inherited from the parent in `SetParent`; only NextClient panels that explicitly request
  it (for example `CBackgroundMenuButton`) use scheme proportional coordinates.

### TrueType text

- The engine's legacy `pfnVGUI2DrawCharacter` callback only exposes one bitmap HUD font,
  so the host rasterizes the shipped `DejaVuSans.ttf` and `marlett.ttf` with the bundled
  `stb_truetype.h` into a growable RGBA atlas (`host_font.cpp`).
- Font pixel height is `round(logicalFontTall * _uiScale)`; scheme metrics and glyph
  advances are converted back to logical units by dividing by `_uiScale`.
- `HostSurface::DrawPrintText` pre-rasterizes every glyph in a text run and uploads the
  atlas once per batch instead of once per newly encountered glyph.
- Any `wchar_t` above `0x10FFFF` is mapped to `?`; control characters and tabs keep the
  stock advance semantics.

### Dialog and resource fixes

- `port/gameui/sdk_overlay/vgui2/src/Scheme.cpp` tolerates missing translations and
  unresolved scheme lookups; `Frame.cpp` fixes system-button scheme resources, makes
  `MoveToCenterOfScreen()` workspace- and parent-aware, clamps fixed-size dialogs to the
  workspace and checks bounds against the workspace origin.
- `port/gameui/nextclient_overlay/.../BasePanel.cpp` provides a fallback background layout
  parser, workspace-aware dialog placement, proportional main-menu item heights and the
  main-menu logo (created from `Resource/GameLogo.res`, positioned below the menu and faded
  with the menu).
- `GameConsole.cpp` centers and enlarges the console in the workspace (up to 840x520 logical,
  24-unit margin) on initialization and activation.
- `LoadingDialog.cpp` initializes `m_bShowBackground`/`m_RestrictPanel`, keeps the default
  centered loading dialog, recenters after every resource/error layout load, respects the
  workspace origin in non-centered placement and releases the static background panel on
  close.
- `VideoAdvancedDialog.cpp` and `OptionsSubMultiplayer.cpp` re-center their dialogs after
  the resource load / modal activation instead of using hard-coded or stale positions.
- Corrected dialog resources are generated into `port/gameui/ui_overrides/resource/` and
  layered over the stock and NextClient assets during CI staging (see `CI.md`).
