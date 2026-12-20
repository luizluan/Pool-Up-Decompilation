# Pool 'm Up C++ Recompilation and Browser Port Specification

**Feature Branch**: N/A — local repository; `001-cross-platform-port` artifact

**Created**: 2026-11-29

**Status**: Draft

The project has two required deliverables. The Windows game is a standalone executable compiled from C++20 source recovered from the original Pool 'm Up program. The browser port compiles the same recovered game core to WebAssembly. Both must faithfully reproduce the supported original release in classic mode. The player supplies the original MSF for both, and the original executable for the resources it holds, such as the mouse cursors.

## Classic recompilation requirements

**Source of behavior (FR-022).** Recover the reachable game and engine routines from the local Ghidra pseudocode. Use the x86 instructions in the executable identified by FR-005 to resolve missing functions, indirect calls, offsets, signedness and floating-point operations. Preserve the original branches, constants, tables, initialization, update order and side effects. Record the original address in the C++ and in the associated test. Code in the existing prototype, a screenshot, an asset filename or the conventional rules of pool cannot establish what the original program did.

**Unresolved behavior (FR-023).** If the evidence is incomplete, record the address, the observed facts, the missing evidence and a comparison that would settle the question. Leave that part of the recovery open. Do not fill the gap with guessed constants, an approximate formula, a default action, a silent stub or an invented control. A passing test whose expected value came only from the prototype cannot close that gap.

**Original data and presentation (FR-024).** Read each asset from the user's MSF by the identifier and format used by its original consumer. Preserve palette indices, masks, transparency, texture lookup tables, frame selection, draw order and screen coordinates at the logical 640 × 480 resolution. Recover the ball and cue drawing routines even when the extractor labels their inputs as raw data. Colored circles, a dotted aiming line, hand-drawn sprites and AI-generated replacements cannot stand in for those routines in classic mode. Preserve original in-game artwork, lettering and audio, including the language embedded in those assets. The mouse cursors are Win32 resources of the executable identified by FR-005, not MSF entries. Read them statically from the supplied executable and show them where the original calls `0x42df80`. If the player supplies only the MSF, the host keeps its default arrow and reports that the original cursors are missing.

**Controls and simulation (FR-025).** Recover what each mouse and keyboard event does on each screen, including coordinate conversion, press and release, aiming, power selection, pause and transitions. Preserve timer behavior, random number consumption, movement, collisions, pocketing, turns, scores, fouls, bonuses and the order of audio events. For example, the prototype's hold-to-charge gesture cannot establish the original shot controls. Trace the input through to the impulse applied to the cue ball.

**Build and platform boundary (FR-026).** The Windows build must compile and link the recovered C++ and start the game independently. Launching, copying or wrapping the original EXE does not satisfy this requirement. The standard library and platform adapters may provide memory, window, input, display, audio, clock and storage services. Preserve the game-visible effect of those calls. Record intentional platform differences, including the storage location and disabled legacy upload in FR-012 and FR-013. Enhancements begin only after classic parity has been verified.

**Acceptance against the original (FR-027).** Run repeatable scenarios against the FR-005 release, the rebuilt Windows executable and the browser port with the same assets, initial state, random seed or recorded random state, input sequence and timing. Record the reference origin, observations, both results and any differences. Cover startup and menus, a stationary rack, aiming and taking a shot, a moving ball, a collision, a foul, pocketing and a complete match in each supported mode. Compare logical frames at the same game step, integer state and event order exactly. Compare audio selection, decoded samples, trigger order and playback timing. Measurement tolerances must be grounded in reference precision or observed repeatability. They cannot excuse a change in a rendered frame, a missed click, an audible difference, a different trajectory or a different match result. Keep captures and original data local. Record which paths have actually passed.

**Browser fidelity (FR-028).** Use the recovered C++ for all game behavior, including texture selection, input interpretation, simulation ticks and mixing. The browser host delivers input, presents the logical framebuffer, plays the core's audio and provides storage. Map pointer coordinates to the original viewport even when the canvas is scaled or letterboxed. Preserve press and release order and the original game cadence across display refresh rates. Compare the browser independently with the original. Agreement with Windows alone cannot establish fidelity if both builds share the same error.

Here, “same executable behavior” means that the rebuilt game passes these classic-mode comparisons. Binary identity is a separate claim and requires an actual byte comparison. The original EXE fingerprint in FR-005 identifies the reference release.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Provide the original package and play without installing (Priority: P1)

The user selects an original distribution, either the preinstalled ZIP or an installer distributed as a ZIP or standalone EXE. The system identifies the format, extracts the required data, and opens the game without running the installer.

**Why this priority**: This is the primary entry point. It avoids installing the original game, dealing with legacy installer compatibility, or preparing assets manually.

