# Which renderer the shipped APK actually uses

Short answer: **OpenGL ES, through one of three swappable `libref_*.so` backends, and the
build is wired to try the GLES3 backend first.** Nothing in the build uses desktop OpenGL,
Vulkan, or SDL's `SDL_Renderer` as the main path. All evidence below comes from the shipped
binaries (`.data.rel.ro` initialisers + `R_AARCH64_RELATIVE` relocations, imports, strings),
not from the public tree.

## What ships

The Xash APK carries three renderers per ABI (the game APK carries none - it depends on the
engine APK):

| Library | arm64 | What it is |
|---|---|---|
| `libref_gles3compat.so` | 1.22 MB | GLES3 backend (`gl2_shim` - GL2-style API emulated on an ES3 context) |
| `libref_gles1.so` | 1.17 MB | GLES1 backend (FWGS NanoGL wrapper) |
| `libref_gl4es.so` | 4.84 MB | desktop-GL 1.x/2.x emulated on GLES2 by `gl4es` |

`libSDL2.so` owns the EGL/GLES context: `libxash.so` imports `SDL_GL_CreateContext`,
`SDL_GL_SetAttribute`, `SDL_GL_GetProcAddress`, `SDL_GL_MakeCurrent`, `SDL_GL_SwapWindow`.
The renderer libraries themselves import **no** `gl*`/`egl*` symbols at all - they receive
their entry points from the engine at load time.

## How the backend is picked

`R_Init` (`engine/client/dll_int/ref_common.c`) resolves the renderer in this order:

1. `-ref <name>` on the command line,
2. the archived `r_refdll` cvar,
3. otherwise it walks a static `short_names[]` array until one loads.

In the **shipped** `libxash.so` that array is, in order:

```
gles3compat   ->  libref_gles3compat.so
gles1         ->  libref_gles1.so
gl4es         ->  libref_gl4es.so
```

with `long_names[]` = `GLES3 (gl2_shim)`, `GLES1 (NanoGL)`, `GL4ES`.

Evidence (arm64 `libxash.so`): the array lives at `.data.rel.ro:0x2cd270`, its elements are
initialised by `R_AARCH64_RELATIVE` relocations whose addends are the string addresses
`0x33830` = `"gles3compat"`, `0x31fae` = `"gles1"`, `0x4a1c4` = `"gl4es"`; the long-name
array follows at `0x2cd288..0x2cd298`. The `r_refdll` cvar struct sits at `0x2cd2a0` with
the **empty** default string at `0x2cd2a8` (slot addend `0x2c7e4` = `""`), so nothing forces
a renderer on first launch - the array order does.

Upstream builds that array as `gl, gles1, gles2, gl4es, gles3compat` (`gles3compat` last) -
checked in `FWGS/xash3d-fwgs` at `e8845fc4` (2026-05-20), which predates his build (the binary
stamps itself `2026-09-10 17:45:15 -0300`). On Android only three are compiled in, so upstream
order would be `gles1, gl4es, gles3compat`; the dev's build is `gles3compat, gles1, gl4es`.
**This reorder is his source change in `ref_common.c`**; it adds no symbols, so it does not
show up in the DWARF symbol drift.

It matters because of the next point.

## Why GLES3 first: NextClient's custom render resolution

The engine has a NextClient feature that renders the 3D scene at a user-chosen size and
blits it to the window. It lives inside the otherwise stock `VID_SaveWindowSize`
(`engine/platform/sdl2/vid_sdl2.c`), needs framebuffer objects, and is GLES3-only:

```
nk_render_width / nk_render_height / NK_RENDER_SIZE
"NK: resolucao de renderizacao %dx%d, esticada pelo engine para %dx%d"
"^3Warning: ^7NK: resolucao: precisa de GLES3 (GL_VERSION %s)"
"^3Warning: ^7NK: resolucao: framebuffer incompleto (0x%x), usando a nativa"
"^3Warning: ^7NK: resolucao: blit falhou (0x%x), usando a nativa"
"^3Warning: ^7NK: resolucao: sem %s"
```

All four warnings are referenced from `VID_SaveWindowSize` (proved by `adrp`/`add`
materialisation of `.rodata:0x27283`, `0x3f32b`, `0x2426f`; string `0x40abf` is the
"renderizacao %dx%d" one). On a GLES1/GLES2 backend the feature degrades to the native
resolution and warns. The GameUI side writes the cvars - `libGameUI.so` contains
`nk_render_width`, `nk_render_height` and `"nk_render_width %d; nk_render_height %d"`, and
`nextclient_english.txt` has the token `GameUI_NkResCustom` = "Custom resolution:".

So the renderer preference list was deliberately turned around: GLES3 first, so the custom
render resolution works on first launch, with NanoGL and GL4ES left as fallbacks for old
devices (and `r_refdll` still lets the user force them; GameUI exposes the current one through
the host API `VGUI_GetRendererVgui2` / `VGUI_SetRenderer_f`, which both read `r_refdll`).

