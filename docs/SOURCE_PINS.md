# Upstream pins

The trees this port is built on are git submodules under `upstream/`, pinned to exact
commits. Rebuilding at these pins reproduces the reference APKs' sources (except the engine
commit and the never-published parts, see below).

| Submodule | URL | Pin | Date | Why this one |
|---|---|---|---|---|
| `upstream/NextClient` | `https://github.com/CS-NextClient/NextClient` (**public**) | `1b0c7bd4593ea7e59479b584c47c8cf6939ed3f4` | 2026-12-12 | `main` tip at extraction time; GameUI 2.4.0, `GameUINext004` / `ServerBrowserEx001` |
| `GameUI-10210` (CI fetch, `port/gameui10210`) | `https://github.com/V3tR1l1oN/GameUI-10210` (**public**) | `86ff094c09951794f41b2712e5ee9a0e106ee5d5` | 2026-11-17 | complete Valve GameUI 10210 source (GameUI + vgui2 controls + career/demo UI + support sources); produces the shipped `libGameUI.so` |
| `upstream/NclNitroApi` | `https://github.com/CS-NextClient/NclNitroApi` (**public**) | `ea8b002773d7d7e5c8362c6ba791b1aec460f78e` | 2026-10-03 | the Nitro account/backend repo the dev's tree used; its `dep/` records the older Linux-port SDK pin (`c9f95e6`) |
| `upstream/ncl-hl1-source-sdk` | `https://github.com/CS-NextClient/ncl-hl1-source-sdk` (**public**) | `795021995fe9b0ef94fb0cbc1cb6fb269372011b` | 2026-11-19 | NextClient's `dep/ncl-hl1-source-sdk` gitlink / `main` (`support map prefix search and dialog context menus`). Supplies vgui2 / tier1 / tier2 / public sources and the GameUI-required headers |
| `upstream/cs16-client` | `https://github.com/Velaron/cs16-client` (**public**) | `bb60674c120ae9bf8fa7854018bea8a77e71c17f` | 2026-08-24 | exact commit in the reference APK name `CS16Client_1.35-bb60674.apk` |
| `upstream/vgui2-dev` | `https://github.com/kungfulon/vgui2-dev` (**public**) | `bb7fdba43994bf27934d75d5031d917a448e1010` | 2022-11-08 | the `vgui2_support_vgui2-dev` package the host vendored: same header set, and `src/Panel.cpp` + `src/VGui2Interfaces.cpp` + `src/KeyValues.cpp` are exactly the DWARF-listed files |
| `upstream/xash3d-fwgs` | `https://github.com/FWGS/xash3d-fwgs` (**public**) | `f31b8c3b0cb6290c666222348d8ff2b1ba2f6e26` | 2026-12-09 | closest reproducible commit to the reference engine (see caveat) |
| `upstream/freevgui` | `https://github.com/FWGS/freevgui` (**public**, no mirror needed) | `410c35cd7ed4271ebc0b49ddb5351a248447c319` | 2026-12 | the clearest public implementation of the host contract: `platform/xash3d-fwgs/app.cpp` defines both the legacy `VGUI_SUPPORT_INIT InitAPI( vguiapi_t * )` and the versioned `GetVGUISupportAPI`, and `XashFillInterface` lists the 8 entry points (`Startup`, `Shutdown`, `GetPanel`, `Paint`, `Mouse`, `Key`, `MouseMove`, `TextInput`) our `libvgui2_support.so` must supply. The tree is VGUI**1**, so only that platform directory is reusable. `xash3d-fwgs` pins this exact commit as `3rdparty/freevgui` (built only for x86 desktop, hence the submodule rather than the subproject) |
| `upstream/vgui2-support` | `https://github.com/kungfulon/fwgs-vgui2-support` (**public**, no mirror needed) | `91868378f21ebb39aefd255db5ae6e21b74a4a3b` | 2019 | the closest public relative of the private host: `vgui2_support/src/vgui_int.cpp` is the same `extern "C" EXPORT_FUNCTION InitAPI( vguiapi_t * )` contract, and the tree also carries `CBaseUI`, `BaseUISurface`, `CGameUIFuncs`, `KeyValues` — the starting point for reconstructing the 5 private `.cpp` files |
| `upstream/source-engine` | `https://github.com/nillerusr/source-engine` (**public**) | `9f9a2053b7a449ec8389c3eeaad693aa113396ec` | 2026-12 | original public `tier0`, `tier1`, `vstdlib`, `public`, `common` and `utils/lzma` sources with Android/Linux support; `port/shims` compiles the real tier0/vstdlib from here and adds thin old-GoldSrc/NCL ABI adapters |

## What the public trees do NOT contain

The shipped binaries were built from a tree that is **not** fully public. Verified by
cross-checking the DWARF paths against the public repos at the pins above:

| Missing | Proof | Consequence |
|---|---|---|
| `ncl-hl1-source-sdk/android_stubs/{tier0,vstdlib}` | the SDK at `7950219` has no `android_stubs/` directory at all | the dev's exact stub files are still private, but the original public `nillerusr/source-engine` tier0/tier1/vstdlib sources replace them; `port/shims` builds those originals with thin ABI adapters for the old GoldSrc/NCL vtables |
| `nextclient/gameui/src/Account/*` (`NkAccount`, `NkHttp`, `NkJson`, `NkAvatares`, `NkAvatarSteam`) | paths are in `libGameUI.so`'s DWARF, but `nextclient/gameui/src` in the public tree has no `Account/` and the full history (478 commits) never had it | the account/friends UI has to be re-created or obtained from the dev |
| `nextclient/steam_api_proxy/src/api_impl/{NkVoice,AvatarDownloader,AvatarPublisher,CustomAvatarStore,SteamFriendsProxy,...}` | only `SteamAPI.cpp` is public; DWARF lists the rest | the Steam proxy's friends/avatar/voice parts are binary-only |
| `cs16-client/cl_dll/nk/*` (47 files) | public `cs16-client` has no `cl_dll/nk`; the paths only exist in `libclient_android_arm64.so` | the HUD suite (radar/crosshair/killfeed/avatars) is binary-only, see `HUD_AND_RADAR.md` |
| `cs16-client/3rdparty/mainui_cpp/menus/Nk*` (5 pages) | public tree has `mainui_cpp` but no `Nk*` pages | the NextClient settings pages are binary-only |
| `3rdparty/vgui2_support/*.cpp` (`vgui_int`, `vgui_surf`, `vgui2_surf`, `vgui2_gameui`, `vgui2_int`) | not in `xash3d-fwgs`; only in the dev's fork | reconstructed in `port/vgui2_support`; public `kungfulon/xash3d-fwgs` branch `vgui2_support` (`162e13a`) was checked and is a VGUI1/old global-surface host, not drop-in for NextClient's typed vgui2, so our typed host stays built from the public SDK/freevgui/vgui2-dev contracts; three public relatives are pinned to help: `upstream/freevgui` (engine-side `InitAPI`, same `vguiapi_t` contract), `upstream/vgui2-support` (`InitAPI` + `CBaseUI`/`BaseUISurface` family) and `upstream/vgui2-dev` (the vendored `vgui2_support_vgui2-dev` package, supplies `Panel.cpp`/`VGui2Interfaces.cpp`/`KeyValues.cpp`) |
| engine commit `a4d4155-dirty` | not reachable from `FWGS/xash3d-fwgs` | pinned to `f31b8c3b`, engine loader added by `port/engine`; the source-level drift this pin causes is listed in `LIB_MODIFICATIONS.md` (108 names, of which the `Nk*`/`VGui*` ones are NextClient code and the rest is version skew) |

These are exactly the pieces that must be written from the binaries; everything else can be
compiled from the pins above.

## Why every pin is a public URL

All nine submodules point at **public** upstream repositories, because this repo itself is
public and CI builds on free standard runners:

- it makes `git submodule update --init --recursive` work for anyone who clones it, with no
  credentials;
- it keeps the repo free of redistributed upstream code: the tree stores only *gitlinks*
  (commit SHAs), so nothing of `CS-NextClient`, `Velaron` or `FWGS` is republished here;
- CI never relies on submodules anyway — it clones each upstream at the pin into a scratch
  directory, so a private mirror would only have needed a PAT secret to no purpose.

An earlier iteration used private mirrors (`venomxtreme-cs/<name>-src`, made because GitHub
refuses `PATCH visibility=private` on a *fork*) so the analysis could be held privately. Those
repos still exist untouched; nothing here references them any more. Their push recipe, for the
record:

```bash
git clone --mirror https://github.com/CS-NextClient/NextClient.git NextClient.git
git -C NextClient.git push --mirror https://github.com/venomxtreme-cs/NextClient-src.git
```

The pins are unchanged either way: a mirror keeps every commit, so the exact SHAs resolve both
privately and publicly.

Caveat: these are the upstreams' own licences (Xash3D FWGS GPLv3, cs16-client/`vgui2-dev` GPL,
NextClient is the dev's own terms). This repo holds no copy of them — only pins — which is why
publishing it does not redistribute anyone's code.

NextClient's own submodules (`dep/ncl-hl1-source-sdk`, `vcpkg`) are pinned by that commit;
`git submodule update --init --recursive` gets them. To make the VGUI2 work land in your
account, run `tools/remap_submodules.ps1` (or `.sh`), which points
`dep/ncl-hl1-source-sdk` at your fork.

### GameUI build dependencies (public, pinned in CI)

The NextClient GameUI CMake port (`port/gameui/CMakeLists.txt`) and the shipped full
GameUI 10210 port (`port/gameui10210/CMakeLists.txt`) take these public
upstream checkouts as source-root cache variables; `.github/workflows/build-apks.yml`
fetches them at the exact commits below before configuring:

| Dependency | Public URL | Pin | Why |
|---|---|---|---|
| `GameUI-10210` | `https://github.com/V3tR1l1oN/GameUI-10210` | `86ff094c09951794f41b2712e5ee9a0e106ee5d5` | complete Valve GameUI 10210 sources; CI passes `-DGAMEUI10210_ROOT=...` and packages `gameui10210/libGameUI.so` |
| `taocpp/json` | `https://github.com/taocpp/json` | `330129305f15fbfba5e0716db25e245f0b4d8b0f` (tag `1.0.0-beta.14`) | GameUI config/account JSON |
| `taocpp/PEGTL` | `https://github.com/taocpp/PEGTL` | `d59d07a84cd437e2047c8303387c274587698aa9` (tag `3.2.9`) | parser headers required by taocpp/json |
| `concurrencpp` | `https://github.com/David-Haim/concurrencpp` | `7a88f5401e15e1b64acae70077e40df1a5a9f6bf` (tag `v.0.1.7`) | async task runtime used by GameUI |
| `source-engine` (tier0/tier1/vstdlib) | `https://github.com/nillerusr/source-engine` | `9f9a2053b7a449ec8389c3eeaad693aa113396ec` | original public `tier0`, `tier1`, `vstdlib` sources compiled by `port/shims` into `libtier0.so`/`libvstdlib.so`; CI sparse-checks out `tier0 tier1 vstdlib public common mathlib unitlib inputsystem utils/lzma` |

### Stock resource trees committed to `port/gameui/fallback_assets`

The APK assets include the stock Counter-Strike/Valve/Condition Zero UI resource,
texture, sound and localization trees. They were assembled once from these pinned
trees and are committed as data (no upstream checkout is needed at CI time):

| Source | Pin | Files contributed |
|---|---|---|
| `tonitaga/cstrike` | `db0613b843c1de499105bb25579d7b2281fdefd2` | `cstrike/resource`, `cstrike/gfx/vgui`, `cstrike/gfx/shell`, `valve/gfx/vgui`, `platform/resource`, `platform/Friends`, `platform/servers` |
| `ThoratSoham/Counter-Strike-Condition-Zero-AI-Enabled` | `69b658d3fc9ebe2bb4aa376fbdf724824e7038d6` | `czero/resource`, `czero/gfx/career`, `czero/gfx/thumbnails`, `czero/gfx/shell` |
| `venomxtreme-cs/FreshStrike1.6-private` | `653da67259ab1457623e323f1c8b77bb51077018` | `stage_seed/valve/resource`, `stage_seed/valve/sound/UI`, `stage_seed/cstrike/resource`, `stage_seed/cstrike/gfx/shell/splash.bmp` |
| `baarsik/CounterStrikeExtended` | `a39897bd9a0fbd72228d030ef6aa25f5b9db7d54` | non-English `gameui_*`, `valve_*`, `cstrike_*` translations from `src/deploy/localization/{valve,cstrike}/resource` |

## Caveat: the reference engine commit is not public

`libxash.so` in `Xash3D FWGS_0.21-a4d4155.apk` reports `a4d4155-dirty`. That commit is
**not** reachable from `FWGS/xash3d-fwgs` (checked: not on `main`, not on any branch, not
fetchable by SHA), so it must have come from a local/fork branch of the developer.

Consequences:

- If you have that engine fork, re-pin with
  `git -C upstream/xash3d-fwgs fetch origin <sha> && git -C upstream/xash3d-fwgs checkout <sha>`
  and commit the submodule pointer.
- Otherwise use `f31b8c3b` and expect the engine-side loader patch (`port/engine/`) to need
  small adjustments: the stock tree has no `vgui2_support` hook, which is exactly what
  `port/engine/vgui2_host.{h,c}` adds.

## How the pins are stored (no clone needed)

The submodule pointers were written directly, so importing upstreams does not require
cloning them first:

```bash
git update-index --add --cacheinfo 160000,<sha>,upstream/<name>
```

Because the directories are not checked out, a later `git add -A` marks them deleted and
drops the gitlinks. After any `git add -A`, run `tools/pin_submodules.ps1`, which rewrites
every entry from the table above:

```powershell
.\tools\pin_submodules.ps1
git commit -m "..."
git submodule status      # must list all three with the pinned SHAs
```

On a fresh clone:

```bash
git submodule update --init --recursive
```

## Verifying a pin

```bash
git -C upstream/NextClient log -1 --format='%H %ad %s' --date=short
git -C upstream/NclNitroApi log -1 --format='%H %ad %s' --date=short
git -C upstream/ncl-hl1-source-sdk log -1 --format='%H %ad %s' --date=short
git -C upstream/cs16-client log -1 --format='%H %ad %s' --date=short
git -C upstream/xash3d-fwgs log -1 --format='%H %ad %s' --date=short
git -C upstream/freevgui log -1 --format='%H %ad %s' --date=short
git -C upstream/vgui2-support log -1 --format='%H %ad %s' --date=short
git -C upstream/source-engine log -1 --format='%H %ad %s' --date=short
```

They must print exactly the SHAs in the table.
