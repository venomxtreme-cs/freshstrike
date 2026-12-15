# Upstream pins

The trees this port is built on are git submodules under `upstream/`, pinned to exact
commits. Rebuilding at these pins reproduces the reference APKs' sources (except the engine
commit and the never-published parts, see below).

| Submodule | URL | Pin | Date | Why this one |
|---|---|---|---|---|
| `upstream/NextClient` | `https://github.com/venomxtreme-cs/NextClient-src` (private mirror of `CS-NextClient/NextClient`) | `1b0c7bd4593ea7e59479b584c47c8cf6939ed3f4` | 2026-12-12 | `main` tip at extraction time; GameUI 2.4.0, `GameUINext004` / `ServerBrowserEx001` |
| `upstream/NclNitroApi` | `https://github.com/venomxtreme-cs/NclNitroApi-src` (private mirror) | `ea8b002773d7d7e5c8362c6ba791b1aec460f78e` | 2026-10-03 | the Nitro account/backend repo the dev's tree used; its `dep/` pins the SDK below |
| `upstream/ncl-hl1-source-sdk` | `https://github.com/venomxtreme-cs/ncl-hl1-source-sdk-src` (private mirror) | `c9f95e6f91f67d79002a79df13244a7538ab799f` | — | **the SDK commit the reference APK was built from** (gitlink recorded in NclNitroApi). vgui2 / tier1 / tier2 / public sources |
| `upstream/cs16-client` | `https://github.com/venomxtreme-cs/cs16-client-src` (private mirror) | `bb60674c120ae9bf8fa7854018bea8a77e71c17f` | 2026-08-24 | exact commit in the reference APK name `CS16Client_1.35-bb60674.apk` |
| `upstream/vgui2-dev` | `https://github.com/venomxtreme-cs/vgui2-dev-src` (private mirror) | `bb7fdba43994bf27934d75d5031d917a448e1010` | 2022-11-08 | the `vgui2_support_vgui2-dev` package the host vendored: same header set, and `src/Panel.cpp` + `src/VGui2Interfaces.cpp` + `src/KeyValues.cpp` are exactly the DWARF-listed files |
| `upstream/xash3d-fwgs` | `https://github.com/venomxtreme-cs/xash3d-fwgs-src` (private mirror) | `f31b8c3b0cb6290c666222348d8ff2b1ba2f6e26` | 2026-12-09 | closest reproducible commit to the reference engine (see caveat) |
| `upstream/freevgui` | `https://github.com/FWGS/freevgui` (**public**, no mirror needed) | `410c35cd7ed4271ebc0b49ddb5351a248447c319` | 2026-12 | the clearest public implementation of the host contract: `platform/xash3d-fwgs/app.cpp` defines both the legacy `VGUI_SUPPORT_INIT InitAPI( vguiapi_t * )` and the versioned `GetVGUISupportAPI`, and `XashFillInterface` lists the 8 entry points (`Startup`, `Shutdown`, `GetPanel`, `Paint`, `Mouse`, `Key`, `MouseMove`, `TextInput`) our `libvgui2_support.so` must supply. The tree is VGUI**1**, so only that platform directory is reusable. `xash3d-fwgs` pins this exact commit as `3rdparty/freevgui` (built only for x86 desktop, hence the submodule rather than the subproject) |
| `upstream/vgui2-support` | `https://github.com/kungfulon/fwgs-vgui2-support` (**public**, no mirror needed) | `91868378f21ebb39aefd255db5ae6e21b74a4a3b` | 2019 | the closest public relative of the private host: `vgui2_support/src/vgui_int.cpp` is the same `extern "C" EXPORT_FUNCTION InitAPI( vguiapi_t * )` contract, and the tree also carries `CBaseUI`, `BaseUISurface`, `CGameUIFuncs`, `KeyValues` — the starting point for reconstructing the 5 private `.cpp` files |

## What the public trees do NOT contain

The shipped binaries were built from a tree that is **not** fully public. Verified by
cross-checking the DWARF paths against the public repos at the pins above:

| Missing | Proof | Consequence |
|---|---|---|
| `ncl-hl1-source-sdk/android_stubs/{tier0,vstdlib}` | the SDK at `c9f95e6` has no `android_stubs/` directory at all | the shims are reconstructed in `port/shims/` (see `OTHER_MODULES.md`) |
| `nextclient/gameui/src/Account/*` (`NkAccount`, `NkHttp`, `NkJson`, `NkAvatares`, `NkAvatarSteam`) | paths are in `libGameUI.so`'s DWARF, but `nextclient/gameui/src` in the public tree has no `Account/` and the full history (478 commits) never had it | the account/friends UI has to be re-created or obtained from the dev |
| `nextclient/steam_api_proxy/src/api_impl/{NkVoice,AvatarDownloader,AvatarPublisher,CustomAvatarStore,SteamFriendsProxy,...}` | only `SteamAPI.cpp` is public; DWARF lists the rest | the Steam proxy's friends/avatar/voice parts are binary-only |
| `cs16-client/cl_dll/nk/*` (47 files) | public `cs16-client` has no `cl_dll/nk`; the paths only exist in `libclient_android_arm64.so` | the HUD suite (radar/crosshair/killfeed/avatars) is binary-only, see `HUD_AND_RADAR.md` |
| `cs16-client/3rdparty/mainui_cpp/menus/Nk*` (5 pages) | public tree has `mainui_cpp` but no `Nk*` pages | the NextClient settings pages are binary-only |
| `3rdparty/vgui2_support/*.cpp` (`vgui_int`, `vgui_surf`, `vgui2_surf`, `vgui2_gameui`, `vgui2_int`) | not in `xash3d-fwgs`; only in the dev's fork | reconstructed in `port/vgui2_support`; three public relatives are pinned to help: `upstream/freevgui` (engine-side `InitAPI`, same `vguiapi_t` contract), `upstream/vgui2-support` (`InitAPI` + `CBaseUI`/`BaseUISurface` family) and `upstream/vgui2-dev` (the vendored `vgui2_support_vgui2-dev` package, supplies `Panel.cpp`/`VGui2Interfaces.cpp`/`KeyValues.cpp`) |
| engine commit `a4d4155-dirty` | not reachable from `FWGS/xash3d-fwgs` | pinned to `f31b8c3b`, engine loader added by `port/engine`; the source-level drift this pin causes is listed in `LIB_MODIFICATIONS.md` (108 names, of which the `Nk*`/`VGui*` ones are NextClient code and the rest is version skew) |

These are exactly the pieces that must be written from the binaries; everything else can be
compiled from the pins above.

## Why private mirrors instead of forks

GitHub refuses `PATCH visibility=private` on a *fork* (422), but a plain repository is fine.
So each upstream was imported with a real mirror push into a **new private repo** under the
account (all branches, tags and history preserved, `refs/pull/*` excluded because GitHub
rejects pushing to hidden refs):

```bash
git clone --mirror https://github.com/CS-NextClient/NextClient.git NextClient.git
git -C NextClient.git push --mirror https://github.com/venomxtreme-cs/NextClient-src.git
```

Result — the private copies this repo now points at:

```
venomxtreme-cs/NextClient-src           <- CS-NextClient/NextClient
venomxtreme-cs/NclNitroApi-src          <- CS-NextClient/NclNitroApi
venomxtreme-cs/ncl-hl1-source-sdk-src   <- CS-NextClient/ncl-hl1-source-sdk
venomxtreme-cs/cs16-client-src          <- Velaron/cs16-client
venomxtreme-cs/xash3d-fwgs-src          <- FWGS/xash3d-fwgs
venomxtreme-cs/vgui2-dev-src            <- kungfulon/vgui2-dev
```

The pins are unchanged: a mirror keeps every commit, so the exact SHAs still resolve. The
public fork `venomxtreme-cs/NextClient` still exists but is no longer used by `.gitmodules`.

Two of the eight pins are used straight from their public repos, because they are only
*dependencies of the reconstruction* (public reference code, not the dev's private sources)
and mirroring them would add nothing:

```
upstream/freevgui        -> FWGS/freevgui                     (public)
upstream/vgui2-support   -> kungfulon/fwgs-vgui2-support      (public)
```

Caveat: these are verbatim copies, so the upstream licences apply (Xash3D FWGS GPLv3,
cs16-client/`vgui2-dev` GPL, NextClient is the dev's own terms). Keeping them private and
unmodified is the safe way to hold them.

NextClient's own submodules (`dep/ncl-hl1-source-sdk`, `vcpkg`) are pinned by that commit;
`git submodule update --init --recursive` gets them. To make the VGUI2 work land in your
account, run `tools/remap_submodules.ps1` (or `.sh`), which points
`dep/ncl-hl1-source-sdk` at your fork.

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
```

They must print exactly the SHAs in the table.
