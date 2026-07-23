cmake_minimum_required(VERSION 3.20)
project(CS2_Internal_ESP LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)

# ---- ImGui ----
file(GLOB IMGUI_SRC
    libs/imgui/imgui.cpp
    libs/imgui/imgui_draw.cpp
    libs/imgui/imgui_tables.cpp
    libs/imgui/imgui_widgets.cpp
    libs/imgui/imgui_impl_dx11.cpp
    libs/imgui/imgui_impl_win32.cpp
)

# ---- MinHook ----
file(GLOB MINHOOK_SRC libs/minhook/src/*.c)

# ---- DLL (основной чит) ----
add_library(esp_dll SHARED
    src/dllmain.cpp
    src/hooks.cpp
    src/render.cpp
    src/entity.cpp
    ${IMGUI_SRC}
    ${MINHOOK_SRC}
)

target_include_directories(esp_dll PRIVATE
    src
    libs/imgui
    libs/minhook/include
)

target_link_libraries(esp_dll PRIVATE d3d11 dxgi)

# ---- Injector ----
add_executable(injector injector/injector.cpp)