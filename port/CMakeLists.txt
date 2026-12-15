cmake_minimum_required(VERSION 3.21)
project(freshstrike_port CXX)

# Builds the pieces that live in THIS repo (not the upstream trees).
# Engine-side code (port/engine/*.c) is compiled inside the xash3d-fwgs subtree.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Checked-out engine tree, needed for the stock engine/vgui_api.h that the host
# ABI is defined by. Override with -DXASH_ENGINE_ROOT=... when the engine lives
# somewhere else (CI clones it into a scratch dir).
set(XASH_ENGINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../upstream/xash3d-fwgs"
    CACHE PATH "xash3d-fwgs checkout (must contain engine/vgui_api.h)")

# ---------------------------------------------------------------------------
# GameUI host
# ---------------------------------------------------------------------------
add_library(vgui2_support SHARED
    vgui2_support/src/vgui2_startup.cpp
    vgui2_support/src/vgui2_glue.cpp
    vgui2_support/src/vgui2_input.cpp
    vgui2_support/src/vgui2_log.cpp
)

target_include_directories(vgui2_support PRIVATE
    engine
    vgui2_support/src
    # stock engine/vgui_api.h (legacy_vguiapi_t) - the ABI InitAPI() must speak
    ${XASH_ENGINE_ROOT}/engine
)

target_compile_options(vgui2_support PRIVATE -fno-exceptions -fno-rtti -fvisibility=hidden -Wall)
target_link_libraries(vgui2_support PRIVATE dl log)

# The reference host exports only InitAPI (everything else is hidden).
set_target_properties(vgui2_support PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

set_target_properties(vgui2_support PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "vgui2_support"
)

# ---------------------------------------------------------------------------
# tier0 / vstdlib shims
#
# These are NOT public code: the reference build has
#   android_stubs/tier0/tier0_android.cpp
#   android_stubs/vstdlib/vstdlib_android.cpp
# inside the ncl-hl1-source-sdk fork. Put your implementation in
# port/shims/tier0/ and port/shims/vstdlib/ and they are picked up here.
# See docs/OTHER_MODULES.md for the required exports and the DWARF command
# that gives you exact prototypes.
# ---------------------------------------------------------------------------
foreach(shim tier0 vstdlib)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/shims/${shim}/CMakeLists.txt")
        add_subdirectory(shims/${shim})
    else()
        message(STATUS "shims/${shim}: not present yet (see docs/OTHER_MODULES.md)")
    endif()
endforeach()

# ---------------------------------------------------------------------------
# NextClient GameUI + vgui2 (Android)
#
# Built from the public NextClient gameui tree and ncl-hl1-source-sdk. Source
# roots are cache variables so CI can clone them into a scratch directory and
# local builds can use upstream/ directly.
# ---------------------------------------------------------------------------
if(ANDROID)
    add_subdirectory(gameui)
endif()
