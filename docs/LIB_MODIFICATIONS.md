# What the dev actually changed inside the shipped `.so` files

This answers one question precisely: **which libraries did he modify, and what exactly did
he add to each one?** Everything below is derived from the binary itself, not from
guessing: DWARF line tables (which record every source file that went into the build), the
dynamic symbol table, and strings.

## Method

The reference libraries ship **unstripped**, with line tables that keep the build machine
paths (`D:/MUSICAS/...`). For each library:

1. `dwarf_sources.py` extracts every source path recorded in `.debug_line`.
2. `lib_surface2.py` normalises those paths and classifies each one:
   * **stock** – the file exists in the upstream tree at our pin;
   * **dev-only** – the file does not exist upstream (added file);
   * **submodule** – path lives under a dependency submodule not fetched in this checkout.
3. `func_drift.py` resolves every `DW_TAG_subprogram` with a body to its source file and
   checks the identifier against the upstream text of that file. A name that is absent is a
   function the dev added to an otherwise stock file.
4. `elf_info.py` reports `SONAME`, `DT_NEEDED`, and the exports/imports.

Raw output per library is checked in under `docs/evidence/`. Scripts are in
`tools/apk_audit/`.

## Verdict per library

| Library (arm64) | Role | Verdict | Evidence |
|---|---|---|---|
| `libxash.so` | engine | **heavily modified** | 232 stock sources, 9 new NK sources, 108 new functions in 27 stock files, now needs `libstdc++` |
| `libfilesystem_stdio.so` | engine filesystem | **patched** | 3 new functions in `filesystem/android.c` |
| `libmenu.so` (Xash APK) | engine menu (`FWGS/mainui`) | **stock** | 147/147 sources upstream, 0 new functions |
| `libref_gl4es.so`, `libref_gles1.so`, `libref_gles3compat.so` | renderers (GLES backends) | **patched inline** | +`viewmodel_fov` cvar in each (`R_Init`), no new files/functions - see §9 |
| `libSDL2.so` | window / GL context / input | **stock** | no NK symbols; only stock `SDL_GL_*` usage |
| `libvgui2_support.so` | VGUI2 host (engine side) | **new, private library** | not in FWGS at all; 6 host sources + vendored `vgui2-dev` |
| `libclient_android_arm64.so` | game client | **patched** | +47 files in `cl_dll/nk/`, 4 hooks in stock files |
| `libmenu_android_arm64.so` | `mainui_cpp` | **patched** | +5 `menus/Nk*.cpp`; everything else stock |
| `libyapb_android_arm64.so` | bots | **stock** | 44/44 upstream, no additions |
| `libcs_android_arm64.so` | server DLL | **stock, stripped** | no debug info, no NK identifiers |
| `libGameUI.so` | GameUI | **patched + private files** | 345 stock sources; Account/Nk/GeoIP files; 12 hooks in stock files |
| `libsteam_api.so` | Steam proxy | **mostly private** | 19 stock files, the rest is his own proxy + curl/mbedtls |
| `libvgui2.so` | SDK VGUI2 | **stock + font path** | 91/91 stock, only `surfacelib/StbFont.*` added |
| `libtier0.so`, `libvstdlib.so` | SDK stubs | **replaced with original source-engine builds** | the `android_stubs` sources were never published, but original public `nillerusr/source-engine` tier0/tier1/vstdlib now builds in `port/shims` with thin GoldSrc/NCL ABI adapters (see `OTHER_MODULES.md`) |

So the answer is: **yes, the engine is modified** — more than any other library — and so are
the client, the menu, GameUI, the filesystem module and all three GLES renderer backends.
`libyapb`, the engine menu and SDL are untouched.

The rendering path itself is documented separately in `RENDERING_BACKEND.md`: the build is
wired to try the **GLES3** backend (`libref_gles3compat.so`) first, then NanoGL, then GL4ES,
because NextClient's custom render resolution needs framebuffer blits.

## 1. Engine — `libxash.so`

The binary stamps its own build as `2026-09-10 17:45:15 -0300` (FWGS 0.21, NDK 29, clang 21).
Unique line-table paths: 709, of which 638 are project files (the rest are NDK/libc++
headers). 232 are stock, 348 belong to un-fetched dependency submodules, and 58 are outside
upstream. Those 58 are:

* **9 new NextClient sources**
* 21 vendored `engine/client/soundlib/libmpg/*` (MP3 decoder copied in-tree; upstream uses
  `3rdparty/mpg123`)
