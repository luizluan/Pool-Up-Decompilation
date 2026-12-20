@echo off
setlocal

set "TOOLCHAIN=C:\Users\Public\poolup-toolchain"
set "PATH=%TOOLCHAIN%\mingw64\bin;%TOOLCHAIN%\ninja;%TOOLCHAIN%\cmake\bin;%PATH%"

cd /d "%~dp0"

if not exist "build\poolup_cli.exe" (
    echo Executable not found. Running build.bat first...
    call build.bat
    if not exist "build\poolup_cli.exe" exit /b 1
)

start "" "build\poolup_cli.exe"
