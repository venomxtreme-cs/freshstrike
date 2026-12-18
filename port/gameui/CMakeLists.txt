cmake_minimum_required(VERSION 3.21)

# NextClient GameUI + vgui2 Android build.
#
# Everything here is built from public upstream sources:
#   1. ncl-hl1-source-sdk: vgui2/src, vgui2/vgui_controls, tier1, tier2
#   2. NextClient: nextclient/gameui + the public packages it links
#   3. two small third-party headers/libraries (taocpp-json, concurrencpp)
#
# The tiny shims under android_compat/ exist only for Windows-only pieces the
# public SDK still references on non-Windows builds (GL texture-env call, SDL
# clipboard probes, x86 cpuid). The private engine surface / engine_mini pieces
# live under android/ and are filled in as the port progresses. The offline
# Steam stand-in for the few remaining NextClient ServerBrowser calls is
# compiled directly into libGameUI.so; there is no libsteam_api.so.

set(NEXTCLIENT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../upstream/NextClient"
    CACHE PATH "CS-NextClient/NextClient checkout")
set(NCL_SDK_SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../upstream/ncl-hl1-source-sdk"
    CACHE PATH "CS-NextClient/ncl-hl1-source-sdk checkout (pristine)")
set(TAOCPP_JSON_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../upstream/taocpp-json"
    CACHE PATH "taocpp/json checkout (include/tao/json)")
set(TAOCPP_PEGTL_ROOT "${TAOCPP_JSON_ROOT}/external/PEGTL"
    CACHE PATH "taocpp/PEGTL 3.x checkout (include/tao/pegtl)")
set(CONCURRENCPP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../upstream/concurrencpp"
    CACHE PATH "David-Haim/concurrencpp checkout (include/concurrencpp)")

foreach(required_dir
        "${NEXTCLIENT_ROOT}/nextclient/gameui"
        "${NCL_SDK_SOURCE_ROOT}/vgui2/src"
        "${TAOCPP_JSON_ROOT}/include"
        "${TAOCPP_PEGTL_ROOT}/include"
        "${CONCURRENCPP_ROOT}/include")
    if(NOT EXISTS "${required_dir}")
        message(FATAL_ERROR "GameUI build: missing source tree ${required_dir}")
    endif()
endforeach()

# Android/LP64 header fixes for the public source SDK are applied to a staged
# copy in the build directory so the upstream checkout stays pristine. The
# overlay files are whole files (same convention as overlay/ for the engine).
set(NCL_SDK_STAGE "${CMAKE_CURRENT_BINARY_DIR}/ncl-sdk")
if(NOT EXISTS "${NCL_SDK_STAGE}/.overlay_applied")
    file(REMOVE_RECURSE "${NCL_SDK_STAGE}")
    file(COPY "${NCL_SDK_SOURCE_ROOT}/" DESTINATION "${NCL_SDK_STAGE}")
endif()
# The upstream lib/ directory only holds prebuilt 32-bit x86 Linux libraries
# (libtier0.so, libvstdlib.so, libsteam_api.so, libcef.lib). Android uses the
# port/shims tier0/vstdlib targets and compiles the offline Steam stub directly
# into libGameUI.so instead; keeping the staged copy around makes recursive
# *.so collection pick wrong-architecture files and shadow the real builds.
file(REMOVE_RECURSE "${NCL_SDK_STAGE}/lib")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/sdk_overlay/" DESTINATION "${NCL_SDK_STAGE}")
file(TOUCH "${NCL_SDK_STAGE}/.overlay_applied")
set(NCL_SDK_ROOT "${NCL_SDK_STAGE}")

