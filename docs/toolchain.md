# Toolchain — Pool 'm Up Port

**Last updated**: 2026-12-05

## Current status (functional)

| Tool | Status |  Path |
|---|---|---|
| Ninja | **Installed** | `C:\Users\Public\poolup-toolchain\ninja\ninja.exe` |
| CMake 4.5.1 | **Installed** | `C:\Users\Public\poolup-toolchain\cmake\bin\cmake.exe` |
| GCC 16.2.0 (MinGW-w64 UCRT) | **Installed** | `C:\Users\Public\poolup-toolchain\mingw64\bin\g++.exe` |
| Python 3.12 |  Installed | `C:\Python312\python.exe` |
| Emscripten 7.0.3 | **Installed** | `C:\Users\Public\poolup-toolchain\emsdk` (with built-in Node 24.19.0 and Python 3.13.3) |
| Git | **Uninstalled** | local repository started with Dulwich isolated |

The toolchain was installed in ** portable form** in `C:\Users\Public\poolup-toolchain`
(no administrator). The path does not contain spaces on purpose: the linker of the
MinGW fails to resolve `default-manifest.o` when compiler path
contains spaces.

## Why aren't you on the global PATH?

No system environment variable changed. Use one of the scripts:

- `build.bat` — configures (if necessary), compiles and runs the tests.
- `run.bat` — open the game.
- `docs\toolchain-env.ps1` — for interactive use in PowerShell:
  ```powershell
  . .\docs\toolchain-env.ps1
  cmake --version
  ninja --version
  g++ --version
  ```

## Build

```bat
build.bat
```

Equivalente manual:

```powershell
$env:PATH = "C:\Users\Public\poolup-toolchain\mingw64\bin;C:\Users\Public\poolup-toolchain\ninja;C:\Users\Public\poolup-toolchain\cmake\bin;$env:PATH"

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_CXX_COMPILER="C:\Users\Public\poolup-toolchain\mingw64\bin\g++.exe" `
  -DCMAKE_MAKE_PROGRAM="C:\Users\Public\poolup-toolchain\ninja\ninja.exe"

ninja -C build
ctest --test-dir build --output-on-failure
```

Executables are connected **statically**(`-static-static-libgcc
-static-libstdc++`): require none of `libstdc++-6.dll`, `libgcc_s_seh-1.dll`
or `libwinpthread-1.dll` next door. Only use Windows (Kernel32,
User32, GDI32 e UCRT).

## Emscripten (WASM) — installed

Installed **without Git and no administrator**: downloaded ZIP from the emsdk repository
(`archive/refs/heads/main.zip`), extracted in
`C:\Users\Public\poolup-toolchain\emsdk`, and then:

```powershell
cd C:\Users\Public\poolup-toolchain\emsdk
C:\Python312\python.exe .\emsdk.py install latest   # resolves to 7.0.3
C:\Python312\python.exe .\emsdk.py activate latest
```

`install` lowers Google Storage precompiled binaries (does not use git).

To compile WASM target:

```bat
web\build_wasm.bat
```

Manual equivalent and execution instructions: `web\BUILD_WASM.md`.

## Project target versions

- C++20
- CMake 3.22+ (installed: 4.5.1)
- GCC 16.2.0 / MinGW-w64 (installed)
- Emscripten 7.0.3 (installed)
- SDL3 (future native host optional; current host is pure Win32)
