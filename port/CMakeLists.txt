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

# Checked-out nillerusr/source-engine tree: original public tier0/tier1/vstdlib
# sources (tier0 and vstdlib are compiled by port/shims; tier1 is a private
# static archive inside libvstdlib.so). Override with -DSOURCE_ENGINE_ROOT=...
set(SOURCE_ENGINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../upstream/source-engine"
    CACHE PATH "nillerusr/source-engine checkout (tier0, tier1, vstdlib, public, common, utils/lzma)")

# ---------------------------------------------------------------------------
# tier0 / vstdlib (original source-engine sources + GoldSrc/NCL ABI adapters)
#
# libtier0.so is built from the public nillerusr/source-engine tier0 tree;
# libvstdlib.so from its vstdlib tree + private tier1, with thin adapters in
# port/shims/* restoring the old 12-slot ICommandLine and 7-slot
# IKeyValuesSystem vtables the NCL/NextClient libraries were compiled against.
# See docs/OTHER_MODULES.md.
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
# ---------------------------------------------------------------------------
# Full Valve GameUI 10210 (GoldSrc client UI) for Android
#
# Built from the pinned V3tR1l1oN/GameUI-10210 tree. This is the shipped
# libGameUI.so: complete GameUI + vgui2 controls + career/demo UI, layered over
# the host's vgui2/surface interfaces.
# ---------------------------------------------------------------------------
if(ANDROID)
    add_subdirectory(gameui10210)
endif()

if(ANDROID)
    add_subdirectory(gameui)
endif()