# Same overlay convention for the (Win32/x86-oriented) NextClient tree: stage
# the pieces needed by GameUI in the build directory and apply whole-file
# Android/LP64 fixes from nextclient_overlay/ without touching the checkout.
set(NEXTCLIENT_STAGE "${CMAKE_CURRENT_BINARY_DIR}/ncl-nextclient")
if(NOT EXISTS "${NEXTCLIENT_STAGE}/.overlay_applied")
    file(REMOVE_RECURSE "${NEXTCLIENT_STAGE}")
    foreach(_ncl_sub
            nextclient/gameui
            nextclient/packages
            nextclient/goldsrc_abi
            nextclient/client_mini
            nextclient/engine_mini
            nextclient/launcher/include
            dep/nitro_utils
            dep/stb)
        file(MAKE_DIRECTORY "${NEXTCLIENT_STAGE}/${_ncl_sub}")
        file(COPY "${NEXTCLIENT_ROOT}/${_ncl_sub}/" DESTINATION "${NEXTCLIENT_STAGE}/${_ncl_sub}")
    endforeach()
endif()
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/nextclient_overlay/" DESTINATION "${NEXTCLIENT_STAGE}")
file(TOUCH "${NEXTCLIENT_STAGE}/.overlay_applied")
set(NEXTCLIENT_STAGED_ROOT "${NEXTCLIENT_STAGE}")

# ---------------------------------------------------------------------------
# Source SDK common defines / include paths (mirror of the SDK root CMakeLists)
# ---------------------------------------------------------------------------
set(SDK_INCLUDE_PATHS
    "${CMAKE_CURRENT_SOURCE_DIR}/android_compat"
    "${NEXTCLIENT_STAGED_ROOT}/nextclient/goldsrc_abi/include"
    "${NCL_SDK_ROOT}/HLTV"
    "${NCL_SDK_ROOT}/public"
    "${NCL_SDK_ROOT}/public/tier0"
    "${NCL_SDK_ROOT}/public/tier1"
    "${NCL_SDK_ROOT}/public/cl_dll"
    "${NCL_SDK_ROOT}/public/HLTV"
    "${NCL_SDK_ROOT}/public/html"
    "${NCL_SDK_ROOT}/cef"
    "${NCL_SDK_ROOT}/cef/include"
)

set(SDK_DEFINES
    GNUC
    POSIX
    LINUX
    _LINUX
    NO_MALLOC_OVERRIDE
    MATHLIB_HEADER_ONLY
    "_DLL_EXT=\".so\""
    "SOURCE_SDK_GFX_PATH=\"gfx/vgui2\""
    NO_HLSDK_ARCHTYPES
    VALVE_LITTLE_ENDIAN=1
    USE_OPTICK=0
)

# The SDK only detects x86_64 for its pointer-sized integer type.
if(CMAKE_ANDROID_ARCH_ABI MATCHES "^(arm64-v8a|x86_64)$")
    list(APPEND SDK_DEFINES X64BITS)
endif()

