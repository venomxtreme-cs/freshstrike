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
| `tier0` / `vstdlib` | console/spew/plat + KeyValues/CommandLine/random | `nillerusr/source-engine` (public: `tier0`, `tier1`, `vstdlib`, `public`) | **done** — real source-engine sources built in `port/shims/tier0` + `port/shims/vstdlib`, with thin old GoldSrc/NCL ABI adapters |
| `vgui2_support` (host) | `InitAPI`, `BaseUI001`, `VGui2_Startup`, VGUI2 glue | **not public as a compatible host** (`kungfulon/xash3d-fwgs` `vgui2_support` branch is VGUI1/old global surface) | this repo, `port/vgui2_support` (typed host built from public SDK/freevgui/vgui2-dev contracts) |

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

The dev's exact `android_stubs/` files and the typed host glue remain private, but the
underlying **tier0 / tier1 / vstdlib implementations are public**: `nillerusr/source-engine`
contains the original Valve-derived `tier0`, `tier1`, `vstdlib`, `public`, `common` and LZMA
sources with Linux/Android support (`docs/SOURCE_PINS.md`). `port/shims` compiles those
originals and only adapts the old GoldSrc/NCL ABI at the edges. For `vgui2`, the original
`ncl-hl1-source-sdk` `vgui2` tree is public and already built by `port/gameui`. For
`vgui2_support`, `kungfulon/xash3d-fwgs`'s `vgui2_support` branch (`162e13a`) exists but is a
VGUI1/old global-surface host, incompatible with NextClient's typed vgui2, so
`port/vgui2_support` remains the typed host implemented from public SDK/freevgui/vgui2-dev
contracts.

### tier0 ABI — required exports (45)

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

The public NCL headers still expect the 45 old entry points above. `port/shims/tier0`
builds the full original source-engine tier0 (which supplies `Msg`, `Warning`, `Error`,
spew, assert dialogs, `Plat_*`, `Is64BitOS`, `GetCPUInformation`, interlocked helpers, ...)
and adds `tier0_compat.cpp` for the exports source-engine no longer emits under the old
signature (`GetCommandLine()` plus the old `long`-based `ThreadInterlockedIncrement/
Decrement/Exchange/ExchangeAdd/CompareExchange` wrappers over the 64-bit/32-bit atomics).
`CommandLine()` remains in `libvstdlib.so` and forwards to source-engine's
`CommandLine_Tier0()`.

### vstdlib ABI — required exports (non-ABI subset)

```
CommandLine ICommandLine CCommandLine
KeyValuesSystem IKeyValuesSystem CKeyValuesSystem
  RegisterSizeofKeyValues(int) AllocKeyValuesMemory(int) FreeKeyValuesMemory(void*)
  GetSymbolForString(const char*) GetStringForSymbol(HKeySymbol)
  AddKeyValuesToMemoryLeakList(void*, HKeySymbol) RemoveKeyValuesFromMemoryLeakList(void*)
IUniformRandomStream CUniformRandomStream RandomInt RandomFloat RandomSeed RandomGaussianFloat
CGaussianRandomStream InstallUniformRandomStream
```

The old vtable order (from `public/vstdlib/IKeyValuesSystem.h`) is: `RegisterSizeofKeyValues`,
`AllocKeyValuesMemory`, `FreeKeyValuesMemory`, `GetSymbolForString`,
`GetStringForSymbol`, `AddKeyValuesToMemoryLeakList`, `RemoveKeyValuesFromMemoryLeakList`.

`port/shims/vstdlib` builds the original source-engine `vstdlib` plus a hidden private
`tier1` static archive (`KeyValues`, string/buffer/checksum/math utilities, LZMA). Source-engine's
modern `IKeyValuesSystem` has 11 slots and its `ICommandLine` has 15 slots, while NextClient's
prebuilt SDK code expects the old 7-slot and 12-slot vtables. `vstdlib_compat.cpp` supplies
those old-vtable singletons (`KeyValuesSystem()` forwards to source-engine's
`KeyValuesSystem` renamed `SE_KeyValuesSystem`; `CommandLine()` forwards to tier0's
`CommandLine_Tier0()`), and the random functions come directly from source-engine
`vstdlib/random.cpp`. The version script (`vstdlib.map`) exports the old accessors, random
API and static libc++ ABI while keeping source-engine tier1/`CreateInterface` symbols hidden.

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

1. `tier0` + `vstdlib` (everything links against them) — **implemented in `port/shims/`**
   from original public `nillerusr/source-engine` tier0/tier1/vstdlib plus the old-ABI
   adapters; all vstdlib symbols that `libGameUI.so`/`libvgui2.so`/`libsteam_api.so` import
   (`CommandLine`, `KeyValuesSystem`, `RandomFloat`, libc++ runtime) are covered, and the old
   45-symbol tier0 contract is preserved
2. `vgui2` on GLES2
3. `engine_mini` on `cl_enginefuncs_s`
4. `gameui`
5. `client_mini`, `nitro_api`, `steam_api_proxy`, `filesystem_proxy`
6. host (`vgui2_support`) + engine patch + assets

Each step can be verified against the reference APK: build your module, drop it next to the
reference ones, and read `nextclient_gameui.log` / `next_version` output.
