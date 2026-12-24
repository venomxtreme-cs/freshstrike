# Building both APKs in GitHub Actions

Workflow: [`.github/workflows/build-apks.yml`](../.github/workflows/build-apks.yml)

It produces the same two APKs the developer shipped — the engine app and the CS 1.6 client —
but **from source only**:

| Job | Source | Gradle task | Artifact |
|---|---|---|---|
| `xash3d` | `FWGS/xash3d-fwgs` @ `f31b8c3b` | `assembleContinuous` | `xash3d-fwgs-apk` |
| `cs16` | `Velaron/cs16-client` @ `bb60674` | `assembleGitRelease` + `apksigner` | `cs16-client-apk` |
| `publish` | downloads both APK artifacts | — | pushes them to the private `venomxtreme-cs/freshstrike-private` repo |

No reference APK is downloaded, unpacked or repacked anywhere in the pipeline.

## Private APK mirror

After both build jobs succeed, the `publish` job uploads the two APKs to
[`venomxtreme-cs/freshstrike-private`](https://github.com/venomxtreme-cs/freshstrike-private)
on its `main` branch:

* `app-continuous.apk` — Xash3D FWGS engine (`su.xash.engine.test`)
* `app-git-release.apk` — CS 1.6 client (`su.xash.cs16client.freshstrike`)
* `BUILD_INFO.txt` / `README.md` — source commit, workflow run link, ABIs and build time

Each publish is a fresh orphan commit force-pushed to `main`, so the repo always holds
the latest pair without accumulating APK history. The generated README tells users to
install **both** APKs, because the engine APK owns the running
`libvgui2_support.so`/`libGameUI.so` stack and updating only the CS 1.6 client launcher
cannot update GameUI. The push authenticates with a
read-write deploy key scoped to `freshstrike-private` only, stored as the
`FRESHSTRIKE_PRIVATE_DEPLOY_KEY` secret in the public repo. Keeping the build in the
public repo avoids the private-repo Actions billing block; the private repo is only the
download mirror. The 90-day public artifact uploads remain as a second copy.

## Why this repo is public

Private-repo Actions minutes are billed, and this account's billing is blocked, so every job
died at startup with *"The job was not started because recent account payments have failed or
your spending limit needs to be increased"* — zero steps, jobs created and failed in a second.
Public repos run on free standard runners, so the repo was made public
(`venomxtreme-cs/freshstrike`). Nothing upstream is redistributed: the tree holds only
submodule gitlinks and this repo's own code, and every pin resolves against a public upstream.

## What "with our mods" means

The workflow builds the pinned upstream trees, then overlays this repo on top before compiling:

1. **`port/`** — always built with the Android NDK for the requested ABI and copied into
   `android/app/src/main/jniLibs/<abi>/` of both apps:
   * `libvgui2_support.so` (the GameUI host, `InitAPI`/`InitAPIEx`)
   * `libtier0.so`, `libvstdlib.so` (original public `nillerusr/source-engine`
     tier0/tier1/vstdlib + old-ABI adapters, needed by `libGameUI`/`libvgui2`)
2. **`overlay/xash3d-fwgs/`** — copied over the engine tree if present. This is where the
   engine patch set lands: `vgui_draw.c` (VGUI ABI + `InitAPI` probe), `ref_common.c`
   (renderer order), `vid_sdl2.c` (custom render resolution), `filesystem/android.c`
   (asset index), `android.c` (JNI hooks), `in_joy.c`/`soundlib`,
   `cl_hitch.c` (frame-hitch profiler) and `cl_presence.c` (presence publisher),
   both hooked from `cl_main.c` (which also adds the server-query `ping` key via
   `NET_GetQueryLatencyMs`), `common/masterlist.c` (query RTT tracking),
   `mod_bmodel.c` (reachable clipnode bound),
   `dll_int/cl_game.c` (SteamID helpers + `pfnGetPlayerInfo` + voice tweak wrappers),
   `common/ivoicetweak.h` + `engine/client/voice.h` + `engine/client/sound/voice.c`
   (NextClient voice tweak ABI, microphone loopback test and `voice_micboost`),
   `parse/cl_parse.c` (`svc_print` status hook),
   `common/host.c` + `common/cvar.c` + `common/config_save.h` (deferred config
   autosave timer and `Host_ConfigChanged`), `common/cmd.c`
   (`nk_userconfig_tirar` userconfig comment/backup command, English messages),
   `client/input/in_keys.c` (`Key_RepairBinds` default mouse/wheel bind repair and
   `key_bind_repair_ver` guard cvar), `client/input.h`,
   `common/http/net_http_xash.c` + `common/net_ws.h` (`HTTP_SubmitToMemory` /
   `HTTP_PostToMemory` / `HTTP_RequestToMemory` with method, headers, body and
   Content-Type support, validation and redirect rewriting),
   and `XashActivity.java` (`presencePost` /
   `restartGame` app-shell hooks; no MOTD; landscape orientation requested before
   `super.onCreate`), `android/app/src/main/AndroidManifest.xml` (`sensorLandscape`),
   `server/sv_game.c` + `dll_int/cl_game.c` missing-cvar warning dedupe,
   `server/sv_cmds.c` dedicated-only operator pause commands, `ref/gl/gl_opengl.c`
   GLES texture-unit query fix, and `tools/ci/patch_sdl_android.py` (patching
   SDL's `Android_GLES_SwapWindow` to recover from a recreated EGL surface).
3. **`overlay/cs16-client/`** - copied over the game tree if present: `cl_dll/nk` HUD suite,
   `mainui_cpp` `Nk*` pages, client hooks, `cl_dll/particleman/CFrustum.cpp`
   (`GL_PROJECTION_MATRIX` fixed to `0x0BA7`), and the Android launcher guard
   (`android/app/src/main/java/su/xash/cs16client/EngineGuard.java`,
   `MainActivity.java`, `CZeroActivity.java`). Because Xash3D loads GameUI libraries
   from the engine APK, the launcher refuses to start an engine older than
   `versionCode` 42790979 (the first build with the new GameUI stack) and shows a
   dialog telling the user to install `app-continuous.apk`. `HostStartupImpl` also logs
   `FreshStrike build=<commit> host=<path>` so `nextclient_gameui.log` identifies the
   exact host library and source build that actually ran.

Until those overlay directories exist, the jobs still build: pinned upstream + our `port/`
libraries. So the pipeline is green from day one and each ported module is picked up the moment
it is committed — nothing in the workflow has to change to "include the mods".

## Module coverage of the current build

Being explicit about what the two jobs actually compile, because "the mods" is not one thing —
half of NextClient's Android build is public and half never was:

| Module | Where it comes from | State |
|---|---|---|
| `libvgui2_support.so` (VGUI host: `InitAPI`, input, paint, shutdown) | our `port/vgui2_support` | **built** |
| `libtier0.so`, `libvstdlib.so` (Android shims GameUI/vgui2 link against) | original public `nillerusr/source-engine` `tier0`/`tier1`/`vstdlib` + `port/shims` old-ABI adapters | **built** |
| engine, filesystem, menu, three GLES renderers | `xash3d-fwgs` pin | **built** (stock) |
| `cl_dll`, ReGameDLL_CS, `mainui_cpp`, yapb | `cs16-client` pin | **built** (stock) |
| NextClient GameUI (`libGameUI.so`, GameUI 2.4.0) | `CS-NextClient/NextClient` pin - built by our Android CMake port in `port/gameui/` with SDK/NextClient overlays; private `Nk*`/`Account/*` modules are not in the public tree | **built** (kept in the build tree but no longer packaged: `gameui10210/libGameUI.so` is the shipped GameUI) |
| Full Valve GameUI 10210 (`libGameUI.so`) | `V3tR1l1oN/GameUI-10210` pin `86ff094`, built by `port/gameui10210/` (129 GameUI sources + vgui2 controls + career/demo UI + support sources, Android overlays, offline Steam/SDL shims compiled in) | **built and packaged** (replaces NextClient `libGameUI.so` in both APKs) |
| `libvgui2.so` (runtime GameUI links to) | `ncl-hl1-source-sdk` pin `7950219`, `vgui2/src` — text is drawn by the host's TrueType atlas (`port/vgui2_support/src/host_font.cpp`) | **built** |
| Steam stand-in | `port/gameui/android/steam_api_stub.cpp` compiled hidden into `libGameUI.so` — offline apps/utils/matchmaking defaults; no `libsteam_api.so` built, linked, packaged or preloaded | **built** (offline stub) |
| NextClient HUD (`cl_dll/nk`, 47 files: radar, killfeed, avatars) | **not public** — exists only inside the shipped `libclient_android_arm64.so` | **cannot be compiled from source at all** |
| `Nk*` menu pages (`mainui_cpp/menus`) | **not public** — same reason | **cannot be compiled from source at all** |
| NextClient assets (`cstrike/`, `platform/`) | `CS-NextClient/NextClient` `assets/` (Git LFS) | copyable; the game reads them from external storage, not from APK assets |

So the engine APK can gain the full NextClient GameUI once the Android port of that tree is
done, but the CS16 APK can never gain the NextClient HUD from GitHub: those sources were never
published, and the only place they exist is the developer's binary. Adding them would mean
reimplementing them from the reverse-engineered evidence in `HUD_AND_RADAR.md`.

`tools/ci/apk_manifest.py` now runs in both jobs and fails the build if `libvgui2_support.so`,
`libtier0.so`, `libvstdlib.so`, `libGameUI.so`, `libvgui2.so` (and
`libxash.so` for the engine APK) are not inside the artifact, or if any
`libsteam_api.so` entry is present, so the pipeline cannot silently
regress to a stock APK. The copied native libraries are stripped with the NDK `llvm-strip`
before packaging because the GameUI build retains DWARF sections in Release.

## Engine build details the workflow relies on

`android/app/build.gradle.kts` has no CMake; it hands the build to the engine's own
`scripts/configure-ninja.py`, which:

* clones SDL2 `release-2.32.8` into `3rdparty/SDL` and configures it,
* clones `FWGS/hlsdk-portable` `mobile_hacks` into `3rdparty/hlsdk-portable`,
* configures `3rdparty/mainui` (`-DBUILD_AS_PART_OF_ENGINE=ON`),
* runs `waf configure --android=<abi>,,21 --enable-bundled-deps` and generates ninja.

That is why the job does `git submodule update --init --recursive` and why SDL2 arriving late is
fine. `android/app/build.gradle.kts` also adds `3rdparty/extras/xash-extras` to the assets and
`3rdparty/SDL/android-project/...` to the Java sources, so both must exist before Gradle
configures — the submodule update covers them.

## Game build details

`cs16-client/android` uses `externalNativeBuild.cmake` on the repo's root `CMakeLists.txt`, which
adds `cl_dll`, `3rdparty/ReGameDLL_CS`, `3rdparty/mainui_cpp` and `3rdparty/yapb`. Its
`ndkVersion` is `28.2.13676358`, so the job installs that NDK too; our own `port/` libraries are
built with `29.0.14206865` (same as the engine APK) and are compatible.

Release output has no signing config upstream, so the job `zipalign`s and `apksigner`s
(`--v1 --v2 --v3`) the APK with the committed debug key `tools/ci/ci.keystore` (alias
`freshstrike`, store/key password `android`, `CN=freshstrike CI`, cert SHA-256
`60:32:A2:85:...:C9:82`). Keeping the key in the repo — the same approach as upstream's
`android/debug.keystore` — means every run produces the same signer, so a new build
installs over the previous one. It is public by design and not for store releases. The
artifact installs next to the original Play/developer app (different package id and
signature), so the original does not need to be uninstalled. The engine job only signs
an engine APK if upstream's build output is not already signed; that fallback uses the
same committed key.

Run `49434405576` and earlier cs16 artifacts were signed with a per-run generated key;
if one of those was installed, uninstall it once with
`adb uninstall su.xash.cs16client.freshstrike` before installing a current build.

## CS16 GameUI assets and resource overrides

The `cs16` job stages the GameUI resource tree in
`$RUNNER_TEMP/cs16/android/app/src/main/assets` in this order:

1. `port/gameui/fallback_assets/` — complete stock Counter-Strike/Valve/Condition
   Zero UI resources: loading dialogs, menus, schemes, English and translated
   `gameui_*`/`valve_*`/`cstrike_*`/`platform_*`/`vgui_*`/`serverbrowser_*`/`trackerui_*`
   strings, 800/1280 loading backgrounds, HD layouts, career textures and map
   thumbnails, shell lists/splash, `platform/Friends`, `platform/servers`, `gfx/vgui`
   weapon/skin art and UI sounds, so dialogs resolve even when the external game
   directory is missing files.
2. `$RUNNER_TEMP/ncl/NextClient/assets/cstrike/` and `.../platform/` — the NextClient
   resource overlay and platform data.
3. `port/gameui/ui_overrides/resource/` — FreshStrike's corrected resources:
   `OptionsSubVideo.res`, `OptionsSubMultiplayer.res`, `OptionsSubVoice.res`,
   `OptionsSubMiscellaneous.res`, `OptionsSubAudio.res`,
   `MultiplayerAdvancedDialog.res` and `GameLogo.res`.
4. The merged `resource/` tree is mirrored to `Resource/`, the servers tree to
   `servers/`/`Servers/`, and `sound/UI` to `sound/ui`, because APK asset lookups are
   case-sensitive while the engine and GameUI mix both spellings.

The GameUI libraries are built from `port/gameui10210` (full Valve GameUI 10210)
instead of `port/gameui`; CI copies `$build/gameui10210/libGameUI.so` into jniLibs.
The workflow's staging and manifest checks assert the expanded fallback tree
(`BackgroundScheme.txt`, `HD_BackgroundLayout.txt`, 800/1280 backgrounds,
`Career*.res`, `career_points.tga`, `cs_logo.tga`, `DialogHelpIngame.res`, BuyMenu
resources, translated resource/platform/Friends/servers strings, `gfx/vgui`,
`gfx/career`, `gfx/thumbnails`, `gfx/shell`, and both `sound/UI`/`sound/ui`).

The override files remove `BuildModeDialog` blocks (which otherwise create visible
floating dialogs), fix `OptionsSubVoice.res` field names, hide the page-local
Cancel/OK/Apply buttons duplicated by `PropertyDialog`, fit the pages to the 589x370
logical page area, add the missing EAX/A3D toggles to `OptionsSubAudio.res`, and provide
`GameLogo.res` for the main-menu logo. The staging step and `apk_manifest.py` both assert
that all overrides are present under both `assets/resource/` and `assets/Resource/`.

## Running it

```bash
gh workflow run build-apks.yml -f abi=arm64-v8a
gh run watch
gh run download <run-id>
```

Manual dispatch takes `abi`, a space-separated list defaulting to
`arm64-v8a armeabi-v7a` so one APK installs on both 64-bit and 32-bit phones; push
triggers run on changes to `port/`, `overlay/`, `tools/ci/` or the workflow itself.

The list is written into each Gradle project by `tools/ci/patch_android_abis.py`
(engine `ninja.abiFilters`, game `defaultConfig.ndk.abiFilters`). Do not use
`-Pandroid.injected.build.abi` for this: AGP accepts a single ABI there and silently
keeps the first, which is how run `49434405576` produced arm64-only APKs. Adding
another ABI also requires the `port/` libraries for it, since the verifier requires
`libtier0.so`, `libvstdlib.so` and `libvgui2_support.so` in every packaged ABI.

## Not in the pipeline yet

* stock game content (maps, models, sounds) - never shipped by anyone, comes from the user's own
  Half-Life/CS install.
