# The NextClient HUD suite (`cl_dll/nk`) and menu pages

The HUD is **not** part of GameUI and **not** a separate `.so`. The dev compiled it into the
client DLL: `libclient_android_arm64.so` contains 47 files (23 `.cpp` + 24 `.h`) under
`cs16-client/cl_dll/nk/`, all named in Portuguese (`Abate` = kill, `Desenho` = drawing,
`Placar` = scoreboard, `Visao` = view). This document maps those files to features and to
the cvars they own, so each can be ported and tested independently.

Evidence: `REVERSED/data/sources/libclient_android_arm64.so.txt` (DWARF line tables) and
the cvar strings inside the binary.

---

## 1. Feature → file map

| Feature | Files | What it does |
|---|---|---|
| **Radar** | `NkHudRadar`, `NkRadarMapa`, `NkRadarBsp`, `NkRadarDesenho`, `NkRadarFigura`, `NkRadarTrack`, `NkRadarInimigos`, `NkRadarArquivo`, `NkRadarAviso`, `NkRadarTexto`, `NkRadarCvares` | round radar: BSP-derived map outline, mapshot images, player/enemy markers with tracks and fades, objective markers (bomb/hostage), map name/round notices, per-map config load |
| **Crosshair** | `NkHudCrosshair`, `NkCrosshairCvares` | fully configurable crosshair: type, size, thickness, gap, dot, outline, color/alpha, recoil, sniper style, per-weapon gap |
| **Killfeed** | `NkFeedAbate`, `FeedAbate`, `DeteccaoAbate`, `NkDeteccao` | kill/death detection (event + weapon heuristics) and the styled death notice with icons, rarity, fade, max lines |
| **Scoreboard** | `NkPlacarAvatares` | scoreboard with per-player avatars downloaded via the Nitro/Steam proxy |
| **Chat** | `NkChat` | colored chat in HUD and console, wrapping, fade |
| **Stats** | `NkStats` | per-round/session stats used by the scoreboard and HUD widgets |
| **View/zoom** | `NkVisao` | view/zoom effects, FOV, spectator behaviour |
| **2D drawing** | `NkDesenho2D` | the drawing primitive layer everything above uses (lines, boxes, sprites, text, color, alpha) |
| **Server extras** | `NkExtrasServidor` | per-server extras shown in HUD/scoreboard (server-provided data) |
| **Bindings/control** | `NkControle` | multi-button binds, control state helpers |
| **Legacy bridge** | `FeedAbate`, `DeteccaoAbate` (non-`Nk` files) | the older kill-detection/feed implementation kept for compatibility |

## 2. Cvars owned by the HUD

Extracted from the binary, grouped:

**Radar** — `hud_radar`, `hud_radar_alpha`, `hud_radar_scale`, `hud_radar_mapscale`,
`hud_radar_mapshot`, `hud_radar_rotate`, `hud_radar_table_rotate`,
`hud_radar_table_scale`, `hud_radar_always_centered`, `hud_radar_fit_map`,
`hud_radar_fit_mapscale`, `hud_radar_square_with_scoreboard`, `hud_radar_enemies`,
`hud_radar_inimigos`, `hud_radar_objectives`, `hud_radar_buyzone`, `hud_radar_showhealth`,
`hud_radar_shownames`, `hud_radar_showtracks`, `hud_radar_green_shade`,
`hud_radar_panel_pos`, `hud_radar_x`, `hud_radar_y`, `hud_radar_round`,
`hud_radar_status`, `cl_radartype`.

**Crosshair** — `cl_crosshair_advanced`, `_alpha`, `_color`, `_dot`, `_gap`,
`_gap_useweapon`, `_length`, `_outline`, `_outline_thickness`, `_recoil`,
`_recoil_max`, `_recoil_speed`, `_size`, `_sniper_style`, `_sniper_width`,
`_thickness`, `_translucent`, `_type`, `_usealpha`.

**Killfeed** — `hud_deathnotice_draw`, `_time`, `_fade`, `_gap`, `_max`, `_style`,
`_old`, `_iconscale`, `_iconshd`, `_iconcolor`, `_outlinethickness`, `_killrarity`,
`_detect`, `_detect_status`.

**Chat / text** — `hud_saytext`, `_time`, `_fade`, `_max`, `_classic_color`,
`_console`, `_internal`, `_old`, `_x`, `_y`; `hud_colored`, `hud_color`,
`hud_textmode`, `hud_vgui2print`, `hud_centerid`.

**Scoreboard** — `cl_scoreboard_avatarsize`, `cl_scoreboard_rowgap`.

**Misc** — `hud_fastswitch`, `hud_spectator`, `hud_drawhistory_time`, `hud_redraw`,
`hud_update`, `hud_msg`, `nk_aa`, `nk_aimassist`, `nk_aim_friccao`, `nk_acoes` (the
`nk_*` family also carries aim/assist and action helpers).

## 3. Menu pages (`libmenu_android_arm64.so`)

The 2D menu is the cs16-client `mainui_cpp` fork, extended with:

| File | Page |
|---|---|
| `menus/NkMenu.cpp` | NextClient main menu entry point |
| `menus/NkRadarSettings.cpp` | radar settings page (binds the `hud_radar_*` cvars) |
| `menus/NkCrosshairSettings.cpp` | crosshair editor (live preview, binds `cl_crosshair_*`) |
| `menus/NkFeedSettings.cpp` | killfeed settings |
| `menus/NkChatSettings.cpp` | chat settings |
| `menus/InputDevices.cpp`, `Gamepad.cpp`, `Gyro.cpp`, `Crosshair.cpp` | touch/gamepad/gyro input + stock crosshair page modified for the NK cvars |

These pages are the only UI that edits the HUD cvars, so a port must ship both or the
settings are unreachable.

## 4. Voice

`libsteam_api.so` contains `api_impl/NkVoice.cpp` / `NkVoice.h`: the Steam voice interface is
implemented over the Nitro transport rather than Valve's servers. Porting the steam proxy
without it loses in-game voice.

## 5. Upstream successor (`client_mini`)

The current NextClient tree has rewritten this whole area as `nextclient/client_mini`
(`src/hud/...`, English names, GL-based radar with `radar/map/{Overview,MapBspGeometry,
MapRender,MapLayerCache}`, `radar/layers/{PlayersLayer,ObjectivesLayer,BackdropLayer}`,
`radar/policy/{Visibility,SmokeRegistry,RadarPolicy}`, `radar/markers/*`,
`radar/render/*`). It is **not** in the shipped APK (no `client_mini` sources or symbols),
so it is not required for parity — but it is the natural source for improvements once the
`cl_dll/nk` HUD is ported.

## 6. Port plan for the HUD

1. Keep the HUD in `cl_dll` (`libclient_android_arm64.so`) — it is where the shipped build
   puts it, and it needs no new interface.
2. Port `NkDesenho2D` first: it is the drawing contract for everything else.
3. Then `NkHudRadar` + `NkRadar*` (needs `NkRadarArquivo`/`NkRadarBsp` for map data; verify
   the BSP reader against `cstrike/maps/*.bsp` on device).
4. Then crosshair (pure cvars + drawing), killfeed, scoreboard, chat.
5. Port the five `menus/Nk*` pages last so every cvar stays reachable.
6. Compare against `client_mini` for bug fixes only after parity.