# ---------------------------------------------------------------------------
# tier1 (static)
# ---------------------------------------------------------------------------
set(TIER1_SOURCES
    "${NCL_SDK_ROOT}/tier1/bitbuf.cpp"
    "${NCL_SDK_ROOT}/tier1/newbitbuf.cpp"
    "${NCL_SDK_ROOT}/tier1/byteswap.cpp"
    "${NCL_SDK_ROOT}/tier1/characterset.cpp"
    "${NCL_SDK_ROOT}/tier1/checksum_crc.cpp"
    "${NCL_SDK_ROOT}/tier1/checksum_md5.cpp"
    "${NCL_SDK_ROOT}/tier1/checksum_sha1.cpp"
    "${NCL_SDK_ROOT}/tier1/datamanager.cpp"
    "${NCL_SDK_ROOT}/tier1/diff.cpp"
    "${NCL_SDK_ROOT}/tier1/generichash.cpp"
    "${NCL_SDK_ROOT}/tier1/interface.cpp"
    "${NCL_SDK_ROOT}/tier1/KeyValues.cpp"
    "${NCL_SDK_ROOT}/tier1/kvpacker.cpp"
    "${NCL_SDK_ROOT}/tier1/mempool.cpp"
    "${NCL_SDK_ROOT}/tier1/memstack.cpp"
    "${NCL_SDK_ROOT}/tier1/NetAdr.cpp"
    "${NCL_SDK_ROOT}/tier1/splitstring.cpp"
    "${NCL_SDK_ROOT}/tier1/rangecheckedvar.cpp"
    "${NCL_SDK_ROOT}/tier1/reliabletimer.cpp"
    "${NCL_SDK_ROOT}/tier1/stringpool.cpp"
    "${NCL_SDK_ROOT}/tier1/strtools.cpp"
    "${NCL_SDK_ROOT}/tier1/strtools_unicode.cpp"
    "${NCL_SDK_ROOT}/tier1/tier1.cpp"
    "${NCL_SDK_ROOT}/tier1/tokenreader.cpp"
    "${NCL_SDK_ROOT}/tier1/sparsematrix.cpp"
    "${NCL_SDK_ROOT}/tier1/uniqueid.cpp"
    "${NCL_SDK_ROOT}/tier1/utlbuffer.cpp"
    "${NCL_SDK_ROOT}/tier1/utlbufferutil.cpp"
    "${NCL_SDK_ROOT}/tier1/utlstring.cpp"
    "${NCL_SDK_ROOT}/tier1/utlsymbol.cpp"
    "${NCL_SDK_ROOT}/tier1/utlbinaryblock.cpp"
    "${NCL_SDK_ROOT}/tier1/pathmatch.cpp"
    "${NCL_SDK_ROOT}/tier1/qsort_s.cpp"
    # x86 cpuid source replaced for ARM
    "${CMAKE_CURRENT_SOURCE_DIR}/android/tier1_processor_detect_android.cpp"
)

add_library(ncl_tier1 STATIC ${TIER1_SOURCES})
target_include_directories(ncl_tier1 PUBLIC ${SDK_INCLUDE_PATHS})
target_compile_definitions(ncl_tier1 PUBLIC ${SDK_DEFINES} TIER1_STATIC_LIB WIN32_LEAN_AND_MEAN)
target_compile_options(ncl_tier1 PRIVATE -w -fms-extensions)
target_link_libraries(ncl_tier1 PUBLIC tier0 vstdlib)

# ---------------------------------------------------------------------------
# tier2 (static)
# ---------------------------------------------------------------------------
add_library(ncl_tier2 STATIC
    "${NCL_SDK_ROOT}/tier2/KeyValuesCompat.cpp"
    "${NCL_SDK_ROOT}/tier2/tier2.cpp"
)
target_include_directories(ncl_tier2 PUBLIC ${SDK_INCLUDE_PATHS})
target_compile_definitions(ncl_tier2 PUBLIC ${SDK_DEFINES})
target_compile_options(ncl_tier2 PRIVATE -w -fms-extensions)
target_link_libraries(ncl_tier2 PUBLIC ncl_tier1 tier0 vstdlib)

# ---------------------------------------------------------------------------
# HLTV/demo helpers exported by the SDK (hl1_source_sdk_export)
# ---------------------------------------------------------------------------
add_library(ncl_sdk_export STATIC
    "${NCL_SDK_ROOT}/HLTV/common/mem.cpp"
    "${NCL_SDK_ROOT}/HLTV/common/BitBuffer.cpp"
    "${NCL_SDK_ROOT}/HLTV/common/byteorder.cpp"
    "${NCL_SDK_ROOT}/HLTV/common/DirectorCmd.cpp"
    "${NCL_SDK_ROOT}/HLTV/common/common.cpp"
)
target_include_directories(ncl_sdk_export PUBLIC ${SDK_INCLUDE_PATHS})
target_compile_definitions(ncl_sdk_export PUBLIC ${SDK_DEFINES})
target_compile_options(ncl_sdk_export PRIVATE -w -fms-extensions)
target_link_libraries(ncl_sdk_export PUBLIC ncl_tier1 ncl_tier2 tier0 vstdlib)

