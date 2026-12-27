@echo off
setlocal
if not exist prototypes\bin mkdir prototypes\bin
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VCVARS="
if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        if exist "%%I\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
    )
)
if not defined VCVARS (
    if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" (
        set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    )
)
if not defined VCVARS (
    echo ERROR: Visual Studio / Build Tools with C++ x64 workload not found.
    exit /b 1
)
call "%VCVARS%" >nul || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /Fe:prototypes\bin\proto_phasescope.exe /Fo:prototypes\bin\ prototypes\proto_phasescope.cpp || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /Fe:prototypes\bin\proto_vrrlab.exe /Fo:prototypes\bin\ prototypes\proto_vrrlab.cpp || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /Fe:prototypes\bin\proto_whinemap.exe /Fo:prototypes\bin\ prototypes\proto_whinemap.cpp || exit /b 1
echo === RUNNING PROTOS ===
prototypes\bin\proto_phasescope.exe
echo.
prototypes\bin\proto_vrrlab.exe
echo.
prototypes\bin\proto_whinemap.exe