Stock upstream has since grown the same primitive: `ref/gl` registers `r_scene_scale`
(0.1–8.0, "render the 3D scene at this fraction of the window resolution, HUD is
unaffected") and `gl_fbo_nearest` (upscale without filtering). That gives the same
scene-vs-HUD separation as `nk_render_width`/`nk_render_height`, so no
`VID_SaveWindowSize` FBO/blit surgery is needed. What remains is compatibility: map the
two NextClient cvars onto `r_scene_scale` so configs written by the old GameUI keep
working once the settings page is built.

## The renderers are patched (inline, not via new symbols)

Contrary to the first pass of the audit, the three `libref_*` libraries are **not** pristine.
Each registers an extra cvar, immediately after the `r_studio_*` block in `R_Init`:

| cvar | default | flags | description |
|---|---|---|---|
| `viewmodel_fov` | `"90"` | `1` = `FCVAR_ARCHIVE` | `"NextClient: viewmodel field of view"` |

Present in all three backends at:

| Library | cvar struct | name / default / description slots |
|---|---|---|
| `libref_gles3compat.so` | `.data:0x584b0` | `0x584b0`, `0x584b8`, `0x584d0` |
| `libref_gles1.so` | `.data:0x52cc0` | `0x52cc0`, `0x52cc8`, `0x52ce0` |
| `libref_gl4es.so` | `.data:0x180f38` | `0x180f38`, `0x180f40`, `0x180f58` |

(`viewmodel_fov` does not exist anywhere in the FWGS tree, so it is the dev's cvar; the
registration is the only code change in the renderer libraries - `func_drift` finds no added
functions, and the gl4es/NanoGL sources themselves show no NextClient strings.)

The value is consumed outside the renderer:

* `libxash.so` lists `viewmodel_fov` in the NextClient **sandbox cvar table**
  (`.data.rel.ro:0x2bf0d0..0x2bf228`, the same table that holds `cl_forwardspeed`,
  `sensitivity`, `viewmodel_offset_*`, `cl_bob*`, `rate`, `fps_max`). That table is read by
  `CL_NkSandboxConectar/Desconectar/PodeSetar/RestaurarArquivo` and `CL_ParseUserMessage`
  in `engine/client/parse/cl_nk_servidor.h`, i.e. the server may set/restore it through the
  sandbox protocol.
* `libGameUI.so` exposes it in `CVideoAdvancedDialog`: slider + "auto" checkbox
  (`m_pFovViewmodelSlider`, `m_pFovViewmodelAutoCheckbox`, `kFovViewmodelAutoCheckboxKey`,
  `UpdateViewmodelFovSliderFromText`, `UpdateViewmodelFovTextFromSlider`,
  `#GameUI_FovViewModelAngle` = "FOV angle for view model").
* `libclient_android_arm64.so` has the viewmodel side of it (`_vm_fov_scale`,
  `V_CalcViewModelLag`, `viewmodel_offset_*`).

For the port this means the renderer work package is **not** "reuse stock refs": the fork
needs `viewmodel_fov` (plus the GLES3 custom-resolution path in `vid_sdl2.c`). Everything
else in the three ref libs matches the pinned tree at file level (59/59, 63/63 sources).

## What is *not* a renderer path

* `libvgui2.so`, `libGameUI.so`, `libvgui2_support.so`, `libclient`, `libmenu` import **zero**
  `gl*`/`egl*` symbols. VGUI2 paints through `ISurface`, which is the host, which is the
  engine's `vgui_draw.c`, which calls the loaded `ref.dll`. So GameUI pixels come out of the
  same GLES backend as the world - see `VGUI2_RENDERING.md`.
* `libxash.so` imports `SDL_RenderCopy` / `SDL_RenderPresent` / `SDL_RenderSetLogicalSize`,
  but that is the stock `VID_SW` software-framebuffer path in `vid_sdl2.c`. No
  `libref_soft.so` ships in either APK, so it can never be selected.
* No Vulkan loader, no `libGL.so`, no desktop GL anywhere in either APK.

## Port checklist for this area

1. Build `ref_gl` + `gl4es` (=> `libref_gl4es.so`) and `ref_gl` + `nanogl` (=> `libref_gles1.so`)
   from the SDK fork, with the `viewmodel_fov` cvar added.
2. Build `ref/gles3compat` + `gl2_shim` (=> `libref_gles3compat.so`) with the same cvar.
3. Patch `ref_common.c` so the Android name array is `gles3compat, gles1, gl4es`.
4. Patch `vid_sdl2.c`: `VID_SaveWindowSize` custom-resolution FBO/blit with the GLES3 check
   and the five warning strings; keep `VID_NudgeCompositorRepaint`.
5. Make GameUI's video page write `viewmodel_fov` and `nk_render_width`/`nk_render_height`
   (same cvars, same tokens).

## Reproduce

```
python tools/apk_audit/renderer_probe.py \
    <libxash.so> <libref_gles3compat.so> <libref_gles1.so> <libref_gl4es.so>
```

prints the renderer name array (with its `.data.rel.ro` slots), the `r_refdll` default, and the
`viewmodel_fov` struct in each backend. Raw output of the run used here is checked in as
`docs/evidence/renderer_selection.txt`; the per-library source/function diff is in
`docs/evidence/libref_*_{dev_files,added_symbols}.txt`.