# ---------------------------------------------------------------------------
# vgui2 (shared, libvgui2.so)
# ---------------------------------------------------------------------------
add_library(vgui2 SHARED
    "${NCL_SDK_ROOT}/vgui2/src/Bitmap.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/InputWin32.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/key_values_export.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/lang_code.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/LocalizedStringTable.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/SurfaceNext.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/Scheme.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/System.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/vgui.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/vgui_border.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/vgui_internal.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/vgui_key_translation.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/VPanel.cpp"
    "${NCL_SDK_ROOT}/vgui2/src/VPanelWrapper.cpp"
    "${NCL_SDK_ROOT}/public/UnicodeFileHelpers.cpp"
    "${NCL_SDK_ROOT}/public/filesystem_helpers.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/android_compat/SDL_clipboard.h"
)
target_include_directories(vgui2
    PRIVATE
        ${SDK_INCLUDE_PATHS}
        "${NCL_SDK_ROOT}/vgui2/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/android_compat"
)
target_compile_definitions(vgui2 PRIVATE ${SDK_DEFINES} NOMINMAX)
target_compile_options(vgui2 PRIVATE -w -fms-extensions)
target_link_libraries(vgui2 PRIVATE ncl_tier1 ncl_tier2 tier0 vstdlib log dl m)
set_target_properties(vgui2 PROPERTIES
    OUTPUT_NAME "vgui2"
    PREFIX "lib"
)

# ---------------------------------------------------------------------------
# Third-party headers/libraries used by NextClient packages + GameUI
# ---------------------------------------------------------------------------
add_library(taocpp_json INTERFACE)
target_include_directories(taocpp_json INTERFACE
    "${TAOCPP_JSON_ROOT}/include"
    "${TAOCPP_PEGTL_ROOT}/include")

set(CONCURRENCPP_SOURCES
    "${CONCURRENCPP_ROOT}/source/task.cpp"
    "${CONCURRENCPP_ROOT}/source/executors/executor.cpp"
    "${CONCURRENCPP_ROOT}/source/executors/manual_executor.cpp"
    "${CONCURRENCPP_ROOT}/source/executors/thread_executor.cpp"
    "${CONCURRENCPP_ROOT}/source/executors/thread_pool_executor.cpp"
    "${CONCURRENCPP_ROOT}/source/executors/worker_thread_executor.cpp"
    "${CONCURRENCPP_ROOT}/source/results/impl/consumer_context.cpp"
    "${CONCURRENCPP_ROOT}/source/results/impl/result_state.cpp"
    "${CONCURRENCPP_ROOT}/source/results/impl/shared_result_state.cpp"
    "${CONCURRENCPP_ROOT}/source/runtime/runtime.cpp"
    "${CONCURRENCPP_ROOT}/source/threads/async_lock.cpp"
    "${CONCURRENCPP_ROOT}/source/threads/async_condition_variable.cpp"
    "${CONCURRENCPP_ROOT}/source/threads/thread.cpp"
    "${CONCURRENCPP_ROOT}/source/timers/timer.cpp"
    "${CONCURRENCPP_ROOT}/source/timers/timer_queue.cpp"
)
add_library(concurrencpp STATIC ${CONCURRENCPP_SOURCES})
target_include_directories(concurrencpp PUBLIC "${CONCURRENCPP_ROOT}/include")
target_compile_features(concurrencpp PUBLIC cxx_std_20)
target_compile_definitions(concurrencpp PRIVATE CRCPP_NO_WIN32)
set_target_properties(concurrencpp PROPERTIES CXX_EXTENSIONS NO)

# ---------------------------------------------------------------------------
# NextClient public packages linked by GameUI
# ---------------------------------------------------------------------------
set(NCL_NEXTCLIENT_DIR "${NEXTCLIENT_STAGED_ROOT}/nextclient")