* 2 `public/miniz.c/.h` (upstream keeps `3rdparty/miniz`)
* 26 SDL2 headers (upstream submodule is SDL3)

### 1.1 New files and their functions (from DWARF)

| File | Functions | What it is |
|---|---|---|
| `engine/client/cl_nk_presenca.c` | `NKP_Enviar`, `CL_NkPresencaInit`, `CL_NkPresencaFrame`, `CL_NkPresencaShutdown` | Steam **presence** publisher: builds the "in game / map" payload and ships it to Android (`Android_NkPresencaPost`, `nkPresencaPost`) |
| `engine/client/cl_nk_tranco.c` | `NK_Tranco_Linha`, `NK_Tranco_Init`, `NK_Tranco_Inicio`, `NK_Tranco_Fim`, `NK_Tranco_Shutdown` | **frame-hitch profiler**. Strings: `nk_tranco_log`, `nk_trancos.log`, `[t=%.2fs] tranco %.1f ms (%.0f fps ...)`, 30 s summaries. It is a stutter meter, not gameplay |
| `engine/client/cl_nk_ttf.c` | `NK_TTF_LoadFile`, `NK_TTF_Resolver`, `NK_TTF_Reset`, `NK_TTF_Rasterizar`, `NK_TTF_AplicarNaFonte`, `NK_TTF_DrawChar`, `NK_TTF_Avanco`, `NK_TTF_Init` | **TrueType text** for the engine font subsystem (`hud_nk_ttf`, `*nk_ttf_%d`) |
| `engine/client/parse/cl_nk_servidor.h` | `CL_NkServidorInit/Limpar`, `CL_NkLerDelta`, `CL_NkAplicarDelta`, `CL_NkMsgSync`, `CL_NkTrocaSom`, `CL_NkMsgSandboxCvar`, `CL_NkSandbox*`, `CL_NkPrintNclStrings_f` | **server-side protocol extensions**: delta strings, sandbox cvar policy with backup file (`nk_sandbox_backup.txt`), MOTD, per-map sound swap |
| `engine/client/nk_auth/nk_ticket.cpp` | `NK_SetSeedSerial`, `NK_GenerateTicket` | **Steam auth ticket** generation (`NK_Sha256_32`, `NK_Rijndael256`, `nk_seed.txt`, `CL_NK_MarcaAparelho`) |
| `engine/client/nk_auth/re_Rijndael.{cpp,h}` | crypto | AES/Rijndael used by the ticket |
| `engine/client/nk_auth/re_sha2.{cpp,h}` | crypto | SHA-256 used by the ticket |

`nk_seed.txt` / `CL_NK_MarcaAparelho` is device binding: the seed file is tied to the
device, and a copied file is re-rolled ("veio de outro aparelho; sorteando um novo").

### 1.2 Functions added inside stock engine files (108)

`engine/client/vgui/vgui_draw.c` gains 41 functions — the whole **extended VGUI2 host
ABI** used by `libvgui2_support`:

* `VGUI_*Vgui2` (20): `UploadTextureFile`, `UploadTextureBGRA`, `UploadTextureBlockBGRA`,
  `UpdateTextureWhole`, `DrawPolygon`, `SetupDrawingTextAdditive`, `PlaySound`,
  `GetCursorPos`, `SetCursorPos`, `GetRenderer`, `GetUIScale`, `GetVideoMode`,
  `GetVideoModesCount`, `GetVideoModeInfo`, `KeyForBind`, `KeyGetBinding`,
  `KeyNumToString`, `KeyStringToKeyNum`, `ImageExists`, `EngineFree`
* `VGui_*2` (17): `Startup2`, `Shutdown2`, `ActivateGameUI2`, `HideGameUI2`,
  `ShowConsole2`, `HideConsole2`, `ClearConsole2`, `ConsolePrintf2`, `LoadingStarted2`,
  `LoadingFinished2`, `StartProgressBar2`, `StopProgressBar2`, `AddServerToList2`,
  `AddServerPlayersToList2`, `MouseMove2`, `NeedKeyboard2`, `SyncDownloadProgress`
* `VGUI_*_f` (4): `Dummy_f`, `FullRestart_f`, `SetRenderer_f`, `SetVideoMode_f`

Other stock files:

| File | Added functions |
|---|---|
| `cl_main.c` | `CL_Avatar_Tick`, `CL_QueryPlayers_f`, `CL_UI_PlayersCallback`, `CL_SetPause_f`, `CL_Unpause_f`, `CL_NkResumeGame_f`, `CL_NkMotivoDesconexao`, `CL_NkTemMotivoDesconexao` |
| `dll_int/cl_game.c` | `CL_ParseStatusOutput`, `CL_ParseSteamIDFromString`, `CL_ClearPlayerSteamIDs`, `Voice_GetSpeakingVolume` |
| `dll_int/cl_gameui.c` | `UI_AddServerPlayersToList` |
| `input/in_joy.c` | `Joy_NkFrame`, `Joy_NkDrawCursor`, `Joy_NkKeyEvent`, `Joy_NkHideTouch`, `Joy_NkPadConnected`, `Joy_NkPadDisconnected`, `Joy_NkPadEsc_f`, `Joy_NkToggleOSK`, `Joy_NkTouchUsed` |
| `input/in_keys.c` | `Key_NkRepararBinds` (ported as `Key_RepairBinds`, see `ENGINE_PATCHES.md`) |
| `input/in_osk.c` | `OSK_IsActive` |
| `input/in_touch.c` | `IN_TouchVGui2Frame`, `Touch_EditorInMenu` |
| `sound/s_main.c` | `S_NkThreadMix` |
| `sound/s_stream.c` | `S_NkEntrouNoJogo`, `S_NkMusicaDoServidor`, `S_NkTocandoMusicaDoServidor` |
| `sound/voice.c` | `Voice_TweakStart/GetControl/SetControl/Active/SpeakingVolume` (ported, see `ENGINE_PATCHES.md`), `Voice_Diag_f` (developer diagnostic, not ported) |
| `soundlib/snd_mp3.c` | `FS_ReadMpg`, `FS_SeekMpg`, `NK_ReadMpgMem`, `NK_SeekMpgMem` |
| `common/cmd.c` | `Cmd_NkUserconfigTirar_f` (ported as `Cmd_UserconfigComment_f`; command string `nk_userconfig_tirar` stays verbatim, see `ENGINE_PATCHES.md`) |
| `common/host.c` | `Host_NkConfigMudou` (ported as `Host_ConfigChanged`, see `ENGINE_PATCHES.md`), `Host_ProfLog` (no-op `ret` stub, not ported) |
| `common/http/net_http_xash.c` | `HTTP_RequestToMemory`, `HTTP_PostToMemory`, `HTTP_SubmitToMemory`, `HTTP_GetToMemory` (ported, see `ENGINE_PATCHES.md`) |
| `common/masterlist.c` | `NET_GetQueryLatencyMs` |
| `common/mod_bmodel.c` | `NK_MaxClipNode16_r`, `NK_MaxClipNode32_r` |
| `dll_int/ref_common.c` | **no new symbol**: the Android renderer list is reordered to `gles3compat, gles1, gl4es` (see §9 / `RENDERING_BACKEND.md`) |
| `platform/android/android.c` | `Android_ShowMOTD`, `Android_CloseMOTD`, `Android_RestartGame`, `Android_NkPresencaPost` |
| `platform/sdl2/joy_sdl2.c` | `Platform_Vibrate` |
| `platform/sdl2/vid_sdl2.c` | `VID_NudgeCompositorRepaint`, plus the NextClient custom render resolution inside stock `VID_SaveWindowSize` (GLES3 FBO + blit, see `RENDERING_BACKEND.md`) |
| `server/sv_client.c` | `SV_SetPause_f`, `SV_Unpause_f`, `SV_Ack` |
| `server/sv_cmds.c` | `SV_ServerSetPause_f`, `SV_ServerUnpause_f` |

A handful of the remaining names (`CL_PlayCDTrack_f`, `SDL_main`,
`wai_getExecutablePath`, `COM_CheckLibraryDirectDependency`) are probably ordinary drift
between the reference build (`a4d4155-dirty`) and the pinned upstream (`f31b8c3b`), not
NextClient work.

### 1.3 Architectural consequence

`libxash.so` now `DT_NEEDED` **`libstdc++.so`** (stock Xash is pure C) and contains C++
crypto for the ticket. It also **dlopens `libvgui2_support.so`**:

```
"libvgui2_support.so"
"Failed to load vgui2_support library: %s"
"Failed to find InitAPI entry point in vgui2_support module"
"InitAPI"
```

