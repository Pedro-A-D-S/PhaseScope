cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED PHASESCOPE_VERSION OR PHASESCOPE_VERSION STREQUAL "")
    set(PHASESCOPE_VERSION "1.0.0")
endif()
project(PhaseScope VERSION ${PHASESCOPE_VERSION} LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PHASESCOPE_ANALYZE "Enable MSVC /analyze static security analysis" OFF)

set(PS_SECURITY_CXX_FLAGS /W4 /WX /permissive- /utf-8 /GS /sdl /guard:cf)
if(PHASESCOPE_ANALYZE)
    list(APPEND PS_SECURITY_CXX_FLAGS /analyze /analyze:external-)
endif()
set(PS_SECURITY_LINK_FLAGS /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT /GUARD:CF)

# Locate fxc.exe dynamically across any installed Windows 10/11 SDK version
file(GLOB WIN_SDK_FXC_DIRS LIST_DIRECTORIES true "C:/Program Files (x86)/Windows Kits/10/bin/*/x64")
list(SORT WIN_SDK_FXC_DIRS ORDER DESCENDING)
find_program(FXC_EXE fxc.exe
    HINTS
        ENV WindowsSdkVerBinPath
        ${WIN_SDK_FXC_DIRS}
        "C:/Program Files (x86)/Windows Kits/10/bin/x64"
)
if(NOT FXC_EXE)
    message(FATAL_ERROR "fxc.exe not found in Windows SDK")
endif()
message(STATUS "Using HLSL compiler: ${FXC_EXE}")

set(SHADER_GEN_DIR "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${SHADER_GEN_DIR}")

set(SHADER_SRC "${CMAKE_SOURCE_DIR}/shaders/pan_stage.hlsl")
set(VS_HDR "${SHADER_GEN_DIR}/pan_stage_vs.h")
set(PS_HDR "${SHADER_GEN_DIR}/pan_stage_ps.h")

add_custom_command(
    OUTPUT "${VS_HDR}"
    COMMAND "${FXC_EXE}" /nologo /T vs_5_0 /E VSMain /O3 /Fh "${VS_HDR}" /Vn g_panStageVS "${SHADER_SRC}"
    DEPENDS "${SHADER_SRC}"
    COMMENT "Compiling HLSL vertex shader pan_stage.hlsl (VSMain)"
)
add_custom_command(
    OUTPUT "${PS_HDR}"
    COMMAND "${FXC_EXE}" /nologo /T ps_5_0 /E PSMain /O3 /Fh "${PS_HDR}" /Vn g_panStagePS "${SHADER_SRC}"
    DEPENDS "${SHADER_SRC}"
    COMMENT "Compiling HLSL pixel shader pan_stage.hlsl (PSMain)"
)

add_library(phasescope_core STATIC
    src/core/timing.cpp
    src/core/phase_math.cpp
    src/core/session_store.cpp
)
target_include_directories(phasescope_core PUBLIC src)
target_compile_definitions(phasescope_core PUBLIC UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_compile_options(phasescope_core PRIVATE ${PS_SECURITY_CXX_FLAGS})

add_executable(PhaseScope WIN32
    src/main.cpp
    src/app.cpp
    src/hardware/display_probe.cpp
    src/hardware/raw_input.cpp
    src/hardware/dualsense_hid.cpp
    src/hardware/nvml_probe.cpp
    src/hardware/audio_click.cpp
    src/render/d3d12_engine.cpp
    src/render/ui_renderer.cpp
    src/ui/layout.cpp
    src/ui/controls.cpp
    src/ui/uia_provider.cpp
    resources/app.rc
    "${VS_HDR}"
    "${PS_HDR}"
)
target_include_directories(PhaseScope PRIVATE src "${SHADER_GEN_DIR}")
target_compile_definitions(PhaseScope PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    PS_VER_MAJOR=${PROJECT_VERSION_MAJOR}
    PS_VER_MINOR=${PROJECT_VERSION_MINOR}
    PS_VER_PATCH=${PROJECT_VERSION_PATCH}
    PS_VER_STR="${PROJECT_VERSION}.0"
)
target_compile_options(PhaseScope PRIVATE ${PS_SECURITY_CXX_FLAGS})
target_link_options(PhaseScope PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup /WX ${PS_SECURITY_LINK_FLAGS})
target_link_libraries(PhaseScope PRIVATE
    phasescope_core
    d3d12
    d3d11
    dxgi
    d2d1
    dwrite
    windowscodecs
    dwmapi
    setupapi
    hid
    xinput
    ole32
    oleaut32
    uiautomationcore
    uuid
    winmm
    shell32
    shlwapi
)

add_executable(PhaseScopeTests
    tests/test_core.cpp
)
target_include_directories(PhaseScopeTests PRIVATE src)
target_compile_definitions(PhaseScopeTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_compile_options(PhaseScopeTests PRIVATE ${PS_SECURITY_CXX_FLAGS})
target_link_options(PhaseScopeTests PRIVATE ${PS_SECURITY_LINK_FLAGS})
target_link_libraries(PhaseScopeTests PRIVATE phasescope_core)

add_executable(win_capture
    tools/win_capture.cpp
)
target_compile_definitions(win_capture PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(win_capture PRIVATE ${PS_SECURITY_CXX_FLAGS})
target_link_options(win_capture PRIVATE ${PS_SECURITY_LINK_FLAGS})
target_link_libraries(win_capture PRIVATE user32 gdi32 dwmapi ole32 windowscodecs)

# Embed Per-Monitor V2 DPI manifest cleanly
set_property(TARGET PhaseScope PROPERTY VS_DPI_AWARE "PerMonitor")
target_sources(PhaseScope PRIVATE resources/app.manifest)
