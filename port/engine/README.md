# Engine integration (xash3d-fwgs fork)

Files: `vgui2_host.h`, `vgui2_host.c`.

## Where to hook

| Point | Call |
|---|---|
| `Host_Init()` — after the filesystem is up and `si.basedir` / game dir are known | `setenv("XASH3D_BASEDIR", …)`, `setenv("XASH3D_GAMELIBDIR", …)`, `VGui2_LoadHost(…)` |
| video init / resolution change | the host's `Startup` (called once by `VGui2_LoadHost`); if your host supports resize, call it again with the new size |
| `V_Init()` / frame loop, after the 2D menu drew (or was skipped) | `VGui2_Frame()` |
| input, before the 2D menu consumes the key | `if (VGui2_IsActive()) { VGui2_HandleKey(…); return; }` |
| `Host_Shutdown()` | `VGui2_UnloadHost()` |

`XASH3D_GAMELIBDIR` is where `libGameUI.so` + `libvgui2.so` + `libtier0.so` +
`libvstdlib.so` live. The offline Steam stand-in is compiled into `libGameUI.so`,
so `libsteam_api.so` is neither built nor loaded. `XASH3D_BASEDIR` is only used
for `nextclient_gameui.log`.

## GameUI path

The dev's engine builds it with `"%s/%sGameUI.%s"` (dir + `lib` + `GameUI` + `so`) and logs
`can't initialize gameui DLL: %s` on failure. Any path works — it is passed through to the
host as `clientlib`.

## Menu coexistence

Do **not** unload `libmenu`. Xash needs `GetMenuAPI` for `UI_*`. GameUI is a second UI:

```
if (VGui2_IsActive())  -> route input to GameUI, skip 2D menu drawing
else                   -> normal libmenu path
```

## If you reuse the shipped `libvgui2_support.so`

Its `InitAPI` writes its own layout (`+0xF8 … +0x260`, see
`docs/GAMEUI_IN_XASH.md` appendix A), so either:

- compile a struct with that layout and read `Startup/Shutdown/Paint` from the documented
  offsets, or
- skip `InitAPI` entirely and `dlsym` the exported `VGui2_GameUIActivate`,
  `VGui2_GameUIHide`, `VGui2_IsGameUIActive` symbols, calling
  `vgui_support::VGui_Startup` through `InitAPI`'s `+0x100` slot.

## If you build `port/vgui2_support`

Then both sides use `vgui2_host.h` and nothing above applies.