The engine owns the GL/2D side (`VGUI_UploadTexture*Vgui2`, `VGUI_DrawPolygonVgui2`, …) and
hands those callbacks to the support module through `InitAPI`. This confirms
`VGUI2_RENDERING.md`: `libvgui2` itself has no rasterizer.

## 2. Engine filesystem — `libfilesystem_stdio.so`

Stock everywhere except `filesystem/android.c`, which gains exactly three functions:

```
FS_AndroidAssetsIsGamePackage
NK_AssetIndexDir
NK_AssetResolve
```

That is the **APK asset index**: detecting whether the game payload is an Android package,
and resolving paths into it. It is the code that makes the `assets/` tree in the CS16 APK
readable as a game directory.

## 3. Client — `libclient_android_arm64.so`

213 stock files, **47 dev-only**, all under `cl_dll/nk/` (23 `.cpp` + 24 `.h`) — the HUD
suite already documented in `HUD_AND_RADAR.md`.

Only four hooks were added to stock files:

| File | Added |
|---|---|
| `cl_dll/health.cpp` | `NkMsgFunc_HealthNEx` (health message through NextClient rendering) |
| `cl_dll/hud/scoreboard.cpp` | `NkSpecQuebrar` (spectator scoreboard layout break) |
| `cl_dll/view.cpp` | `V_CalcRefdefOriginal` (keeps the untouched view calc for weapon/recoil code) |
| `game_shared/voice_status_hud.cpp` | `NkVoiceEnsureIcons` (voice icon atlas) |

Exports confirm the suite is live: `NkStats_Init`, `NkVisao_Init`, `NkExtras_Init`,
`NkControle_Draw/Key`, `NkMira_Quadro`, `NkStats_Morte`, ….

Everything else in the client is the upstream `cs16-client` at `bb60674`.

## 4. Menu — `libmenu_android_arm64.so`

156 stock files; exactly five dev-only files:

```
3rdparty/mainui_cpp/menus/NkMenu.cpp
3rdparty/mainui_cpp/menus/NkRadarSettings.cpp
3rdparty/mainui_cpp/menus/NkCrosshairSettings.cpp
3rdparty/mainui_cpp/menus/NkFeedSettings.cpp
3rdparty/mainui_cpp/menus/NkChatSettings.cpp
```

Exported entry points: `UI_NkSettings_Menu`, `UI_NkRadar_Menu`, `UI_NkCrosshair_Menu`,
`UI_NkFeed_Menu`, `UI_NkChat_Menu`, plus `CMenuNkChat`, `CMenuNkRadar`, … The rest of
`mainui_cpp` is unmodified (the `menu_*_Precache/Shutdown` names are macro expansions, not
new code).

The engine's own menu (`libmenu.so` in the Xash APK) is **stock** — 147/147 files upstream.

## 5. GameUI — `libGameUI.so`

345 source paths resolve to public trees; the private part is:

| Group | Files |
|---|---|
| `gameui/src/Account/` | `NkAccount`, `NkAvatares`, `NkAvatarSteam`, `NkHttp`, `NkJson` (5 `.cpp` + 4 `.h`) |
| `gameui/src/GameUi/Nk*` | `NkAmigosBotao`, `NkAvisoPanel`, `NkCardServidorAmigo`, `NkConversaDialog`, `NkDesenho`, `NkPainelAmigos`, `NkPonte`, `NkRotuloQuebra` |
| `gameui/src/GameUi/OptionsDialog/Nk*` | `NkCorHudPreview`, `NkHudCvares`, `NkJanelaFeed`, `NkJanelaRadar`, `NkLinhaSlider`, `NkLunetaPreview`, `NkMiraPreview`, `NkSeletorCor`, `NkSteamModo` |
| `gameui/src/GameUi/OptionsDialog/OptionsSub*` | `Account`, `Hud`, `HudCrosshair`, `HudLuneta`, `HudMisc`, `HudNotices`, `HudRecoil`, `Touch` |
| `gameui/src/GameUi/` | `FriendsDialog`, `ImageLib/BmpWin32Compat.h` |
| `gameui/src/ServerBrowser/` | `GeoIPResolver` |
| `engine_mini/include/next_engine_mini/` | `AvatarServiceInterface.h` |

Note that `gameui/src/Browser/*` (the CEF main-menu browser) **is** public in the NextClient
repo and was compiled into this library; CEF is not in `DT_NEEDED`, so it is loaded at
runtime.

Functions added to otherwise stock GameUI files (12):

