cmake_minimum_required(VERSION 3.21)

# Full Valve GameUI 10210 (GoldSrc client UI) for Android.
#
# Source: V3tR1l1oN/GameUI-10210 at pinned commit, the complete GameUI + vgui2
# controls + GoldSrc demo/career UI tree used by Counter-Strike 1.6. This builds
# the real libGameUI.so (exports CreateInterface plus the GameUI007 /
# GameConsole003 factories through the stock InterfaceReg chain) and replaces
# the partial NextClient GameUI in the shipped APKs.
#
# Android/LP64 fixes are whole-file overlays applied to a staged copy in the
# build directory so the upstream checkout stays pristine (same convention as
# port/gameui and overlay/). The offline Steam stand-in and SDL key-name
# fallbacks are compiled in directly; libGameUI.so has no DT_NEEDED on
# libsteam_api.so or libSDL2.so.

set(GAMEUI10210_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../upstream/GameUI-10210"
    CACHE PATH "V3tR1l1oN/GameUI-10210 checkout")

if(NOT EXISTS "${GAMEUI10210_ROOT}/GameUI/GameUI_Interface.cpp")
    message(FATAL_ERROR "GameUI-10210 build: missing source tree ${GAMEUI10210_ROOT}")
endif()

# Stage the checkout and apply the Android/LP64 overlay files on top.
set(GAMEUI10210_STAGE "${CMAKE_CURRENT_BINARY_DIR}/gameui10210-src")
if(NOT EXISTS "${GAMEUI10210_STAGE}/.overlay_applied")
    file(REMOVE_RECURSE "${GAMEUI10210_STAGE}")
    file(COPY "${GAMEUI10210_ROOT}/" DESTINATION "${GAMEUI10210_STAGE}")
endif()
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/overlays/" DESTINATION "${GAMEUI10210_STAGE}")
file(TOUCH "${GAMEUI10210_STAGE}/.overlay_applied")
set(GAMEUI10210_SRC "${GAMEUI10210_STAGE}")

