# The GameUI host: what `libvgui2_support.so` really is

This file exists because the first reading of the binary ("a thin loader that calls into
`libvgui2.so`'s vtable") was **wrong**, and the difference decides how the port has to be
built. Everything below is from the shipped binaries; `tools/apk_audit/host_probe.py`
reproduces it (`docs/evidence/host_probe.txt`).

## The facts

| Question | Answer |
|---|---|
| Exports | **1362** symbols: 841 `vgui::*`, **0** `vgui2::*`, 521 other |
| Entry points | `InitAPI` **and** `CreateInterface` (no `GetVGUISupportAPI`) |
| `DT_NEEDED` | `libdl, libm, libstdc++, libc` only (no `libvgui2.so`, no GL) |
| Undefined vgui/vgui2 symbols | **0** — it is self-contained |
| DWARF sources | 79 files from `3rdparty/freevgui/*`, 29 from `3rdparty/vgui2_support/*`, **0** from `vgui2/src` or `vgui_controls` |

So the host is a **freevgui (VGUI1) build** with the NextClient support glue on top — not a
VGUI2 widget build and not a thin loader. `libvgui2.so` (1333 exports, `SurfaceNext`, `CVGui`,
`CInputWin32`, `VPanelWrapper`, StbFont) is a *separate* module that the host loads and whose
interfaces it hands to `libGameUI.so`.

That is consistent with `LIB_MODIFICATIONS.md` §8: `libvgui2` imports no GL, and GameUI carries
its own panel layer (0 undefined `vgui2::` symbols), resolving interfaces from the factory list
it is given in `Initialize(factories, count)`.

## How VGUI2 pixels get drawn

`libvgui2.so`'s `SurfaceNext` is only a shell. All **100** of its methods forward through one
exported pointer:

```
vgui::g_pSurfaceNext   .data+0xb1030   initial value = NULL

SurfaceNext::DrawPrintText(wchar_t*, int):
    adrp x8, ...            ; GOT slot for vgui::g_pSurfaceNext
    ldr  x8, [x8]
    ldr  x0, [x8]           ; the backend object
    ldr  x8, [x0]           ; its vtable
    ldr  x3, [x8, #0x98]    ; backend slot for DrawPrintText
    br   x3
```

Therefore **whatever host is used must install a backend object into `vgui::g_pSurfaceNext`**
before anything paints. The symbol is an exported data symbol (`D`, not hidden), so a loader can
`dlsym` it and store its own object — no relinking needed. In the reference build this is the
private `vgui2_surf.cpp`/`vgui_surf.cpp`, drawing with the engine callbacks from the support API
on top of freevgui's `vgui::SurfaceBase`.

## The engine-side ABI (this part is fixed)

The engine does **not** call a NextClient-specific struct. `engine/client/vgui/vgui_draw.c`
does what stock Xash does:

```c
vgui.legacy = gLegacyEngfuncs;      /* engine half, stock layout */
F = COM_GetProcAddress( hInstance, "InitAPI" );
F( &vgui.legacy );
vgui.legacy.initialized = true;
/* then engine uses: */
dllFuncs.Startup/Shutdown/GetPanel/Paint/Mouse/Key/MouseMove/TextInput
```

The struct is `legacy_vguiapi_t` from `engine/vgui_api.h` (`vguiapi_t`), append-only:

| Field | Offset |
|---|---|
| `initialized` | 0 |
| `DrawInit` … `GetKeyModifiers` (22 engine callbacks) | 8 … 184 |
| `Startup( int width, int height )` | **192** |
| `Shutdown` | 200 |
| `GetPanel` | 208 |
| `Paint` | 216 |
| `Mouse` | 224 |
| `Key` | 232 |
| `MouseMove` | 240 |
| `TextInput` | 248 |
| `SetPaintOffset` (appended later) | 256 |

`port/vgui2_support/src/vgui2_startup.cpp` now declares `InitAPI( legacy_vguiapi_t * )` and
`static_assert`s every one of those offsets, so a layout drift on either side fails the build
instead of crashing on device. It fills only the support half, exactly like
`freevgui/platform/xash3d-fwgs/app.cpp` does.

### Why there are two entry points

The legacy struct has nowhere to put "which client library" or the engine function table, and
no "is GameUI active" call. Our engine loader needs those, so the module also exports

```
InitAPIEx( vgui2_host_api_t * )   /* our contract: Startup(clientlib,w,h,engfuncs),
                                     ActivateGameUI, HideGameUI, IsGameUIActive */
```

`port/engine/vgui2_host.c` prefers `InitAPIEx` and **falls back to stock `InitAPI`**, so the
same engine build can load our host *and* the reference `libvgui2_support.so`
(`VGui2_IsLegacy()` reports which path was taken). The reference module of course has no
`InitAPIEx`, so it is exercised through the fallback.

## Status

```
build-arm64/libvgui2_support.so
  exports : InitAPI, InitAPIEx          (everything else hidden)
  NEEDED  : libdl, liblog, libm, libc
```

Verified with `llvm-nm -D --defined-only` and `elf_info.py`; the build is the CMake project in
`port/` (`docs/README.md` has the command lines).

What our host does today: loads `libfilesystem_stdio` + `libvgui2` (no Steam library is loaded;
the offline Steam stand-in lives inside `libGameUI.so`), resolves the
10 VGUI2 interfaces through their factories, loads `libGameUI.so` and drives `GameUI007`
(`Initialize(factories,3)`, `Start(engfuncs,0,NULL)`), and forwards paint/input.

What is still missing for a real on-device frame:

1. **The `ISurfaceNext` backend.** Build the object that `vgui::g_pSurfaceNext` must point at,
   over the engine's `DrawQuad`/`BindTexture`/`UploadTexture`/`SetupDrawing*` callbacks. Two
   routes: port freevgui's `platform/xash3d-fwgs/{surface,input,clip}.cpp` (public, pinned
   `upstream/freevgui`) and adapt `vgui::SurfaceBase` to VGUI2's backend vtable, or write the
   backend directly on the 25 engine callbacks (smaller, no VGUI1 dependency).
   The vtable contract is already extracted — `tools/apk_audit/surface_slots.py` walks the
   forwarders and prints `method -> slot` (`docs/evidence/surface_slots.txt`): **98 methods,
   slots `0x10`…`0x318`**, no aliasing:

   | slot | method | slot | method |
   |---|---|---|---|
   | 0x10 | `Shutdown` | 0x238 | `GetPopup` |
   | 0x18 | `RunFrame` | 0x248 | `RecreateContext` |
   | 0x20 | `GetEmbeddedPanel` | 0x250 | `AddPanel` |
   | 0x30 | `PushMakeCurrent` | 0x270 | `SolveTraverse` |
   | 0x40 | `DrawSetColor` | 0x278 | `PaintTraverse` |
   | 0x50 | `DrawFilledRect` | 0x288 | `GetWorkspaceBounds` |
   | 0x60 | `DrawLine` | 0x2a0 | `CalculateMouseVisible` |
   | 0x70 | `DrawSetTextFont` | 0x2a8 | `NeedKBInput` |
   | 0x98 | `DrawPrintText` | 0x2b8 | `SurfaceGetCursorPos` |
   | 0xb0 | `DrawFlushText` | 0x2c8 | `DrawTexturedPolygon` |
   | 0xd0 | `DrawSetTextureFile` | 0x2e0 | `SetLanguage` |
   | 0x108 | `GetScreenSize` | 0x2f8 | `DrawUpdateRegionTextureBGRA` |
   | 0x1e0 | `CreateFont` | 0x318 | `AccessChromeHTMLController` |
2. Store it: `dlsym( "vgui::g_pSurfaceNext" )` (the symbol is exported data, no relink needed)
   right after loading `libvgui2.so`.
3. Then painting order is: engine `Paint` → our host → `CVGui::RunFrame` →
   `SurfaceNext::PaintTraverse` → backend → engine draw callbacks → `ref_gles3compat`.

Step 1 is the last host-side blocker for a T1 test APK (`docs/TEST_APK.md`).

## Reproduce

```
python tools/apk_audit/host_probe.py    <libvgui2_support.so> <libvgui2.so>
python tools/apk_audit/surface_slots.py <libvgui2.so>
```

Raw output used here: `docs/evidence/host_probe.txt`, `docs/evidence/surface_slots.txt`.