| File | Added |
|---|---|
| `GameUi/GameUi.cpp` | `NkGameUiProf`, `NkGameUiInfoValueForKey`, `NkTraceLigado`, `NkServidorAtual`, `NkServidorAleatorioIniciar`, `NkServidorAleatorioFrame` |
| `GameUi/OptionsDialog/OptionsSubKeyboard.cpp` | `NkTraceKB` |
| `GameUi/OptionsDialog/OptionsSubMultiplayer.cpp` | `NkAvatarDaSteam`, `NkNomeDaSteam`, `WriteAvatarTGA32` |
| `ServerBrowser/DialogGameInfo.cpp` | `NkPlayersInfoValueForKey` |
| `ServerBrowser/ServerBrowserDialog.cpp` | `NkInfoValueForKey` |

`NkServidorAleatorio*` is the "random server" button; `WriteAvatarTGA32` writes a Steam
avatar out as TGA for the scoreboard.

## 6. Steam proxy — `libsteam_api.so`

Only 19 files come from the public tree. The rest is his proxy:

```
steam_api_proxy/src/api_impl/NkVoice.cpp/.h
steam_api_proxy/src/api_impl/SteamFriendsProxy.cpp/.h
steam_api_proxy/src/api_impl/AvatarDownloader.h
steam_api_proxy/src/api_impl/AvatarPublisher.h
steam_api_proxy/src/api_impl/CustomAvatarStore.h
steam_api_proxy/src/api_impl/SteamAppsProxy.h
steam_api_proxy/src/api_impl/SteamUserProxy.h
steam_api_proxy/src/api_impl/SteamUtilsProxy.h
steam_api_proxy/src/api_impl/SteamGameServerProxy.h
steam_api_proxy/src/api_impl/SteamBadge.h
steam_api_proxy/src/api_impl/RevEmu2013Ticket.h
steam_api_proxy/src/api_impl/re_Rijndael.cpp/.h
steam_api_proxy/src/api_impl/re_sha2.cpp/.h
steam_api_proxy/src/api_impl/Win32SyncCompat.h
```

Added to the public `SteamAPI.cpp`: `NextClient_IsRealSteam`, `NextClient_GetLocalSteamAvatar`,
`NextClient_GetCurrentGameLanguage`, `NkUnwindCallback`, `NkWriteBacktrace`.

It links `libcurl` (with the mbedTLS backend) and mbedTLS statically — that is where the
14 MB come from.

## 7. Host — `libvgui2_support.so` (a **freevgui** build, not VGUI2)

Not part of any FWGS tree. Sources recorded in the binary (235 unique, of which 79 belong to
`3rdparty/freevgui/*` and 29 to `3rdparty/vgui2_support/*`; **none** to `vgui2/src` or
`vgui_controls`):

```
3rdparty/vgui2_support/vgui_int.cpp
3rdparty/vgui2_support/vgui_surf.cpp + vgui_surf.h
3rdparty/vgui2_support/vgui2_surf.cpp
3rdparty/vgui2_support/vgui2_gameui.cpp
3rdparty/vgui2_support/vgui2_int.cpp
3rdparty/vgui2_support/{input.cpp,input.h,surface.cpp,clip.cpp,support.h,vgui.h}
3rdparty/vgui2_support_vgui2-dev/{include,src}   <- public: kungfulon/vgui2-dev   @ bb7fdba
3rdparty/freevgui/**                              <- public: FWGS/freevgui         @ 410c35c
```

