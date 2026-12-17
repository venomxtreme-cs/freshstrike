# Complete module matrix — everything the NextClient dev shipped

This is the authoritative list of **all** modules involved, not just GameUI. It is derived
from three independent sources, each of which can be re-checked later:

| Evidence source | What it proves |
|---|---|
| **DWARF line tables** in the shipped `.so` files (`REVERSED/tools/dwarf_sources.py`) | which source files were actually compiled into each binary, with the dev's build-machine paths (`D:/MUSICAS/...`) |
| **Symbol tables** (`llvm-nm -C`) | which libraries' code is linked in (statically) vs imported (`.so` dependency) |
| **Public trees** at the pinned SHAs | module names, CMake structure, intended platform |

Re-run everything with:

```powershell
python REVERSED\tools\dwarf_sources.py <lib.so> > sources.txt
```

The extracted lists live in `REVERSED/data/sources/*.txt` and
`REVERSED/data/libGameUI_sources.txt` (1410 entries, 425 from the dev's own trees).

---

## 1. Shipped artifacts and what is inside them

| Artifact (arm64) | Size class | Compiled from (dev's paths) | Notes |
|---|---|---|---|
| `libtier0.so` | small | `dep/NclNitroApi/dep/ncl-hl1-source-sdk/android_stubs/tier0/tier0_android.cpp` | the dev's exact Android stub - now replaced by original public `nillerusr/source-engine` tier0 + old-ABI wrappers in `port/shims/tier0` |
| `libvstdlib.so` | large | `.../android_stubs/vstdlib/vstdlib_android.cpp` | KeyValues + CommandLine + random; now original public `nillerusr/source-engine` vstdlib + hidden tier1 + old-vtable adapters in `port/shims/vstdlib` |
| `libvgui2.so` | large | `ncl-hl1-source-sdk` → `vgui2/src/*`, `vgui2/surfacelib/*`, `tier1/*`, `stb` | the widget toolkit + GLES2 `SurfaceNext`, `Scheme`, `System`, `InputWin32`, `VPanel`, `VPanelWrapper`, `Bitmap`, font amalgam |
| `libGameUI.so` | 19.5k symbols | `nextclient/gameui` (202 files), `engine_mini` (headers + 1 TU), `nitro_utils` (9), `ncl-hl1-source-sdk` `tier1`+`tier2`+`vgui2/vgui_controls`+`public/vgui_controls` (220), `stb` | **GameUI + its own copy of the VGUI2 panel/controls layer**, statically linked curl, mbedtls, concurrencpp, TaskCoro, cvars, crosshair, settings, view |
| `libsteam_api.so` | 838 files | `nextclient/steam_api_proxy/src` (28), `nitro_utils`, `packages/data_encoding`, `stb` | Steam API emulation over Nitro, incl. **`NkVoice`** |
| `libvgui2_support.so` | host | `3rdparty/vgui2_support/{vgui_int,vgui_surf,vgui2_gameui,vgui2_int,vgui2_surf}.cpp` + `3rdparty/vgui2_support_vgui2-dev/src/{interface,KeyValues,Panel,VGui2Interfaces}.cpp` | the **custom host** with `InitAPI`, `BaseUI001`, `VGui2_Startup`, Portuguese logs — see `GAMEUI_IN_XASH.md` |
| `libmenu_android_arm64.so` | 189 files | `cs16-client/3rdparty/mainui_cpp` (fork) | the 2D menu, **with NextClient pages** (Nk*) |
| `libclient_android_arm64.so` | 301 files | `cs16-client/cl_dll` + **`cl_dll/nk`** (47 files) | the client DLL, **with the whole NK HUD/radar/killfeed suite** |
| `libyapb_android_arm64.so` | — | `YaPB` | bots, unrelated to NextClient |
| `libfilesystem_stdio.so` | — | `xash3d-fwgs/filesystem/*` + `VFileSystem009.cpp` | **stock FWGS**, not the NextClient proxy |
| `libxash.so`, `libref_*`, `libSDL2.so` | - | Xash3D FWGS fork | engine + renderers; the three GL backends carry a `viewmodel_fov` cvar and the shipped engine prefers `ref_gles3compat` (`RENDERING_BACKEND.md`) |

### What is statically linked inside `libGameUI.so`

Proven by symbol namespaces (counts from `llvm-nm -C`):

| Component | Symbols | Meaning |
|---|---|---|
| `concurrencpp` | 212 | coroutine/executor runtime for the async account & server browser |
| `curl` | 792 | HTTP for accounts, avatars, GeoIP, server queries |
| `mbedtls` | 1071 | TLS under curl |
| `settings`/`cvars`/`key_binding` | 194 / 47 / 73 | settings registry, cvars, key bindings (`packages/gameplay/*`) |
| `view::` | 157 | the shared view/camera library (`view` package) |
| `crosshair` | 40 (plus `COptionsSubHudCrosshair`) | crosshair model shared with the HUD |
| `TaskCoro` | 13 | task scheduler used by the launcher/gameui |
| `NitroApi` strings | 2748 | Nitro account/backend bindings (`NclNitroApi`) |
| **absent** | — | `ncl_image`, `ncl_material`, `ncl_studio`, `EASTL`, `maxminddb`, `connect_link`, `hwid_collector`, `bzip2`, CMRC — i.e. the newer 3D/`client_mini` stack is **not** in this build |

That last row is the key architectural fact: the APK is NextClient **before** the
`client_mini` rewrite. The HUD/radar live in `cl_dll/nk` (client side), not in a separate
`client_mini` library.

---

## 2. Every upstream module: shipped or not?

`nextclient/` modules (repo `CS-NextClient/NextClient` @ `1b0c7bd`):

| Module | Purpose | In the APK? | Evidence | Android work |
|---|---|---|---|---|
| `gameui` | main menu, server browser, friends, options, console | **yes**, `libGameUI.so` | 202 source paths `nextclient/gameui/src/...` | NDK build; CEF excluded; Xash page added |
| `engine_mini` | GameUI's engine view (`EngineMini009`) | **yes**, compiled in | `next_engine_mini` string, `EngineMini009` interface, 9 `EngineMini` strings | rebind to `cl_enginefuncs_s`, no funchook |
| `client_mini` | HUD/radar/damage/death-notice/crosshair rewrite | **no** | zero `client_mini` sources/symbols; HUD exists in `cl_dll/nk` instead | optional future replacement; port after the nk HUD |
| `nitro_api` | GoldSrc detour engine/account layer (`nitro_api2.dll`) | **partially** — the Nitro *client* code is statically linked into GameUI/steam proxy, but the Windows detour runtime is not | `NitroApi*` strings; no `funchook`/`xbyak` symbols; no `libnitro_api2.so` | use the non-detour parts only; route through engine_mini |
| `steam_api_proxy` | `libsteam_api.so` replacement over Nitro | **yes**, `libsteam_api.so` | 28 source paths incl. `NkVoice.cpp` | build as-is; tolerate `SteamAPI_Init()==false` |
| `filesystem_proxy` | `VFileSystem009` provider (`FileSystem_Proxy.dll`) | **no** | stock `filesystem/*.c` in `libfilesystem_stdio.so` | not needed for Android; keep stock |
| `goldsrc_abi` | runtime hooking of GoldSrc 8684 | **no** | 0 funchook symbols in every shipped lib | **drop** on Android |
| `launcher` | NextClient launcher/updater (`NextLauncher`) | **no** | no launcher source paths; launcher is desktop-only | not applicable to Xash/Android |
| `packages/connect_link` | server connect handoff | no | — | not in this build |
| `packages/data_encoding` | sha256/base encodings | **yes** (into steam proxy) | `data_encoding/src/sha256.cpp` | port directly |
| `packages/data_types` | shared POD types | headers only | — | port headers |
| `packages/gameplay` | container for the five shared game/HUD/settings packages below | **yes** (all five) | build paths + symbols | port the five sub-packages |
| `packages/hwid_collector` | hardware id for accounts | no | — | Android equivalent later |
| `packages/ncl_gl` | GL abstraction | no | — | only needed by `client_mini` |
| `packages/ncl_image` | image loaders | no | — | only needed by CEF/new UI |
| `packages/ncl_material` | material system | no | — | only needed by `client_mini` |
| `packages/ncl_math` | math | headers/templates | — | port headers |
| `packages/ncl_perf` | timers/profiling | inline | — | port headers |
| `packages/ncl_studio` | studio model rendering | no | — | only needed by `client_mini` |
| `packages/ncl_utils` | misc utils | no | — | optional |
| `packages/task_coro` | TaskCoro runtime | **yes** | 13 `TaskCoro` symbols | port |
| `packages/gameplay/view` | shared camera/view | **yes** | 157 `view::` symbols | port |
| `packages/gameplay/cvars` | cvar registry | **yes** | 47 `cvars` symbols | port |
| `packages/gameplay/crosshair` | crosshair model | **yes** | 40 symbols + options page | port |
| `packages/gameplay/settings_code` | settings registry | **yes** | 194 `Settings` symbols | port |
| `packages/gameplay/key_binding` | key binding model | **yes** | 73 `KeyBinding` symbols | port |
| `dep/ncl-hl1-source-sdk` | the HL1 SDK fork = `tier0`, `tier1`, `tier2`, `vgui2`, `public/*` | **yes** | 220 paths | GLES2 surface + fonts (the big one) |
| `dep/nitro_utils` | config/address parsing, `proc_maps` | **yes** | 9 paths | port |
| `dep/stb` | image + truetype | **yes** | 2 paths | port |
| `vgui2_support_vgui2-dev` | vendored VGUI2 dev package (Panel/App/KeyValues/interfaces) | **yes** | 4 DWARF paths (`src/Panel.cpp`, `src/VGui2Interfaces.cpp`, `src/KeyValues.cpp`, `src/interface.cpp`) | **public**: `upstream/vgui2-dev` |
| `dep/SDL2` | gamepad/input | via Xash SDL2 | — | use Xash's SDL2 |
| `dep/curl`, `dep/cpr` | HTTP | **yes** (curl statically) | 792 curl symbols | use NDK-built curl |
| `dep/bzip2` | compression | no | — | not in this build |
| `dep/easyloggingpp` | logging | no | — | not in this build |
| `dep/funchook` | x86 function hooking | **no** | 0 symbols | drop |
| `dep/glad` | GL loader | **no** | — | only needed by `client_mini` |
| `dep/optic` | ray tracing overlay | no | — | irrelevant |
| `dep/nextclientapi_amxx` | AMXX plugin API | no | — | server-side, irrelevant |
| `dep/yy-thunks` | MSVC thunks | no | — | Windows only |

Outside NextClient but part of what the dev built:

| Module | Purpose | Shipped | Evidence |
|---|---|---|---|
| `cs16-client/cl_dll/nk` | **HUD suite** — radar, killfeed, crosshair, chat, avatars, stats | **yes** | 47 source paths |
| `cs16-client/3rdparty/mainui_cpp` + `menus/Nk*` | 2D menu with NextClient settings pages | **yes** | 189 + 5 source paths |
| `xash3d-fwgs` fork (`vgui2_support`, engine loader patches) | loads GameUI, paints VGUI2, touch bridge | **yes** | `libvgui2_support.so`, engine strings |

See `HUD_AND_RADAR.md` for the per-feature breakdown of the first two.

### Binary-only modules (no public sources)

Cross-checking the DWARF paths against the public trees shows four groups that were built
from the dev's private tree and have **no public source** anywhere (the full 478-commit
NextClient history never contained them):

| Group | DWARF proof | Effect |
|---|---|---|
| `gameui/src/Account/*` — `NkAccount`, `NkHttp`, `NkJson`, `NkAvatares`, `NkAvatarSteam`, `NkConversaDialog`, `NkCardServidorAmigo` | paths in `libGameUI.so`, `Account/` absent from `nextclient/gameui/src` | account + friends/chat UI must be reconstructed |
| `steam_api_proxy` friends/avatar/voice (`NkVoice`, `AvatarDownloader`, `AvatarPublisher`, `CustomAvatarStore`, `SteamFriendsProxy`, `SteamBadge`) | only `SteamAPI.cpp` is public | Steam friends/voice must be reconstructed |
| `cl_dll/nk/*` (47 files) | public `cs16-client` has no `cl_dll/nk` | whole HUD suite must be reconstructed |
| `mainui_cpp/menus/Nk*.cpp` (5 pages) | not in public `cs16-client` | settings pages must be reconstructed |

Everything else in the tables above compiles from the pinned submodules.

The binary audit behind these claims — which stock files were *patched*, not just which
files are missing — is in `LIB_MODIFICATIONS.md`, with the raw per-library output under
`docs/evidence/`. Short version: `libxash.so` has 108 added functions in 27 stock files and
9 new sources, plus inline patches without new symbols (`ref_common.c` renderer order,
    `vid_sdl2.c` custom render resolution); `libclient` has 4 hooks; `libmenu_android` has 5
new menu files; `libGameUI` has 12 hooks; `libfilesystem_stdio` has 3; the three `libref_*`
GLES backends each add the `viewmodel_fov` cvar (no new files/functions); `libyapb`, the
engine menu and SDL are untouched.

---

## 3. Interfaces the shipped build exports / consumes

| Interface string | Exported by | Consumed by |
|---|---|---|
| `GameUI007`, `GameUINext004`, `ServerBrowserEx001` | `libGameUI.so` | engine, `libmenu` |
| `GameMenuExports001` | `libmenu_android_arm64.so` | GameUI (2D menu handoff) |
| `EngineMini009` | inside `libGameUI.so` | GameUI internals |
| `BaseUI001`, `InitAPI` | `libvgui2_support.so` | engine |
| `VGUI_Surface026` / `Next001`, `VGUI_Scheme009` / `Next001` | `libvgui2.so` | GameUI, support lib |
| `VGUI_Panel007`, `VGUI_ivgui006`, `VGUI_Input004`, `VGUI_InputInternal001`, `VGUI_Localize003`, `VGUI_System009` | `libvgui2.so` | GameUI, support lib |
| `KeyValues003`, `VFileSystem009` | `libvstdlib.so` / `libfilesystem_stdio.so` | everyone |
| `NITRO_API_001` | Nitro client code (static) | GameUI account pages |

---

## 4. Port order (dependency-true)

```text
tier0 shim ─┐
vstdlib shim ├─▶ vgui2 (GLES2 SurfaceNext/Scheme/system/fonts) ─▶ vgui2_support host
             │                                                        │
             └─▶ engine_mini (on cl_enginefuncs_s) ──▶ gameui ◀────────┘
                                                        │
                          packages: settings_code, cvars, view, crosshair, TaskCoro,
                                    data_encoding, nitro_utils, stb, curl, mbedtls
                                                        │
                          steam_api_proxy (avatars, friends, NkVoice)
                                                        │
                          libmenu Nk pages  ◀── shared .res/config files ──▶  cl_dll/nk HUD
```

Status of each step:

- [x] `tier0` shim — rebuilt, 45/45 exports match
- [x] `vstdlib` shim — rebuilt, every imported symbol covered
- [ ] `vgui2` GLES2 — next milestone (`SurfaceNext`/`Scheme`/fonts)
- [ ] `vgui2_support` host — glue/input in progress (`port/vgui2_support`)
- [ ] `engine_mini` on `cl_enginefuncs_s`
- [ ] `gameui` build integration
- [ ] `settings_code`/`cvars`/`view`/`crosshair`/`TaskCoro`
- [ ] `steam_api_proxy` (incl. `NkVoice`)
- [ ] `cl_dll/nk` HUD suite
- [ ] `mainui_cpp` Nk pages
- [ ] assets (`resource/`, `gfx/vgui2/`, `nextclient_*.txt`)

---

## 5. Features covered, by module

`gameui` — main menu, Find Servers (Internet/LAN/Favorites/History/Spectate/Friends tabs +
Xash3D tab), server info/add-server/password dialogs, GeoIP, Friends dialog, account pages,
avatars, chat dialog, game console (with NextClient console), Options pages (audio, video,
mouse, keyboard, multiplayer, HUD crosshair, radar, killfeed, chat), Create Game, demo
player/editor, mod info, loading dialog, player list, sign-on/notice panel.
`client_mini` (not shipped) has the successors of the HUD pieces.

`cl_dll/nk` — HUD radar (BSP overview, enemies, tracks, figures, file loading, notices),
HUD crosshair (with cvars), kill detection + killfeed, scoreboard with avatars, chat,
2D drawing helpers, stats, view/zoom, server extras, control/binding helpers.

`mainui_cpp` Nk pages — `NkMenu`, `NkChatSettings`, `NkCrosshairSettings`,
`NkFeedSettings`, `NkRadarSettings`, plus gyro/gamepad/input-device support.

`steam_api_proxy` — Steam user/friends/apps/utils/gameserver emulation, avatar
publish/download/store, RevEmu ticket, Rijndael/sha2 helpers, **`NkVoice`** voice transport.

---

## 6. Things that look like modules but are not

- `libmenu` vs GameUI: two different loaders, both run. GameUI does not replace libmenu.
- `freevgui` in `xash3d-fwgs/3rdparty`: VGUI1 toolkit, not built on Android - but its
  `platform/xash3d-fwgs/app.cpp` is the reference implementation of the `InitAPI` host
  contract, so it is pinned as `upstream/freevgui` for the host port.
- `filesystem_proxy`: the APK uses stock `libfilesystem_stdio.so`; the NextClient proxy is
  a Windows convenience only.
- CEF browser: `src/Browser` is excluded from every non-Windows build (the SDK note is
  literally "real CEF isn't ported to Linux here"), and no CEF symbols exist in the APK.
