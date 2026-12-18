# tier0 / vstdlib — original source-engine sources + old GoldSrc/NCL ABI adapters

The reference APK built `libtier0.so` / `libvstdlib.so` from the developer's private
`ncl-hl1-source-sdk/android_stubs/{tier0,vstdlib}` files. Those exact files are not public,
but the original Valve-derived implementation sources are: **`nillerusr/source-engine`**
(pinned as `upstream/source-engine` at `9f9a2053b7a449ec8389c3eeaad693aa113396ec`) contains
Android/Linux-capable `tier0`, `tier1`, `vstdlib`, `public`, `common` and `utils/lzma` trees.

This directory builds those originals and adds only thin ABI shims for the older GoldSrc/NCL
contracts that NextClient's prebuilt SDK code was compiled against:

```
shims/tier0/CMakeLists.txt       original tier0 + POSIX platform sources -> libtier0.so
shims/tier0/tier0_compat.cpp     GetCommandLine() + old ThreadInterlocked* wrappers
shims/vstdlib/CMakeLists.txt     original vstdlib + hidden tier1 archive -> libvstdlib.so
shims/vstdlib/vstdlib_compat.cpp old 12-slot ICommandLine / 7-slot IKeyValuesSystem singletons
shims/vstdlib/vstdlib.map        exported symbols (accessors, random, static libc++ ABI)
```

Key points:

- `libtier0.so` is compiled from the source-engine tier0 sources with the upstream Android
  define set. Source-engine supplies the full original tier0 API (`Msg`, `Warning`, `Error`,
  spew, assert dialogs, `Plat_*`, CPU info, ...). `tier0_compat.cpp` adds the old entry points
  the source-engine headers no longer export with the GoldSrc signatures (`GetCommandLine`
  and the `long`-based `ThreadInterlockedIncrement/Decrement/Exchange/ExchangeAdd/
  CompareExchange`; on 32-bit ABIs also the C-linkage pointer interlocked variants, which
  LP64 gets directly from source-engine). Its link uses `-Wl,--exclude-libs,ALL`, so the
  static libc++/libc++abi/compiler-rt runtime pulled in by `-static-libstdc++` stays
  internal to tier0 instead of preempting libvstdlib's exported C++ ABI.
- `libvstdlib.so` is compiled from source-engine `vstdlib/*.cpp` plus
  `public/tier0/memoverride.cpp` (with upstream's non-Windows
  `NO_MEMOVERRIDE_NEW_DELETE=1`, so the statically linked libc++abi supplies operator
  new/delete), linked with a private hidden `se_tier1` static archive. The old-ABI
  accessors and a small exported keep-alive reference (`__vstdlib_runtime_symbols`) pull
  and export the static libc++_static/libc++abi/compiler-rt symbols (`__dynamic_cast`,
  `__emutls_get_address`, `std::logic_error`/`std::runtime_error` and their derived
  exception classes/RTTI, `std::__next_prime`, operator new/delete, `_Z*`, `__cxa*`,
  `__gxx*`) through `vstdlib.map`.
  Source-engine's modern `ICommandLine` has 15 vtable slots and its `IKeyValuesSystem` has
  11; NextClient's prebuilt libraries expect the old 12-slot and 7-slot layouts.
  `vstdlib_compat.cpp` exports `CommandLine()` (forwarding to tier0's `CommandLine_Tier0()`,
  seeding the source-engine singleton from `Plat_GetCommandLine()` on first use because
  the engine never calls its `CreateCmdLine()` and NCL vgui2 calls `GetCmdLine()`/`FindParm()`
  unconditionally) and `KeyValuesSystem()` (forwarding to source-engine's `SE_KeyValuesSystem`). The modern
  `KeyValuesSystem` implementation and `se_tier1` are both compiled with
  `KeyValuesSystem=SE_KeyValuesSystem` so internal tier1 `KeyValues` calls use the modern
  implementation, while only the old adapter is exported as `KeyValuesSystem`.
- Random stream functions (`RandomSeed`, `RandomFloat`, `RandomInt`,
  `RandomGaussianFloat`, `InstallUniformRandomStream`, `RandomFloatExp`) come directly from
  source-engine `vstdlib/random.cpp`. `vstdlib.map` exports these, the old accessors and the
  static libc++ ABI the NCL modules import, and keeps source-engine tier1/`CreateInterface`
  symbols hidden.

`port/CMakeLists.txt` picks both up; the build takes the checkout path from
`-DSOURCE_ENGINE_ROOT=...` (CI fetches the pin sparsely into `$RUNNER_TEMP/ncl/source-engine`
and passes that argument in both APK jobs).
