cmake_minimum_required(VERSION 3.20)
project(KaxusMenu VERSION 0.1.0 LANGUAGES C CXX)

# Same dependencies and versions as NexusV2 (YimMenuV2 base).
include(cmake/imgui.cmake)
include(cmake/json.cmake)

add_subdirectory(sandbox)

# Drives KaxusMenu.dll as Victory does, with the D3D12 debug layer (dlltest/main.cpp).
add_executable(KaxusDllTest dlltest/main.cpp)
target_link_libraries(KaxusDllTest PRIVATE d3d12 dxgi)
add_dependencies(KaxusDllTest KaxusMenu)
