# Testing on a device: what is buildable now

The build/test harness is ready and verified (repack + zipalign + sign + verify passes on the
original APK). What is *not* ready is any library that differs from the dev's binaries, so a
meaningful test APK is still **four build units away**.

## Where the port stands

13 of 15 work packages are open, 98 new private files and 40 stock-file patches in total. The
critical path to a first installable, meaningful test APK is much shorter:

| Stage | What gets swapped into the APK | New files needed | Proves |
|---|---|---|---|
| **T0** | nothing (round-trip only) | 0 - **done** | repack/sign pipeline works |
| **T1** | our `libxash.so` (VGUI ABI + `InitAPI` loader), our `libvgui2_support.so`, our `libfilesystem_stdio.so`; his `libGameUI`, `libsteam_api`, client, menu | host **6**, `vgui_draw.c` **1**, filesystem **1** | our host satisfies *his* GameUI's imports; engine loads host; asset index resolves |
| **T2** | + our `libvgui2.so` (SDK + StbFont) | 0 (build config only) | our VGUI2 build is ABI-compatible with his GameUI |
| **T3** | + our `libGameUI.so` stub | 1 | the `GameUI007` protocol works with our code on both sides |
| **T4** | everything (Account, Nk panels, HUD, menus, assets) | 82 | full parity |

T1 is the highest-value test: it exercises the riskiest interface (engine → `InitAPI` → host →
`GameUI007`) using his own 51 MB GameUI as the reference implementation.

## Harness

```
tools/apk_test/repack_apk.py        zip surgery: replace lib/<abi>/*.so, drop old signatures
tools/apk_test/build_test_apk.ps1   repack -> zipalign -> apksigner sign -> verify
tools/apk_test/install_test_apk.ps1 device check + adb install -r
```

Build a test APK (originals are never modified; output defaults to `build/apk_test/`):

```powershell
& tools\apk_test\build_test_apk.ps1 `
    -BaseApk "C:\...\Xash3D FWGS_0.21-a4d4155.apk" `
    -Libs @{
        'libvgui2_support.so' = 'C:\...\build\arm64\libvgui2_support.so'
        'libxash.so'          = 'C:\...\build\arm64\libxash.so'
    }
```

Install:

```powershell
& tools\apk_test\install_test_apk.ps1 -Apk .\build\apk_test\Xash3D_FWGS_0.21-a4d4155-test.apk
```

No device is attached at the moment (`adb devices` is empty), so T1 needs one.

## What to watch

* `adb logcat` tags `SDL`, `Xash`, `DEBUG`, and the engine's own log file in the game dir.
* Expected chain on success: engine `dlopen("libvgui2_support.so")` → `InitAPI` found → host
  loads `libGameUI.so` → `GameUI007` interface created → `VGui_Startup2`.
* The failure table in `GAMEUI_IN_XASH.md` maps each error string to the layer that is wrong
  (`Failed to load vgui2_support`, `Failed to find InitAPI`, `Cannot find interface GameUI007`,
  `Unable to load module ...`).

## Known caveats

* The dev's APK is signed with his key; ours uses the local debug key, so **uninstall the
  original first** (different signature). `install_test_apk.ps1 -Uninstall -Package <name>`
  helps, but the game data directory on `/sdcard` may need clearing for a clean first run.
* The engine finds the game through the APK asset index (`libfilesystem_stdio` patch), so
  T1 without that patch will start but show "game directory not found".
* `extractNativeLibs` is true in both APKs (libs are deflated), so `zipalign -p` is only a
  safety measure; apksigner still needs the aligned archive.
* The host is loadable but cannot paint yet: `libvgui2.so`'s `SurfaceNext` forwards through the
  exported `vgui::g_pSurfaceNext` pointer, which is NULL until a host installs its own drawing
  backend (`docs/HOST_PORT.md`). Without it the menu hierarchy is built and input works, but the
  screen stays black.
