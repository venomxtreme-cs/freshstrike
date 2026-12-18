# freshstrike — NextClient GameUI on Xash3D (Android)

Private port of the **NextClient GameUI/VGUI2 stack** onto **Xash3D FWGS**, rebuilt for
Android, the same way the `CS16Client 1.35` + `Xash3D FWGS 0.21-a4d4155` pair does it.

## What this repo contains

```
docs/
  GAMEUI_IN_XASH.md      how the three layers fit + exact call order + failure table
  MODULE_MATRIX.md       EVERY module the dev shipped, with per-module evidence/status
  LIB_MODIFICATIONS.md   per-library binary audit: what he changed inside each .so
  HOST_PORT.md           what libvgui2_support.so actually is + the InitAPI ABI we must speak
  RENDERING_BACKEND.md   which GL backend the APK loads (GLES3 first) + renderer patches
  APK_CONTENTS.md        every data file added to the two APKs (assets, configs, dex)
  TEST_APK.md            test-on-device plan + repack/sign/install harness (tools/apk_test)
  CI.md                  the GitHub Actions workflow that builds both APKs from source
  ENGINE_PATCHES.md      overlay/xash3d-fwgs: engine changes done and still open
  NAMING.md              English naming policy + original-to-English module map
  HUD_AND_RADAR.md       the cl_dll/nk HUD suite + the NextClient menu pages + NkVoice
  NEXTCLIENT_PATCHES.md  the changes NextClient needs for Xash/Android
  OTHER_MODULES.md       libmenu vs legacy VGUI1 vs the rest of the NextClient modules
port/
  engine/                engine-side loader (vgui2_host.h/.c) + integration steps
  vgui2_support/         the GameUI host library (InitAPI, module loading, GameUI007)
  shims/                 original source-engine tier0/vstdlib + old-ABI adapters (see docs/OTHER_MODULES.md)
upstream/                (git submodules, pinned - see docs/SOURCE_PINS.md)
  NextClient             @ 1b0c7bd   GameUI / VGUI2 / Nitro / Steam proxy
  cs16-client            @ bb60674   game modules + Android host
  xash3d-fwgs            @ f31b8c3   engine (reference build was a4d4155-dirty, not public)
  vgui2-dev              @ bb7fdba   the host's vendored VGUI2 dev package
  freevgui               @ 410c35c   engine-side VGUI2 support API (public)
  vgui2-support          @ 9186837   public `InitAPI` host reference (public)
  source-engine          @ 9f9a205   original public tier0 / tier1 / vstdlib sources
```

Upstream sources are **submodules**, so your changes stay in this repo:

```
upstream/cs16-client    clean upstream  + overlay/cs16-client/
upstream/xash3d-fwgs    clean upstream  + overlay/xash3d-fwgs/
upstream/NextClient     clean upstream  + overlay/NextClient/
```

Apply overlays with `tools/apply_overlay.ps1` (copies files, keeps upstream pristine so you
can `git -C upstream/... checkout .` at any time).

## Two tracks

**Track A — binary reuse (get it running first).**
Ship the five GameUI libraries + the host from the reference APK, add only the engine loader.
Proves your engine/env/assets are correct before any C++ porting. See
`docs/GAMEUI_IN_XASH.md` §0.

**Track B — own build (the actual port).**
Build, in this order, each one independently testable:

1. `libtier0.so` / `libvstdlib.so` shims
2. `vgui2` on GLES2 (`SurfaceNext`/`SchemeNext`)
3. `gameui` + `engine_mini` bound to Xash `cl_enginefuncs_s` (`EngineMini009`)
4. `nitro_api` / `steam_api_proxy`
5. `vgui2_support` (this repo, `port/vgui2_support`)
6. engine patch (this repo, `port/engine`) + assets
7. the HUD suite (`cl_dll/nk`) and the NextClient menu pages — see `docs/HUD_AND_RADAR.md`

"All modules" is not just GameUI: [`docs/MODULE_MATRIX.md`](docs/MODULE_MATRIX.md) lists every
module the dev actually compiled (recovered from the DWARF line tables of the shipped `.so`
files, not from the public repo) and says which of them exist in the reference build:
`gameui`, `engine_mini`, `steam_api_proxy`, `nitro_utils`, `data_encoding`, `TaskCoro`,
`settings_code`, `cvars`, `view`, `crosshair`, the VGUI2 SDK fork, plus `cl_dll/nk`
(radar/crosshair/killfeed/avatars/chat) and the `mainui_cpp` NextClient pages.

## Runtime contract (must match)

```
XASH3D_BASEDIR     → <basedir>/nextclient_gameui.log      (host writes diagnostics)
XASH3D_GAMELIBDIR  → libGameUI.so, libvgui2.so, libtier0.so,
                     libvstdlib.so, libfilesystem_stdio.so
```