# Exact 129-file compile set from projects/vs2026/GameUI.vcxproj (paths
# rebased from the project directory to the tree root).
set(GAMEUI10210_SOURCES
    "${GAMEUI10210_SRC}/GameUI/BackgroundMenuButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/BasePanel.cpp"
    "${GAMEUI10210_SRC}/GameUI/BitmapButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/BitmapImagePanel.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerBaseFrame.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerBotFrame.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerBox.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerDefinitions.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerGame.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerGameTasks.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerMapFrame.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerProfile.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerProfileButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/CareerProfileFrame.cpp"
    "${GAMEUI10210_SRC}/GameUI/ChangeGameDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/CDKeyEntryDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/CommandCheckButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/ContentControlDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/CreateMultiplayerGameBotPage.cpp"
    "${GAMEUI10210_SRC}/GameUI/CreateMultiplayerGameDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/CreateMultiplayerGameGameplayPage.cpp"
    "${GAMEUI10210_SRC}/GameUI/CreateMultiplayerGameServerPage.cpp"
    "${GAMEUI10210_SRC}/GameUI/CvarLatch.cpp"
    "${GAMEUI10210_SRC}/GameUI/CvarNegateCheckButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/CvarSlider.cpp"
    "${GAMEUI10210_SRC}/GameUI/CvarTextEntry.cpp"
    "${GAMEUI10210_SRC}/GameUI/CvarToggleCheckButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/DemoEditDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/DemoEventsDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/DemoPlayerDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/DemoPlayerFileDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/DottedLabel.cpp"
    "${GAMEUI10210_SRC}/GameUI/GameConsole.cpp"
    "${GAMEUI10210_SRC}/GameUI/GameConsoleDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/GameUI_Interface.cpp"
    "${GAMEUI10210_SRC}/GameUI/HelpDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/ImageButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/KeyToggleCheckButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/LabeledCommandComboBox.cpp"
    "${GAMEUI10210_SRC}/GameUI/labelslidercombo.cpp"
    "${GAMEUI10210_SRC}/GameUI/LoadGameDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/LoadingDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/LogoFile.cpp"
    "${GAMEUI10210_SRC}/GameUI/ModInfo.cpp"
    "${GAMEUI10210_SRC}/GameUI/MultiplayerAdvancedDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/MusicManager.cpp"
    "${GAMEUI10210_SRC}/GameUI/NewGameDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/OptionsDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/OptionsSubAdvanced.cpp"
    "${GAMEUI10210_SRC}/GameUI/OptionsSubAudio.cpp"
    "${GAMEUI10210_SRC}/GameUI/OptionsSubKeyboard.cpp"
    "${GAMEUI10210_SRC}/GameUI/OptionsSubMouse.cpp"
    "${GAMEUI10210_SRC}/GameUI/OptionsSubMultiplayer.cpp"
    "${GAMEUI10210_SRC}/GameUI/OptionsSubVideo.cpp"
    "${GAMEUI10210_SRC}/GameUI/OptionsSubVoice.cpp"
    "${GAMEUI10210_SRC}/GameUI/PanelListPanel.cpp"
    "${GAMEUI10210_SRC}/GameUI/PlayerListDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/RefreshSteamLogin.cpp"
    "${GAMEUI10210_SRC}/GameUI/RunGameEngine.cpp"
    "${GAMEUI10210_SRC}/GameUI/SaveGameDialog.cpp"
    "${GAMEUI10210_SRC}/GameUI/ScriptObject.cpp"
    "${GAMEUI10210_SRC}/GameUI/Sys_Utils.cpp"
    "${GAMEUI10210_SRC}/GameUI/Taskbar.cpp"
    "${GAMEUI10210_SRC}/GameUI/TaskButton.cpp"
    "${GAMEUI10210_SRC}/GameUI/TextEntryBox.cpp"
    "${GAMEUI10210_SRC}/GameUI/vcontrolslistpanel.cpp"
    "${GAMEUI10210_SRC}/GameUI/VGuiSystemModuleLoader.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/AnimatingImagePanel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/BitmapImagePanel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/BuildGroup.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/BuildModeDialog.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Button.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/CheckButton.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/ComboBox.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/controls.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Divider.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/EditablePanel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/FocusNavGroup.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Frame.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/HTML.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Image.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/ImageList.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/ImagePanel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Label.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/ListPanel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Menu.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/MenuButton.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/MenuItem.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/MessageBox.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Panel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/PanelHorizListPanel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/PanelListPanel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/ProgressBar.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/PropertyDialog.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/PropertyPage.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/PropertySheet.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/QueryBox.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/RadioButton.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/RichText.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/ScrollBar.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/ScrollBarSlider.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/SectionedListPanel.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Slider.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/TestScriptController.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/TextEntry.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/TextImage.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/ToggleButton.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/Tooltip.cpp"
    "${GAMEUI10210_SRC}/vgui2/controls/URLLabel.cpp"
    "${GAMEUI10210_SRC}/engine/interface.cpp"
    "${GAMEUI10210_SRC}/public/checksum_md5.cpp"
    "${GAMEUI10210_SRC}/engine/utlbuffer.cpp"
    "${GAMEUI10210_SRC}/engine/utlsymbol.cpp"
    "${GAMEUI10210_SRC}/engine/BaseSystemModule.cpp"
    "${GAMEUI10210_SRC}/common/ObjectList.cpp"
    "${GAMEUI10210_SRC}/cstrike/common/parsemsg.cpp"
    "${GAMEUI10210_SRC}/cstrike/common/Random.cpp"
    "${GAMEUI10210_SRC}/cstrike/game_shared/shared_util.cpp"
    "${GAMEUI10210_SRC}/cstrike/game_shared/bot/bot_profile.cpp"
    "${GAMEUI10210_SRC}/cstrike/dlls/weapontype.cpp"
    "${GAMEUI10210_SRC}/HLTV/DemoPlayer/private/HLTV/common/DirectorCmd.cpp"
    "${GAMEUI10210_SRC}/HLTV/common/byteorder.cpp"
    "${GAMEUI10210_SRC}/HLTV/DemoPlayer/private/HLTV/common/BitBuffer.cpp"
    "${GAMEUI10210_SRC}/HLTV/DemoPlayer/private/HLTV/common/common.cpp"
    "${GAMEUI10210_SRC}/public/characterset.cpp"
    "${GAMEUI10210_SRC}/vgui2/src/public/filesystem_helpers.cpp"
    "${GAMEUI10210_SRC}/engine/KeyValues.cpp"
    "${GAMEUI10210_SRC}/engine/MemPool.cpp"
    "${GAMEUI10210_SRC}/engine/controls.cpp"
    # Offline Steam interface accessors + SDL key-name helpers (hidden symbols)
    "${CMAKE_CURRENT_SOURCE_DIR}/android/steam_stub.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/android/sdl_key_compat.cpp"
)

