# NextClient → Xash/Android: exact patch list

Target: `CS-NextClient/NextClient` @ `1b0c7bd` (public tree, same interfaces as the shipped
`libGameUI.so`). Everything below is what the Android build in the reference APK proves was
changed, plus what still has to be written.

## 1. Build system

| File | Change |
|---|---|
| `CMakePresets.json` | add `android-arm64` / `android-armv7` / `android-x86_64` configure presets: `CMAKE_TOOLCHAIN_FILE=$ENV{ANDROID_NDK}/build/cmake/android.toolchain.cmake`, `ANDROID_ABI=…`, `ANDROID_PLATFORM=android-21`, `CMAKE_BUILD_TYPE=Release` |
| `nextclient/gameui/CMakeLists.txt` | `if(ANDROID)` branch: skip `-m32 -march=pentium4`, skip `-static-libstdc++ -static-libgcc`; keep C++23 |
| `nextclient/gameui/CMakeLists.txt` | already excludes `src/Browser/` for non-Windows — keep that on Android (no CEF) |
| `vcpkg.json` / triplet | `arm64-android`, `armv7-android`, `x86_64-android`; deps that must build from source: `curl`, `concurrencpp`, `mbedtls` (these paths appear inside the shipped `libGameUI.so`, so that is exactly what the dev did) |
| output names | `libGameUI.so`, `libvgui2.so`, `libsteam_api.so`, `libnitro_api2.so` (Android needs the `lib` prefix; the APK uses `libGameUI.so`, not `GameUI.so`) |

## 2. Engine binding: drop GoldSrc, use Xash

The shipped `libGameUI.so` contains **zero** `funchook` symbols, i.e. `nextclient/goldsrc_abi`
detours are not compiled on Android. Instead:

| Where | Change |
|---|---|
| `nextclient/gameui/src/GameUi/GameUI.cpp` | `CGameUI::Start(cl_enginefuncs_s*, int, void*)` already receives the engine table — keep the signature, store the pointer |
| `nextclient/engine_mini` | implement the module against that table (Xash's `cl_enginefuncs_t`, `engine/cdll_int.h`). Remove `goldsrc_abi` includes and `funchook` usage |
| `nextclient/gameui` export | keep `CreateInterface` serving `GameUI007`, `GameUINext004`, `ServerBrowserEx001` |
| `nextclient/engine_mini` export | `EngineMini009` (the host/GameUI resolves it) |
| `nextclient/client_mini` | port as-is; it consumes GameUI callbacks, not engine internals |

Engine functions the port needs from that table (standard GoldSrc order, Xash implements
them): `pfnCmd_Argc/Argv`, `pfnCvar_RegisterVariable`, `pfnCvar_Set/GetString/GetFloat`,
`pfnGetScreenInfo`, `pfnGetGameDirectory`, `pfnEngineFprintf`, `pfnClientCmd`,
`pfnGetPlayerInfo`, `pfnGetLocalPlayerIndex`, `pfnGetViewModelFOV`, `pfnSetServerInfo`-class
calls, plus `GetClientTime`/`GetFrameTime`. Anything build-specific (engine 8684 globals,
`hw.so` exports) must be replaced with table calls.

## 3. VGUI2 on GLES2

`dep/ncl-hl1-source-sdk/vgui2` is the NextClient fork. Required changes:

- surface backend: EGL + GLES2 instead of WGL/GLX (`SurfaceNext`, `VGUI_SurfaceNext001`);
- keep `VGUI_Surface026`, `VGUI_Scheme009`, `VGUI_Localize003`, `VGUI_System009`,
  `VGUI_Input004`, `VGUI_InputInternal001` exports — the host resolves them;
- fonts: `FontManager` reading via `VFileSystem009` (no Win32 GDI);
- `gfx/vgui2/**` textures loaded through the filesystem, not absolute paths.

## 4. `tier0` / `vstdlib` shims (you must write these)

The shipped `libGameUI.so`, `libvgui2.so`, `libsteam_api.so` import these from
`libtier0.so` / `libvstdlib.so`. Required exports (non-C++-ABI subset):

**tier0**
```
Msg ConMsg DevMsg DMsg NetMsg ConLog DevLog Log NetLog
Warning ConWarning DevWarning DWarning NetWarning
Error _ExitOnFatalAssert
_SpewInfo _SpewMessage _DSpewMessage SpewActivate SpewOutputFunc GetSpewOutputFunc IsSpewActive
AssertValidStringPtr _AssertValidReadPtr _AssertValidWritePtr _AssertValidReadWritePtr
DoNewAssertDialog ShouldUseNewAssertDialog
CommandLine GetCommandLine Plat_FloatTime Plat_MSTime
Is64BitOS GetCPUInformation
ThreadInterlockedIncrement/Decrement/Exchange/ExchangeAdd/ExchangePointer/CompareExchange(+Pointer)
```

**vstdlib**
```
CommandLine  ICommandLine  CCommandLine
KeyValuesSystem IKeyValuesSystem CKeyValuesSystem (Alloc/FreeKeyValuesMemory, GetStringForSymbol, RegisterSizeofKeyValues, RemoveKeyValuesFromMemoryLeakList)
IUniformRandomStream CUniformRandomStream RandomInt RandomFloat RandomSeed RandomGaussianFloat CGaussianRandomStream InstallUniformRandomStream
```

The reference build also exports the C++ runtime from these libs (so GameUI does not depend
on `libc++_shared.so`). You can either do the same (static libc++) or ship
`libc++_shared.so` and keep the shims ABI-free.

## 5. Steam proxy

`nextclient/steam_api_proxy` → `libsteam_api.so` exports `NextClient_*` and `NITRO_API_001`.
It needs a real backing library (`libsteam_api_orig.so`) or must fail gracefully:
`SteamAPI_Init()` returning false is already handled by the host (logged, non-fatal).
Keep `SteamAPI_Shutdown`, `SteamAPI_RunCallbacks` stubs so nothing null-calls.

## 6. Assets

Copy into the game dir:

```
resource/GameMenu.res
resource/UI/*.res              (ServerBrowser, Friends, Options, CreateGame, …)
resource/ClientScheme.res
resource/nextclient_*.txt      (localization incl. Nk* tokens)
resource/gameui_*.txt
gfx/vgui2/**                   (incl. gfx/vgui2/nk/)
```

## 7. Validation loop

1. `next_version` in console prints module versions (upstream command) — proves GameUI,
   client_mini and engine_mini are the ones you built.
2. `<basedir>/nextclient_gameui.log` shows each host step; the first wrong line names the
   broken module.
3. If VGUI2 draws nothing: check `libvgui2.so` GLES2 surface init and that
   `InitializeVGui2Interfaces` got the factory list (host step 7).
4. If keys do nothing: input must go to `vgui2::input()` (`+0x28`), not to `IGameUI`.
