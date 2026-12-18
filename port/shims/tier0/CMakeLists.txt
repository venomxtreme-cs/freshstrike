# libtier0.so - Android build of the original public tier0 sources
#
# Sources come from nillerusr/source-engine (pinned upstream/source-engine):
#   tier0/*.cpp + the POSIX platform files from tier0/wscript, built for
#   Android with the same DEFINE set the upstream wscript uses.
#
# tier0_compat.cpp adds the few old GoldSrc/NCL ABI entry points the original
# tree no longer exports verbatim (GetCommandLine and the long-based
# ThreadInterlocked* helpers).

set(SE_ROOT "${SOURCE_ENGINE_ROOT}")
if(NOT EXISTS "${SE_ROOT}/tier0/dbg.cpp")
    message(FATAL_ERROR "libtier0: missing source-engine checkout at ${SE_ROOT} (needs tier0/dbg.cpp)")
endif()

set(TIER0_SOURCES
    "${SE_ROOT}/tier0/assert_dialog.cpp"
    "${SE_ROOT}/tier0/commandline.cpp"
    "${SE_ROOT}/tier0/cpu.cpp"
    "${SE_ROOT}/tier0/cpumonitoring.cpp"
    "${SE_ROOT}/tier0/cpu_usage.cpp"
    "${SE_ROOT}/tier0/dbg.cpp"
    "${SE_ROOT}/tier0/dynfunction.cpp"
    "${SE_ROOT}/tier0/fasttimer.cpp"
    "${SE_ROOT}/tier0/mem.cpp"
    "${SE_ROOT}/tier0/mem_helpers.cpp"
    "${SE_ROOT}/tier0/memdbg.cpp"
    "${SE_ROOT}/tier0/memstd.cpp"
    "${SE_ROOT}/tier0/memvalidate.cpp"
    "${SE_ROOT}/tier0/minidump.cpp"
    "${SE_ROOT}/tier0/pch_tier0.cpp"
    "${SE_ROOT}/tier0/PMELib.cpp"
    "${SE_ROOT}/tier0/progressbar.cpp"
    "${SE_ROOT}/tier0/security.cpp"
    "${SE_ROOT}/tier0/systeminformation.cpp"
    "${SE_ROOT}/tier0/stacktools.cpp"
    "${SE_ROOT}/tier0/thread.cpp"
    "${SE_ROOT}/tier0/threadtools.cpp"
    "${SE_ROOT}/tier0/tier0_strtools.cpp"
    "${SE_ROOT}/tier0/tslist.cpp"
    "${SE_ROOT}/tier0/vprof.cpp"
    # POSIX platform half (tier0/wscript selects these off-Windows)
    "${SE_ROOT}/tier0/cpu_posix.cpp"
    "${SE_ROOT}/tier0/platform_posix.cpp"
    "${SE_ROOT}/tier0/pme_posix.cpp"
    "${SE_ROOT}/tier0/vcrmode_posix.cpp"
    # old-ABI compatibility exports
    "${CMAKE_CURRENT_SOURCE_DIR}/tier0_compat.cpp"
)

add_library(tier0 SHARED ${TIER0_SOURCES})

target_include_directories(tier0 PRIVATE
    "${SE_ROOT}"
    "${SE_ROOT}/public"
    "${SE_ROOT}/public/tier0"
    "${SE_ROOT}/public/tier1"
    "${SE_ROOT}/public/vstdlib"
    "${SE_ROOT}/common"
)

set(SE_ANDROID_DEFINES
    TIER0_DLL_EXPORT=1
    ANDROID=1
    _ANDROID=1
    LINUX=1
    _LINUX=1
    POSIX=1
    _POSIX=1
    GNUC
    NO_HOOK_MALLOC
    "_DLL_EXT=\".so\""
    "WAF_CFLAGS=\"cmake\""
    "WAF_LDFLAGS=\"\""
)
if(CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a" OR CMAKE_ANDROID_ARCH_ABI STREQUAL "x86_64")
    list(APPEND SE_ANDROID_DEFINES PLATFORM_64BITS=1)
endif()

target_compile_definitions(tier0 PRIVATE ${SE_ANDROID_DEFINES})

# Upstream builds tier0 as C++11 with GNU extensions. -include cstddef is
# needed because public/tier0/basetypes.h #defines nullptr for Linux, which
# would otherwise break libc++ headers pulled in by source-engine code.
target_compile_options(tier0 PRIVATE
    -w
    -fms-extensions
    -fsigned-char
    -fpermissive
    -include cstddef
)
set_target_properties(tier0 PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS ON
    PREFIX "lib"
    OUTPUT_NAME "tier0"
)

# -static-libstdc++ maps to the static libc++ runtime on the NDK, so
# libtier0.so stays self-contained like the reference library. Excluding every
# static archive (libc++_static, libc++abi, compiler-rt builtins, libunwind)
# keeps those runtime symbols internal to tier0; libvstdlib.so is the library
# that exports the static C++ ABI for the NCL modules (as in the reference APK).
# Otherwise tier0's copies of __dynamic_cast/__emutls_get_address/_Znwm...
# would preempt libvstdlib's definitions and break its version script.
target_link_options(tier0 PRIVATE
    -static-libstdc++
    -Wl,--exclude-libs,ALL
)
target_link_libraries(tier0 PRIVATE dl m log)
