# Engine patch set (`overlay/xash3d-fwgs/`)

The engine APK is the pinned `FWGS/xash3d-fwgs` tree plus the files in
`overlay/xash3d-fwgs/`, copied over the checkout by the CI workflow (`cp -a
overlay/xash3d-fwgs/. "$RUNNER_TEMP/xash/"`) before Gradle configures waf.

Overlay files are **whole files**, not patches: that keeps the CI step to a single `cp` and
makes it obvious which stock files the port touches. Each one carries a comment block naming
the NextClient change and why, so a later diff against a newer upstream pin stays readable.

## Done

| File | Change |
|---|---|
| `engine/client/dll_int/ref_common.c` | `R_CollectRendererNames()` orders the Android renderers `gles3compat, gles1, gl4es` (stock FWGS lists `gles3compat` last, so GLES3 devices silently fell back to GLES1). Both name arrays reordered consistently. NextClient's custom render resolution in `VID_SaveWindowSize` needs GLES3, which is why the order matters. |
| `ref/gl/gl_opengl.c` | registers `viewmodel_fov` (`"90"`, `FCVAR_ARCHIVE`, "NextClient: viewmodel field of view") next to the `r_studio_*` cvars. All three shipped renderer libraries (`gles3compat`, `gles1`, `gl4es`) are builds of this same `ref/gl` source, so this single change is what the three binaries each carry. Consumed by the client library through the sandbox cvar table (`_vm_fov_scale`) and exposed in GameUI as `#GameUI_FovViewModelAngle`. |
| `engine/platform/android/android.c` | JNI hooks for the app shell: `Android_PresencePost()` and `Android_RestartGame()` (Java `presencePost(String)`, `restartGame()`, implemented in the `XashActivity.java` overlay below). Method IDs are optional — a missing Java method clears the JNI exception and leaves the hook a no-op, so the engine still runs with an activity that does not implement them. |
| `engine/platform/platform.h` | declarations for the two hooks above, inside `#if XASH_ANDROID`. |
| `engine/client/input/in_osk.c` + `engine/client/input.h` | `OSK_IsActive()` — true while the built-in IME owns input, so touch controls can stop injecting keys underneath the on-screen keyboard. |
| `engine/client/cl_hitch.c` + `cl_hitch.h` | **new file**: frame-hitch profiler (`Hitch_Init/Shutdown/Begin/End`), the English rename of the dev's `cl_nk_tranco.c` (see `NAMING.md`). `nk_tranco_log` keeps the shipped contract: `0` off, `1` appends hitches (>25 ms) and 30 s summaries to `nk_trancos.log`, `2` also echoes them to the console. Cvar, values and log name stay verbatim because users' configs and existing installs use them. The dev's per-stage breakdown (`NK_Tranco_Marca` + `nk_tranco_nomes`) is not reconstructed — the stage names are not recoverable from the shipped binary — so the line reports frame interval, window average and engine work time instead. |
| `engine/client/cl_presence.c` + `cl_presence.h` | **new file**: in-game presence publisher (`CL_PresenceInit/Frame/Shutdown`), the English rename of `cl_nk_presenca.c`. Sends `connect` / `heartbeat` (30 s) / `disconnect` to the app shell as the percent-encoded query string the shipped engine uses (`action=xash_%s&plataforma=xash_android&session=...&version=...&endereco=...&mapa=...[&nick=...][&modo=...]`); the Java side performs the request via `presencePost`. The developer hardcoded their own backend, so this port ships no endpoint: `presence_url` must be set or the module stays dormant. Query keys stay verbatim, see `NAMING.md`. |
| `engine/client/cl_main.c` | hooks the profiler: `Hitch_Init()` in `CL_Init`, `Hitch_Shutdown()` in `CL_Shutdown`, and `Hitch_Begin()`/`Hitch_End()` around the body of `Host_ClientFrame()`. Measuring between successive frames (rather than inside one) also counts the frame-timer wait, which is what the player feels as stutter. It also calls `CL_PresenceInit/Shutdown/Frame` on the same lifecycle. |
| `engine/common/mod_bmodel.c` | adds `MaxClipNode16_r` / `MaxClipNode32_r` (English rename of the shipped `NK_MaxClipNode16_r` / `NK_MaxClipNode32_r`) and calls them from `Mod_SetupSubmodels()`: after the stock reachable-node count, `hulls[0].lastclipnode` is raised to the highest clipnode index actually reachable from the submodel head node by any child (so sparse/non-contiguous child indices are covered, not just the visited count). Recursion is bounded by `mod->numnodes` and a depth cap of 4096 so broken or cyclic maps cannot recurse forever or walk past the clipnode array. |
| `engine/client/dll_int/cl_game.c` | adds the SteamID helpers (`CL_ParseSteamIDFromString`, `CL_ParseStatusOutput`, `CL_ClearPlayerSteamIDs`, per-slot cache) and fills `hud_player_info_t::m_nSteamID` in `pfnGetPlayerInfo()`: local player uses numeric `*sid` or falls back to `cls.steamid`; bots get the synthetic `0x011000010bad0000 | (entnum & 0xffff)` id; other players resolve numeric `*sid`, cached id, then `*steamid`/`sid`/`steamid`/`*guid`/`guid` userinfo keys, then `hashedcdkey` (binary SteamID64 or string). `CL_ParseSteamIDFromString` accepts Steam2 `STEAM_X:Y:Z` (X <= 1), Steam3 `[U:1:N]`, `0x` hex, and decimal SteamID64/account-id forms, matching the shipped validation ranges. |
| `engine/client/parse/cl_parse.c` | `svc_print` passes the server text through `CL_ParseStatusOutput()` before the existing `Con_Printf`, so a server `status` broadcast populates the per-slot SteamID cache for `pfnGetPlayerInfo()`. |
| `android/app/src/main/java/su/xash/engine/XashActivity.java` | **app shell**: implements the two JNI hooks that `android.c` looks up. `presencePost(String)` queues the engine's query URL on a single daemon background worker (keeps `connect`/`heartbeat`/`disconnect` in order and never blocks the render thread) and issues a plain `HttpURLConnection` GET with 5 s connect/read timeouts, accepting only `http`/`https`. `restartGame()` schedules a pending alarm that relaunches the same launch intent after this process exits, then finishes and exits, so the engine comes back in a fresh process instead of reusing SDL/native state. **No MOTD hooks**: `nkShowMotd`/`nkCloseMotd` are deliberately absent (excluded on request; the JNI lookup in `android.c` is optional). No backend URL is compiled in either — the engine supplies the endpoint through `presence_url`. |

