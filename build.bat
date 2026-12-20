@echo off
setlocal

set "TOOLCHAIN=C:\Users\Public\poolup-toolchain"
set "PATH=%TOOLCHAIN%\mingw64\bin;%TOOLCHAIN%\ninja;%TOOLCHAIN%\cmake\bin;%PATH%"

if not exist "%TOOLCHAIN%\mingw64\bin\g++.exe" (
    echo ERROR: Toolchain not found at %TOOLCHAIN%
    echo See docs\toolchain.md
    pause
    exit /b 1
)

cd /d "%~dp0"

if not exist "build\build.ninja" (
    echo Configuring CMake...
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
        -DCMAKE_CXX_COMPILER="%TOOLCHAIN%\mingw64\bin\g++.exe" ^
        -DCMAKE_MAKE_PROGRAM="%TOOLCHAIN%\ninja\ninja.exe"
    if errorlevel 1 (
        echo Configuration failed.
        pause
        exit /b 1
    )
)

echo Building...
ninja -C build
if errorlevel 1 (
    echo Build failed.
    pause
    exit /b 1
)

echo.
echo Running tests...
ctest --test-dir build --output-on-failure
if errorlevel 1 (
    echo Tests failed.
    pause
    exit /b 1
)

echo.
echo Build and tests completed successfully.
echo Executable: build\poolup_cli.exe
echo To start the game, run run.bat
pause
