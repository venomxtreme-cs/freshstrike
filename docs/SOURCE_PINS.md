# Upstream pins

The three trees this port is built on are git submodules under `upstream/`, pinned to
exact commits. Rebuilding at these pins reproduces the reference APKs (except the engine
commit, see the note at the bottom).

| Submodule | URL | Pin | Date | Why this one |
|---|---|---|---|---|
| `upstream/NextClient` | `https://github.com/venomxtreme-cs/NextClient` (your fork of `CS-NextClient/NextClient`) | `1b0c7bd4593ea7e59479b584c47c8cf6939ed3f4` | 2026-12-12 | `main` tip at extraction time; exports `GameUI007` / `GameUINext004` / `ServerBrowserEx001`, matches the shipped `libGameUI.so` interface set |
| `upstream/cs16-client` | `https://github.com/Velaron/cs16-client` | `bb60674c120ae9bf8fa7854018bea8a77e71c17f` | 2026-08-24 | exact commit in the reference APK name `CS16Client_1.35-bb60674.apk` |
| `upstream/xash3d-fwgs` | `https://github.com/FWGS/xash3d-fwgs` | `f31b8c3b0cb6290c666222348d8ff2b1ba2f6e26` | 2026-12-09 | closest reproducible commit to the reference engine (see caveat) |

Imported into the account as owned copies as well:

```
venomxtreme-cs/NextClient           fork of CS-NextClient/NextClient      (pinned commit present)
venomxtreme-cs/ncl-hl1-source-sdk   fork of CS-NextClient/ncl-hl1-source-sdk (VGUI2 sources, 7950219)
```

Those two are **public forks** (GitHub refuses to make a fork private: `PATCH visibility`
returns 422). That is fine because they stay unmodified - all porting work lives in
`overlay/` inside this private repo and is applied with `tools/apply_overlay.ps1`. Keep the
forks pristine so `git -C upstream/NextClient checkout .` always works.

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
the three entries from the table above:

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
git -C upstream/cs16-client log -1 --format='%H %ad %s' --date=short
git -C upstream/xash3d-fwgs log -1 --format='%H %ad %s' --date=short
```

The first two must print exactly the SHAs in the table; the engine prints its pin.
