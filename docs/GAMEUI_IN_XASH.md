# How to make GameUI run inside Xash (the way the dev did it)

> **Shipped build note:** FreshStrike now packages `port/gameui10210` — the full
> Valve GameUI 10210 source (`V3tR1l1oN/GameUI-10210` @ `86ff094`, 129 GameUI/vgui2
> sources + support sources) built as `libGameUI.so` — instead of the partial
> NextClient GameUI. The host/engine contract below is unchanged; `GameUI007` and
> the stock dialogs/career UI now come from GameUI 10210, while the engine/host,
> `libtier0`/`libvstdlib` shims and `libvgui2` stay layered underneath.

This is the working recipe derived from `CS16Client_1.35` + `Xash3D FWGS 0.21-a4d4155`.
Three layers have to agree: **engine**, **host library**, **GameUI module**.

```
libxash.so (your engine fork)
  │  Host_Init: setenv(XASH3D_BASEDIR, XASH3D_GAMELIBDIR)
  │  dlopen("libvgui2_support.so") → dlsym("InitAPI")
  │  InitAPI(&api)                     ← host fills {Startup,Shutdown,Paint,Activate,...}
  │  api.Startup(gameui_path, w, h, &cl_engfuncs)
  ▼
libvgui2_support.so (the host)
  │  opens <basedir>/nextclient_gameui.log
  │  dlopen("libfilesystem_stdio.so") → CreateInterface("VFileSystem009")
  │  preload libtier0, libvstdlib, libvgui2, libsteam_api  (RTLD_GLOBAL!)
  │  dlopen("libGameUI.so")
  │  SteamAPI_Init() (optional)
  │  factory = GameUI.CreateInterface
  │  factory("GameUI007") → g_gameUI
  │  InitializeVGui2Interfaces("...", factories, n)   ← binds VGUI2 surface/input
  │  root panel created, GameUI::Initialize(factories, 3)
  │  GameUI::Start(cl_enginefuncs_s*, 0, ...)
  ▼
libGameUI.so (NextClient, rebuilt for Android)
     GameUI007 / GameUINext004 / ServerBrowserEx001
     draws through libvgui2.so (SurfaceNext/SchemeNext on GLES2)
```

The 2D menu (`libmenu`) is **not** replaced. The engine keeps calling `UI_*`; GameUI is a
second, independent UI that draws over the game and is toggled with
`ActivateGameUI/HideGameUI/IsGameUIActive`.

---

## 0. Fastest path: prove it works before you rewrite anything

Use the shipped binaries to get a running reference on your engine, then replace one piece
at a time.

1. From `CS16Client_1.35-bb60674.apk` take, per ABI:
   `libGameUI.so`, `libvgui2.so`, `libsteam_api.so`, `libtier0.so`, `libvstdlib.so`.
   From `Xash3D FWGS 0.21-a4d4155.apk` take `libvgui2_support.so`.
2. Put them all in **one directory** and export it:
   ```sh
   export XASH3D_BASEDIR=/storage/emulated/0/xash
   export XASH3D_GAMELIBDIR=/storage/emulated/0/xash/libs
   ```
3. Copy assets into the game dir: `resource/*.res`, `resource/UI/*`, `gfx/vgui2/**`,
   `nextclient_*.txt`, `gameui_*.txt`.
4. Start the game, then read `$XASH3D_BASEDIR/nextclient_gameui.log`.
   If the last line is `chegou ate Initialize/Start`, the host reached the GameUI.

Anything that fails prints its own exact line (see §6).

---

## 1. Engine side (your `libxash` fork)

Drop in `port/engine/vgui2_host.h` + `vgui2_host.c` (in this repo). Then:

```c
// Host_Init(), after FS_Init / game dir is known
setenv("XASH3D_BASEDIR",    si.basedir,    1);
setenv("XASH3D_GAMELIBDIR", gamelibdir,    1);
VGui2_LoadHost("libvgui2_support.so", gamelibdir,
               GameUI_path, &cl_engfuncs, vid.width, vid.height);

// V_Init() / every resolution change
if (VGui2_Host() && VGui2_Host()->Startup)
    ;  // Startup already called; re-call only if your host supports resize

// each frame, after the 2D menu decided not to draw
VGui2_Frame();

// input (before the 2D menu consumes it)
if (VGui2_IsActive()) { VGui2_HandleKey(down, keynum, 0); return; }

// shutdown
VGui2_UnloadHost();
```

Order matters: the host needs the **filesystem** up (it resolves `VFileSystem009`) and the
**game directory** known (it loads GameUI from `XASH3D_GAMELIBDIR`).

`GameUI_path` — the module name/path. The dev's engine builds `"%s/%sGameUI.%s"`
(directory + `lib` + `GameUI` + `so`) and reports `can't initialize gameui DLL: %s` on
failure. Any path works as long as the host receives it.

### Two ways to wire the host

| Option | When | Consequence |
|---|---|---|
| **Reuse `libvgui2_support.so`** (shipped) | you want it working now | its `InitAPI` writes *its own* struct layout, not ours — see appendix A. You must either match those offsets or only call `InitAPI`+`Startup` and take `Startup/Shutdown/Paint` from its exported `VGui2_*` symbols |
| **Build `port/vgui2_support`** | you want everything in your repo | you own the struct (`vgui2_host.h`), but you also have to implement the `vgui2::InitializeVGui2Interfaces/surface()/input()` glue (§2) |

For the second option the remaining glue is the real work: the shipped host is not a thin
loader, it also initializes VGUI2 (`InitializeVGui2Interfaces`), creates the root panel and
wires input (`vgui2::input()`, `vgui::XashKey`). That code is **not** in `FWGS/freevgui`
(that is VGUI1) nor in `kungfulon/fwgs-vgui2-support` (2019, VGUI1-era), so plan for it — but
both are pinned (`upstream/freevgui` @ `410c35c`, `upstream/vgui2-support` @ `9186837`) because
their `platform/xash3d-fwgs/app.cpp` / `vgui2_support/src/vgui_int.cpp` give the exact
`InitAPI` fill order and pointer-vs-copy rule to copy.

---

## 2. Host library (`libvgui2_support.so`)

Exports: `InitAPI`, `CreateInterface`. Recovered sequence (all steps logged):

1. `<XASH3D_BASEDIR>/nextclient_gameui.log` (append), fallback `/sdcard/xash/`.
2. `Sys_LoadModule("libfilesystem_stdio.so")` → `CreateInterface("VFileSystem009")`.
3. From `XASH3D_GAMELIBDIR`: `dlopen(..., RTLD_GLOBAL)` for `libtier0.so`,
   `libvstdlib.so`, `libvgui2.so`, `libsteam_api.so`.
   **This is the trick that makes a GameUI from another APK directory load at all.**
4. `Sys_LoadModule(GameUI)`.
5. `SteamAPI_Init()` (non-fatal if it returns false / is missing).
6. `Sys_GetFactoryThis()` + `Sys_GetFactory(GameUI)` (both non-null).
7. `BaseUI::Initialize(factories, 3)`:
   - loads 3 modules (GameUI + two more),
   - builds a factory array (with a null factory as filler),
   - `factory("GameUI007")` → `g_gameUI`, `factory("GameConsole…")` → console,
   - `vgui2::InitializeVGui2Interfaces(name, factories, count)`,
   - stores `vgui2::surface()`.
8. `BaseUI::Start(surface, n)`:
   - creates the VGUI2 root panel (`vgui2::Panel`, cursor, bounds, invisible),
   - gets the scheme/fonts, attaches the surface,
   - passes the engine surface pointer into the GameUI object.
9. From then on, engine calls go straight into the GameUI vtable.

