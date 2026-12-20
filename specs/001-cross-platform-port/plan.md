# Implementation Plan for the Pool 'm Up Recompilation and Browser Port

**Branch**: N/A — local repository **Date**: 2026-11-29 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/001-cross-platform-port/spec.md`

## Summary

Build the standalone Windows executable and the browser port from C++20 recovered from the supported original. The desktop and WebAssembly hosts share the recovered core and the local package importer. Each host must pass its own comparison with the original. The executable and MSF fingerprints, permitted platform adaptations and comparison criteria are defined in the [classic recompilation requirements](spec.md#classic-recompilation-requirements).

## Technical Context

**Language/Version**: C++20 for the importer, resources, game core, hosts, tests and port tools. The browser page only loads the WebAssembly module and forwards files, input, display and audio. Do not write game logic, tests or reference models in Python. The offline catalog script in `scripts/analysis/` and the Python bundled inside the Emscripten SDK are the only exceptions.

**Primary Dependencies**: CMake, Emscripten, SDL3 for the first native host, Canvas 2D/Web Audio for the web host, CTest/Catch2. ZIP Library and setup extractor will be chosen after the installer's static identification.

**Storage**: User-provided package; application data directory settings in native and IndexedDB browser.

**Testing**: Synthetic File Tests, assets, physics, and rules C++ Tests, native/web smoke tests and comparative replays. Original Fixtures stay local and ignored.

**Target Platform**: Native Windows and modern browsers with WASM initially; portable core for other destinations.

**Project Type**: C++ Library + desktop application + WebAssembly application.

**Performance Goals**: Maintain the logical area of 640×480 and the cadence measured in the original, without linking the simulation to the screen update rate.

**Constraints**: Offline, never run setup, no original versioned content, none called Win32/MFC in the core.

**Scale/Scope**: One game, two distribution formats, one core and two initial hosts.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

- [x] Original packages and features ignored and provided by the user.
- [x]  Separate core of native/web. hosts
- [x]  Setup processed statically and import with safety limits.
- [x]  Traceable translation and planned comparative tests.
- [x]  Scope limited to one core, one importer and two hosts; bindings postponed.

## Source Acquisition and Import Pipeline

### Fontes registradas

1. MyAbandonware: <https://www.myabandonware.com/game/pool-m-up-zle> — page confirms options **Pre-installed game** and **Setup**.
2. Softonic: <https://pool-m-up.en.softonic.com/> — user-provided alternative; payload still needs to be cataloged.

Do not automate scraping or downloads as product requirement. The user provides the file; each package is identified by the content and validated by payload hashes.

### Compulsory flow

```text
local file
   │
   ├─ ZIP: validate entries and limits
   │     ├─ contains a preinstalled game: locate EXE and Media/PoolEmUp.MSF
   │     └─ contains an installer: extract it into memory or temporary storage
   │
   └─ Installer EXE: identify its signature and the supported unpacker
         │
         └─ extract the payload statically without executing code
               │
               └─ locate EXE and MSF, validate hashes, and emit a manifest
                         │
                         └─ the runtime reads the MSF and the executable's resources and starts the game
```

The runtime reads only static resources from the executable (the cursor groups 105–111 through a PE resource reader). It never maps or runs its code. When a plain MSF is selected, the native host looks for `Pool 'm Up.exe` one directory above it; the browser takes the executable from the preinstalled ZIP. Hosts receive cursor images through the platform `Cursor` interface; a missing interface or executable leaves the host's default arrow.

The importer will be a C++ library used by both hosts. External tools can help in the search, but the final stream of the browser cannot depend on an external process. If the setup requires a new format, the support will only be announced after native and WASM tests.

## Project Structure

### Documentation (this feature)

```text
specs/001-cross-platform-port/
├── spec.md
├── plan.md
└── tasks.md

docs/
├── cpp-translation-guide.md
└── HANDOFF.md
```

### Source Code (repository root; planned structure)

```text
include/poolup/          # minimal public API
src/
├── import/              # ZIP, installer, and normalized payload
├── core/
│   ├── resources/       # MSF, RCX/RIW/RAX/RWAV, and types still to be analyzed
│   ├── game/            # rules, turns, jokers, and scoring
│   ├── physics/         # math, movement, and collisions
│   ├── render/          # logical framebuffer and compositing
│   └── audio/           # platform-independent mixer
└── platform/
    ├── sdl/             # native host
    └── wasm/            # host WebAssembly
apps/native/             # native executable and CLI
web/                     # file picker, canvas, audio, and TypeScript shell
tests/
├── unit/
├── integration/
├── security/
└── parity/
tools/                   # development tools without original assets
└── upscale/             # local AI pipeline, manifests, and review
```

**Structure Decision**: Keep import and game in shared libraries. SDL and browser only in adapters. The core will produce framebuffer and eventos/PCM; hosts present these data.

## Implementation Phases

1. **Foundation**: prepare local toolchain, CMake and tests; catalog packages and identify setup without running it.
2. **Importation**: implement secure ZIP, static setup extraction, standardisation and hashes; share code between native/WASM.
3. **Resources**: port the MSF reader and decoders in C++ and verify them against the original MSF; do not depend on the old PNGs in runtime.
4. **Vertical slice**: open host, import package, draw the table and balls, receive input and play a sound.
5. **Game**: reconstruct math, physics, rules, screens and persistence in the order of the translation guide.
6. **Parity and distribution**: Capture reference scenarios on the supported original, compare Windows and WASM outputs against them, and document the observed differences. Track package availability separately from parity.
7. **Compulsory improvements after parity**: Generate 2×/4× asset with local AI, review each image and mask, separate visual scale from simulation and offer classic/enhanced and fallback mode. The inclusion of the improved package can be configurable in port generation, but the pipeline and enhancements will be implemented. Add quality of life only by small specifications and without changing standard rules.

### IA Improvement Pipeline

```text
decoded original assets
  -> upscale images and masks locally at 2× and 4×
  -> review contact sheets, animations, and alignment
  -> manifest: source hash, model and version, parameters, output hash, and review
  -> generate the package in build/enhanced/ (ignored)
  -> enhanced mode with per-asset fallback to the original
```

The model will be chosen after comparison of quality, license and local execution capacity. The game will not depend on AI service or send external processing resources. Logic will remain at 640×480; only the presentation will use greater resolution. Each additional improvement should be optional, measurable and documented before implementation.

## Translation Strategy

- Use addresses as identity until you understand each function; provisional names must be marked.
- Only port game and engine reachables and required APIs. Replace CRT/MFC with standard library and hosts.
- Rebuild classes/structs before removing casts and offsets.
- Do not preserve `ExceptionList`, SEH, absolute addresses or binary vtables in the new C++.
- Resolve jump tables and virtual dispatch from the original disassembly. Follow referenced code outside the current export inventory. Keep a missing target open until its behavior is recovered.
- Start each comparison with original inputs and independently obtained expected outputs. Link the original code path, recovered C++ symbol, test and result. Retain the distinction between a translated function and one verified against the original.
- Follow [`docs/cpp-translation-guide.md`](../../docs/cpp-translation-guide.md) and record each function completed.

## Complexity Tracking

No exception to the constitution in this plan.
