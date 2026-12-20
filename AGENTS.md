# Project Instructions

## Source of Truth

- Requirements: `specs/001-cross-platform-port/spec.md`.
- Technical decisions: `specs/001-cross-platform-port/plan.md`.
- Implementation: `specs/001-cross-platform-port/tasks.md`.
- Mandatory rules: `.specify/memory/constitution.md`.
- Port method: `docs/cpp-translation-guide.md`.

Update affected documents when requirements, architecture, or tasks change.

### Mandatory reading triggers

These documents are not loaded automatically. Read each one before the matching work, and do not read them for unrelated work:

- Any change to code, tests, assets, build, or repository content: `.specify/memory/constitution.md`.
- Starting, resuming, or closing a task: `tasks.md` and `docs/HANDOFF.md`.
- Porting or verifying game behavior: `docs/cpp-translation-guide.md` and the classic recompilation requirements in `spec.md`.
- Changing requirements, architecture, dependencies, or the project layout: `spec.md` and `plan.md`.

Read only the relevant section of a large document when its headings identify it.

## Project Boundaries

- Keep the original game, installers, MSF files, extracted and derived assets (including AI-upscaled assets), and downloaded tools and models out of version control.
- Extract the installer statically and locally. Never execute it or modify the system during import.
- Keep the C++ core independent of Win32, MFC, SDL, browsers, and absolute paths.
- Replace CRT and MFC with the C++ standard library and platform adapters.
- Deliver both the Windows recompilation and the browser port with full classic fidelity. Recover game behavior from the original pseudocode and x86 instructions and compare each target with the supported original. A prototype, screenshot or synthetic test cannot supply missing game logic. Follow the [classic recompilation requirements](specs/001-cross-platform-port/spec.md#classic-recompilation-requirements).
- If evidence is incomplete, record the original address, the unresolved behavior and how to verify it. Leave the affected task open. Never fill gaps with invented controls, physics, art, timing or rules.
- Implement AI upscaling and enhancements after achieving parity. Only the inclusion and activation of the enhancement package may be configurable. Preserve the classic rules and physics.
- Configure remotes, publish, or commit only when the user explicitly requests it.

## Implementation

- Write all repository additions and edits in English. Follow the [repository language requirement](specs/001-cross-platform-port/spec.md#repository-language).
- Use C++20 and CMake. Compile the same core natively and with Emscripten.
- Write the port, its tests and its tools in C++. Do not add Python models, reference checks or tests of game behavior.
- Write tests before porting logic whenever the expected behavior can be derived from a specification or the original.
- Preserve the original address in comments and tests for traceability.
- Mark a task complete only after its stated verification passes. For parity claims, identify the original reference and the comparison result.
