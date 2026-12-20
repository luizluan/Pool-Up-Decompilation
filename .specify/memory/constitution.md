# Pool 'm Up Recompilation Constitution

## Core Principles

### I. Original content outside the repository

New code and documentation can be versioned. Executables, installers, ZIPs, MSFs and features extracted or derived from the game — including images magnified by AI — must remain local and ignored. Runtime must obtain this data from a copy provided by the user or from a locally generated enhancement package.

### II. Platform-independent core

Rules, physics, asset handling, and game state must form a testable C++ library independent of Win32, MFC, and browsers. Rendering, input, audio, time and persistence enter through small platform interfaces.

### III. Evidence-based fidelity

Both the Windows recompilation and the browser port must reproduce the original game in classic mode. Compile both from the same recovered C++. Use the local Ghidra exports and resolve uncertainties against the supported x86 executable. Preserve original addresses in source and tests. Record missing evidence and leave affected behavior open. Invented or approximate game logic, controls and assets are prohibited on both targets. Follow the [classic recompilation requirements](../../specs/001-cross-platform-port/spec.md#classic-recompilation-requirements).

### IV. Tests follow the behavior

Parsers must have tests for boundary conditions and malformed inputs. Rules and physics must have unit tests and comparative cases. Classic parity requires original-reference comparisons for the Windows executable and the shared core on WebAssembly. Record exact outcomes and justify any numerical tolerance.

### V. Local and secure import

ZIP and setup must be processed without uploading, without running package code and without changing system records or directories. The importer must reject traversal, links, ambiguous duplicates, excessive files, truncated data and unknown versions.

### VI. Simplicity and incremental scope

Do not port CRT/MFC or translate pseudocode blindly. Deliver first import and a vertical slice; then physical, rules and screens. High resolution with AI and improvements are mandatory in final delivery, but only after parity; your inclusion and activation in a build can be configurable. Additional abstractions and bindings for other languages only when there is a real consumer.

## Development Workflow

1. Update specification and plan before changing your intention or architecture.
2. Select a task and write your tests and checks.
3. Implement the smallest viable increment.
4. Test native and WASM when the change reaches shared code.
5. Update `tasks.md` and `docs/HANDOFF.md` with real status.

## Governance

Changes in these principles require updating of this constitution, plan and affected tasks. A breach needs to be corrected or explicitly justified before implementation.

**Version**: 1.1.0 | **Ratified**: 2026-11-29 | **Last Amended**: 2026-12-07
