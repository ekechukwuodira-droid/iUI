cmake_minimum_required(VERSION 3.20)
project(iui LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)

# Layer 1: platform- and domain-neutral core (standard library only).
file(GLOB_RECURSE CORE_SRC CONFIGURE_DEPENDS src/core/*.cpp)
add_library(iui_core ${CORE_SRC})
target_include_directories(iui_core PUBLIC include)
target_link_libraries(iui_core PUBLIC Threads::Threads)

# Domain stack: audio and video widgets (core only).
file(GLOB_RECURSE MEDIA_SRC CONFIGURE_DEPENDS src/media/*.cpp)
add_library(iui_media ${MEDIA_SRC})
target_link_libraries(iui_media PUBLIC iui_core)

# Domain stack: publishing (units, rulers, color, canvas, spelling, dialogs, document accessibility — core only).
file(GLOB_RECURSE PUBLISHING_SRC CONFIGURE_DEPENDS src/publishing/*.cpp)
add_library(iui_publishing ${PUBLISHING_SRC})
target_link_libraries(iui_publishing PUBLIC iui_core)

# Platform connector, pure part: Win32 message/key translation and window styles (core only, no <windows.h>).
file(GLOB WIN_SRC CONFIGURE_DEPENDS src/platform/win32/*.cpp)
add_library(iui_platform_win32 ${WIN_SRC})
target_link_libraries(iui_platform_win32 PUBLIC iui_core)

option(IUI_BUILD_TESTS "Build iui unit tests" ON)
option(IUI_BUILD_EXAMPLES "Build iui example executables" ON)

if(IUI_BUILD_TESTS)
  enable_testing()
  set(DIR_core core)
  set(DIR_core_modules core)
  set(DIR_controls core)
  set(DIR_media media)
  set(DIR_publishing publishing)
  set(DIR_win32 platform)
  foreach(t core core_modules controls media publishing win32)
    add_executable(${t}_tests tests/${DIR_${t}}/${t}_tests.cpp)
    target_include_directories(${t}_tests PRIVATE tests)
    add_test(NAME ${t} COMMAND ${t}_tests)
  endforeach()
  target_link_libraries(core_tests PRIVATE iui_core)
  target_link_libraries(core_modules_tests PRIVATE iui_core)
  target_link_libraries(controls_tests PRIVATE iui_core)
  target_link_libraries(media_tests PRIVATE iui_media)
  target_link_libraries(publishing_tests PRIVATE iui_publishing)
  target_link_libraries(win32_tests PRIVATE iui_platform_win32)
endif()

# Platform connector, Windows-only part: the HWND host, Direct2D backend glue and system services.
if(WIN32)
  # Native Direct3D 11 / Direct2D renderer DLL (LOEL-1.0-or-later).
  add_library(iui_native SHARED
    native/windows/src/dllmain.cpp
    native/windows/src/Exports.cpp
    native/windows/src/TextVisualNode.cpp
    native/windows/src/RectangleVisualNode.cpp
    native/windows/src/SceneGraph.cpp
    native/windows/src/ImageVisualNode.cpp
    native/windows/src/PathVisualNode.cpp
    native/windows/src/D3D11Context.cpp
    native/windows/src/TextMetrics.cpp
    native/windows/src/PathCommands.cpp
    native/windows/src/ImageExport.cpp
    native/windows/src/TextOutline.cpp
  )
  set_target_properties(iui_native PROPERTIES
    OUTPUT_NAME "iUI.Native"
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
  )
  target_include_directories(iui_native PRIVATE native/windows/include native/windows/src)
  target_compile_definitions(iui_native PRIVATE _CRT_SECURE_NO_WARNINGS WIN32 _WINDOWS _USRDLL NOMINMAX IUI_NATIVE_EXPORTS UNICODE _UNICODE)
  target_link_libraries(iui_native PRIVATE d3d11 dxgi d2d1 dwrite windowscodecs user32 ole32)

  file(GLOB_RECURSE WIN_HOST_SRC CONFIGURE_DEPENDS src/platform/win32/host/*.cpp)
  add_library(iui_platform_win32_host ${WIN_HOST_SRC})
  target_include_directories(iui_platform_win32_host PRIVATE src/platform/win32/host)
  target_compile_definitions(iui_platform_win32_host PUBLIC IUI_WIN32_HOST UNICODE _UNICODE _WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(iui_platform_win32_host PUBLIC iui_platform_win32 user32 gdi32 imm32 comdlg32 shell32 ole32)

  if(IUI_BUILD_EXAMPLES)
    add_executable(hello_win32 WIN32 examples/hello_win32.cpp)
    target_link_libraries(hello_win32 PRIVATE iui_media iui_platform_win32_host)
    target_link_options(hello_win32 PRIVATE /ENTRY:mainCRTStartup)   # keep a plain main() for the example
    add_dependencies(hello_win32 iui_native)
    add_custom_command(TARGET hello_win32 POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:iui_native> $<TARGET_FILE_DIR:hello_win32>)
  endif()

  if(IUI_BUILD_TESTS)
    add_executable(win32_live_tests tests/platform/win32_live_tests.cpp)
    target_include_directories(win32_live_tests PRIVATE tests src/platform/win32/host)
    target_link_libraries(win32_live_tests PRIVATE iui_platform_win32_host)
    add_dependencies(win32_live_tests iui_native)
    add_custom_command(TARGET win32_live_tests POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:iui_native> $<TARGET_FILE_DIR:win32_live_tests>)
    add_test(NAME win32_live COMMAND win32_live_tests)
  endif()
endif()
