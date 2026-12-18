# libvstdlib.so - Android build of the original public vstdlib + tier1 sources
#
# Sources come from nillerusr/source-engine (pinned upstream/source-engine):
#   vstdlib/{coroutine,cvar,jobthread,KeyValuesSystem,random,vcover}.cpp
#   public/tier0/memoverride.cpp
# linked with the needed source-engine tier1 files as a private static archive
# (hidden visibility + version script so no tier1/CreateInterface symbol can
# preempt the NCL SDK tier1 code statically linked into libvgui2/libGameUI).
# Both tier1 and the modern KeyValuesSystem are bound to SE_* symbols so the
# old 7-method vtable exported as KeyValuesSystem() cannot be called by them.
#
# vstdlib_compat.cpp supplies the old GoldSrc/NCL vtable contracts:
#   CommandLine()     12-slot ICommandLine over source-engine CommandLine_Tier0()
#   KeyValuesSystem()  7-slot IKeyValuesSystem over source-engine KeyValuesSystem
# and the random stream functions come from the original vstdlib/random.cpp.

set(SE_ROOT "${SOURCE_ENGINE_ROOT}")
if(NOT EXISTS "${SE_ROOT}/vstdlib/random.cpp")
    message(FATAL_ERROR "libvstdlib: missing source-engine checkout at ${SE_ROOT} (needs vstdlib/random.cpp)")
endif()

set(SE_INCLUDES
    "${SE_ROOT}"
    "${SE_ROOT}/public"
    "${SE_ROOT}/public/tier0"
    "${SE_ROOT}/public/tier1"
    "${SE_ROOT}/public/vstdlib"
    "${SE_ROOT}/common"
)

