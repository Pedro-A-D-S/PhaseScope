@echo off
setlocal
if exist build_clean rmdir /s /q build_clean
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
cmake -B build_clean -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build_clean || exit /b 1
echo === CLEAN UNIT TESTS ===
build_clean\PhaseScopeTests.exe || exit /b 1
if not exist dist mkdir dist
copy /y build_clean\PhaseScope.exe dist\PhaseScope.exe >nul || exit /b 1
echo === CLEAN BUILD SUCCESS ===