The host preloads those with `RTLD_GLOBAL` precisely because they can live in another APK's
library directory. There is no `libsteam_api.so`: the offline Steam stand-in is compiled
into `libGameUI.so`.

## Build (verified)

`port/shims/tier0` and `port/shims/vstdlib` build the original public
`nillerusr/source-engine` tier0/tier1/vstdlib sources with thin old GoldSrc/NCL ABI adapters,
producing `libtier0.so` and `libvstdlib.so` alongside `libvgui2_support.so` (no
`libc++_shared.so` dependency; `libvstdlib.so` links its own copy of the kernel libs and
`libtier0.so`, which provides the Android log/spew side).

```bash
cmake -B build-arm64 -S port -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-21 -DCMAKE_BUILD_TYPE=Release
cmake --build build-arm64
```

On Windows with only the Android SDK installed (no standalone CMake/Ninja):

```powershell
$cm   = "$env:LOCALAPPDATA\Android\Sdk\cmake\3.22.1\bin\cmake.exe"
$nj   = "$env:LOCALAPPDATA\Android\Sdk\cmake\3.22.1\bin\ninja.exe"
$ndk  = "$env:LOCALAPPDATA\Android\Sdk\ndk\29.0.13846066"
& $cm -B build-arm64 -S port -G Ninja "-DCMAKE_MAKE_PROGRAM=$nj" `
      "-DCMAKE_TOOLCHAIN_FILE=$ndk\build\cmake\android.toolchain.cmake" `
      -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-21 -DCMAKE_BUILD_TYPE=Release
& $cm --build build-arm64
```

The old ABI contract with the reference libraries is covered symbol by symbol:
`libtier0.so` still provides all 45 old exports (via the original source-engine tier0 plus the
`tier0_compat.cpp` wrappers), and every `tier0`/`vstdlib` symbol imported by `libGameUI.so` and
`libvgui2.so` (`CommandLine`, `KeyValuesSystem`, `RandomFloat`, libc++ runtime) is covered by the
original source-engine vstdlib build.
`libvgui2_support.so` now exports `InitAPI` (the stock `legacy_vguiapi_t` contract the
engine calls, with `static_assert`s on every offset) plus `InitAPIEx`, our extended entry
point for `port/engine/vgui2_host.c`; everything else is hidden. The whole input path
(`Key`/`Mouse`/`MouseMove`/`TextInput`), `Paint` and `Shutdown` are wired to the VGUI2
interface vtables. Why the module is not what its name suggests (`841 vgui::` symbols,
`0 vgui2::`) is in `docs/HOST_PORT.md`.

## Repo location and cloning

```
https://github.com/venomxtreme-cs/freshstrike   (public)
```

```bash
git clone https://github.com/venomxtreme-cs/freshstrike
cd freshstrike
git submodule update --init --recursive      # brings in the nine pinned upstreams
```

(The GitHub account that owns the token here is `venomxtreme-cs`; `itsmoha21` does not exist.
If you move the repo, only the remote URL changes.)

The repo is public because GitHub Actions minutes for private repos are billed, and the
account's billing is blocked ("recent account payments have failed"); public repos build on
free standard runners. Nothing upstream is redistributed: the tree stores only submodule
gitlinks (commit SHAs), and every pin resolves against a public upstream
(`CS-NextClient/*`, `Velaron/cs16-client`, `FWGS/xash3d-fwgs`, `kungfulon/vgui2-dev`,
`FWGS/freevgui`, `kungfulon/fwgs-vgui2-support`, `nillerusr/source-engine`). See `docs/SOURCE_PINS.md`.

### How the upstreams were imported without cloning them first

Submodule pointers can be written straight into the index, so a huge clone is not needed:

```bash
git update-index --add --cacheinfo 160000,<full-sha>,upstream/<name>
git commit -m "import upstreams"
```

**Important:** because those directories are never checked out, a plain `git add -A`
records them as deleted and drops the gitlinks. After any `git add -A`, restore them with
`tools/pin_submodules.ps1` (does exactly the three `update-index` calls above).

Exact SHAs, dates and the engine-commit caveat are in [`docs/SOURCE_PINS.md`](docs/SOURCE_PINS.md).

## Licensing / attribution

- Xash3D FWGS is GPLv3; cs16-client is GPLv2; NextClient asks that any client built on it
  use a **distinct name** (this repo is "freshstrike", so that is satisfied).
- The reference APK's `libvgui2_support.so` and `libtier0/libvstdlib` shims are someone
  else's build: fine for local testing, not for redistribution.
- Do not ship Valve assets; `resource/`, `gfx/vgui2/` come from the game / NextClient
  assets and must be handled accordingly.