**Independent Test**: Import each supported distribution and verify that the same validated payload is available for runtime, without installing anything or modifying the system.

**Acceptance Scenarios**:

1. **Given** a valid pre-installed ZIP, **When** the user selects it, **Then** the system locates and validates `Pool 'm Up.exe` and `Media/PoolEmUp.MSF`.
2. **Given** a supported setup, **When** the user selects it, **Then** the system unpacks the payload statically and produces the same normalized payload without running the setup.
3. **Given** an invalid, unknown or unsafe package, **When** the import occurs, **Then** the system explains the problem and does not execute any content.
4. **Given** a browser, **When** a package is imported, **Then** all processing takes place locally and no game data is sent to the network.

---

### User Story 2 - Play the same version on desktop and browser (Priority: P1)

With validated assets, the user plays in a native window or in the browser, with 640×480 presentation, controls, audio, physics and rules equivalent to the original.

**Why this priority**: The goal of the project is to preserve the game and make it accessible on current platforms.

**Independent Test**: Capture the original game's state, logical frames and audio events for a repeatable scenario. Replay that scenario on Windows and in the browser and compare each result to the original.

**Acceptance Scenarios**:

1. **Given** valid assets, **When** the vertical slice is started, **Then** the table and balls appear and the player can take a shot.
2. **Given** a one- or two-player match, **When** the rules are implemented, **Then** turns, fouls, jokers, score and bonuses follow the documented behavior of the original.
3. **Given** the same replay and payload, **When** run in native and WASM, **Then** the results are equivalent according to recorded tolerances.
4. **Given** unavailability of audio or storage, **When** the game continues, **Then** the system reports the limitation without corrupting the match.

---

### User Story 3 - Reuse the core in other integrations (Priority: P2)

A developer compiles the core to another platform or connects it to another language through a stable interface without rewriting the rules.

**Why this priority**: This supports future frontends and language bindings without delaying the native and web releases.

**Independent Test**: Compile a small client that loads assets, advances the simulation, and reads its state independently of Win32 and MFC.

**Acceptance Scenarios**:

1. **Given** a new backend, **When** it implements the platform interfaces, **Then** it reuses the core without changing the rules.
2. **Given** a binding requested, **When** it uses the public API, **Then** does not access memory or internal core structures.

### User Story 4 - Use visual improvements and quality of life (Priority: P2)

The final release includes a mandatory enhancement phase. Users can generate a local package of AI-upscaled images, choose whether to include it in a build, switch between classic and enhanced visuals, and use modern presentation and accessibility options.

**Why this priority**: Modern display support is required for the final release and follows parity with the original game.

**Independent Test**: Generate the enhancement package from the same assets, run the same replay in classic and enhanced modes, and confirm that changes are limited to presentation and the selected options.

**Acceptance Scenarios**:

1. **Given** valid original assets and an evaluated local model, **When** the user runs the upscaler, **Then** the pipeline generates upscaled images and masks with a provenance and review manifest.
2. **Given** a missing or rejected enhanced asset, **When** the improved mode is used, **Then** the port falls back to the corresponding original asset.
3. **Given** the same replay, **When** run in classical or improved mode, **Then** physics, rules, scoring and final state remain equivalent.
4. **Given** a high-density screen, **When** the user chooses scale 2×/4×, full screen or optional filters, **Then** the ratio 4:3 and legibility are preserved.

### Edge Cases