set(SE_ANDROID_DEFINES
    ANDROID=1
    _ANDROID=1
    LINUX=1
    _LINUX=1
    POSIX=1
    _POSIX=1
    GNUC
    NO_HOOK_MALLOC
    # Upstream non-Windows default: let the statically linked libc++abi supply
    # operator new/delete (exported through vstdlib.map _Z*) instead of
    # memoverride.cpp's custom ones. memoverride.cpp still builds the rest.
    NO_MEMOVERRIDE_NEW_DELETE=1
    "_DLL_EXT=\".so\""
)
if(CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a" OR CMAKE_ANDROID_ARCH_ABI STREQUAL "x86_64")
    list(APPEND SE_ANDROID_DEFINES PLATFORM_64BITS=1)
endif()

set(SE_COMPILE_OPTIONS
    -w
    -fms-extensions
    -fsigned-char
    -fpermissive
    -include cstddef
)

# ---------------------------------------------------------------------------
# private tier1 static archive (hidden; only used to satisfy vstdlib's link)
# ---------------------------------------------------------------------------
set(SE_TIER1_SOURCES
    "${SE_ROOT}/utils/lzma/C/LzmaDec.c"
    "${SE_ROOT}/tier1/bitbuf.cpp"
    "${SE_ROOT}/tier1/byteswap.cpp"
    "${SE_ROOT}/tier1/characterset.cpp"
    "${SE_ROOT}/tier1/checksum_crc.cpp"
    "${SE_ROOT}/tier1/checksum_md5.cpp"
    "${SE_ROOT}/tier1/checksum_sha1.cpp"
    "${SE_ROOT}/tier1/commandbuffer.cpp"
    "${SE_ROOT}/tier1/convar.cpp"
    "${SE_ROOT}/tier1/datamanager.cpp"
    "${SE_ROOT}/tier1/diff.cpp"
    "${SE_ROOT}/tier1/generichash.cpp"
    "${SE_ROOT}/tier1/ilocalize.cpp"
    "${SE_ROOT}/tier1/interface.cpp"
    "${SE_ROOT}/tier1/KeyValues.cpp"
    "${SE_ROOT}/tier1/keyvaluesjson.cpp"
    "${SE_ROOT}/tier1/kvpacker.cpp"
    "${SE_ROOT}/tier1/lzmaDecoder.cpp"
    "${SE_ROOT}/tier1/lzss.cpp"
    "${SE_ROOT}/tier1/mempool.cpp"
    "${SE_ROOT}/tier1/memstack.cpp"
    "${SE_ROOT}/tier1/NetAdr.cpp"
    "${SE_ROOT}/tier1/newbitbuf.cpp"
    "${SE_ROOT}/tier1/rangecheckedvar.cpp"
    "${SE_ROOT}/tier1/reliabletimer.cpp"
    "${SE_ROOT}/tier1/snappy-sinksource.cpp"
    "${SE_ROOT}/tier1/snappy-stubs-internal.cpp"
    "${SE_ROOT}/tier1/snappy.cpp"
    "${SE_ROOT}/tier1/sparsematrix.cpp"
    "${SE_ROOT}/tier1/splitstring.cpp"
    "${SE_ROOT}/tier1/stringpool.cpp"
    "${SE_ROOT}/tier1/strtools.cpp"
    "${SE_ROOT}/tier1/strtools_unicode.cpp"
    "${SE_ROOT}/tier1/tier1.cpp"
    "${SE_ROOT}/tier1/tokenreader.cpp"
    "${SE_ROOT}/tier1/uniqueid.cpp"
    "${SE_ROOT}/tier1/utlbinaryblock.cpp"
    "${SE_ROOT}/tier1/utlbuffer.cpp"
    "${SE_ROOT}/tier1/utlbufferutil.cpp"
    "${SE_ROOT}/tier1/utlstring.cpp"
    "${SE_ROOT}/tier1/utlsymbol.cpp"
    "${SE_ROOT}/tier1/processor_detect_linux.cpp"
    "${SE_ROOT}/tier1/qsort_s.cpp"
)
set_source_files_properties("${SE_ROOT}/utils/lzma/C/LzmaDec.c"
    PROPERTIES LANGUAGE CXX)

add_library(se_tier1 STATIC ${SE_TIER1_SOURCES})
target_include_directories(se_tier1 PRIVATE ${SE_INCLUDES})
target_compile_definitions(se_tier1 PRIVATE TIER1_STATIC_LIB=1 KeyValuesSystem=SE_KeyValuesSystem ${SE_ANDROID_DEFINES})
target_compile_options(se_tier1 PRIVATE ${SE_COMPILE_OPTIONS} -fvisibility=hidden)
set_target_properties(se_tier1 PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS ON
    CXX_VISIBILITY_PRESET hidden
    C_VISIBILITY_PRESET hidden
)

# ---------------------------------------------------------------------------
# original vstdlib sources + old-ABI adapters
# ---------------------------------------------------------------------------
set(VSTDLIB_SOURCES
    "${SE_ROOT}/vstdlib/coroutine.cpp"
    "${SE_ROOT}/vstdlib/cvar.cpp"
    "${SE_ROOT}/vstdlib/jobthread.cpp"
    "${SE_ROOT}/vstdlib/KeyValuesSystem.cpp"
    "${SE_ROOT}/vstdlib/random.cpp"
    "${SE_ROOT}/vstdlib/vcover.cpp"
    "${SE_ROOT}/public/tier0/memoverride.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/vstdlib_compat.cpp"
)

# Keep the modern source-engine KeyValuesSystem internal; vstdlib_compat.cpp
# exports the old 7-method KeyValuesSystem() the NCL vgui2 build calls.
set_source_files_properties("${SE_ROOT}/vstdlib/KeyValuesSystem.cpp"
    PROPERTIES COMPILE_DEFINITIONS "KeyValuesSystem=SE_KeyValuesSystem")

add_library(vstdlib SHARED ${VSTDLIB_SOURCES})
target_include_directories(vstdlib PRIVATE ${SE_INCLUDES})
target_compile_definitions(vstdlib PRIVATE VSTDLIB_DLL_EXPORT=1 ${SE_ANDROID_DEFINES})
target_compile_options(vstdlib PRIVATE ${SE_COMPILE_OPTIONS})
# vstdlib itself keeps default visibility so the static libc++/libc++abi
# symbols (operator new/delete, __cxa_*, typeinfo, ...) the NCL libraries
# import are visible to the version script below; the script exports only the
# old-ABI accessors, random streams and that static C++ runtime ABI.
set_target_properties(vstdlib PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS ON
)

target_link_options(vstdlib PRIVATE
    -static-libstdc++
    "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/vstdlib.map"
    # Force the static libc++abi / builtins members that define the
    # exception/RTTI and emulated-TLS helpers the NCL libraries import from
    # libvstdlib.so (nothing in vstdlib itself references them otherwise).
    -Wl,-u,__dynamic_cast
    -Wl,-u,__emutls_get_address
)
# The version script already exports the intended libc++ runtime symbols;
# --exclude-libs keeps the private tier1 archive out of .dynsym completely.
target_link_options(vstdlib PRIVATE -Wl,--exclude-libs,libse_tier1.a)
target_link_libraries(vstdlib PRIVATE tier0 se_tier1 dl m log android)

set_target_properties(vstdlib PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "vstdlib"
)
