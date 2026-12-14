# tier0 / vstdlib Android shims

Not public code. The reference build has exactly two files:

```
ncl-hl1-source-sdk/android_stubs/tier0/tier0_android.cpp     (Msg, Spew, Plat_*, Interlocked…)
ncl-hl1-source-sdk/android_stubs/vstdlib/vstdlib_android.cpp (CommandLine, KeyValuesSystem, random)
```

(proven by DWARF: `libtier0.so` → `DW_AT_decl_file
"D:/MUSICAS/n/dep/NclNitroApi/dep/ncl-hl1-source-sdk/android_stubs/tier0/tier0_android.cpp"`).

Put your implementation here:

```
shims/tier0/CMakeLists.txt      add_library(tier0 SHARED …)   -> libtier0.so
shims/tier0/*.cpp
shims/vstdlib/CMakeLists.txt    add_library(vstdlib SHARED …) -> libvstdlib.so
shims/vstdlib/*.cpp
```

`port/CMakeLists.txt` picks them up automatically when those CMakeLists exist.

Before writing any body, take the exact prototype from the reference library:

```bash
llvm-dwarfdump --name=Msg          libtier0.so
llvm-dwarfdump --name=SpewOutputFunc libtier0.so
llvm-dwarfdump --debug-info        libvstdlib.so > vstdlib.dwarf.txt
```

Required export lists and the `IKeyValuesSystem` method order are in
[`../../docs/OTHER_MODULES.md`](../../docs/OTHER_MODULES.md).

Build with static libc++ (what the reference does) if you do not want to ship
`libc++_shared.so`:

```cmake
target_link_options(tier0 PRIVATE -static-libstdc++)
```
