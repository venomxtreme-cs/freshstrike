# The "other" GameUI ports — what else has to move to Xash

Short answer: there is **no second GameUI implementation** to port. What people call "the
other GameUI" is one of these three different things, and each has its own status:

| Thing | What it is | Where it lives | Status on Xash/Android |
|---|---|---|---|
| **`libmenu` (mainui)** | the 2D menu: pause, options, touch pages, fonts, `UI_*` API | `cs16-client/3rdparty/mainui_cpp` (public) | **already works**, no port needed. Keep it |
| **Xash legacy VGUI1 (`freevgui`)** | old GoldSrc VGUI1 support lib | `upstream/freevgui` (public, pinned `410c35c`) | the **library** is not built on Android (`wscript` enables it only for `win32/linux/darwin` + `x86`) and its widgets are VGUI1, so the toolkit is irrelevant. Its `platform/xash3d-fwgs/` glue **is** relevant: it is a working implementation of the `InitAPI`/`GetVGUISupportAPI` host contract (`docs/LIB_MODIFICATIONS.md` §7) |
| **NextClient GameUI family** | GameUI + VGUI2 + engine_mini + client_mini + nitro + Steam proxy | `CS-NextClient/NextClient` | **needs the port** (details below) |

So "porting the other GameUI" = porting the remaining **NextClient modules**, not a second
GameUI front-end.

---

## Module-by-module status

| Module | Purpose | Public source | Android work |
|---|---|---|---|
| `gameui` | main menu, Find Servers, Friends, Options, Create Game, console | `nextclient/gameui` | NDK build, GLES2 via vgui2, CEF excluded, Xash "page" in server browser |
| `vgui2` | the widget toolkit + `SurfaceNext`/`SchemeNext` | `dep/ncl-hl1-source-sdk/vgui2` (public submodule) | **biggest job**: GLES2/EGL surface backend, fonts via `VFileSystem009` |
| `engine_mini` | GameUI's view of the engine (`EngineMini009`) | `nextclient/engine_mini` | replace GoldSrc detours with `cl_enginefuncs_s` calls |
| `client_mini` | client-side data used by GameUI (HUD/chat/settings, callbacks) | `nextclient/client_mini` | Android build; no engine internals |
| `goldsrc_abi` | runtime hooking of GoldSrc engine 8684 | `nextclient/goldsrc_abi` | **drop on Android** (`funchook` = 0 symbols in the shipped libs) |
| `nitro_api` | NextClient account/friends backend (`NITRO_API_001`) | `nextclient/nitro_api` (+ `dep/NclNitroApi`) | Android build; can be stubbed |
| `steam_api_proxy` | `libsteam_api.so` proxy → `libsteam_api_orig.so` / Nitro | `nextclient/steam_api_proxy` | Android build; must tolerate `SteamAPI_Init()==false` |
| `filesystem_proxy` | `libfilesystem_stdio.so` provider (`VFileSystem009`) | `nextclient/filesystem_proxy` | Android build |
| `tier0` / `vstdlib` | console/spew/plat + KeyValues/CommandLine/random | **not public** | **done** - `port/shims/tier0`, `port/shims/vstdlib` |
| `vgui2_support` (host) | `InitAPI`, `BaseUI001`, `VGui2_Startup`, VGUI2 glue | **not public** | this repo, `port/vgui2_support` |

### What the dev actually wrote (proof from DWARF)

The shipped libraries keep their debug info, including the source paths of the custom code:

```
libtier0.so   Msg()  decl_file:
  D:/MUSICAS/n/dep/NclNitroApi/dep/ncl-hl1-source-sdk/android_stubs/tier0/tier0_android.cpp
libGameUI.so  (lambdas, static libs):
  D:/MUSICAS/n/nextclient/gameui/src/ServerBrowser/BaseGamesPage.cpp
  D:/MUSICAS/n/dep/NclNitroApi/dep/ncl-hl1-source-sdk/...
libclient/menu/cs:
  D:/MUSICAS/nextxash-project/cs16-client/...
libvgui2_support.so:
  VGui2_Startup / BaseUI / vgui2::InitializeVGui2Interfaces (own glue, Portuguese logs)
```

So the custom surface is exactly:

1. `android_stubs/tier0/tier0_android.cpp` — one file implementing the tier0 API
2. `android_stubs/vstdlib/vstdlib_android.cpp` — one file implementing vstdlib
3. `vgui2_support` sources (host + `vgui2::InitializeVGui2Interfaces`, `surface()`, `input()`)
4. NK patches inside `nextclient/gameui`, `client_mini`, `mainui`

`android_stubs/` and the host are **not in the public SDK** — they have to be re-created.
The public SDK does ship the headers (`public/tier0/*.h`, `public/vstdlib/*.h`) and the
VGUI2 sources, which is enough to write both shims.

### tier0 shim — required exports (45)

```
Msg ConMsg DevMsg DMsg NetMsg ConLog DevLog Log NetLog
Warning ConWarning DevWarning DWarning NetWarning
Error _ExitOnFatalAssert
_SpewInfo _SpewMessage _DSpewMessage SpewActivate SpewOutputFunc GetSpewOutputFunc IsSpewActive
AssertValidStringPtr _AssertValidReadPtr _AssertValidWritePtr _AssertValidReadWritePtr
DoNewAssertDialog ShouldUseNewAssertDialog
CommandLine GetCommandLine Plat_FloatTime Plat_MSTime Is64BitOS GetCPUInformation
ThreadInterlockedIncrement/Decrement/Exchange/ExchangeAdd/ExchangePointer/CompareExchange(+Pointer)
```

`GetCommandLine` and `CommandLine()` are also re-exported by the vstdlib shim in the
reference build — keep one implementation and alias the other.

### vstdlib shim — required exports (non-ABI subset)

```
CommandLine ICommandLine CCommandLine
KeyValuesSystem IKeyValuesSystem CKeyValuesSystem
  RegisterSizeofKeyValues(int) AllocKeyValuesMemory(int) FreeKeyValuesMemory(void*)
  GetSymbolForString(const char*) GetStringForSymbol(HKeySymbol)
  AddKeyValuesToMemoryLeakList(void*, HKeySymbol) RemoveKeyValuesFromMemoryLeakList(void*)
IUniformRandomStream CUniformRandomStream RandomInt RandomFloat RandomSeed RandomGaussianFloat
CGaussianRandomStream InstallUniformRandomStream
```

`IKeyValuesSystem` method order (from `public/vstdlib/IKeyValuesSystem.h`, which you *do*
have): `RegisterSizeofKeyValues`, `AllocKeyValuesMemory`, `FreeKeyValuesMemory`,
`GetSymbolForString`, `GetStringForSymbol`, `AddKeyValuesToMemoryLeakList`,
`RemoveKeyValuesFromMemoryLeakList`.

### Getting exact signatures (no guessing)

The reference libs carry DWARF, so prototypes are recoverable per function:

```bash
llvm-dwarfdump --name=Msg   libtier0.so
llvm-dwarfdump --name=SpewOutputFunc libtier0.so
llvm-dwarfdump --debug-info libvstdlib.so > vstdlib.dwarf.txt
```

Check `DW_TAG_formal_parameter` / `DW_AT_type` children before writing the shim body —
a wrong varargs signature is the usual cause of stack corruption here.

---

## Why the 2D menu is *not* the "other GameUI"

- `libmenu` is loaded by the engine's menu loader (`GetMenuAPI`, `-menulib`), GameUI by the
  support library. They run side by side.
- The NextClient main menu (Find Servers/Friends/…) lives in **GameUI**, not in libmenu.
- `GameMenu.res` commands (`OpenServerBrowser`, `OpenFriendsDialog`, `OpenConsole`) are
  handled by GameUI's `CBasePanel`; libmenu only keeps the in-game/pause 2D path.
- If GameUI is missing you keep libmenu and lose the NextClient screens; if libmenu is
  missing the engine logs `can't init menu API` and the 2D menu breaks even with GameUI up.

## Porting order for the remaining modules

1. `tier0` + `vstdlib` shims (everything links against them) — **implemented in
   `port/shims/`**, export lists below are matched exactly (45/45 tier0 symbols,
   all vstdlib symbols that `libGameUI.so`/`libvgui2.so`/`libsteam_api.so` import)
2. `vgui2` on GLES2
3. `engine_mini` on `cl_enginefuncs_s`
4. `gameui`
5. `client_mini`, `nitro_api`, `steam_api_proxy`, `filesystem_proxy`
6. host (`vgui2_support`) + engine patch + assets

Each step can be verified against the reference APK: build your module, drop it next to the
reference ones, and read `nextclient_gameui.log` / `next_version` output.