add_library(ncl_utils STATIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_utils/src/backend_config_parser.cpp"
)
target_include_directories(ncl_utils PUBLIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_utils/include")
target_compile_features(ncl_utils PUBLIC cxx_std_23)
target_link_libraries(ncl_utils PUBLIC taocpp_json)

add_library(ncl_material STATIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_material/src/MaterialDoc.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_material/src/material_parse.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_material/src/MaterialResolve.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_material/src/ProgramManifest.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_material/src/MaterialPreset.cpp"
)
target_include_directories(ncl_material PUBLIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_material/include")
target_compile_features(ncl_material PUBLIC cxx_std_23)
target_link_libraries(ncl_material PUBLIC ncl_utils taocpp_json)

# ncl_image + stb_image implementation, zlib from the Android platform
add_library(ncl_image STATIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_image/src/Decode.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_image/src/Encode.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/stb/src/impl.cpp"
)
target_include_directories(ncl_image PUBLIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_image/include"
    "${NEXTCLIENT_STAGED_ROOT}/dep/stb/include")
target_compile_features(ncl_image PUBLIC cxx_std_23)
target_link_libraries(ncl_image PUBLIC ncl_utils z)

add_library(ncl_math STATIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_math/src/quaternion.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_math/src/matrix.cpp"
)
target_include_directories(ncl_math PUBLIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_math/include")
target_compile_features(ncl_math PUBLIC cxx_std_20)
target_compile_options(ncl_math PRIVATE -fno-fast-math -ffp-contract=off)

add_library(goldsrc_abi INTERFACE)
target_include_directories(goldsrc_abi INTERFACE
    "${NCL_NEXTCLIENT_DIR}/goldsrc_abi/include")
target_compile_features(goldsrc_abi INTERFACE cxx_std_23)

add_library(ncl_studio STATIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_studio/src/bone_animation.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_studio/src/studio_mesh_builder.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_studio/src/StudioMetadata.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_studio/src/StudioReferencePose.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_studio/src/StudioWearBake.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_studio/src/StudioTextures.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_studio/src/studio_validate.cpp"
)
target_include_directories(ncl_studio PUBLIC
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_studio/include")
target_compile_features(ncl_studio PUBLIC cxx_std_23)
target_compile_options(ncl_studio PRIVATE -fno-fast-math -ffp-contract=off)
target_link_libraries(ncl_studio PUBLIC goldsrc_abi ncl_math ncl_utils)

add_library(data_encoding STATIC
    "${NCL_NEXTCLIENT_DIR}/packages/data_encoding/src/aes.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/data_encoding/src/base64.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/data_encoding/src/md5.cpp"
    "${NCL_NEXTCLIENT_DIR}/packages/data_encoding/src/sha256.cpp"
)
target_include_directories(data_encoding PUBLIC
    "${NCL_NEXTCLIENT_DIR}/packages/data_encoding/include")
target_compile_features(data_encoding PUBLIC cxx_std_23)

add_library(view STATIC
    "${NCL_NEXTCLIENT_DIR}/packages/gameplay/view/src/view_bob.cpp"
)
target_include_directories(view PUBLIC
    "${NCL_NEXTCLIENT_DIR}/packages/gameplay/view/include")
target_compile_features(view PUBLIC cxx_std_23)
target_link_libraries(view PUBLIC ncl_math)

add_library(crosshair INTERFACE)
target_include_directories(crosshair INTERFACE
    "${NCL_NEXTCLIENT_DIR}/packages/gameplay/crosshair/include")

add_library(cvars INTERFACE)
target_include_directories(cvars INTERFACE
    "${NCL_NEXTCLIENT_DIR}/packages/gameplay/cvars/include")

add_library(settings_code STATIC
    "${NCL_NEXTCLIENT_DIR}/packages/gameplay/settings_code/src/settings_code.cpp"
)
target_include_directories(settings_code PUBLIC
    "${NCL_NEXTCLIENT_DIR}/packages/gameplay/settings_code/include")
target_compile_features(settings_code PUBLIC cxx_std_23)
target_link_libraries(settings_code PUBLIC cvars crosshair data_encoding)

add_library(nitro_utils STATIC
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src/config/FileConfigProvider.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src/high_resolution_counter.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src/MemoryTools.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src/MemoryToolsEx.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src/net_utils.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src/random_utils.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src/string_utils.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src/platform/platform_linux.cpp"
    "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/dep/proc_maps_parser/pmparser.cpp"
)
target_include_directories(nitro_utils
    PUBLIC
        "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/include"
    PRIVATE
        "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/src"
        "${NEXTCLIENT_STAGED_ROOT}/dep/nitro_utils/dep/proc_maps_parser/include"
)
target_compile_features(nitro_utils PUBLIC cxx_std_20)
target_link_libraries(nitro_utils PUBLIC dl)

# Header-only NextClient interfaces used by GameUI
add_library(nextclient_profiling INTERFACE)
target_include_directories(nextclient_profiling INTERFACE
    "${NCL_NEXTCLIENT_DIR}/packages/ncl_perf/include")
target_compile_definitions(nextclient_profiling INTERFACE USE_PROFILER=0)

add_library(client_mini_iface INTERFACE)
target_include_directories(client_mini_iface INTERFACE
    "${NCL_NEXTCLIENT_DIR}/client_mini/include")
target_link_libraries(client_mini_iface INTERFACE cvars goldsrc_abi)

add_library(next_launcher_iface INTERFACE)
target_include_directories(next_launcher_iface INTERFACE
    "${NCL_NEXTCLIENT_DIR}/launcher/include"
    "${NCL_NEXTCLIENT_DIR}/launcher/include/next_launcher")

add_library(engine_mini_iface INTERFACE)
target_include_directories(engine_mini_iface INTERFACE
    "${NCL_NEXTCLIENT_DIR}/engine_mini/include")

# ---------------------------------------------------------------------------
# vgui_controls (static, linked into GameUI)
# ---------------------------------------------------------------------------
file(GLOB VGUI_CONTROLS_SOURCES
    "${NCL_SDK_ROOT}/vgui2/vgui_controls/*.cpp"
)
# Mirrors the commented-out entries in the SDK's vgui_controls CMakeLists:
# unused/Windows-only controls are not part of the library.
list(FILTER VGUI_CONTROLS_SOURCES EXCLUDE REGEX "/(CircularProgressBar|consoledialog|CvarToggleCheckButton|cvartogglecheckbutton|FileOpenStateMachine|HTML|PerforceFileExplorer|PerforceFileList|perforcefilelistframe|RotatingProgressBar|ScalableImagePanel|subrectimage)\\.cpp$")
list(APPEND VGUI_CONTROLS_SOURCES
    "${NCL_SDK_ROOT}/public/vgui_controls/vgui_controls.cpp"
)

add_library(vgui_controls STATIC ${VGUI_CONTROLS_SOURCES})
target_include_directories(vgui_controls
    PUBLIC
        ${SDK_INCLUDE_PATHS}
        "${NCL_SDK_ROOT}/vgui2/src"
)
target_compile_definitions(vgui_controls PUBLIC ${SDK_DEFINES} NOMINMAX)
target_compile_features(vgui_controls PUBLIC cxx_std_23)
target_compile_options(vgui_controls PRIVATE -w -fms-extensions)
target_link_libraries(vgui_controls PUBLIC ncl_tier1 ncl_tier2 vgui2 tier0 vstdlib)

# ---------------------------------------------------------------------------
# GameUI (shared, libGameUI.so)
# ---------------------------------------------------------------------------
file(GLOB GAMEUI_SOURCES
    LIST_DIRECTORIES FALSE
    "${NCL_NEXTCLIENT_DIR}/gameui/src/*.cpp"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/*.cpp"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/Controls/*.cpp"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/CreateMultiPlayerGameDialog/*.cpp"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/ImageLib/*.cpp"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/MaterialEditor/*.cpp"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/OptionsDialog/*.cpp"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/ServerBrowser/*.cpp"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/utils/*.cpp"
)
# Browser/ is the CEF/JS API, Windows-only in the public tree.
# The offline Steam stub is compiled in directly (hidden symbols); no
# libsteam_api.so is built, linked, packaged or preloaded.
list(APPEND GAMEUI_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/android/steam_api_stub.cpp"
)

add_library(gameui SHARED ${GAMEUI_SOURCES})
target_include_directories(gameui PRIVATE
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/Controls"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/CreateMultiPlayerGameDialog"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/GameUi/OptionsDialog"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/config"
    "${NCL_NEXTCLIENT_DIR}/gameui/src/utils"
    "${NCL_NEXTCLIENT_DIR}/gameui/src"
    "${NCL_NEXTCLIENT_DIR}/gameui/include"
    ${SDK_INCLUDE_PATHS}
    "${NCL_SDK_ROOT}/vgui2/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/android_compat"
)
target_compile_definitions(gameui PRIVATE ${SDK_DEFINES} NOMINMAX _HAS_STATIC_RTTI=0)
target_compile_features(gameui PRIVATE cxx_std_23)
target_compile_options(gameui PRIVATE -w -fms-extensions)
target_link_libraries(gameui PRIVATE
    vgui_controls
    vgui2
    ncl_tier1
    ncl_tier2
    ncl_sdk_export
    tier0
    vstdlib
    ncl_utils
    ncl_material
    ncl_image
    ncl_math
    ncl_studio
    data_encoding
    view
    crosshair
    cvars
    settings_code
    nitro_utils
    goldsrc_abi
    client_mini_iface
    next_launcher_iface
    engine_mini_iface
    nextclient_profiling
    taocpp_json
    concurrencpp
    log
    dl
    m
    z
    android
)
set_target_properties(gameui PROPERTIES
    OUTPUT_NAME "GameUI"
    PREFIX "lib"
)

# ---------------------------------------------------------------------------
# vgui2_support (typed VGUI2/GameUI host, libvgui2_support.so)
# ---------------------------------------------------------------------------
add_library(vgui2_support SHARED
    "${CMAKE_CURRENT_SOURCE_DIR}/../vgui2_support/src/host_surface.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../vgui2_support/src/host_font.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../vgui2_support/src/host_interfaces.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../vgui2_support/src/vgui2_glue.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../vgui2_support/src/vgui2_input.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../vgui2_support/src/vgui2_startup.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../vgui2_support/src/vgui2_log.cpp"
)

target_include_directories(vgui2_support PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../vgui2_support/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../engine"
    "${XASH_ENGINE_ROOT}/engine"
    ${SDK_INCLUDE_PATHS}
)

target_compile_definitions(vgui2_support PRIVATE ${SDK_DEFINES} NOMINMAX)

# FreshStrike source commit for runtime diagnostics. GITHUB_SHA is set in
# Actions; local builds fall back to git, and "unknown" keeps source archives
# compiling.
set(FRESHSTRIKE_BUILD_ID "")
if(DEFINED ENV{GITHUB_SHA} AND NOT "$ENV{GITHUB_SHA}" STREQUAL "")
    string(SUBSTRING "$ENV{GITHUB_SHA}" 0 12 FRESHSTRIKE_BUILD_ID)
else()
    execute_process(
        COMMAND git rev-parse --short=12 HEAD
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../.."
        OUTPUT_VARIABLE FRESHSTRIKE_BUILD_ID
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
endif()
if(NOT FRESHSTRIKE_BUILD_ID)
    set(FRESHSTRIKE_BUILD_ID "unknown")
endif()
target_compile_definitions(vgui2_support PRIVATE
    FRESHSTRIKE_BUILD_COMMIT="${FRESHSTRIKE_BUILD_ID}"
)
target_compile_features(vgui2_support PRIVATE cxx_std_23)
target_compile_options(vgui2_support PRIVATE -fexceptions -frtti -fms-extensions -w)
target_link_libraries(vgui2_support PRIVATE dl log m)
# Keep libc++ / static helper symbols out of the host's dynamic export table:
# only the four NK_EXPORT entry points (GetVGUISupportAPI, InitAPI, InitAPIEx,
# Vgui2_NextEngineMiniFactory) should be visible.
target_link_options(vgui2_support PRIVATE -Wl,--exclude-libs,ALL)
set_target_properties(vgui2_support PROPERTIES
    OUTPUT_NAME "vgui2_support"
    PREFIX "lib"
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)
