# Naming policy and English names

The developer's tree is written in Portuguese, and its new modules carry an `Nk` prefix
(`NkRadarDesenho`, `cl_nk_tranco`, `NkPresencaPost`...). This port does not.

**Rule: everything we write, call or document uses English names.** The `Nk` prefix is gone,
Portuguese identifiers are gone, and the reverse-engineering evidence keeps the original name
only as a reference column. That keeps the code readable, greppable and consistent with the
upstream Xash/cs16-client style it lives in.

Where a name is a *wire* or *file* contract (a CVAR the servers set, a file the game reads, a
log name), the original string is kept verbatim even though the code around it is English —
renaming it would change behaviour.

## Engine: new files

| Original | English name we use |
|---|---|
| `engine/client/cl_nk_presenca.c` | `engine/client/cl_presence.c` |
| `engine/client/cl_nk_tranco.c` | `engine/client/cl_hitch.c` (frame-hitch profiler) |
| `engine/client/cl_nk_ttf.c` | `engine/client/cl_ttf_text.c` |
| `engine/client/parse/cl_nk_servidor.h` | `engine/client/parse/cl_server_ext.h` |
| `engine/client/nk_auth/nk_ticket.cpp` | `engine/client/auth/ticket.cpp` |
| `engine/client/nk_auth/re_Rijndael.{cpp,h}` | `engine/client/auth/rijndael.{cpp,h}` |
| `engine/client/nk_auth/re_sha2.{cpp,h}` | `engine/client/auth/sha2.{cpp,h}` |

Functions follow the same rule: `CL_NkPresencaInit` → `CL_PresenceInit`,
`NK_Tranco_Inicio/Fim` → `Hitch_Begin/End`, `NK_TTF_LoadFile` → `TTF_LoadFile`, etc.

## Engine: config autosave overlay (stock files)

| Original | English name we use |
|---|---|
| `Host_NkConfigMudou` (`engine/common/host.c`) | `Host_ConfigChanged` |
| `Cmd_NkUserconfigTirar_f` (`engine/common/cmd.c`) | `Cmd_UserconfigComment_f` |
| `Key_NkRepararBinds` (`engine/client/input/in_keys.c`) | `Key_RepairBinds` |
| `nk_kb_binds_ver` (`engine/client/input/in_keys.c`, internal cvar) | `key_bind_repair_ver` |

`engine/common/config_save.h` is a new English helper header for `Host_ConfigChanged`.
The console command `nk_userconfig_tirar`, the file names `userconfig.cfg` /
`userconfig.cfg.bak_nkmenu` and the comment prefix are shipped contracts and keep their
original strings (see below). All new console and file messages are English. The developer's
`Host_ProfLog` is a no-op `ret` stub and is not ported. The HTTP memory helpers
(`HTTP_SubmitToMemory`, `HTTP_PostToMemory`, `HTTP_RequestToMemory`, `HTTP_GetToMemory`)
already use English names in the developer's `net_http_xash.c` and keep them unchanged.

## Engine: app-shell JNI

| Original | English |
|---|---|
| `Android_ShowMOTD` / `nkShowMotd` | *not ported* (excluded on request) |
| `Android_CloseMOTD` / `nkCloseMotd` | *not ported* |
| `Android_NkPresencaPost` / `nkPresencaPost` | `Android_PresencePost` / `presencePost` |
| `Android_RestartGame` / `nkRestartGame` | `Android_RestartGame` / `restartGame` |

## Client HUD (`cl_dll/nk/`, 47 files)

| Original | English |
|---|---|
| `DeteccaoAbate` | `HitDetection` |
| `FeedAbate` | `KillFeed` |
| `NkChat` | `Chat` |
| `NkControle` | `Controls` |
| `NkCrosshairCvares` | `CrosshairCvars` |
| `NkDesenho2D` | `Draw2D` |
| `NkDeteccao` | `Detection` |
| `NkExtrasServidor` | `ServerExtras` |
| `NkFeedAbate` | `KillFeedNotice` |
| `NkHudCrosshair` | `HudCrosshair` |
| `NkHudRadar` | `HudRadar` |
| `NkPlacarAvatares` | `ScoreboardAvatars` |
| `NkRadarArquivo` | `RadarFile` |
| `NkRadarAviso` | `RadarWarning` |
| `NkRadarBsp` | `RadarBsp` |
| `NkRadarCvares` | `RadarCvars` |
| `NkRadarDesenho` | `RadarDrawing` |
| `NkRadarFigura` | `RadarBlip` |
| `NkRadarInimigos` | `RadarEnemies` |
| `NkRadarMapa` | `RadarMap` |
| `NkRadarTexto.h` | `RadarText.h` |
| `NkRadarTrack` | `RadarTrack` |
| `NkStats` | `Stats` |
| `NkVisao` | `Vision` |

## GameUI (private part, 35 files)

