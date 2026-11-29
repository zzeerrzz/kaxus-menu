# The menu (both UIs, commands, settings): shared by the sandbox and KaxusMenu.dll.
set(KAXUS_MENU_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Sandbox.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/SandboxStubs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/NexusGameStubs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/KaxusFeatures.cpp
    ${PROJECT_SOURCE_DIR}/src/core/frontend/manager/styles/Nexus/Nexus.cpp
    ${PROJECT_SOURCE_DIR}/src/kaxus/NativeShim.cpp
    ${PROJECT_SOURCE_DIR}/GTAVMenuBase/menu.cpp
    ${PROJECT_SOURCE_DIR}/GTAVMenuBase/menucontrols.cpp
    ${PROJECT_SOURCE_DIR}/GTAVMenuBase/menukeyboard.cpp
    ${PROJECT_SOURCE_DIR}/GTAVMenuBase/menusettings.cpp
    ${PROJECT_SOURCE_DIR}/GTAVMenuBase/menuutils.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/submenus/Settings/GUISettings.cpp
    ${PROJECT_SOURCE_DIR}/src/core/commands/ColorCommand.cpp
    ${PROJECT_SOURCE_DIR}/src/core/commands/StringCommand.cpp
    ${PROJECT_SOURCE_DIR}/src/core/commands/Vector3Command.cpp
    ${PROJECT_SOURCE_DIR}/src/core/frontend/Notifications.cpp
    ${PROJECT_SOURCE_DIR}/src/core/localization/Localization.cpp
    ${PROJECT_SOURCE_DIR}/src/core/filemgr/BaseObj.cpp
    ${PROJECT_SOURCE_DIR}/src/core/filemgr/File.cpp
    ${PROJECT_SOURCE_DIR}/src/core/filemgr/FileMgr.cpp
    ${PROJECT_SOURCE_DIR}/src/core/filemgr/Folder.cpp
    ${PROJECT_SOURCE_DIR}/src/core/frontend/manager/Category.cpp
    ${PROJECT_SOURCE_DIR}/src/core/frontend/manager/Submenu.cpp
    ${PROJECT_SOURCE_DIR}/src/core/frontend/manager/styles/Sidebar/Sidebar.cpp
    ${PROJECT_SOURCE_DIR}/src/core/frontend/manager/styles/ThemePersistence.cpp
    ${PROJECT_SOURCE_DIR}/src/core/renderer/TextureManager.cpp
    ${PROJECT_SOURCE_DIR}/src/core/frontend/widgets/Toggle.cpp
    ${PROJECT_SOURCE_DIR}/src/core/commands/BoolCommand.cpp
    ${PROJECT_SOURCE_DIR}/src/core/commands/Command.cpp
    ${PROJECT_SOURCE_DIR}/src/core/commands/ListCommand.cpp
    ${PROJECT_SOURCE_DIR}/src/core/commands/FloatCommand.cpp
    ${PROJECT_SOURCE_DIR}/src/core/commands/IntCommand.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/items/Button.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/items/BoolCommandItem.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/items/Group.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/items/ToggleSlider.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/items/ImGuiItem.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/items/ListCommandItem.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/items/FloatCommandItem.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/items/IntCommandItem.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/MenuFonts.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/fonts/MainFont.cpp
    ${PROJECT_SOURCE_DIR}/src/game/frontend/fonts/IconFont.cpp
)

function(kaxus_menu_target target)
    target_compile_features(${target} PRIVATE cxx_std_23)
    target_compile_definitions(${target} PRIVATE
        NEXUS_SANDBOX _CRT_SECURE_NO_WARNINGS WIN32_LEAN_AND_MEAN NOMINMAX IMGUI_DEFINE_MATH_OPERATORS)
    target_compile_options(${target} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/shim" "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/GTAVMenuBase" "${PROJECT_SOURCE_DIR}/inc" "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
    target_precompile_headers(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/SandboxPch.hpp)
    target_link_libraries(${target} PRIVATE imgui nlohmann_json::nlohmann_json d3d12 dxgi d3dcompiler dwmapi gdi32 shell32 shlwapi)
    target_link_options(${target} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/MAP>)
endfunction()

# The window to try the menu out of the game.
add_executable(NexusV2_Sandbox WIN32 main.cpp ${KAXUS_MENU_SOURCES})
kaxus_menu_target(NexusV2_Sandbox)

# The menu inside Victory (see dll/KaxusMenuDll.cpp).
add_library(KaxusMenu SHARED ${PROJECT_SOURCE_DIR}/dll/KaxusMenuDll.cpp ${KAXUS_MENU_SOURCES})
kaxus_menu_target(KaxusMenu)
set_target_properties(KaxusMenu PROPERTIES PREFIX "")
