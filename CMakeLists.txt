cmake_minimum_required(VERSION 3.24)
project(YandexOverlay LANGUAGES CXX)
include(FetchContent)
FetchContent_Declare(imgui URL https://codeload.github.com/ocornut/imgui/zip/refs/tags/v1.91.9b)
FetchContent_MakeAvailable(imgui)
set(ui ${imgui_SOURCE_DIR})
add_executable(YandexOverlay WIN32 src/main.cpp
    ${ui}/imgui.cpp ${ui}/imgui_draw.cpp ${ui}/imgui_tables.cpp ${ui}/imgui_widgets.cpp
    ${ui}/backends/imgui_impl_win32.cpp ${ui}/backends/imgui_impl_dx11.cpp)
target_include_directories(YandexOverlay PRIVATE ${ui} ${ui}/backends)
target_compile_features(YandexOverlay PRIVATE cxx_std_20)
target_compile_options(YandexOverlay PRIVATE /utf-8 /bigobj)
target_compile_definitions(YandexOverlay PRIVATE UNICODE _UNICODE NOMINMAX)
target_link_libraries(YandexOverlay PRIVATE windowsapp d3d11 dwmapi windowscodecs)