## Covered by stock upstream

| Item | How stock covers it |
|---|---|
| device vibration | `engine/platform/sdl2/vibrate_sdl2.c` already implements `Platform_Vibrate` / `Platform_Vibrate2` on top of SDL haptics / `SDL_GameControllerRumble`, wired from `engine/client/dll_int/cl_mobile.c`. That matches the two shipped engine entry points, so no `joy_sdl2.c` patch is needed. |
| custom render resolution | `ref/gl` already registers `r_scene_scale` (`0.1`–`8.0`, "render the 3D scene at this fraction of the window resolution, HUD is unaffected") and `gl_fbo_nearest` ("disable filter when upscaling"), in `gl_opengl.c`/`gl_fbo.c`. That is the same effect the developer implemented in `VID_SaveWindowSize` with `nk_render_width`/`nk_render_height`. The remaining work is only mapping those two contract cvars onto `r_scene_scale` for users whose configs already contain them; no renderer or `vid_sdl2.c` patch is needed for the scaling itself. |

## Deliberately not ported

| Item | Why |
|---|---|
| `nkShowMotd` / `nkCloseMotd` | excluded on request; the MOTD WebView flow is not part of this port. The shipped `libxash.so` has `Android_ShowMOTD`/`Android_CloseMOTD` and the matching Java methods, but they stay out of the overlay. Code and hooks use English names throughout, see `NAMING.md`. |

## Still open

| File | Change | Notes |
|---|---|---|
| `engine/client/vgui/vgui_draw.c` | 41 extended VGUI2 ABI functions (`VGUI_*Vgui2` ×20, `VGui_*2` ×17, `VGUI_*_f` ×4) | **deferred**: that table is how the *developer's* prebuilt `libvgui2_support.so` talks to the engine. Our host (`port/vgui2_support`) speaks the stock `legacy_vguiapi_t` plus its own `InitAPIEx`, so nothing needs the 41 extra entries yet. It becomes necessary only if we load a GameUI built against the dev's host. |
| `engine/client/cl_main.c` | `CL_Avatar_Tick`, `CL_QueryPlayers_f`, `CL_UI_PlayersCallback`, pause/unpause, disconnect-reason helpers | scoreboard avatars + pause (the hitch and presence hooks are already done, above) |
| `engine/client/dll_int/cl_game.c` | `Voice_GetSpeakingVolume` | voice tweak speaking volume (the SteamID helpers are already done, above) |
| `engine/client/dll_int/cl_gameui.c` | `UI_AddServerPlayersToList` | server-browser player list |
| `engine/client/input/in_joy.c` | 9 `Joy_Nk*` functions (cursor, touch hide, OSK, pad events) | touch controls in menus |
| `engine/client/input/in_keys.c`, `in_osk.c`, `in_touch.c` | `Key_NkRepararBinds`, `IN_TouchVGui2Frame`, `Touch_EditorInMenu` | bind repair + VGUI2 touch routing (`OSK_IsActive` is already done, above) |
| `engine/client/sound/*`, `soundlib/snd_mp3.c` | `S_NkThreadMix`, server-music helpers, `Voice_*`, `FS_ReadMpg`/`NK_*Mpg*` | server music + voice |
| `engine/common/cmd.c`, `host.c`, `http/net_http_xash.c`, `masterlist.c` | userconfig strip, config-change hooks, `HTTP_*ToMemory`, query latency | |
| `engine/client/parse/cl_server_ext.h` | sandbox cvar policy, delta strings, per-map sound swap | new file, see `LIB_MODIFICATIONS.md` §1.1 |
| `engine/client/cl_ttf_text.c`, `auth/*` | TrueType text, auth ticket crypto | new files, English names per `NAMING.md` |
| `platform/sdl2/vid_sdl2.c` | `VID_NudgeCompositorRepaint` only | custom render resolution does **not** need this patch: stock `r_scene_scale` + `gl_fbo_nearest` already scale the 3D scene and keep the HUD native. What remains is mapping the NextClient contract cvars `nk_render_width`/`nk_render_height` onto `r_scene_scale`; the compositor repaint helper is separate. |
| `server/sv_client.c`, `sv_cmds.c` | pause/unpause, `SV_Ack` | needs matching client code |
| `filesystem/android.c` | asset index | see `LIB_MODIFICATIONS.md` §2 |

## Verifying

`git -C upstream/xash3d-fwgs diff --no-index` against each overlay file shows the delta.
The CI job fails before packaging if the overlay stops applying cleanly (the `cp` is
unconditional, so a move upstream shows up as a compile error, not as a silent revert).
