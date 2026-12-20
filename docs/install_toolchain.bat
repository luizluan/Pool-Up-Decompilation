@echo off
:: ============================================================================
:: C++ toolchain installer for Pool 'm Up Port
:: Run as Administrator
:: ============================================================================

@echo off
setlocal enabledelayedexpansion

echo ============================================================================
echo   Installing the C++ toolchain for Pool 'm Up
echo ============================================================================

:: Check if you're an administrator
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo ERROR: Run as Administrator (right-click the script and select Run as administrator)
    pause
    exit /b 1
)

:: Check chocolatey
where choco >nul 2>&1
if %errorlevel% neq 0 (
    echo Installing Chocolatey...
    powershell -ExecutionPolicy Bypass -Scope Process -Force -Command "iex ((New-Object System.Net.WebClient).DownloadString('https://community.chocolatey.org/install.ps1'))"
    if %errorlevel% neq 0 (
        echo  Error installing Chocolatey. Manually install: https://chocolatey.org/install
        goto :skip_choco
    )
) else (
    echo Chocolatey's already installed.
)
:skip_choco

:: Update PATH
set "PATH=%PATH%;%ALLUSERSPROFILE%\chocolatey\bin"

:: Install CMake
echo Installing CMake...
where cmake >nul 2>&1
if %errorlevel% neq 0 (
    choco install cmake -y
    if %errorlevel% neq 0 (
        echo  Error installing CMake via chocolatey. Download manually: https://cmake.org/download/
    ) else (
        echo CMake installed.
    )
) else (
    echo CMake is already installed: %cmake%
)

:: Install Ninja
echo Installing Ninja...
where ninja >nul 2>&1
if %errorlevel% neq 0 (
    choco install ninja -y
    if %errorlevel% neq 0 (
        echo  Error installing Ninja via chocolatey. Download manually: https://github.com/ninja-build/ninja/releases
    ) else (
        echo  Ninja installed.
    )
) else (
    echo  Ninja is already installed.
)

:: Final check
echo.
echo ============================================================================
echo   Tool verification
echo ============================================================================

for %%f in (cmake,ninja,cl,clang++,emcc) do (
    where %%f >nul 2>&1
    if !errorlevel! equ 0 (
        echo [OK] Found %%f
    ) else (
        echo [MISSING] %%f was not found
    )
)

echo.
echo ============================================================================
echo   For Emscripten (WASM), manually follow:
echo ============================================================================
echo 1. git clone https://github.com/emscripten-core/emsdk.git
echo 2. cd emsdk
echo 3. ./emsdk install latest
echo 4. ./emsdk activate latest
echo 5. source ./emsdk_env.ps1
echo.

echo.
echo ============================================================================
echo   To compile the project:
echo ============================================================================
echo cd "C:\Users\Luiz Luan\sources\Pool Up Decompilation"
echo mkdir build
echo cd build
echo cmake .. -G Ninja -DCMAKE_BUILD_TYPE=Release
echo ninja poolup_cli
echo.

pause
