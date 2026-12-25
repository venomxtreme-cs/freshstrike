# What the dev put in the two APKs

Inventory of `CS16Client_1.35-bb60674.apk` (153.5 MB, 1597 entries, 402.9 MB unpacked) and
`Xash3D FWGS_0.21-a4d4155.apk` (63.5 MB, 1202 entries, 147.9 MB unpacked). The binaries are
covered in `LIB_MODIFICATIONS.md`; this file is the **data** side (assets, configs, dex, res).

Generated with `tools/apk_audit/apk_list.py`, which writes a full CSV of every entry with
size/CRC. Originals are never modified.

## CS16Client APK

### Libraries (all four ABIs present)

| ABI | files | size |
|---|---|---|
| `arm64-v8a` | 9 | 96.5 MB |
| `x86_64` | 9 | 91.9 MB |
| `x86` | 9 | 74.1 MB |
| `armeabi-v7a` | 9 | 73.5 MB |

Per ABI: `libGameUI.so`, `libsteam_api.so`, `libclient_android_*.so`, `libyapb_android_*.so`,
`libmenu_android_*.so`, `libvgui2.so`, `libtier0.so`, `libvstdlib.so`,
`libcs_android_*.so`. Verdicts per library are in `LIB_MODIFICATIONS.md`.

### `assets/` (1521 files, 66.4 MB)

| Tree | Files | What it is |
|---|---|---|
| `assets/resource/` | 370 | the **VGUI2 resource tree**: `ClientScheme.res`, every dialog `.res` (`FriendsDialog.res`, `CreateMultiplayerGame*Page.res`, `LoadingDialog*.res`, …), `BackgroundLayout*.txt`, `cstrike_<lang>.txt`, **`nextclient_<lang>.txt`**, `schemes/` (incl. `TrackerScheme_*.res`), fonts and backgrounds |
| `assets/sound/` | 513 | stock CS sounds |
| `assets/platform/` | 243 | **NextClient platform data**: `defaults/{MasterServer.vdf,ServerBrowser.vdf,backend.json,user_game_config.ini}`, `resource/avatar_64round.tga`, `resource/flags/<CC>.tga` (country flags for the server browser), `servers/*.db` (incl. 4.7 MB `LightGeo.db` — GeoIP) |
| `assets/gfx/` | 180 | `hud/` 125 (deathnotice art + `legacy/`, radar sprites), `shell/` 41 (menu headers/buttons), **`vgui2/` 14** (VGUI2 skin bitmaps) |
| `assets/maps/` | 4 | stock maps |
| `assets/addons/` | 43 | **`addons/yapb/`** bot configs and `data/graph/*.graph` (waypoint graphs for 25 maps) |
| `assets/titles/` | 21 | Steam **title token translations**, one per language (`brazilian.txt`, `schinese.txt`, …) |
| `assets/touch/` | 128 | touch button layouts |
| `assets/media/` | 7 | startup videos |
| `assets/touch_presets/` | 5 | controller presets |
| `assets/userconfig.d/` | 2 | `userconfig.cfg`, `touch_defalias.cfg` |
| root of `assets/` | 3 | **`BotChatter.db`** (30 KB), **`BotProfile.db`** (9.7 KB), `touch.cfg` |

NextClient-specific backup files shipped by mistake (or on purpose) — the `.bak_nkamigo`
suffix means the friend-list string files:

```
assets/resource/nextclient_<lang>.txt.bak_nkamigo   21 files
assets/touch/scoreboard_{full,short}.cfg.bak_nkmoldura   2 files
```

`assets/resource/schemes/TrackerScheme_*.res.i` (`.i` = preprocessed) are two 16 KB aborted
intermediate files — also left in the APK.

### Manifest / dex / resources

* `AndroidManifest.xml` — 2.6 KB, activity + permissions only (thin wrapper).
* `classes.dex` 2 KB + `classes2.dex` 3.8 KB — a **minimal launcher**, all logic is native.
* `res/mipmap-*` — launcher icons, including a second `ic_launcher_cz*` set (CZ variant).

## Xash3D FWGS APK

| Entry | Files | Size | Notes |
|---|---|---|---|
| `lib/` | 32 | 125.4 MB | per ABI: `libxash.so`, `libSDL2.so`, `libmenu.so`, `libfilesystem_stdio.so`, `libref_gl4es.so`, `libref_gles1.so`, `libref_gles3compat.so`, **`libvgui2_support.so`** — the shipped engine prefers the GLES3 backend (`RENDERING_BACKEND.md`) |
| `assets/gfx/` | 69 | 2.1 MB | engine shell gfx |
| `assets/resource/` | 40 | 0.7 MB | engine menu resources |
| `assets/touch_default/` | 37 | 0.4 MB | stock touch layout |
| `assets/logos/`, `assets/scripts/` | 8 | 39 KB | boot logos + 2 Python scripts |
| `res/` | 911 | 0.7 MB | standard app resources |
| `classes*.dex` + `kotlin/` | 17 | 16.1 MB | the real Android app (Java + Kotlin) |

The NextClient-specific library in the engine APK is **`libvgui2_support.so`** (3.4 MB
arm64); the engine loads it with `dlopen` and calls `InitAPI` (see
`LIB_MODIFICATIONS.md` §1.3).

## Port additions

The from-source CS16 build layers `port/gameui/fallback_assets/` (complete stock
Counter-Strike/Valve/Condition Zero UI resources, ~700 files) under
`port/gameui/ui_overrides/resource/` over the stock and NextClient resources during
CI staging. The fallback tree ships all stock dialogs, 800/1280 loading backgrounds,
HD layouts, career textures/thumbnails, `gfx/vgui` weapon/skin art, shell lists and
splash, `media/gamestartup.mp3`, `logos/*.bmp` spray logos (stock Valve set),
`platform/config/*.vdf`, `platform/Friends`, `platform/servers`, all non-English
`gameui_*`/`valve_*`/
`cstrike_*`/`platform_*`/`vgui_*`/`serverbrowser_*`/`trackerui_*` strings, and the
stock `sound/UI` UI sounds (mirrored to `sound/ui`). The engine overlay also
normalizes search-path separators in `filesystem/searchpath.c`, and the VGUI2
host decodes `.bmp` logos as a fallback after `.tga`. The overrides ship corrected
versions of `OptionsSubVideo.res`, `OptionsSubMultiplayer.res`, `OptionsSubVoice.res`,
`OptionsSubMiscellaneous.res`, `OptionsSubAudio.res`, `MultiplayerAdvancedDialog.res`
and `GameLogo.res` under both `assets/resource/` and `assets/Resource/`; the APK
manifest check requires all of them plus the expanded resource tree. The shipped
`libGameUI.so` remains the NextClient GameUI built by `port/gameui`.

## Reproduce checklist

* assets: copy `assets/` wholesale into the port's game dir; the NextClient files are
  `nextclient_*.txt`, `ClientScheme.res` + `schemes/`, `gfx/vgui2/`, `gfx/hud/radar/`,
  `gfx/hud/deathnotice/`, `platform/`, `titles/`, `addons/yapb/`.
* ignore the `.bak_*` and `.res.i` leftovers.
* `BotChatter.db` / `BotProfile.db` belong to YAPB and go next to `addons/yapb/`.
* `platform/servers/LightGeo.db` is only needed if server-browser GeoIP is enabled.