### GameUI vtable slots (verified, arm64)

| Method | Offset |
|---|---|
| `ActivateGameUI` | `+0x28` (slot 5) |
| `HideGameUI` | `+0x58` (slot 11) |
| `IsGameUIActive` | `+0x60` (slot 12) |

`port/vgui2_support/src/vgui2_startup.cpp` already calls these.

### Input path (verified)

```
engine key → vgui_support::VGui_Key(action, code)
           → vgui::XashKey(action, code)        (scancode → VGUI key mapping)
           → VGui2_Key(action, code)            (NK wrapper)
                ├─ vgui2::surface()->… (+0x2a0)
                └─ vgui2::input()->…   (+0x28)
```

So input must go into **VGUI2's input singleton**, not into `IGameUI`.

---

## 3. GameUI module requirements (`libGameUI.so`)

Exports `CreateInterface` only. Must serve:

```
GameUI007, GameUINext004, ServerBrowserEx001, EngineMini009
```

Compiled from `CS-NextClient/NextClient` with these Android changes (the dev's diff):

1. **No `goldsrc_abi` / funchook** on Android (`funchook` = 0 symbols in the shipped lib).
   The engine binding becomes `EngineMini009` over the `cl_enginefuncs_s` pointer passed to
   `CGameUI::Start`. Xash's `cl_enginefuncs_t` is the legacy GoldSrc table, so most
   `engine_mini` calls map 1:1; remove only the build-specific detours.
2. **VGUI2 GLES2**: `ncl-hl1-source-sdk` `vgui2` on EGL/GLES2 (`SurfaceNext`,
   `SchemeNext`), fonts from `VFileSystem009`.
3. **CEF browser excluded** (`src/Browser/`), as upstream already does for non-Windows.
4. **Dependencies**: `libtier0.so` + `libvstdlib.so` shims (yours), plus statically linked
   curl/concurrencpp/mbedtls (this is what the `_deps/...` build paths in the shipped lib
   prove).
5. **Assets**: `resource/GameMenu.res`, ServerBrowser/Friends/Options/CreateGame `.res`,
   `ClientScheme.res`, `nextclient_*.txt`, `gameui_*.txt`, `gfx/vgui2/**`.

`CGameUI::Start(cl_enginefuncs_s*, int, void*)` already has the right shape — that is why
the port is possible at all.

---

## 4. Coordination with the 2D menu

- Keep `libmenu` loaded: Xash requires `GetMenuAPI` (`UI_Init`, `UI_UpdateMenu`,
  `UI_SetActiveMenu`, `UI_KeyEvent`, `UI_IsVisible`, …).
- `UI_SetActiveMenu(int)` in libmenu gates on `uiStatic+0xFC` and switches engine input
  between menu and game (`EngFuncs +0x198/0x1A0`).
- `UI_IsVisible()` = `(uiStatic+0xFC != 0) && (uiStatic+0x2C > 0)`.
- When `VGui2_IsActive()` is true: skip drawing the 2D menu and route input to the host.
  GameMenu.res commands (`OpenServerBrowser`, `OpenFriendsDialog`, `OpenConsole`) are
  handled by GameUI, not by libmenu.

---

## 5. Build order that avoids dead ends

1. `libtier0.so` / `libvstdlib.so` shims.
2. `vgui2` GLES2 (`SurfaceNext`/`SchemeNext`).
3. `gameui` + `engine_mini` (Xash ed.).
4. `nitro_api` / `steam_api_proxy` (may be no-op without Steam).
5. host (`vgui2_support`).
6. engine patch + assets.

Each step is testable: the host log tells you exactly which module failed to load.

---

## 6. Failure → cause table (exact strings)

| Log / engine line | Meaning |
|---|---|
| `Failed to load vgui2_support library: %s` | engine could not `dlopen` the host (path/ABI) |
| `Failed to find InitAPI entry point …` | host is not the right build (no `InitAPI` export) |
| `VGui2_Startup: Sys_LoadModule(filesystem_stdio) falhou` | `libfilesystem_stdio.so` not in `XASH3D_GAMELIBDIR`/`LD_LIBRARY_PATH` |
| `VGui2_Startup: factory nao resolveu FILESYSTEM_INTERFACE_VERSION (VFileSystem009)` | wrong filesystem lib version |
| `VGui2_Startup: pre-carga de "%s" falhou: %s` | missing `libtier0/libvstdlib/libvgui2/libsteam_api` next to GameUI |
| `VGui2_Startup: XASH3D_GAMELIBDIR nao definida …` | env var not exported by the launcher |
| `VGui2_Startup: Sys_LoadModule(GameUI) falhou` | `libGameUI.so` missing or its `DT_NEEDED` unresolved |
| `VGui2_Startup: um dos factories (this/GameUI) veio nulo` | GameUI has no `CreateInterface` |
| `VGui2_Startup: BASEUI_INTERFACE_VERSION nao resolveu` | host's own factory broken (build issue) |
| `can't initialize gameui DLL: %s` | engine-side wrapper failed |
| `%s: can't init menu API` | `libmenu` missing — 2D menu broken (independent of GameUI) |

---

## Appendix A — shipped `InitAPI` layout (arm64, `libvgui2_support.so` @ `0x6de20`)

If you reuse the binary host, this is what it writes into your struct (`x0` = your api):

| Offset | Value |
|---|---|
| `+0x0f8` | `0x6cfe0` (BaseUI-ish thunk) |
| `+0x100` | `vgui_support::VGui_Startup(const char*, int, int, void*)` |
| `+0x108` | `vgui_support::VGui_Shutdown()` |
| `+0x110` | `vgui_support::VGui_Paint()` |
| `+0x118` | `0x6cf5c` |
| `+0x120` | `0x6cfb4` |
| `+0x128` | `0x6cf88` |
| `+0x130` | `VGui2_NeedKeyboard` |
| `+0x210` … `+0x2b0` | `VGui2_*` table (21 slots) |

`VGui2_*` table order (slot 0 at `+0x210`):

```
0  VGui2_IsConsoleVisible      7  VGui2_AddServerPlayersToList   14 VGui2_StartProgressBar
1  VGui2_NeedKeyboard          8  VGui2_ShowConsole             15 VGui2_ContinueProgressBar
2  VGui2_IsActive              9  VGui2_HideConsole             16 VGui2_StopProgressBar
3  VGui2_GameUIHide           10  VGui2_ClearConsole            17 VGui2_SetProgressBarStatusText
4  VGui2_GameUIActivate       11  VGui2_ConsolePrintf           18 VGui2_SetSecondaryProgressBar
5  VGui2_IsGameUIActive       12  VGui2_LoadingStarted          19 VGui2_SetSecondaryProgressBarText
6  VGui2_AddServerToList      13  VGui2_LoadingFinished         20 vgui::g_rootPanel
```

Use `tools/dump_reloc_slots.py <lib> 0xce9b8 21` (in `HEREWEGO/REVERSED`) to re-check.

---

## Appendix B — what the host loads in `BaseUI::Initialize`

`0x6d020`: three `Sys_LoadModule` calls, then it builds a factory array from
`provided[0..2]` and `Sys_GetFactory(module[0..1])` (null-factory filler), then:

```
provided[2]("GameUI007")        -> g_gameUI      (global 0xd7ad0)
provided[2]("GameConsole…")     -> g_gameConsole  (global 0xd7ad8)
vgui2::InitializeVGui2Interfaces(name, factories, count)
vgui2::surface()                -> stored
initialized = 1
```

`BaseUI::Start` (`0x6d174`) allocates the root `vgui2::Panel`, sets cursor/bounds/
visibility, attaches the engine surface and hands the GameUI object its engine surface
pointer. Reimplement in that order.
