# ============================================================================
# C++ toolchain installation script for Pool 'm Up Port
# ============================================================================
# Prerequisites: Windows 10/11, PowerShell 5.1+, admin rights
# To install: Run as Administrator: .\docs\install_toolchain.ps1
# ============================================================================

$ErrorActionPreference = "Stop"

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  Installing the C++ toolchain for Pool 'm Up Port" -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan

# ---------------------------------------------------------------------------
# 1. Check that you are running as Administrator
# ---------------------------------------------------------------------------
$isAdmin = ([Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Warning " This script must be executed as Administrator to install tools globally."
    Write-Host "Restart PowerShell as Administrator and run again."
    exit 1
}

# ---------------------------------------------------------------------------
# 2. Enable running of PowerShell scripts (if necessary)
# ---------------------------------------------------------------------------
$executionPolicy = Get-ExecutionPolicy -Scope CurrentUser -ErrorAction SilentlyContinue
if ($executionPolicy -ne "RemoteSigned" -and $executionPolicy -ne "Unrestricted") {
    Write-Host " Enable running of PowerShell scripts..." -ForegroundColor Yellow
    Set-ExecutionPolicy -Scope CurrentUser -ExecutionPolicy RemoteSigned -Force
}

# ---------------------------------------------------------------------------
# 3. Install Chocolatey (Packaging Manager for Windows)
# ---------------------------------------------------------------------------
if (-not (Get-Command choco -ErrorAction SilentlyContinue)) {
    Write-Host "Installing Chocolatey..." -ForegroundColor Yellow
    Set-ExecutionPolicy Bypass -Scope Process -Force
    [System.Net.ServicePointManager]::SecurityProtocol = [System.Net.ServicePointManager]::SecurityProtocol -bor 3072
    $chocoInstall = "$env:TEMP\chocolatey_install.ps1"
    Invoke-WebRequest -Uri "https://community.chocolatey.org/install.ps1" -OutFile $chocoInstall -UseBasicParsing
    & $chocoInstall
    if ($LASTEXITCODE -ne 0) {
        Write-Error " Failed to install Chocolatey."
        exit 1
    }
    Write-Host "Chocolatey installed successfully." -ForegroundColor Green
    # Reload PATH
    $env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "Process")
} else {
    Write-Host "Chocolatey's already installed." -ForegroundColor Green
}

# ---------------------------------------------------------------------------
# 4. Install CMake
# ---------------------------------------------------------------------------
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    Write-Host " Installing CMake via Chocolatey..." -ForegroundColor Yellow
    choco install cmake -y
    if ($LASTEXITCODE -ne 0) {
        Write-Error " Failed to install CMake."
        exit 1
    }
    Write-Host "CMake installed successfully." -ForegroundColor Green
} else {
    Write-Host "CMake is already installed: $(cmake --version | Select-Object -First 1)" -ForegroundColor Green
}

# ---------------------------------------------------------------------------
# 5. Install Ninja
# ---------------------------------------------------------------------------
if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    Write-Host " Installing Ninja via Chocolatey..." -ForegroundColor Yellow
    choco install ninja -y
    if ($LASTEXITCODE -ne 0) {
        Write-Error " Failed to install Ninja."
        exit 1
    }
    Write-Host " Ninja installed successfully." -ForegroundColor Green
} else {
    Write-Host " Ninja is already installed." -ForegroundColor Green
}

# ---------------------------------------------------------------------------
# 6. Install LLVM/Clang (optional, alternative to MSVC)
# ---------------------------------------------------------------------------
if (-not (Get-Command clang++ -ErrorAction SilentlyContinue)) {
    Write-Host " Installing LLVM via Chocolatey..." -ForegroundColor Yellow
    choco install llvm -y
    if ($LASTEXITCODE -ne 0) {
        Write-Warning " Failed to install LLVM via Chocolatey. Visual Studio 2026 MSVC can still be used."
    } else {
        Write-Host "LLVM/Clang installed successfully." -ForegroundColor Green
    }
} else {
    Write-Host "LLVM/Clang is already installed." -ForegroundColor Green
}

# ---------------------------------------------------------------------------
# 7. Instructions for Emscripten (WASM)
# ---------------------------------------------------------------------------
Write-Host ""
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  NEXT MANUAL STEPS - Emscripten (WASM)" -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "Emscripten is not installed via Chocolatey. Follow these steps:" -ForegroundColor Yellow
Write-Host ""
Write-Host "1. Open PowerShell as Administrator"
Write-Host "2. Clone the emsdk repository:"
Write-Host "   git clone https://github.com/emscripten-core/emsdk.git"
Write-Host "3. Enter the folder and install the stable version:"
Write-Host "   cd emsdk"
Write-Host "   ./emsdk install latest"
Write-Host "   ./emsdk activate latest"
Write-Host "4. Enable the environment at each session:"
Write-Host "   ./emsdk activate latest --embed"
Write-Host "   source ./emsdk_env.ps1  (or .emsdk_env for Bash)"
Write-Host "5. Check the installation:"
Write-Host "   emcc --version"
Write-Host ""

# ---------------------------------------------------------------------------
# 8. Final tool verification
# ---------------------------------------------------------------------------
Write-Host ""
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "   Verification of installed tools" -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan

foreach ($cmd in @("cmake", "ninja", "cl", "clang++", "emcc")) {
    $found = Get-Command $cmd -ErrorAction SilentlyContinue
    if ($found) {
        Write-Host "[OK] ${cmd}: $($found.Source)" -ForegroundColor Green
    } else {
        Write-Host "[MISSING] ${cmd}: not found" -ForegroundColor Red
    }
}

Write-Host ""
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "   Installation complete!" -ForegroundColor Green
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host ""
Write-Host " After installation, restart the terminal and run:"
Write-Host "  cd C:\Users\Luiz Luan\sources\Pool Up Decompilation"
Write-Host "  mkdir build && cd build"
Write-Host "  cmake .. -G Ninja -DCMAKE_BUILD_TYPE=Release"
Write-Host "  ninja poolup_cli"
Write-Host ""