| Original | English |
|---|---|
| `Account/NkAccount` | `Account/Account` |
| `Account/NkAvatares` | `Account/Avatars` |
| `Account/NkAvatarSteam` | `Account/SteamAvatar` |
| `Account/NkHttp` | `Account/Http` |
| `Account/NkJson` | `Account/Json` |
| `GameUi/NkAmigosBotao` | `GameUi/FriendsButton` |
| `GameUi/NkAvisoPanel` | `GameUi/NoticePanel` |
| `GameUi/NkCardServidorAmigo` | `GameUi/FriendServerCard` |
| `GameUi/NkConversaDialog` | `GameUi/ChatDialog` |
| `GameUi/NkDesenho` | `GameUi/Drawing` |
| `GameUi/NkPainelAmigos` | `GameUi/FriendsPanel` |
| `GameUi/NkPonte` | `GameUi/Bridge` |
| `GameUi/NkRotuloQuebra` | `GameUi/WrapLabel` |
| `OptionsDialog/NkCorHudPreview` | `OptionsDialog/HudColorPreview` |
| `OptionsDialog/NkHudCvares` | `OptionsDialog/HudCvars` |
| `OptionsDialog/NkJanelaFeed` | `OptionsDialog/FeedWindow` |
| `OptionsDialog/NkJanelaRadar` | `OptionsDialog/RadarWindow` |
| `OptionsDialog/NkLinhaSlider` | `OptionsDialog/SliderRow` |
| `OptionsDialog/NkLunetaPreview` | `OptionsDialog/ScopePreview` |
| `OptionsDialog/NkMiraPreview` | `OptionsDialog/CrosshairPreview` |
| `OptionsDialog/NkSeletorCor` | `OptionsDialog/ColorPicker` |
| `OptionsDialog/NkSteamModo` | `OptionsDialog/SteamMode` |
| `OptionsDialog/OptionsSubAccount` | `OptionsDialog/OptionsSubAccountPage` |
| `OptionsDialog/OptionsSubHud` | `OptionsDialog/OptionsSubHudPage` |
| `OptionsDialog/OptionsSubHudCrosshair` | `OptionsDialog/OptionsSubCrosshairPage` |
| `OptionsDialog/OptionsSubHudLuneta` | `OptionsDialog/OptionsSubScopePage` |
| `OptionsDialog/OptionsSubHudMisc` | `OptionsDialog/OptionsSubHudMiscPage` |
| `OptionsDialog/OptionsSubHudNotices` | `OptionsDialog/OptionsSubNoticesPage` |
| `OptionsDialog/OptionsSubHudRecoil` | `OptionsDialog/OptionsSubRecoilPage` |
| `OptionsDialog/OptionsSubTouch` | `OptionsDialog/OptionsSubTouchPage` |

`FriendsDialog`, `ImageLib/BmpWin32Compat.h`, `ServerBrowser/GeoIPResolver` and
`engine_mini/include/…/AvatarServiceInterface.h` are already English and keep their names.

## Steam proxy (private part, 18 files)

`NkVoice` → `Voice`; `re_Rijndael` / `re_sha2` → `rijndael` / `sha2`. The rest
(`SteamFriendsProxy`, `AvatarDownloader`, `AvatarPublisher`, `CustomAvatarStore`,
`SteamAppsProxy`, `SteamUserProxy`, `SteamUtilsProxy`, `SteamGameServerProxy`, `SteamBadge`,
`RevEmu2013Ticket`, `Win32SyncCompat.h`) is already English.

## mainui pages (5 files)

| Original | English |
|---|---|
| `menus/NkMenu.cpp` | `menus/NextClientMenu.cpp` |
| `menus/NkRadarSettings.cpp` | `menus/RadarSettings.cpp` |
| `menus/NkCrosshairSettings.cpp` | `menus/CrosshairSettings.cpp` |
| `menus/NkFeedSettings.cpp` | `menus/FeedSettings.cpp` |
| `menus/NkChatSettings.cpp` | `menus/ChatSettings.cpp` |

## Kept verbatim (external contracts)

| String | Why |
|---|---|
| `hud_radar_*`, `cl_crosshair_*`, `joy_nk_*`, `nk_sandbox_*`, `nk_tranco_log`, `nk_presenca`, `_vm_fov_scale`, `viewmodel_fov` | server/config contract: users' configs, server-pushed cvars and the existing binaries all use these names |
| `action=xash_*`, `plataforma`, `endereco`, `mapa`, `nick`, `modo` | presence query keys: the app shell/backend wire format, not identifiers we can rename |
| `nk_trancos.log`, `nk_seed.txt`, `nk_sandbox_backup.txt`, `userconfig.cfg`, `userconfig.cfg.bak_nkmenu` | on-disk artefacts the existing installs already have |
| `nk_userconfig_tirar` | console command invoked by the shipped `libGameUI.so` as `nk_userconfig_tirar "%s"` when the Options menu takes over a setting |
| `vgui_support`, `InitAPI`, `GameUI007`, `GameUINext004`, `ServerBrowserEx001` | engine/host interface names |

`docs/LIB_MODIFICATIONS.md`, `docs/MODULE_MATRIX.md` and `docs/HUD_AND_RADAR.md` keep the
original names because they document the shipped binaries; this page is what the code follows.
