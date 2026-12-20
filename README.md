# Pool 'm Up — Windows Recompilation and Browser Port

The goal is to recover Pool 'm Up from its original x86 program and Ghidra pseudocode, compile it into a standalone Windows executable, and port the same C++20 core to the browser through WebAssembly. Classic mode on both targets must reproduce the original game's graphics, controls, sound, timing and rules. See the [classic recompilation requirements](specs/001-cross-platform-port/spec.md#classic-recompilation-requirements).

Supply `Media/PoolEmUp.MSF` from your own copy of the game. The repository contains the port and its technical analysis. Keep the original game, installer, and extracted or enhanced assets local.

## Project Status

The current `poolup_cli.exe` and browser build are playable prototypes. They load original MSF data, but the table still draws colored circles for balls and uses a temporary shot control. The original cue renderer, remaining screens and full-match comparisons are pending. A successful build or passing unit tests does not establish parity. High-resolution visuals and quality-of-life improvements follow verified classic parity on both targets.

The Windows build and all seven C++ test suites pass. The WebAssembly target builds and the resulting module loads in Node. The browser quick start uses the WebAssembly files checked into the repository.

## Play in the Browser

**[Open the game page](https://luizluan.github.io/Pool-Up-Decompilation/)**

The page hosts only the engine. Download the game ZIP from the page's link (the [Internet Archive item](https://archive.org/details/PoolmUp_1020)), choose it in the file picker and click **Start Game**. The ZIP holds the game's media and executable, so the original cursors work. The browser processes the file locally and keeps a copy in its own storage, so the next visit starts at once.

## Try the Browser Build Locally

From the repository root, start a local HTTP server with Python.

```powershell
python -m http.server 8765 --bind 127.0.0.1
```

Open [the local game page](http://127.0.0.1:8765/web/index.html), select `Media/PoolEmUp.MSF` or a preinstalled ZIP containing it, and click **Start Game**. The browser processes the file locally. See the [WebAssembly guide](web/BUILD_WASM.md) for rebuild steps and controls.

## Build for Windows

Set up the [portable toolchain](docs/toolchain.md). Place your original MSF at `Pool 'm Up\Media\PoolEmUp.MSF` under the checkout, or set `POOLUP_GAME_DIR` to the directory containing your copy. The [native build guide](docs/BUILD_NATIVE.md) lists the supported asset paths and diagnostic options.

```bat
build.bat
run.bat
```

`build.bat` configures and compiles the Windows target, then runs CTest. `run.bat` launches the executable.

To generate the Windows ZIP, run `cmake --build build --target package`. Find it in `build/packages/`. Extract it and open `poolup_cli.exe`. Select a local MSF file or preinstalled ZIP when prompted. See the [package instructions](docs/NATIVE_PACKAGE.md).

## Project Layout

| Path | Contents |
| --- | --- |
| `include/poolup/` and `src/core/` | Public interfaces, game state and rules, physics, asset decoding, and audio |
| `src/import/` | ZIP reader, package validation, and installer inspection |
| `apps/native/` and `src/platform/wasm/` | Native Windows and WebAssembly hosts |
| `web/` | Browser entry point and compiled WebAssembly files |
| `tests/` | C++ tests |
| `docs/decompilation/` | Architecture notes and a reproducible catalog of 2,261 functions |

## Development Guide

- [Development handoff](docs/HANDOFF.md) for the current implementation status and next tasks
- [Specification](specs/001-cross-platform-port/spec.md), [technical plan](specs/001-cross-platform-port/plan.md), and [task list](specs/001-cross-platform-port/tasks.md) for requirements, supported inputs, and package fingerprints
- [C++ translation guide](docs/cpp-translation-guide.md) and [decompilation overview](docs/decompilation/00-overview.md) for address-based evidence and the porting method
- [Project instructions](AGENTS.md) for contribution rules, including the English-language requirement