add_library(gameui10210 SHARED ${GAMEUI10210_SOURCES})

# Linux/Android filesystems are case-sensitive: some upstream sources include
# "IGameUIFuncs.h" while the tree ships engine/igameuifuncs.h. Stage exact-name
# copies of headers whose casing differs so both Windows and Linux resolve them.
set(GAMEUI10210_CASE_COMPAT "${CMAKE_CURRENT_BINARY_DIR}/case_compat")
file(MAKE_DIRECTORY "${GAMEUI10210_CASE_COMPAT}")
configure_file("${GAMEUI10210_SRC}/engine/igameuifuncs.h"
    "${GAMEUI10210_CASE_COMPAT}/IGameUIFuncs.h" COPYONLY)

target_include_directories(gameui10210 PRIVATE
    "${GAMEUI10210_CASE_COMPAT}"
    "${CMAKE_CURRENT_SOURCE_DIR}/android_compat"
    "${GAMEUI10210_SRC}/GameUI"
    "${GAMEUI10210_SRC}/cstrike/common"
    "${GAMEUI10210_SRC}/cstrike/public"
    "${GAMEUI10210_SRC}/vgui2/controls"
    "${GAMEUI10210_SRC}/cl_dll"
    "${GAMEUI10210_SRC}/engine"
    "${GAMEUI10210_SRC}/vgui2/src/public"
    "${GAMEUI10210_SRC}/common"
    "${GAMEUI10210_SRC}/public"
    "${GAMEUI10210_SRC}/pm_shared"
    "${GAMEUI10210_SRC}/game_shared"
    "${GAMEUI10210_SRC}/external"
    "${GAMEUI10210_SRC}/external/SDL2"
    "${GAMEUI10210_SRC}"
    # project-specific include additions from the vcxproj
    "${GAMEUI10210_SRC}/HLTV/DemoPlayer/private/HLTV/common"
    "${GAMEUI10210_SRC}/cstrike/game_shared"
    "${GAMEUI10210_SRC}/cstrike/game_shared/bot"
    "${GAMEUI10210_SRC}/HLTV/DemoPlayer/private"
)

# The upstream tree targets 32-bit Windows MSVC. compat.h supplies the C
# runtime aliases (stricmp/_snprintf/_wtoi...) the shared headers call, and the
# overlays remove x86-sized wchar_t static_asserts. -w matches the existing
# GameUI target: old Valve code carries warnings at this ABI.
target_compile_definitions(gameui10210 PRIVATE
    GNUC
    POSIX
    LINUX
    NO_MALLOC_OVERRIDE
    GAMEUI_DLL
)
target_compile_features(gameui10210 PRIVATE cxx_std_17)
set_target_properties(gameui10210 PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    OUTPUT_NAME "GameUI"
    PREFIX "lib"
)
target_compile_options(gameui10210 PRIVATE
    -w
    -fms-extensions
    -include "${CMAKE_CURRENT_SOURCE_DIR}/android_compat/compat.h"
)

# Plat_FloatTime comes from the port's original-source libtier0.so. No
# libvgui2 / libvstdlib / libSDL2 / libsteam_api needed at link time: the
# vgui2 interface backends resolve through the host's CreateInterface factory
# list, the SDL key helpers dlsym libSDL2 lazily, and the Steam accessors are
# internal stubs. libc++_shared is the NDK default C++ runtime, matching every
# other library in the APK.
target_link_libraries(gameui10210 PRIVATE tier0 dl log m)