- ZIP with different root directory, absolute paths, `..`, links, duplicate names or encrypted files.
- Self-extractable setup, unknown installer, truncated payload or variant with different hashes.
- Pre-installed package without MSF, with more than one candidate or with missing assets.
- Very large input, excess files or disproportionate decompression.
- Audio blocked by browser until user gesture; suspended tab; local storage unavailable.
- Numerical differences between original x86, native compilers and WASM.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001** The system MUST accept the preinstalled ZIP and the original installer, either in a ZIP or as a standalone EXE.
- **FR-002** The system MUST identify the format from its contents or signature independently of the file extension or download source.
- **FR-003** The system MUST unpack the installer statically. It MUST NOT run the installer, write to the Windows registry or directory, or otherwise modify the system.
- **FR-004** The system MUST normalize both formats into a payload containing the executable, MSF, and a manifest with provenance and hashes.
- **FR-005** The first release MUST validate the executable against `efc7b17fcc565e9929986f5d12167f494a04bd74304b8dee83843b5bd16b5ce8` and the MSF against `33441825bb32b3aa86b0a373fa70d8b5222c9c20b4ed27cc18200b644452ef5d`.
- **FR-006** The system MUST reject unknown variants with clear instructions until they are analyzed and added to the catalog.
- **FR-007** Import MUST reject path traversal, links, ambiguous duplicates, truncated data, and inputs that exceed size, entry count, or decompression limits.
- **FR-008** Import and gameplay MUST work offline. The browser MUST NOT send the package or assets to a server.
- **FR-009** The repository MUST NOT contain the original game's installers, executables, MSF files, or extracted assets.
- **FR-010** The runtime MUST load assets from the supplied payload without requiring the original installation or pseudocode on the user's computer.
- **FR-011** The game MUST present a logical 640×480 play area and preserve controls, audio, physics, turns, jokers, scoring, and the bonus round.
- **FR-012** The game MUST save settings in platform-specific storage and MUST NOT write them to the Windows directory.
- **FR-013** The legacy score upload MUST remain disabled pending a separate decision. The game MUST NOT contact the legacy service implicitly.
- **FR-014** The core MUST be independent of Win32 and MFC and expose only the public operations needed by the platform hosts.
- **FR-015** Ported behavior MUST be traceable to original addresses or pseudocode and covered by appropriate checks.
- **FR-016** The final release MUST include a local AI pipeline to upscale images and masks by 2× and 4×. The pipeline MUST NOT send assets to external services.
- **FR-017** Native and browser builds MUST support high-resolution presentation while retaining the 640×480 logical simulation, 4:3 aspect ratio, and gameplay geometry.
- **FR-018** The port MUST offer classic and enhanced modes, with per-asset fallback to the original. Including the enhancement package MAY be configurable at build time, and builds without it MUST remain functional.
- **FR-019** Each upscaled asset MUST record its source and output hashes, model and version, parameters, and review status. Derived assets MUST stay out of version control.
- **FR-020** The final release MUST include optional filters, independent volume controls, configurable input, and readability options while preserving default rules and physics.
- **FR-021** Replays run in classic and enhanced modes MUST produce equivalent game states.

### Repository Language

All additions to this repository **MUST** be written in English. This applies to source code and identifiers, comments and docstrings, tests and test descriptions, documentation and specifications, scripts and configuration, file and directory names, and user-facing text and diagnostics. Updates to existing files **MUST** also use English for every added or edited line. Preserve exact external names and verbatim reference data where required for compatibility or traceability.

### Key Entities *(include if feature involves data)*

- **Distribution Package**: Pre-installed ZIP, Setup ZIP or Setup EXE provided by the user.
- **Normalized Game Payload**: validated logical installation, with executable, MSF, version and hashes.
- **Resource Catalog**: MSF entries, types, dimensions, palette, masks and audio.
- **Enhancement Package**: Upscaled images and masks, AI manifest, and review information, generated locally from the validated payload.
- **Game Session**: deterministic match state, players, turn, table, balls, jokers and score.
- **Platform Host**: presentation, input, audio, clock and persistence provided by the native or browser host.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The two formats of MyAbandonware go through the same import tests and produce the known payload without running the setup.
- **SC-002**: The native and browser builds open the vertical slice using only the supplied package, without an original installation.
- **SC-003**: The same set of replays produces equivalent states on both platforms in 100% of registered cases.
- **SC-004**: All malformed test files are rejected without executing code, writing outside the temporary area, or transmitting package data.
- **SC-005**: A complete match of one player and one of two players can be completed without the original executable running.
- **SC-006**: The repository check finds no original game content under version control.
- **SC-007**: The AI pipeline generates the 2× and 4× packages natively, and native and WASM builds can use them. Every upscaled asset has a manifest and a review or documented fallback.
- **SC-008**: All parity replays produce the same final state in classic and enhanced modes. Builds with and without the enhancement package pass the smoke tests.
- **SC-009**: All improvements to FR-020 pass the native/WASM smoke tests, with classic configuration preserved as standard.
- **SC-010** The Windows executable and browser port each complete the FR-027 scenarios with the supplied game data and without running the original executable. Each target has a recorded comparison with the supported release. Unresolved calls, temporary behavior and unexplained differences keep the affected scenario open. Declare full classic parity only when every reachable game path has been accounted for and the comparison record has no outstanding gameplay, visual, audio or input discrepancies on either target.

## Assumptions

- The first supported version is the installation whose hashes have already been recorded. Other variants require catalog entries and dedicated tests.
- The user provides a copy they obtained. The runtime works offline using the supplied package.
- MyAbandonware is the initial reference for both formats. Softonic is an alternative source to be inspected; payloads from different sources are not presumed identical.
- The exact format of the setup and its extractor will be determined by static inspection before implementation.
- The supported original Pool 'm Up release is the behavioral reference for both Windows and the browser.
- Windows native and modern browsers with WASM are the first targets. Additional platforms and bindings require a concrete use case.
- The AI model will be chosen by quality, license and reproducibility, but this pending choice does not make the improvement step optional.
- Builds may omit the improved package to reduce size or accelerate testing; pipeline, enhanced mode and quality-of-life options remain required deliverables.
