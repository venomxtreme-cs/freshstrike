# Building both APKs in GitHub Actions

Workflow: [`.github/workflows/build-apks.yml`](../.github/workflows/build-apks.yml)

It produces the same two APKs the developer shipped — the engine app and the CS 1.6 client —
but **from source only**:

| Job | Source | Gradle task | Artifact |
|---|---|---|---|
| `xash3d` | `FWGS/xash3d-fwgs` @ `f31b8c3b` | `assembleContinuous` | `xash3d-fwgs-apk` |
| `cs16` | `Velaron/cs16-client` @ `bb60674` | `assembleGitRelease` + `apksigner` | `cs16-client-apk` |

No reference APK is downloaded, unpacked or repacked anywhere in the pipeline.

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
   * `libtier0.so`, `libvstdlib.so` (shims, needed by `libGameUI`/`libvgui2`/`libsteam_api`)
2. **`overlay/xash3d-fwgs/`** — copied over the engine tree if present. This is where the
   engine patch set lands: `vgui_draw.c` (VGUI ABI + `InitAPI` probe), `ref_common.c`
   (renderer order), `vid_sdl2.c` (custom render resolution), `filesystem/android.c`
   (asset index), `android.c` (JNI hooks), `in_joy.c`/`voice.c`/`soundlib`.
3. **`overlay/cs16-client/`** — copied over the game tree if present: `cl_dll/nk` HUD suite,
   `mainui_cpp` `Nk*` pages, client hooks.

Until those overlay directories exist, the jobs still build: pinned upstream + our `port/`
libraries. So the pipeline is green from day one and each ported module is picked up the moment
it is committed — nothing in the workflow has to change to "include the mods".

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

Release output has no signing config upstream, so the job generates a throwaway keystore,
`zipalign`s and `apksigner`s the APK. The artifact installs next to the original only after
uninstalling it (different signature).

## Running it

```bash
gh workflow run build-apks.yml -f abi=arm64-v8a
gh run watch
gh run download <run-id>
```

Manual dispatch takes `abi` (default `arm64-v8a`); push triggers run on changes to
`port/`, `overlay/`, `tools/ci/` or the workflow itself.

To build every ABI, pass `-f abi="arm64-v8a armeabi-v7a x86"` (the xash APK also builds
`x86_64` only if the DSL is changed; upstream's `ninja.abiFilters` is `armeabi-v7a, arm64-v8a, x86`).

## Not in the pipeline yet

* the GameUI client-side assets from `NextClient/assets` (`cstrike/`, `platform/`) — they belong
  to the GameUI port and are copied in when `libGameUI` is built from source;
* stock game content (maps, models, sounds) — never shipped by anyone, comes from the user's own
  Half-Life/CS install.