The symbol table settles what it is: **841 `vgui::` symbols (freevgui's VGUI1 classes) and
zero `vgui2::` symbols**, plus `CreateInterface` next to `InitAPI`, with `DT_NEEDED` =
`libdl/libm/libstdc++/libc` and **0** undefined vgui/vgui2 symbols. It is a self-contained
freevgui build with the NextClient glue, not a thin loader over `libvgui2.so`. Evidence and the
consequences are in **`HOST_PORT.md`** (`tools/apk_audit/host_probe.py` reproduces it).

Both public halves are now pinned as submodules (`docs/SOURCE_PINS.md`), so the reconstruction
starts from real code rather than from headers:

| Public tree | Pin | What it gives us | What it does not |
|---|---|---|---|
| `FWGS/freevgui` | `410c35c` | `platform/xash3d-fwgs/{app,surface,input,clip}.cpp` + `support.h` — a **working implementation of the exact contract**: the legacy `extern "C" EXPORT InitAPI( vguiapi_t * )` fills `api->Startup/Shutdown/GetPanel/Paint/Mouse/Key/MouseMove/TextInput`, and the newer versioned `GetVGUISupportAPI( int, vgui_support_interface_t *, const vgui_support_api_t * )` does the same through an interface struct; its `XashFillInterface` is the 8-callback table our host must populate, and it shows how to keep the engine's `vguiapi_t` by pointer instead of copying it | it is VGUI**1** internally (`panel.cpp`, `scheme.cpp`, `font.cpp`), so the widget code is useless to us — only the `platform/xash3d-fwgs/` glue transfers |
| `kungfulon/fwgs-vgui2-support` | `9186837` | `vgui2_support/src/vgui_int.cpp` with the identical `extern "C" EXPORT_FUNCTION InitAPI( vguiapi_t * )` body, plus `CBaseUI`, `BaseUISurface`, `CGameUIFuncs`, `KeyValues`, `interface.cpp` | 2019, built against VGUI1-era headers; no GameUI007 / NextClient panels |

The dev's five private files sit between the two: they keep the `InitAPI` contract of both
public trees, adapt freevgui's `vgui::SurfaceBase` to VGUI2's surface backend, and add the
`GameUI007` module loader (`port/vgui2_support/src/vgui2_api.h` holds the vtable offsets used
for that). Public `kungfulon/xash3d-fwgs` has a `vgui2_support` branch (`162e13a`), but it is
the older VGUI1/global-surface model and is not compatible with NextClient's typed vgui2
host contract, so the typed host in `port/vgui2_support` remains the implementation.

`InitAPI` speaks the **stock** `legacy_vguiapi_t` (`engine/vgui_api.h`), not a NextClient struct
— the engine fills it from `gLegacyEngfuncs` and reads `.Startup` at offset 192 right after the
call. `port/vgui2_support/src/vgui2_startup.cpp` now implements exactly that (with
`static_assert`s on all eight offsets) and additionally exports `InitAPIEx` for our own loader.

## 8. VGUI2 — `libvgui2.so`

91/91 sources are the SDK at `7950219`; the only addition is
`vgui2/surfacelib/StbFont.{cpp,h}` (plus `stb_truetype.h`). So the Android build really does
use the stb font path, as `VGUI2_RENDERING.md` predicted. `DT_NEEDED` lists `libGLESv2.so`
but the library imports **no** GL/EGL entry points — a declared-but-unused dependency.

## 9. Renderers — `libref_gles3compat.so`, `libref_gles1.so`, `libref_gl4es.so`

All three are the FWGS renderer sources plus `gl4es`/`nanogl`/`gl2_shim`, built for Android.
File-level they are clean: 63/63, 59/59 and 59/59 recorded sources resolve upstream, and
`func_drift` finds no added functions. But each carries one **inline** addition: a
`viewmodel_fov` cvar registered in `R_Init`, next to the `r_studio_*` cvars.

| cvar | default | flags | description |
|---|---|---|---|
| `viewmodel_fov` | `"90"` | `1` (`FCVAR_ARCHIVE`) | `"NextClient: viewmodel field of view"` |

| Library | cvar struct (`.data`) | name / string / description slots |
|---|---|---|
| `libref_gles3compat.so` | `0x584b0` | `0x584b0` / `0x584b8` / `0x584d0` |
| `libref_gles1.so` | `0x52cc0` | `0x52cc0` / `0x52cc8` / `0x52ce0` |
| `libref_gl4es.so` | `0x180f38` | `0x180f38` / `0x180f40` / `0x180f58` |

`viewmodel_fov` exists nowhere in the FWGS tree. The value is consumed by the engine's
sandbox cvar table (`.data.rel.ro:0x2bf0d0..0x2bf228` in `libxash.so`, read by
`CL_NkSandbox*` and `CL_ParseUserMessage`) and exposed in GameUI's `CVideoAdvancedDialog`
(`m_pFovViewmodelSlider`, `UpdateViewmodelFovSliderFromText`, token
`#GameUI_FovViewModelAngle`). The client side is `_vm_fov_scale`.

The backend selection array in the shipped `libxash.so` is also reordered
(`gles3compat, gles1, gl4es` instead of `gles1, gl4es, gles3compat`), which is another
`ref_common.c` source change. Full analysis, addresses and the reason (NextClient's
GLES3-only custom render resolution in `VID_SaveWindowSize`) are in
**`RENDERING_BACKEND.md`**.

## 10. Stubs and stock libraries

| Library | Conclusion |
|---|---|
| `libtier0.so` | reference had 45 dev-stub exports; now the original public `nillerusr/source-engine` tier0 (full API) + old-ABI wrappers (`GetCommandLine`, old long `ThreadInterlocked*`) in `port/shims/tier0` |
| `libvstdlib.so` | reference had 428 dev-stub exports; now original public `nillerusr/source-engine` vstdlib + hidden tier1 with old 12-slot/7-slot vtable adapters in `port/shims/vstdlib` |
| `libyapb_android_arm64.so` | stock `yapb` at `4967a22`, no additions |
| `libcs_android_arm64.so` | stripped Regamedll build, exports 9010 symbols, no NK identifiers |
| `libmenu.so` (Xash APK) | stock `FWGS/mainui` at `a247761` |
| `libSDL2.so` | stock SDL2; only the standard `SDL_GL_*`/`SDL_Render*` usage |

## 11. What this adds to the port plan

The earlier 12-unit list is still right, but unit 3 (host surface) is now known to be **6
private files of glue over two public projects**, not a rewrite, and there is a new unit:
**engine patches**. Exact file counts from the audit:

| Work package | New files | Stock files to patch | Status |
|---|---|---|---|
| vgui2 + `StbFont` | 2 | 0 | open |
| packages/gameplay, nitro_utils, TaskCoro, data_* | 0 | 0 | open |
| host core (`InitAPI` ABI, module loading, ifaces, input) | 4 | 0 | **done** (`port/vgui2_support`, builds arm64) |
| host drawing backend (`ISurfaceNext`, 98 slots) | 1 | 0 | open — **the T1 blocker**, contract extracted |
| engine_mini adapter | 2 | 0 | open |
| gameui main body (Browser is public) | 0 | 5 | open |
| steam proxy base | 0 | 0 | open |
| **engine patch set** | **9** | **30** | open - 2 of 9 new files done (`cl_hitch.c`, `cl_presence.c` + `cl_main.c` hooks), stock patches done: `mod_bmodel.c` clipnode bound, `cl_game.c` SteamID helpers + player-info IDs + voice tweak wrappers, `cl_parse.c` status hook, `cl_main.c` + `masterlist.c` query-RTT `ping` keys, `ivoicetweak.h`/`voice.h`/`voice.c` voice tweak ABI + microphone loopback + `voice_micboost`, `XashActivity.java` app shell, config autosave (`host.c`/`cvar.c` `Host_ConfigChanged` + deferred save timer, `cmd.c` `nk_userconfig_tirar` / `Cmd_UserconfigComment_f`, `in_keys.c` `Key_RepairBinds` / `key_bind_repair_ver` + `Host_ConfigChanged` from `Key_SetBinding`, helper header `config_save.h`), and in-memory HTTP helpers (`http/net_http_xash.c` + `net_ws.h`: `HTTP_SubmitToMemory`/`HTTP_PostToMemory`/`HTTP_RequestToMemory` with method, headers, body, Content-Type, validation and redirect rewriting), `ref/gl/gl_opengl.c` GLES `GL_MAX_TEXTURE_IMAGE_UNITS_ARB` query fix next to `viewmodel_fov`, `server/sv_game.c` + `dll_int/cl_game.c` missing-cvar warning dedupe, `cl_game.c` `bindlist` replacement, `server/sv_cmds.c` dedicated-only operator pause commands, `android/app/src/main/AndroidManifest.xml` `sensorLandscape` + `XashActivity.java` orientation before `super.onCreate`, SDL Android swap recovery (`tools/ci/patch_sdl_android.py`), and `overlay/cs16-client/cl_dll/particleman/CFrustum.cpp` `GL_PROJECTION_MATRIX` fix; rest open |
| filesystem asset index | 0 | 1 | open |
| **renderers (gles3compat, gles1, gl4es)** | 0 | **3** | open |
| engine loader (`port/engine`) | 0 | 0 | **done** |
| tier0 / vstdlib | 0 | 0 | **done** (original `nillerusr/source-engine` tier0/tier1/vstdlib + old-ABI adapters in `port/shims`) |
| Account (`gameui/src/Account`) | 9 | 0 | open |
| steam proxy private (friends/avatar/voice/ticket) | 18 | 0 | open |
| `cl_dll/nk` HUD suite | 47 | 4 hooks | open |
| `mainui_cpp` `Nk*` pages | 5 | 0 | open |
| assets (copy from APK) | 0 | 0 | open |
| **Android app shell** (JNI: `presencePost`, `restartGame`; MOTD excluded, endpoint from engine's `presence_url`) | 0 | 1 (`XashActivity.java`) | **done** (`overlay/xash3d-fwgs/android/.../XashActivity.java`: background HTTP GET worker + cold-restart via alarm; no MOTD hooks, no hardcoded backend) |
| **from-source APK pipeline** (`jniLibs`, assets, `gradlew`) | 1 | 0 | open |

Port-side runtime hardening in our own host/GameUI sources: `port/vgui2_support/src/host_surface.cpp`
now keeps the requested filename alive past `DrawSetTextureFile` (the `loadedName` lifetime fix so
`texfile` logs show the real path), skips re-uploading when the same id+filename is already cached
unless `forceReload` is set, invalidates the cache on failed loads/raw uploads, and caps
diagnostic logging and the panel-tree dump. `port/gameui/sdk_overlay/vgui2/vgui_controls/Panel.cpp`
`CTextureIdProperty` reuses an existing valid texture id instead of forcing a reload for every
property application, and `port/gameui/nextclient_overlay/.../GameUi.cpp` normalizes stored scheme
paths (both `resource/schemes/...` and bare filenames) without the removed `scheme-debug` log spam.

The Android GameUI/UI recovery work also adds `port/vgui2_support/src/host_font.cpp`/`host_font.h`
and the bundled `stb_truetype.h` (TrueType glyph atlas for DejaVu Sans/Marlett, batched atlas
uploads), a global logical UI scale of 660 logical height in `HostSurface`/`vgui2_input.cpp`,
log rotation in `vgui2_log.cpp`, and whole-file overlays for
`port/gameui/sdk_overlay/vgui2/src/Scheme.cpp`,
`port/gameui/sdk_overlay/vgui2/vgui_controls/Frame.cpp`,
`port/gameui/nextclient_overlay/nextclient/gameui/src/GameUi/BasePanel.cpp/.h`,
`.../GameUi/GameConsole.cpp`, `.../GameUi/LoadingDialog.cpp`,
`.../GameUi/OptionsDialog/OptionsSubMultiplayer.cpp` and
`.../GameUi/OptionsDialog/VideoAdvancedDialog.cpp`. The corrected dialog `.res` files live in
`port/gameui/ui_overrides/resource/` and are layered over the stock/NextClient assets during CI
staging; see `docs/VGUI2_RENDERING.md` and `docs/CI.md`.

Totals: **100 new files** + **43 stock files patched** (30 engine incl. `ref_common.c`,
5 GameUI, 4 client, 1 filesystem, 3 renderers, 1 `XashActivity.java`). 4 of 18 packages are
done, 14 are open; the first-launch subset is host backend 1 + engine_mini 2 + engine
`vgui_draw` 1 (+ hooks) + filesystem 1 ≈ **5 files**.

Which public projects cover what inside the host:

| Host piece | Comes from |
|---|---|
| `clip.cpp`, `input.cpp`, `input.h`, `surface.cpp`, `support.h`, `vgui.h` | `FWGS/freevgui` → `platform/xash3d-fwgs/` + root (public) |
| `vgui::*` controls, Panel, KeyValues, interfaces | `kungfulon/vgui2-dev` (already a submodule) |
| `vgui_int.cpp`, `vgui_surf.cpp/.h`, `vgui2_surf.cpp`, `vgui2_gameui.cpp`, `vgui2_int.cpp` | **private**, must be ported |

The exact per-library raw output used here is in `docs/evidence/`:

```
libxash_dev_files.txt / libxash_added_symbols.txt
libfilesystem_dev_files.txt / libfilesystem_added_symbols.txt
libclient_dev_files.txt / libclient_added_symbols.txt
libmenu_dev_files.txt / libmenu_added_symbols.txt
libsteam_api_dev_files.txt / libsteam_api_added_symbols.txt
libGameUI_dev_files.txt / libGameUI_added_symbols.txt
libvgui2_dev_files.txt
libvgui2_support_dev_files.txt
libref_gles3compat_dev_files.txt / libref_gles3compat_added_symbols.txt
libref_gles1_dev_files.txt / libref_gles1_added_symbols.txt
libref_gl4es_dev_files.txt / libref_gl4es_added_symbols.txt
```
