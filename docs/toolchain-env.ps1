# Load the portable toolchain into the PATH of this PowerShell session.
# Usage:
#  . .\docs\toolchain-env.ps1
#  cmake --version

$toolchain = "C:\Users\Public\poolup-toolchain"

if (-not (Test-Path "$toolchain\mingw64\bin\g++.exe")) {
    Write-Error "Toolchain not found in $toolchain. Reinstall according to docs/toolchain.md."
    return
}

$env:PATH = "$toolchain\mingw64\bin;$toolchain\ninja;$toolchain\cmake\bin;$env:PATH"

Write-Host "Toolchain loaded:" -ForegroundColor Green
Write-Host "  GCC   : $toolchain\mingw64\bin\g++.exe"
Write-Host "  CMake : $toolchain\cmake\bin\cmake.exe"
Write-Host "  Ninja : $toolchain\ninja\ninja.exe"
