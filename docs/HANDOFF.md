# Project Continuation

**Last verified**: 2026-12-19 (native CTest 19/19 after the high-score table and font metrics ports; Emscripten `ninja -C build-wasm` relinked `web/poolup.js`/`web/poolup.wasm`). Same day, later (documentation-only continuation): re-verified native CTest 19/19 unchanged, then traced widget `0x3145` on the Hall of Fame screen and corrected the wrong "back button" assumption - see [Widget 0x3145 is not a back button](#widget-0x3145-is-not-a-back-button--it-is-upload-local-html-export-traced-2026-12-19). Same day, continued further (still documentation-only): fully traced the intro screen `0x2007`'s state machine and corrected a wrong "registry" claim about `0x409e80` - see [Intro screen 0x2007](#intro-screen-0x2007-traced-2026-12-19-continuation-not-ported) and the corrected note under "Screens and menu". Same day, phase 1 started (implementation): the screen target catalog (`0x42ff90`/`0x4302b0`), the generic activation `0x409e40` (`+0xb4` -> `+0xa0`) and the `0x40a4a0` event/item routing tables are ported and covered by `poolup_screen_manager`; the Menu-tab `0x12` sender and item `0x3157` questions are resolved - see [App event routing](reverse-engineering/0x40a4a0-app-events-and-screen-catalog.md). Native CTest 20/20. Same day, phase 2 note (documentation): the intro screen state machine, timings and element index schedule are decoded - see [0x414b80-intro-state-machine.md](reverse-engineering/0x414b80-intro-state-machine.md); the element classes remain open. Same day, phase 1 continued (implementation): the About (0x2001) and Controls (0x2009) screens are drawn from their recovered layouts, the idle menu maps to the real screen 0x200a, and the 0x40a4a0 event effects are ported in `app::AppState` and wired into `GameCoreStub` - see [App event routing](reverse-engineering/0x40a4a0-app-events-and-screen-catalog.md). Native CTest 21/21.

The deliverables are a faithful Windows recompilation and a faithful browser port of the same C++ core recovered from the original program. See the [classic recompilation requirements](../specs/001-cross-platform-port/spec.md#classic-recompilation-requirements). The port, its tests and its build are C++ only. Python appears only inside the Emscripten SDK and in the offline catalog script described under [Analysis tools](#analysis-tools).

**Start here for remaining work:** [porting-guide/00-README-method.md](porting-guide/00-README-method.md) (phased guide; everything needed is in the exe and MSF, never ask for screenshots).

## Next session: read this first

**See [Next task for the next AI](#next-task-for-the-next-ai) below for the remaining work.** For anything else follow the phased guide in [porting-guide/](porting-guide/00-README-method.md). Phases 1-3 and most of 4 are done; the order is (01 screen framework, 02 intro, 03 Hall of Fame, 04 other screens, 05 game screen, 06 rendering and cursors, 07 settings and import, 08 verification).

Rules the previous sessions broke and the user complained about:

- **Never ask the user for screenshots, videos or "what does it look like".** Positions, sizes, layers, bitmap ids, timings, strings and event wiring are all constants in Pool 'm Up\Pool 'm Up.exe and PoolEmUp.MSF. Read them (recipes in the guide README). If a value seems missing, decode the table you have not read yet.
- Only record UNVERIFIED with the address and the way to verify when the code truly cannot answer. Never invent controls, keys, positions, timings or art.
- Tests first, values taken from the exe or MSF, C++ only, native CTest plus the Emscripten build after every change, and update this file and `tasks.md`.
- Last change (2026-12-19): Hall of Fame name entry ported (`name_entry.h`/`.cpp`, `Table::rename`, `Input::take_typed_chars`, `poolup_text_input`). Native CTest 20/20 and WASM relinked. The screen wiring is not covered by a test; phase 3 lists what is left (event 8 handler, line-fit rule from `0x433f70`, caret, widgets `0x3158`-`0x315a`).

## Next task for the next AI

**Wedstrijd screen 0x2008 is ported (2026-12-20, not yet seen by the owner)**: `include/poolup/game/wedstrijd.h`, `src/core/game/wedstrijd.cpp` (`Pager`), tests in `tests/game/wedstrijd_tests.cpp` (`poolup_wedstrijd`, reads the exe: handler `0x414640`, jump table `0x4147c4`, widget pushes of the hook `0x4142e0`) and a click-through test in `game_render_tests.cpp`. Wedstrijd is Dutch for "match/competition": the screen is a 4-page rules/instructions viewer. Page 0 shows the title bitmap 7000 (`wedstrij`); the buttons `0x311b` (next) and `0x3122` (previous) move through pages 1-3 (bitmaps 7001-7003, all named `wedinstr`, 418 x 235 at (0x6f,0x4c)). Reached by menu item `0x314f` (event `0x5e`). Native CTest 23/23, WASM relinked. **Unverified**: the page counter persists while the screen object is reused (the port keeps it across visits; the original's screen lifetime was not traced), the button highlight stays after a click because the port has no hover-leave tracking (`0x42bad0`), and no frame was compared with the original.

Remaining work, in order: the About credits (`0x40d080`, uses `intro31`/`32`/`41`/`42`: same element classes as the intro, see `include/poolup/game/intro.h`, colour key 0x86 in `decode_bitmap`), then phases 5 (game screen), 6 (rendering and cursors), 7 (settings and installer import, T005-T009) and 8 (parity comparison, T025) of `porting-guide/`, then the enhancement tasks T026-T030 and the final review T031.

Rules that still apply (from `AGENTS.md` and the constitution): C++ only, no Python tests, never invent controls, positions, timings or art; if the code cannot answer, record the address and how to verify it and leave the task open; never ask the owner for screenshots of values that are in the exe or MSF; no commit or push unless the owner asks; keep game files and derived assets out of version control. Build tools: `. .\docs\toolchain-env.ps1`; the VS-bundled git is at `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe` (git is not on PATH). Run in the browser: the web folder is served with `python -m http.server 8765 --directory web` (emsdk python, see `.claude/launch.json`) and the game starts on the intro.

## Honest status

The game that runs today is a **prototype shell**, not a recompilation. The asset pipeline and parts of the physics and rules are recovered from the binary. The shell that hosts them, `src/core/game/game_core_stub.cpp`, was written for the port and does not come from the original. Do not count anything it does as recovered behavior.

| Area | State | Evidence |
| --- | --- | --- |
| ZIP import, inflate, SHA-256 | Working | `poolup_zip_security`, `poolup_sha256` |
| MSF catalog, RCX palette, RIW, RAX, RWAV | Working against the original MSF | `poolup_resources` compares pixel, mask and PCM hashes |
| Physics (`0x40db10`, `0x40df90`, `0x40e160`, `0x40e4a0`, `0x40e740`, `0x40ea40`, `0x4157a0`) | Translated, not yet compared with the running original | `poolup_physics` |
| Rules: mode 0 plus single-player and diamond-rack scenarios (`0x403f50`, `0x404280`, `0x404ac0`, `0x404950`, `0x405190`, `0x40c100`, `0x40f2f0`) | Translated, not yet compared with the running original | `poolup_rules` |
| Main loop, screens, transitions | Screen switching (`0x42af50`, `0x42b0a0`), the target catalog (`0x42ff90`/`0x4302b0`), the `0x409e40` activation and the `0x40a4a0` routing tables are ported, and `game_core_stub` now keeps its screens in the real `ScreenManager` (each as a `StubScreen` carrying the prototype content). The real screen classes other than the menu furniture are still **invented**. The menu furniture of `0x410c20` and the widget framework it rests on are ported | `poolup_widget`, `poolup_screen_manager`. Port the real screen classes (phases 2-4) |
| Menu input | Ported mouse flow through the Menu tab 0x311c, panel `0x413460`/`0x413eb0` and app events `0x40a4a0` (event 0x15 items, 0x12 toggle, 0x1a hide). The invented keyboard keys (N, Enter, C, 1, 2, S, M) are removed. P and Q of the game screen remain | `poolup_widget`, `poolup_game` |
| Shot input | Recovered cue widget state machine (`0x40bbf0`, `0x40ba50`, `0x40baa0`, `0x42fc60`): ball in hand, aim, charge, stroke, shot, with the table rectangle and the table calls that start aiming and ball in hand | `poolup_cue_control`. Not yet compared with the running original |
| Ball drawing | Recovered 15 × 15 textured sprites with visual rotation and the original alpha blend, plus the per-ball shadow and highlight (`0x40f760`, `0x40f8e0`) in layer order. Pocket handling is recovered: the original reparents under drawable widget `0x3074`, removes the shadow/highlight, and skips child drawing. The shared prototype renderer now omits balls with a positive pocket value and uses the recovered reverse insertion order for equal layers; runtime comparison is pending | `poolup_ball_sprite`, `poolup_table_layout`. Not yet compared with the running original |
| Cue | Cue sprite ported (`0x402050`, `0x402420`, `0x4026f0`) and drawn in states 5 to 7. Its bitmap row order is recovered (see [Bitmap row order](#bitmap-row-order)). Its layer and hide rule are **provisional**. The invented turn marker was removed |
| Game panel, score, fouls | Ported (`0x4094b0`, `0x4099d0`, `0x409bd0`, number widget `0x416b80`–`0x417360`, penalty `0x40b930`). See [Game panel](#game-panel-ported-2026-12-12-not-yet-compared-with-the-original) | `poolup_game_panel`. Not yet compared with the running original | `poolup_cue_sprite`. Not yet compared with the running original |
| Cursors | Original cursors read from `Pool 'm Up.exe` resources (`0x42df80`): 0x6f in aim and charge, 0x6b on the hovered Menu tab, default arrow otherwise. Ball-in-hand 0x69/0x6a wait for their widgets. See [Cursors](#cursors-ported-2026-12-12-not-yet-compared-with-the-original) | `poolup_pe_resources`, `poolup_cursor`. Not yet compared with the running original |
| Audio effect selection | Recovered event to effect mapping of the game screen (`0x408530`, `0x4099d0`), channel arbitration (`0x4093c0`, `0x418e60`) and game screen music (`+0xf4`, bonus timer 0x4f). Not yet compared with the original | `poolup_game_sound`. See [Sound effects](#sound-effects-ported-2026-12-12-not-yet-compared-with-the-original) |
| Settings | Platform storage adapter; contents not yet compared | Original reads `poolemup.ini` in `0x409e80`; a *different*, exe-basename `.ini` (via the default profile path of `0x42dc10`) is read from `0x40c3d0` only as a `MediaPath` fallback — see the correction below |
| Setup installer import | Not started | T005, T006, T008, T009 |

The menu background and table image already come from `PoolEmUp.MSF`. Every other element listed as invented must be replaced by recovered code, not refined.

## Build and test

- Portable toolchain in `C:\Users\Public\poolup-toolchain`: Ninja 1.13.2, CMake 4.5.1, GCC 16.2.0 (MinGW-w64 UCRT), Emscripten 7.0.3. See [toolchain.md](toolchain.md).
- `docs\toolchain-env.ps1` adds the toolchain to `PATH` for the session.
- `build.bat` configures, compiles and runs CTest. `run.bat` opens the native prototype.
- The toolchain path cannot contain spaces because of a MinGW linker bug with `default-manifest.o`.
- On 2026-12-19 (later, phase 2 third pass) all 22 native CTest suites passed, including `poolup_intro`, and `ninja -C build-wasm` relinked. Earlier the same day, all 21 native CTest suites passed: `poolup_zip_security`, `poolup_sha256`, `poolup_resources`, `poolup_pe_resources`, `poolup_game`, `poolup_aim`, `poolup_physics`, `poolup_rules`, `poolup_game_panel`, `poolup_game_sound`, `poolup_cursor`, `poolup_ball_sprite`, `poolup_cue_control`, `poolup_table_layout`, `poolup_cue_sprite`, `poolup_high_score`, `poolup_font`, `poolup_widget`, `poolup_screen_manager`, `poolup_app_events` and `poolup_name_entry`. The screen-manager test checks lifecycle order derived from x86; its fake screens do not establish runtime parity. Passing suites do not establish parity with the original.
- The WebAssembly module was last confirmed to load in Node on 2026-12-07. On 2026-12-12 it compiled and the browser showed the rails, pockets, textured balls with shadows and highlights, and the rotated cue following the mouse in four directions. After the row order fix the same day, the browser showed the textured cue horizontal for aim angle 0 and diagonal for a lower-left cursor. After the panel port, it showed the name, `0 out of 00`, `00000` and message 0x1396; a cue-ball scratch then switched the panel to player 2, showed message 5012 dithered in the red palette and added the white ball icon. In this continuation, `screen_manager.cpp` compiled for the Emscripten core library, but the final `poolup_web` link was interrupted before completion.

## Removed Python checks

On 2026-12-12 every Python script under `tests/reference/` was moved out of the repository into the local, ignored `_analysis/` directory:

- `_analysis/discarded-synthetic-tests/`: 28 scripts that modeled menus, rules, physics, audio, replays and other game behavior from the Readme and the prototype. They contained no evidence from the original program.
- `_analysis/discarded-python-reference-checks/`: 6 format checks for MSF, images, audio, hashes, ZIP and inflate. `poolup_resources`, `poolup_sha256` and `poolup_zip_security` already cover them in C++.

None of these scripts counts as verification for any task.

## Recovered engine facts

These facts come from the pseudocode and the disassembly. They describe translated code that still needs comparison with the running original under FR-027.

### Architecture

- MFC with GDI and 8 bpp DIBs. The game does not use DirectX.
- Audio through WINMM `waveOut` and `mmio`.
- Configuration through INI files and the registry.
- Resources are loaded by literal identifier through `0x41d190`.
- Screens identified by asset anchor: menu `0x410c20`, menu buttons `0x413460`, Hall of Fame `0x417580`, table `0x4099d0` and `0x4094b0`, cue `0x402050`.
- See [00-overview.md](decompilation/00-overview.md) and [01-catalog-and-naming.md](decompilation/01-catalog-and-naming.md).

### Aim

- `0x402420` converts radians to `45 - rad * 180 / π`.
- `0x4026f0` draws one of four bitmaps pre-rotated by 90°, using an angle normalized to [-45, +45] and a quadrant. It is ported in `cue_sprite.cpp` (see [Cue sprite](#cue-sprite-ported-not-yet-compared-with-the-original)).

### Cue sprite (ported; not yet compared with the original)

- `0x402050` builds four sources: newcue1..4 (ids 4000 to 4003) drawn with masks 4010 to 4013 (mode 8) over newcuebl (4020, all index 0xcb, black). It keeps the 16-bit palette at `+0xa5` and the diagonal `sqrt(w² + h²)` at `+0x80`.
- `0x402420` re-renders only when the angle changes (`+0x84`). The render angle is `45 - rad·180/3.14159265`. The widget origin is `ftol(cos·(diag/2 + L) + x - W/2 + 0.5)`, and the same with sin for y.
- `0x4026f0` rotates with three shears: x by `tan(θ/2)`, y by `sin θ`, x by `tan(θ/2)`. Each step uses 1/64 sub-pixels. The colour key is the first black palette index (`0x41c3c0`, exact match). Pass 1 builds 24-bit colour and a 0..63 alpha from the key. Pass 3 maps RGB565 through the inverse table. `0x4360fb` is the CRT `floor` (control word `0x173f`, round down).
- Row order: see [Bitmap row order](#bitmap-row-order). The composed source is kept in RIW file order, which is the bottom-up memory order that `0x4026f0` rotates. Aim angle 0 renders at +45° and lays newcue1 horizontal.
- Open points:
  - Layer. The cue is drawn after the rails. The cue widget layer is not traced.
  - Hide rule. The cue is shown only in states 5 to 7. When the original calls vtable `+0x7c(0)` is not traced.
- Code: `cue_sprite.cpp`, tested by `poolup_cue_sprite`.

### Bitmap row order

Recovered on 2026-12-12 from the loaders and the blitter, and checked against the MSF data.

- Every bitmap object keeps its rows bottom-up. `0x41e5f0` sets `+0xb = 1` for both the DIB section and the plain buffer, and `0x41ea30` reads screen row y from memory row `H - 1 - y`. `0x41e8d0` and `0x41e900` are lock and unlock; nothing clears `+0xb`.
- RIW (`0x41d670`): the rows are read in file order, then flipped by `0x423c60` only when `(height < 0) != +0xb`. Every RIW checked has a negative height (poolgame 1000, rail 2000, ball 3000, cue 4000–4003 and newcuebl 4020), so its file rows are already the bottom-up memory rows (the last file row is the top of the screen). `decode_riw` reports this as `bottom_up`.
- RAX (`0x41d000`): the height sign is dropped and the rows are kept in file order. `0x41d120` and the mode 8 blit read them top-down. `decode_rax` now always reports `bottom_up = false`.
- Mode 8 blit (`0x41f350`, setup at lines 314–329 of the pseudocode, case 8 at line 1285): a bottom-up source starts at memory row `H - 1 - y` and walks backwards, while the mask pointer starts at row `y` and walks forwards. Screen row v therefore uses RIW file row `H - 1 - v` with mask row v.
- Data check: in file order the cue masks 4010–4013 cover their bitmaps in 33,770 of 38,416 pixels, and in the paired order in 37,972. The asymmetric table masks agree the same way (pockets 2020, 2030, 2035, 2045 and rail 2002). `poolup_cue_sprite` and `poolup_table_layout` assert this.
- Ball sprite: `0x401160` creates the 15 × 15 bitmap through `0x41d230` → `0x41e4c0` (bottom-up). `0x401400` writes memory row r. Mask 3260 is a mask object (vtable `0x454664`) read top-down. Screen row v shows memory row `14 - v` with mask row v (`ball_sprite_memory_row`).
- The prototype previously paired the cue mask with the wrong rows and flipped the result. The cue had the right shape, but most of its pixels were the newcue1 background. The table, shadow and highlight masks were also paired with the wrong rows.
- `0x41b8b0`, named in earlier notes as the bitmap loader, is a call instruction inside `0x41b870`, not a function.

### Shot control (ported; not yet compared with the original)

- The cue is a widget class (constructor `0x40b730`, vtable `0x4520ac`). The table creates one per player (`0x403d9d` id `0x301d`, `0x403e00` id `0x301e`) as a child at (0, 0) with its parent's size.
- Slots: `+0x84` mouse down `0x40ba50`, `+0x88` mouse up `0x40baa0`, `+0x8c` mouse move `0x42fc60` (hover flag `+0x6d`), `+0x9c` update `0x40bbf0`, `+0xd4` set state, `+0xe0` begin aiming `0x40b9a0` (state 5 plus a forced update), `+0xe4` state 0. Time is `GetTickCount` (`0x425680`).
- State 5, aim: only while hovering or forced. The offsets are `dx, dy = cursor - ftol(ball + 0.5)` (16-bit). If `dy == 0`, the angle is π when `dx >= 0` and 0 otherwise. Otherwise it is `atan(dx / -dy) + π·(dy > 0 ? 1.5 : 0.5)`, with π = 3.14159265. The tip length is 12. Event `0x33`.
- Mouse down in state 5 starts state 6, charging. The length is `(t·63)·0.001f + 12`, clamped to 75. When the cursor leaves the widget, it returns to state 5 with length 12.
- Mouse up must hit the widget rectangle (`0x4053a0`). In state 6 it stores the pull length P and starts state 7, the stroke: `L = P - t·P·0.01f`. When L ≤ 7.5 the shot fires once: event `0x2f` with force `(P - 12)·14` (0 to 882) and shot counter `+0xb0`. When L ≤ 0 the cue goes to state 0 and sends event `0x30`.
- Widget rectangle (2026-12-12): the game screen creates table object 0x301c at (0x33, 0x14), size 0x220 × 0x12f (`0x407bb2..0x407bcb`). Its widget keeps left/top/right/bottom (`0x419530`: right = x + w). The cue is a child at (0, 0) with the same size (`0x403d7e..0x403d9d`); the hit test `0x4053a0` adds the parent offsets (`0x419fb0`) and includes the right and bottom edges, so the cue rectangle is (51, 20)–(595, 323). The cursor is read in window client coordinates (`0x4256f0` uses the root window through vtable `+0x70`). The mouse button reaches the cue only inside that rectangle, and the cue keeps the capture (`0x46aae0`) until release. Assumed: the game screen sits at the window origin.
- Ball in hand, state 1 (2026-12-12). `+0xdc` = `0x40b980(placement)` sets state 1 and `+0xd0`. The update `0x40beab` runs while hovering or forced: cursor 0x69, then the cursor is clamped and simulator ball 0 is moved with ball vtable `+0x10` = `0x40d7c0` (teleport), then event 0x34.
  - Placement 1 (behind the head string): x in [445, 552], y in [62, 278] (`0x40b6c0`: ftol(445), ftol(7.5 + 55), ftol(560 − 7.5), ftol(286 − 7.5)).
  - Placement 0 (whole table): x below 83 + 7.5 becomes ftol(90.5) = 90; x above 561 − 7.5 becomes 553 (`0x40b630`: 0x53, 0x231).
  - Placement 2: x = ftol(445.0f).
  - Mouse up in state 1 (`0x40bb4d`) sends 0x42 only when `0x40f030(0)` passes: every other active ball (state not 0 or 1) must be farther than 15 (distance squared > 4 · 56.25).
- Calls from the table (`+0xdc` ball in hand, `+0xe0` aim), ported in `rules.cpp` as `CueCommand`:
  - `0x404aa9` end of new rack: current player, placement 1.
  - Mode 0 `0x4046bb` (phases 0 and 9 after the switch): new player, placement 0. `0x404783` (phases 1, 7, 8): new player aims. `0x4047d5` (phases 5, 6): current player aims.
  - Solo `0x404510` (phases 0, 1, 7, 8) and `0x4045ac` (5, 6): aim. `0x404554` (phase 9): placement 2.
  - Diamond `0x4045ac` via `0x404591` (phases 0, 5): aim. `0x404406` (phase 9): placement 2.
  - Event 0x42 (`0x404045`): 0x31, then the current player aims.
  - Ported 2026-12-18: the `+0xe8`/`+0xf0` bonus offer (`0x40c170`, state 2, event 0x4d) defers the foul switch, and dispatcher cases 0x3b (`0x40406e`, `assign_special_ball`) and 0x3c (`0x404096`, the deferred switch) complete it. `keep_turn_on_foul` was removed. The offer dialog is ported too; see parity item 8.
- Verified in the browser on 2026-12-12: a new rack gives the hand cursor; the ball follows the cursor clamped to x 445; a click places it and starts aiming; after a shot without contact the other player places on the whole table; a drop on the rack is refused; off the table the cursor is the arrow.
- Open points: state 3 (joker pick, `0x40c038`); the port keeps one cue widget for both players.
- Code: `cue_control.cpp`, tested by `poolup_cue_control`; `Simulator::can_place`, tested by `poolup_physics`; cue commands tested by `poolup_rules`.

### Table pieces (ported; not yet compared with the original)

- The table widget is created at `0x407c5b` through `0x40f4d0`: id `0x301f`, position (0x33, 0x14), layer 2, size 0x220 × 0x12f. Physics uses screen coordinates (left rail at 83 ≈ 0x33 + 33).
- Its constructor creates bitmap children with `0x41af70`(id, bitmap, x, y, layer, 0, 0, parent), at positions relative to the table:
  - Rails: bitmaps 2000–2003 at `0x45282c`, x at `0x45283c`, y at `0x45284c`, layers 0x5a–0x5d.
  - Pockets: bitmaps 2020, 2025, 2030, 2035, 2040 and 2045 at `0x45285c`, x at `0x452874`, y at `0x45288c`, layers 6–11.
- Balls take layers 0x3e and below (`0x40f760`), so pockets draw under them and rails over them.
- `0x40f760` also gives each ball a shadow child (3310 with mask 3311, layer `0x0b + n`) and a highlight child (3300 with mask 3301, layer `0x3f + n`). Ball `n` itself is at layer `0x3e - n`.
- `0x40f8e0` moves them each frame from the ball widget's absolute top-left `(x, y)`:
  - shadow at `(x + (30x - 12610)/1888, y + (30y - 6705)/948)`;
  - highlight at `(x + (17330 - 30x)/1888 + 2, y + (8601 - 30y)/948 + 2)`.
  - The divisions are magic multiplications (`0x22b63cbf >> 40`, `0x8a42f871 >> 41`). The tests show they equal C division over the screen range.
- When a ball's pocket field `+0xb4` changes to a positive value, the x86 path in `0x40f8e0` reparents it under widget `0x3074`, nests other balls with the same pocket value under it, and removes its shadow and highlight widgets. The ball is not directly hidden by a visibility flag: bitmap widget drawing returns without traversing children, so reparenting under `0x3074` hides it in the draw path. See [pocket transition note](reverse-engineering/0x40f8e0-pocketed-ball-renderer.md).
- Ported in `table_layout.h` and tested by `poolup_table_layout`. The prototype draws all table children sorted by layer.
- Equal-layer order is recovered statically: the table constructor creates pocket 2045 before `0x40f760` adds ball 0 shadow, both at layer 11. The new shadow is visited first; the older pocket is painted afterward and overlays it where their pixels overlap. Verify this visible stacking against the original.
- Masks: the RIW header names its RAX mask (`0x41d670`). When byte 0xe has bit 3, the mask id is `byte[0xf] · 100 + byte[0x10]`. Masked bitmaps blend through draw mode 8. The middle pockets have no mask.
- Code: `table_layout.h`, tested by `poolup_table_layout` against the executable's bytes and the MSF headers.

### Physics

- Processor class gate `0x425730`: `GetSystemInfo` `dwProcessorType` 386 returns `0x40000`, 486 returns `0x80000`, 586 returns `0x100000` and anything else returns 0. On 2026-12-12 a 32-bit process on this machine (Windows 11) received 586, while a 64-bit process received 8664. The original is a 32-bit program, so every `>= 0x100000` test takes its second branch. That branch gives 0.0005 s substeps (`0x40da2d`), a random impulse scale of 2000 (`0x40e2ec`), a magnetic factor of ×8 (`0x40e91b`, `0x40f225`) and `ball+0xa8 = 1` (`0x40d60c`). Until this date the port took the other branch (0.001 s, 1000, ×4) and treated `ball+0xa8` as always false. Both are now corrected.
- `0x40df90` tick: fixed 0.0005 s substeps, sleep detection through `previous_time = -1`, and state normalization when motion stops.
- `0x40e160` substep: O(n²) pair phase that skips states 0 and 1 and latches the contact number at `sim+0x6c`. A special ball in state 5 hit by the cue ball receives a force of `(±vy, ∓vx) * 2000` and emits event `0x47`. The integration phase runs `0x40e4a0`, then vtable+8 (`0x40d6c0`: visual rotation and `0x415710` for velocity) and `0x415750` for position, and skips states 0, 3 and 4.
- `0x40e740` contact spring: `curve((dist / 2)²) * delta * 0.5`, applied symmetrically, emitting event `0x35` with a latch. A special ball in state 3 hit by the cue ball respots through `0x40f150` and emits `0x48`. Magnetic attraction is `R² * 660000 * 8 / (|d| · d²)` and emits `0x49`.
- `0x40ea40` rails and pockets: mirrored around (322, 170.5), rails at 83, 54, 561 and 287, pocket triggers 1 to 6, mouth radius 18 at the corners and 14 at the sides. A ball that settles in a pocket is moved to (0, 0) through `0x40d7c0`.
- `0x40db10` rack: order `[7,15,4,12,14,11,10,2,6,3,8,13,9,5,1,0]` from the table at `0x45269c`. The cue ball starts at (445, 170). The triangle uses step `(float)(√166.859375 + 0.9999 + 0.25)` and jitter `((rand() % 1000) * 0.001 - 0.5) * 0.1` with the CRT LCG (`214013`, `2531011`). The five `rand()` calls made by the ball builder are reproduced.
- `0x4157a0` and `0x415a90` force table: 20,000 samples, scale `N / R²`, `r_i = √(i · R² / N)` in single precision, `u = (7.5 / 2^(1/6)) / r_i`, entry `((12u⁶ - 6) · 1e6 · u⁶) / r_i²`, `table[0] = table[1]` and `table[N + 1] = 0`.
- `0x40f2f0` ball types: 0 becomes state 3 (respot), 1 becomes state 4 (magnetic), 2 becomes state 5 (random impulse).
- Dead code: `0x415650` (gravity and drag through `pow`, vtable+4, no callers).
- Visual rotation, ported in `Ball::advance_velocity`. `0x40d6c0` (vtable+8) runs when `ball+0xa8` is set and the force is not (0, 0). It sets the angle `+0x9c = |pos - anchor| · 0x46a968`, where `0x46a968 = (float)(1 / 7.5)` is set at `0x40d370`. It then multiplies `+0x44` in place by the rotation around `+0x90..+0x98`, and runs `0x415710`. Finally it sets the axis to `(vy, -vx, 0)`, the angle to 0 and the anchor `+0xa0/+0xa4` to the position.
- The constructor `0x40d4b0` leaves `+0x44` as type 0 (identity). It sets the axis to `(r5 % 100 + 1, r4 % 100, r3 % 100)` and the anchor to `(r2 % 1000 - 500, r1 % 1000 - 500)`, so every ball starts at a random orientation.
- `0x40d7c0` (teleport, not gated by `+0xa8`) writes `(dy, -dx, |d| · k)` into `+0x90..+0x98` and 0 into `+0x9c`. The rotation it builds therefore has angle 0 and leaves `+0x44` unchanged. `0x40d880` is a vector copy, so the teleport assigns the position.
- Matrix library (`orientation.cpp`): a 4 × 4 float matrix with a type word at `+0x44`. The ball uses only type 0 (identity) and type 2 (rotation). `0x4054a0` builds the rotation from axis and angle (Rodrigues, with the float stores of the original). `0x405780` and `0x406840` compute `a · b`; for types (2, 2) they call `0x406280`, whose x87 summation order is preserved.

### Ball renderer (ported; not yet compared with the original)

- `0x401a10` frees `ball+0xac` and allocates a 0x8100-byte (256 × 129) texture. It loads ID `0xc58` (3160) when `ball+0x84 == 5`, otherwise the ID at `0x45157c + 2 * ball+0x80`: 3000, 3010, … 3150 for balls 0 to 15.
- `0x401b10` loads the shared tables once: IDs 3200 (0x20400 bytes), 3210 (900), 3220, 3230, 3240 and 3250 (0x3c each), and 3260 into a 15 × 15 bitmap created by `0x41cce0`.
- `0x401650` orientation. It reads the rotation matrix `m` (rows of 4 floats) from `0x40d8a0`, which composes `ball+0x44` with the pending rotation. `0x435f60` is `asin` (MSVC `_CIasin`). The formulas below use x87 double precision (control word `0x27f`):
  - `a = m00 == 0 ? π/2 : atan(m02 / m00)`
  - `b = asin(-m01)` when `m00 >= 0`. Otherwise `b = π - asin(-m01)` when `m01 < 0`, and `b = -π - asin(-m01)` when `m01 >= 0`.
  - `c = π/2` when `m11 == 0`. It is `atan(m21 / m11)` when `m00 != 0` and `m20 * m02 / m00 <= m22`. Otherwise `q = m21 / m11` and `c = atan(q) + π` when `q < 0`, or `atan(q) - π` when `q >= 0`.
  - Each negative angle gets `2π` added. Then `+0x88 = ftol(c * 256 / 2π)`, `+0x8c = ftol(a * 256 / 2π)` and `+0x90 = ftol(b * 256 / 2π)`. A change sets the dirty flag `+0xa0`.
  - The sprite moves to `(ftol(x - 7), ftol(y - 7))` through vtable+0x68.
- `0x401400` samples `texture[T[T[P[i] + o8c] + o90] + o88]` row by row inside the bounds at `+0xa4/+0xa8`, where `T` is ID 3200 and `P` is ID 3210. The texture is 256 columns by 129 rows. Adding `o88` can cross into the next row, and the port reproduces that.
- `0x401160` builds the sprite with group `+0x84`. A negative group is derived from the number: 0 → 1, 1–7 → 2, 8 → 4, 9–15 → 3. It then calls `0x401910(8)`: draw mode 8, row bounds 3220/3230 and alpha mask 3260. Draw mode 1 uses row bounds 3240/3250 and color key `0xfd`. Mask 3260 holds 6-bit alpha: `0x3f` inside the ball, with `0x0f` and `0x3d` on 16 rim pixels.
- Draw mode 8 alpha blit, ported as `blend_alpha_index`. The call chain is `0x41b260` → bitmap vtable `0x454694` (`+0x14 = 0x41e090`) → `0x41f300` → `0x41f100` → `0x41f350`, case 8, with an 8-bit target. Alpha 0 keeps the destination and `0x3f` copies the source. Any other alpha gives `inverse[W[a][src] + W[0x3f - a][dst]]`. Both tables belong to the global palette object (`0x41ca60`, created from RCX 100 by `0x41ba00` and `0x41be40`): `+0x1c` is the 0x10000-byte inverse table from RGB565 to the nearest index, which `0x41bf90` rebuilds when the RCX lacks it, and `+0x24` is the 0x8000-byte table of RGB565 words weighted by alpha (64 × 256). RCX 100 is 0x18302 bytes and carries both. The prototype maps the RGBA destination back to its exact palette index before blending.
- Code: `ball_sprite.cpp` and `orientation.cpp`, tested by `poolup_ball_sprite`, which also checks tables 3200–3260 of the original MSF. The prototype draws the sprites in place of the old circles.
- Open:
  - Destination of the alpha blit: the 4-pixel loop reads the destination from one pointer (`puVar33`) and writes through another (`param_16`). The port assumes they are the same frame, so balls drawn later blend over earlier ones. If the original reads a clean background layer instead, overlapping rims differ. To verify, trace the arguments that `0x41f100` passes to `0x41f350`.
  - The palette remap branch of `0x401400` is not ported. It runs when sprite dirty flag `+0xb1` is set and maps texels through the 4-5-4 inverse color table of `0x41ca60`; the exact setter/call chain remains to be documented.
  - The original x86 path reparents a pocketed ball under `0x3074` and removes its shadow/highlight. The widget renderer at `0x419600` draws a bitmap widget and returns without traversing children; because `0x3074` is a bitmap widget (`0x454390`, `0x402020`), its child ball is omitted from rendering. `game_core_stub.cpp` now mirrors that by skipping balls whose pocket value is positive, and sorts equal-layer items in reverse insertion order. Runtime comparison is pending.
  - See the [pocket transition note](reverse-engineering/0x40f8e0-pocketed-ball-renderer.md) for the x86 branch in `0x40f8e0` (including the `0x40fa1b` pocket-widget lookup) and the child-skipping draw path at `0x419600`. The caller of `0x40f8e0` is not traced.

### Rules

- Event chain: `0x419390` dispatch, thunk `0x401ee0`, table handler `0x403f50` with jump table `0x404190` for events `0x2f` to `0x42`.
- Event `0x2f` shot: cue ball velocity `(-cos(angle) · force, -sin(angle) · force)`. How the original produces `angle` and `force` from mouse input is **not recovered**.
- `0x404ac0` pocketing: an open table assigns groups and emits `0x3d`. The player's own ball keeps the turn (5, 6). An opponent ball is a foul (7, 8, event `0x39`). Scratch is 9. The 8-ball counts only in the called pocket.
- `0x404280` end of shot, jump table `0x404860`: no pocketed ball passes the turn (`0x3f`). A foul or scratch switches the turn (`0x43` with `0x44` or `0x31`) and respots the cue ball. The 8-ball pocket is called when the panel closes 7 balls, using `(pocket + 2) % 6 + 1` with a guard against the opponent's called pocket.
- `0x404950` new rack: three different bonus pockets from 1 to 6, rotated by `(v % 6) + 1` without consuming `rand()`, for three `rand()` calls per rack. Groups are cleared. A ball pocketed in a bonus pocket consumes the mark and emits `0x3a` and a negative `0x38`.
- `0x405190` first contact: in a shot, hitting an opponent ball first, or the 8-ball without a called pocket outside phases 0 and 1, is an immediate foul (phase 9 in mode 0, event `0x3f`). A legal contact advances 0→1, 2→3, 5→6 and 7→8. Only the first contact counts.
- `0x40c100` panels: group count and called-pocket 8-ball count, exposed through `winner_by_eight()`. Panel `+0xe8` (`0x40b9d0`, held bonus count) is `PlayerPanel::held_bonus_count()`, and `+0xf0` (`0x40c170`) is `Match::begin_bonus_choice()`.
- `poolup_rules` also covers single-player and diamond-rack scenarios.

## Fixes made to the infrastructure

- `CMakeLists.txt`: `INTERFACE` libraries replaced by real `STATIC` libraries, with static MinGW linking.
- `inflate.cpp` `build_huffman_codes`: code vectors were compacted while `decode_symbol` returned the vector index as the symbol. They now have one entry per symbol. The game ZIP now extracts 2,395,028 bytes into the 6,667,477-byte `PoolEmUp.MSF`, identical byte for byte.
- SHA-256: `sha256_k` repeated the first 8 constants. It now holds the 64 FIPS 180-4 constants and is tested against the official vectors and the FR-005 MSF fingerprint.
- `-DPOOLUP_INFLATE_DEBUG` enables inflate diagnostics. Release builds compile it out.

## Analysis tools

`scripts/analysis/scan_functions.py` regenerates `docs/decompilation/catalog/` from the local Ghidra export. It is an offline analysis helper, not part of the port or its tests. Python is also used internally by Emscripten, which the WebAssembly build cannot avoid.

## Session notes (2026-12-12)

Work of the last session, in commit order on `main`:

- `5943af4`: draw-mode-8 alpha blend for ball sprites.
- `0dc726f`: cue shot control state machine, table rails and pockets.
- `3539b5e`: cue sprite renderer (source composition, placement, three-shear rotation).
- `bcaa26d`: ball shadows and highlights, table children drawn in layer order.
- Uncommitted: [bitmap row order](#bitmap-row-order) recovered and applied to the cue source, table pieces, shadows, highlights and ball sprites. The `poolup_game` frame hash changed to `0x7adfb94c` (a prototype frame, not an original capture).
- Uncommitted: [game panel](#game-panel-ported-2026-12-12-not-yet-compared-with-the-original), foul penalties and 24 bpp dithering.
- Uncommitted: table mode from the one-player flag. `0x409e80` sets the application flag `+0xe4 = 1` and does not read it from `poolemup.ini`. The game screen (`0x407b6a..0x407c04`) reads option 0xb (default 1) and creates the table object `0x403c00` in mode 1 for one player (`0x407bc2`) or mode 0 for two (`0x407bfb`). The prototype always created mode 0 and saved the player count; `start_table` now builds a new `Match` through `rules::table_mode_for` and the player count is no longer persisted (old 3-byte settings blobs are still read). Ball in hand after a foul was checked against the x86 and was already faithful: mode 0 gives the new player placement 0 (`0x4046b1` pushes `ebx = 0`: the whole table, x in [90, 553], y in [62, 278], no overlap with other balls), and solo mode gives placement 2 after a scratch (`0x404550`: x fixed at 445, y in [62, 278]). `poolup_rules` tests both; all 15 CTest suites passed, the WASM built, and the browser log showed `Table started (mode 1, 1 player(s))`.
- Uncommitted implementation: `GameCoreStub::render_table` now hides balls with a positive pocket value, matching the original reparent-under-bitmap child-skip path (`0x40f8e0`, `0x419600`), and paints equal-layer siblings in reverse insertion order (`0x41a200`). Native `ninja -C build` and WASM `ninja -C build-wasm` succeeded. The first WASM link initialized the Emscripten sysroot cache in `build-wasm/emcache` (including 1,075 libc inputs); subsequent links finish normally. Emscripten reports a nonfatal Binaryen 134/133 version warning. No CTest suites were run for this change.
- Uncommitted implementation (same day, later): fixed the two single-player bugs above — the joker explosion animation/widget-hide (`FUN_004100a0`, `Ball::exploded`) and the called-pocket table marker (`FUN_00410630`, `called_pocket_markers_`). See the updated entries under [Single-player gaps](#single-player-gaps-reported-by-the-user-2026-12-12-report-first-two-fixed-2026-12-12). Native `ninja -C build` and `ctest --test-dir build` both passed (17/17); `poolup_widget` and `poolup_screen_manager` (the menu/screen-lifecycle suites) were not touched by this change and still pass, confirming the menu is unaffected. The WASM build and a live-executable comparison were not run for this change.
- Uncommitted implementation (same day, later again): three native-host (`apps/native/main.cpp`) and startup fixes, reported by the user testing the native build directly:
  - **Flicker**: `Win32Framebuffer::present()` drew `FillRect` then `StretchDIBits` straight to the window DC with no double buffering, flashing black every frame. Fixed with an off-screen back buffer (`CreateCompatibleDC`/`CreateCompatibleBitmap`) composed then `BitBlt` in one shot. Platform/host rendering, not game logic (Constitution Principle II).
  - **Colour speckles on every bitmap** (confirmed by the user to be native-only: "o wasm não tem esse bug de cor"): `StretchDIBits` defaults to `BLACKONWHITE`, a legacy 1-bpp-oriented stretch mode; on any client size other than exactly 640 × 480 it corrupts colour (visible as scattered magenta/cyan/green pixels, confirmed absent from the extracted MSF source art at the same coordinates). Fixed with `SetStretchBltMode(back_dc_, HALFTONE)` + the required `SetBrushOrgEx` before `StretchDIBits`. Platform/host rendering, not game logic.
  - **Clicks missed their target whenever the client area was not exactly 640 × 480**: `Win32Input::on_mouse_move` stored the raw client-pixel coordinates, but every widget rect (`menu_root_`, the cue, hit tests) is defined in logical 640 × 480 space; `present()` already letterbox-scales the frame to fit the client, so the two spaces drifted apart on anything but an exact 640 × 480 client. Fixed by giving `Win32Input` the `HWND` and logical size and undoing the same scale/offset formula `present()` uses, in `on_mouse_move`. Platform/host input mapping, not game logic.
  - **Startup screen, confirmed against the original executable by the user** ("no jogo original ele já inicia no novo jogo single player"): `game_core_stub.cpp`'s `init()` set `screen_ = Screen::menu` unconditionally, showing an idle menu screen the port invented as its starting state. The user confirmed the real `Pool 'm Up.exe` goes straight into a 1-player table (consistent with the already-recovered fact that the one-player flag `+0xe4` defaults to 1 and with `0x40c3d0`'s untraced "intro's next screen" — see [Screens and menu](#screens-and-menu-traced-2026-12-12-widget-framework-panel-and-app-events-ported-screen-switching-not-ported)). `init()` now calls `start_new_game()` after loading assets, same as a "New Game"/"1 Player" menu click. The Menu tab/panel are **not** draped over the table screen for this — HANDOFF already records "every screen except the game screen and the intro creates" that furniture, and the game screen's own Menu entry/key handling (N/P/Q) is a separate, still-untraced point; inventing a shared overlay for the table would contradict that. Escape still returns to the idle menu screen (unchanged, already recovered), from which New Game/1-2 Players/Hall of Fame/etc. remain reachable.
  - `tests/game/game_render_tests.cpp` updated: the menu-composite checks now press Escape once after `init()` to reach the idle menu screen the test exercises (since `init()` no longer starts there); the "real table" frame hash moved to `0xb3461f4e` because it is now the *second* `start_table()` of the run (the first is the auto-started 1-player table), not the first — still a self-consistency snapshot, not an original-pixel comparison. Native `ninja -C build` and `ctest --test-dir build` both passed (17/17). Verified live against the rebuilt `poolup_cli.exe`: launch shows the table directly with no colour speckles, Escape returns to the correctly-rendered idle menu (pixel-compared against the extracted `menu8grn` MSF asset). The WASM build was not touched (the user confirmed it has none of these bugs) and was not rebuilt for this change.
- Uncommitted implementation (same day, later still): fixed the called-pocket marker position (see the updated entry under [Single-player gaps](#single-player-gaps-reported-by-the-user-2026-12-12-report-first-two-fixed-2026-12-12)) by reading `DAT_004528fc`/`DAT_00452914` directly from the exe instead of centering on the pocket bitmap's bounding box. Native `ninja -C build` and `ctest --test-dir build` passed (17/17).
- Documentation only (same day, end of session): replaced the outdated "Next steps" section with the [Parity checklist](#parity-checklist-everything-left-before-we-start-on-improvements), gathering every open/untraced point already recorded elsewhere in this file into one place, so the next session can start closing parity gaps (or decide to start on enhancements, which the constitution gates on parity) without re-reading the whole document.

## Session notes (2026-12-18)

- Re-verified the baseline before changing anything: native `ninja -C build` (no work to do, already built) plus `ctest --test-dir build` passed 17/17, and `ninja -C build-wasm` completed the final link that the 2026-12-12 session had left unconfirmed (`web/poolup.js`/`web/poolup.wasm`, with the known nonfatal Binaryen 134/133 warning). No source change was needed to make the WASM link succeed — it was already fine once the toolchain and emsdk environment were sourced in the same shell.
- Investigated parity-checklist item 8 ("bonus round after the 8-ball") by tracing the only two addresses it names, `0x408530`'s event-0x41 case and the 0x4f timer case it posts (neither has exported Ghidra pseudocode; read from `objdump -d -M intel` disassembly, file offset = VA − `0x400000`). **Finding: the premise was wrong.** Event 0x41/0x4f is game-over cleanup (end-of-game message, `bonusove`, a 3010 ms timer, then the `bonusloo` music switch, hiding the table and disabling the cue) — it never touches the rack, the simulator, or any ball. HANDOFF's "Single-player gaps" and parity-checklist item 8 entries are corrected accordingly. See [0x40c038-joker-ball-pick.md](reverse-engineering/0x40c038-joker-ball-pick.md) for the full trace.
- Traced where the real "every ball is a rock" mechanic lives: `Match::assign_special_ball` (`FUN_0040f2f0`) is already ported byte-for-byte and matches the x86 exactly, and its physics (`BallState::SpecialPot/Magnetic/Impulse` in `0x40e740`/`0x40e160`) are already ported too — but nothing calls it and nothing sets `BonusPocket::ball`, so it is dead code today. Traced its one caller in the executable (`0x404091`, inside event 0x3c's dispatcher; *corrected in the second pass: that case is event 0x3b*) and the ball-picking function it gates (`0x40c038`, provisionally `Table::pick_joker_ball`): confirmed the `+0x4c` inline bonus array, the `+0xb4` pointer array into it, the `+0xc0` pending-slot index and `+0xc4` last-picked-ball fields, and the event-`0x46` emission. Also re-confirmed `FUN_0040c100` is exactly the already-ported `PlayerPanel::mark_pot` (it reads "my group" through a virtual accessor at vtable `+0xa0`, not a raw field, which does not change the already-verified behavior).
- Continued in the same session: traced three more addresses right after `FUN_0040c100` in the disassembly — `0x40c170`, `0x40c190` and `0x40c1d0` — and found their callers this time (`0x408eb2`/`0x408ef8`, game-screen events `0xc`/`0xe`, gated on a widget-id click argument in `[0x30f6, 0x30f9)`, the three already-documented bonus-marker buttons). Ported all three as `Match::begin_bonus_choice`/`choose_bonus_type`/`try_assign_bonus_ball` in `rules.h`/`rules.cpp`, plus the ball-under-cursor hit test they depend on as `Simulator::find_ball_near` (`FUN_0040f0c0`) in `physics.h`/`simulator.cpp`. This resolved the earlier "suspicious" state-0/1 filter concern: `can_place` (already ported, pre-dates this session) uses the identical filter, confirming it is an intentional original convention. Added tests to `poolup_rules` covering the choice/pick/reject/commit flow and the hit test's state filter. Native `ninja -C build`/`ctest` (17/17) and `ninja -C build-wasm` both pass with these changes.
- Did not port `0x40c038` itself: a byte-pattern scan of the whole executable found no reference to its address anywhere (no vtable slot, no jump table entry), so it is very likely dead code the developers left in (an earlier/alternate version of the same ball-picking idea, superseded by `0x40c1d0`). Not porting unreferenced code is consistent with the constitution, not a gap. *(Corrected in the second pass: it is referenced through the cue update's jump table `0x40c0dc`, as state 3. It is the live hover preview of the pick.)*
- *(Superseded by the second pass below: event 0x3b does reach `assign_special_ball`.)* The chain is still not reachable from gameplay: `try_assign_bonus_ball` emits event `0x3b`, but `FUN_0040f2f0` (`assign_special_ball`)'s only caller in the executable is gated on event `0x3c` — a different event number, and nothing traced this session turns one into the other. The game screen's own events `0xc`/`0xe` are also not wired into `game_core_stub` (the marker buttons themselves, and the game screen's own widget click routing, are not ported — see parity-checklist item 1). See the updated [0x40c038-joker-ball-pick.md](reverse-engineering/0x40c038-joker-ball-pick.md) for exactly what is and is not closed.
- Changed this session: `include/poolup/game/rules.h`, `src/core/game/rules.cpp`, `include/poolup/game/physics.h`, `src/core/game/physics/simulator.cpp`, `tests/game/rules_tests.cpp`, `docs/HANDOFF.md`, and the new `docs/reverse-engineering/0x40c038-joker-ball-pick.md`.
- Second pass, same day: closed the `assign_special_ball` caller question.
  - The earlier "event 0x3b doesn't reach it" was wrong. Decoding the dispatcher's byte table (`0x4041b0`) shows `0x3b` → `0x40406e`, the `0x40f2f0` call, and `0x3c` → `0x404096`.
  - Gate `this+0x20` is the match mode (`table+0x88`, constructor `0x403c69`); `this+0x24` is the simulator.
  - The player node's parent is the table node (`0x41b620`/`0x42afe0`), so a pick's `0x3b` reaches the dispatcher before the GameScreen.
  - The `+0xd0`/`+0xd4` states are the player's `+0x8c`, shared with the cue commands. The port's former default of 4 was unfounded; it now starts at `Other`.
  - Ported the offer deferral (replacing `keep_turn_on_foul`), the `0x30fb`/`0x30fc` button gates, cases `0x3b`/`0x3c`, and the missing held-bonus gate and release in `0x40c1d0`. Tests were written first. Native 17/17 and the WASM build pass.
  - Also corrected: `0x40c038` is not dead code. It is the state-3 case of the cue update `0x40bbf0` (jump table `0x40c0dc`): the hover preview that writes the candidate ball and emits `0x46`.
  - The offer UI and the hover were ported afterwards (parity item 8); the decline stopgap is gone.

Practical notes for the next session:

- `git` is not on `PATH`. Use the copy shipped with Visual Studio: `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe`. Pushing to `origin main` works with the cached credentials.
- Native build: add `mingw64\bin`, `ninja` and `cmake\bin` of the toolchain to `PATH`, then `ninja -C build` and `ctest --test-dir build --output-on-failure`.
- Browser build: run `emsdk\emsdk_env.ps1` (with `EMSDK_QUIET=1`), then `ninja -C build-wasm`. The output is `web/poolup.js` and `web/poolup.wasm`.
- Browser check: serve the repository root on port 8765 and open `/web/index.html`. The desktop app's browser pane does not fire `requestAnimationFrame`, so drive frames with `Module.ccall('poolup_run_frame')` in a loop with a 16 ms timeout. Inject input with `poolup_mouse_move [x, y]` and `poolup_mouse_button [0, 1|0]`. Press N to start a table.
- Disassembly: `objdump -d -M intel` from the toolchain on `Pool 'm Up\Pool 'm Up.exe`. For `.rdata`, the file offset is the virtual address minus `0x400000`. Ghidra pseudocode lives in `_analysis/decompiled/functions/`. Some functions (for example `0x40f8e0`) have no pseudocode and must be read from the disassembly.
- Numerics: x87 runs with 53-bit precision (control word `0x27f`). Compute in `double` and round to `float` only where the original stores a DWORD. `__ftol` (`0x435b60`) truncates. `0x4360fb` is the CRT `floor`. Magic-number divisions must be checked against plain C division over the input range before being simplified (see `poolup_table_layout`).
- Writing files from PowerShell: use `UTF8Encoding($false)`. `Set-Content -Encoding utf8` adds a BOM.

### Game panel (ported 2026-12-12; not yet compared with the original)

The game screen constructor (`0x407d0a`–`0x407e3b`) builds the panel under the table, and `0x4094b0` refreshes it. Ported in `game_panel.cpp`, tested by `poolup_game_panel`, drawn by the prototype after the table children.

- `0x30e3`: player name bitmap at (0xe0, 0x173), layer 5, from the shorts at `0x451b54` = [5050, 5051].
- `0x30e4`: message bitmap at (0x1ea, 0x169), layer 0xb, initially 0x1396. This is the black square. `0x409bd0(id, priority)` replaces it when the priority is at least the current one (`+0x110`, −1 after `0x408391`) or more than 4000 ms have passed since `+0x90`.
- Number widgets (constructor `0x416b80`, set `0x4171e0`, step `0x417230`, tick `0x417360`, invalidate `0x416db0`, paint `0x417070`), all built with count-up and real-time timer on and an interval of 0x32 ms. They use `cijfers` 5005 split into 10 frames of 14 × 13 (`0x41e220`) and draw every digit with leading zeros, cell i at x + 14·i. Each tick moves the shown value by one unit of every decimal place present in the difference (250 → 110), without overshoot. A digit that changes restarts its bounce at index 1 of `0x453a90` = [0, 7, −4, 2, −1, 0], and each later render advances it modulo 6.
  - `0x30f3`: 1 digit, y 0x18c, x `0x451b58` = [355, 219], layer 8, player vtable `+0xa8(1)` = `+0xa4` (valid pots).
  - `0x30f4`: 2 digits, y 0x18c, x `0x451b60` = [423, 289], layer 9, `+0xac` = `+0xb0` (shots, incremented at `0x40be84` just before event `0x2f`).
  - `0x30f5`: 5 digits, y 0x1b6, x `0x451b68` = [360, 225], layer 0xa, `0x4050f0` → `0x40b870(1)`: `+0xc8 = min(pots / shots, 1.0f) · 10000.0f` (`0x40b8e0`, `0x4515b0` = 1.0f, `0x45204c` = 10000.0f), then `ftol(max(0, +0xc8 − +0xcc))`.
- Foul penalty: every `vtable+0xc8(0xfa)` adds 250 to the current player's `+0xcc` (`0x40b930`). Call sites, all ported in `rules.cpp`: `0x40449b` (solo end of shot, phase 0), `0x4045ef` (mode 0 end of shot, phase 0), `0x404b53` (diamond cue ball), `0x404ba5` (solo cue ball), `0x404d85` (mode 0 opponent ball), `0x405023` (solo wrong group), `0x405299` and `0x4052d6` (first contact). The message images confirm the amount (5012 reads "White Ball in Pocket − 250").
- `0x30f1`: group icon 0xd1b (group 2) or 0xd25, at x `0x451b70` = [0xff, 0x181], y 0x19a, layer 6. It is replaced only when the player has a group.
- `0x30f6..0x30f8`: bonus markers for the slots the player holds at `+0xb4` (stored by `0x40b9f0` at `0x404feb`). Bitmaps 3500/3510/3520, x at `0x451b80`, y at `0x451b98` (index slot + player·3), layer slot + 0x10.
- `0x4099d0(ball, foul)`: message 0x1394 (cue ball), 0x1393 (8-ball), 0x13a2 (foul) or 0x1392, priority 2. It deletes `0x30e9`, moves `0x30e5..0x30e8` 25 px left and renumbers them, then adds ball icon `0xd16 + n` as `0x30e5` at (0x255, 0x1bb), layer 0xc, when the simulator slot exists.
- Event routing (handler `0x408530`, jump table byte `0x40923c`, dword `0x4091bc`): `0x2f` numbers; `0x31`, `0x3b`, `0x44` full refresh; `0x38`/`0x39` `0x4099d0`; `0x3a` message 0x139a and group/bonus; `0x3d` group; `0x3e` message 0x13a0 priority 3 and full refresh; `0x3f` message 0x13a2; `0x41` full refresh and, in mode 0, message 0x139c–0x139f by argument and the group of panel `1 − argument`; `0x43` full refresh for the new player with the points shown at once.
- Fixed 2026-12-19: `NumberWidget::render` stored the digit-divided local back into `drawn_`, so it was always 0 and a changed digit restarted its bounce on every render. `0x416db0` ends with `+0xa8 = +0xa4` (the painted value), which the port now does.
- 24 bpp RIW: 5012 is the only panel bitmap stored with 24 bits. `0x41d670` → `0x4230a0` (case 0x18 → 8) reads its bytes as B, G, R and dithers them to the palette with `0x41c4b0`: Floyd–Steinberg weights 7/3/5/1 in sixteenths, unclamped error, nearest index from the RGB565 inverse table (`palette+0x1c`), two error rows swapped by row parity. Ported as `dither_bgr24_to_indexed`. The extracted PNG of 5012 has its red and blue channels swapped.
- Open points:
  - Bounce clip. The port clips a bounced digit to the widget rectangle. The clip rectangle passed to the bitmap draw at `0x417190` is not traced.
  - Not ported: the table widget calls `0x410630`, `0x4105d0` and `0x410210`, the animated joker buttons of player states 3 and 4 (`0x42b570`, bitmaps 3501/3511/3521), event `0x46` (slot ball marker `0x30fe`), the diamond mode branches (mode 2 points from time, panel index 0), and the Hall of Fame object created by event `0x41`.
  - When `+0xb4` bonus slots are released is not traced.
  - The rules reset both player objects on every new rack. The original constructs them once (`0x40b730`); whether `0x404950` resets their counters is not traced.
### Cursors (ported 2026-12-12; not yet compared with the original)

- `0x42df80(id)`: id 0 becomes `DAT_0047139c`, which nothing writes, so 0 is `LoadCursorA(NULL, IDC_ARROW)`. Ids below 32000 load from the executable. `SetCursor` runs only when the id differs from `DAT_0045f620` (starts at 0xffff). `0x419e30` is a thunk to it. `0x40abb1` calls `ShowCursor(1)` and then cursor 0. Ported as `CursorTracker` (`cursor.h`).
- `0x419dd0` is widget vtable `+0x3c` (`WM_SETCURSOR`). It first asks the widget holding the mouse capture (`0x46aae0`, set at mouse down `0x40ba61`) through vtable `+0x98`. Otherwise it applies the widget's own `+0x48`.
- Cue vtable `+0x98` (`0x40bb90`): states 5 and 6 → 0x6f, state 1 → 0x69, otherwise not handled. The cue update sets 0x6f at `0x40bc23` (state 5 with hover or force) and 0x69 at `0x40bec2` (state 1).
- Button vtable `+0x98` (`0x41b570`): with `+0x3b` set, 0x69, or 0x6a while the button holds the capture. Menu buttons set `+0x48` = 0x6b (`0x40d27e`, `0x4109ae`, `0x410d37`, `0x41458d`, `0x4176ce`).
- Resources: `RT_GROUP_CURSOR` 0x69 → `RT_CURSOR` 5 (open hand, hotspot 8,9), 0x6a → 6 (closed hand, 8,9), 0x6b → 7 (pointing hand, 7,0), 0x6f → 11 (cross-hair with four arrows, 8,8). All are 32 × 32, 1 bpp, black and white, no inverted pixels. Language 1043. `pe_resources.cpp` reads them statically. `poolup_pe_resources` checks a synthetic PE, malformed inputs, and these hotspots and pixels in the FR-005 executable.
- Hosts: the native host takes the executable from the preinstalled ZIP or from one directory above `Media/`, and draws the cursor with `CreateCursor` on `WM_SETCURSOR`. The web host takes it from the ZIP or fetches the bundled copy (`web/Pool 'm Up.exe`, gitignored) and sets a CSS cursor on the canvas. Both accept only the FR-005 hash. Without the executable, the default arrow stays and a warning is logged.
- Verified on 2026-12-12: the native build logs 4 cursors loaded. In the browser, the canvas shows 0x6f with hotspot (8, 8) while aiming, and the default arrow while the balls move.
- Open points:
  - PROVISIONAL: the cue widget covers the whole framebuffer, so 0x6f shows wherever the pointer is while aiming. Outside states 5 and 6 the game screen's `+0x48` is assumed to be 0.
  - Not applied: 0x6b (the menu has no recovered buttons until `0x413460` is ported) and 0x69/0x6a (state 1 and the `+0x3b` buttons are not ported).
  - Untraced callers of `0x42df80`/`0x419e30`: `0x426a1c`, `0x426aba`, `0x42af6c`, `0x42af97`, `0x42b279`, `0x42b335`, `0x42c0fe`, `0x42c115`, `0x42c12f`, `0x42fbb5`, `0x430abb`, `0x4337b5`, `0x4337e7`, `0x433805`, `0x434597`, `0x4345d6`, `0x4345e8`.

### Ball renderer construction (analyzed 2026-12-12; not parity-verified)

- `0x40f760` creates each ball widget at (0, 0) with layer `62 - n`; the per-ball image widgets use bitmap ids `0xcee` and `0xce4` at (0, `11 + n`) and (0, `63 + n`), both layer 0. Constructor argument mapping is confirmed through `0x41af70` -> `0x41b620` -> `0x419530` (x `+0x14`, y `+0x18`, layer `+0x34`). See [reverse-engineering note](reverse-engineering/0x40f760-ball-renderer-construction.md).
- The sibling list is now statically mapped: `0x41a200` inserts by layer, and `0x419600` paints siblings from the `+0xc` endpoint through `+0x8`; equal-layer siblings are visited in reverse insertion order, so older siblings paint over newer ones when pixels overlap. See [sibling-order note](reverse-engineering/0x41a200-widget-sibling-order.md). Confirm visible stacking against the original. Palette remap, pocketed-ball visibility and cue/rail composition remain open; T022 remains incomplete.
- `0x401910` selects the ball bitmap's draw mode: mode 8 uses the 3220/3230 row bounds and alpha mask; mode 1 uses 3240/3250 and color key `0xfd`. This does not recover the missing `0x401400` palette-remap branch. See [draw-mode note](reverse-engineering/0x401910-ball-draw-mode.md). The supported EXE/MSF are present under ignored `Pool 'm Up/`; `input/` is empty and the installer tasks remain blocked.
### Sound effects (ported 2026-12-12; not yet compared with the original)

- The game screen constructor (`0x407edd..0x408283`) loads sound objects into `+0x9c`: index i is RWAV 6002 + i for i < 18, then 6000 (`+0xe4`) and 6001 (`+0xe8`). Names: 0 keu_zach, 1 keu_hard, 2 balzacht, 3 balmidde, 4 balband, 5 pot, 6 potlette, 7 potjoker, 8 jokerexp, 9 jokervee, 10 jokeront, 11 jokerpla, 12 bonusloo (music: `+0xf4 = 0xc` at `0x408a91`), 13 bonusove, 14 dommelsc, 15 gameover, 16 potfoul, 17 foul.
- `0x4093c0(index, priority, 0)` plays an effect when effects are on (`+0xf9`). Game screen events (`0x408530`, event = index + 0xc of byte table `0x40923c`): 0x2f → 1 (priority 4); 0x35 → 3 (2); 0x3b → 11 (4); 0x3e → 15 (5); 0x3f → 17 (3); 0x41 → 13 (4); 0x47 → 10, 0x48 → 8, 0x49 → 9 (5). Event 0x36 (cushion) plays nothing (`0x4085cd`); the port's earlier cushion sound was invented and is removed.
- `0x4099d0(ball, foul)` for 0x38 (foul 0) and 0x39 (foul 1), priority 3: diamond mode → 6 when ball > 0, else 16; otherwise ball < 0 → 7, no foul and ball ≠ 0 → 5, else 16.
- Ported as `sound::effect_for_event` (`game_sound.cpp`), tested by `poolup_game_sound`.
- Channels (ported 2026-12-12 as `sound::EffectChannels`):
  - The game screen constructor calls `0x418fd0` (stop every channel, close the mixer) and `0x418f20(4, 0)` (four channels, priority table `0x46aa30` zero-filled). Channel 0 holds the music, effects use 1..3.
  - `0x4093c0`, three attempts: increment the global rotation `0x46a700` (static initializer `0x407a00` sets 1; wraps above 3 to 1). Skip the channel when its stored priority is higher and it is busy (`0x418f00` → mixer `0x429880`: something plays or waits). Skip it when `GetTickCount` (`0x425680` → import `0x45127c`) − `+0xfc[ch]` ≤ 200. Otherwise call `0x418e60(ch, priority, 0)` and store the time.
  - `0x418e60` stores the priority (`0x418ea0`). A strictly higher priority (the equal case needs the third argument, always 0 here) restarts the channel: `0x42a2d0` → mixer command consumed at `0x429f46`, which flushes the channel queue (`0x429780`) and enqueues the new sound. Otherwise `0x42a330` starts it when the channel is idle or appends it to the channel queue (`0x429800`).
  - A looping sound object (`+0x48`) goes straight to channel 1 (`0x4093e8`). Only the music index is set to loop, and no effect event plays it, so the port leaves the branch out.
  - Port: the core tracks each channel from the effect length (the platform mixers report no state). It starts queued effects at the first frame after the channel frees, while the original mixer chains them at the buffer level. `Audio::stop_sound` was added to the platform interface for the cut.
  - Browser check (2026-12-12): the shot took channel 2, the first break contacts took channels 3 and 1, and later contacts within 200 ms of each channel's last start were dropped. The sounds were not heard in the pane.
- Music (ported 2026-12-12):
  - `+0xf4` is the music index: 0x12 (RWAV 6000 `mainloop`) in the constructor (`0x408099`, `0x4082f2`), 0xc (6014 `bonusloo`) after event 0x4f (`0x408a91`). The constructor, event 0x4f and `0x409330` (settings change, called from `0x40a791` and `0x40b2bd`) all re-read the music (0xe) and effects (0xf) settings (`0x419430`). With music on, they set the track to loop (`0x418ef0(1)`) and call `0x418e60(0, 0, 0)`; with music off, they stop channel 0. With effects off, they stop channels 1..3. Priority 0 never restarts channel 0, so a playing loop keeps playing.
  - Event 0x41 (end of game) plays `bonusove` and creates a one-shot timer (vtable `0x451cd4`, tick `0x4083c0`) that posts 0x4f after 0xbc2 = 3010 ms (`0x4089bd`, `0x4089e8`). 0x4f stops channel 0 and switches to `bonusloo`.
  - The app plays its own track for the other screens (`0x40aa2a..0x40aaf9`): 6001 `introloo` for screen 0x2007, otherwise 6000 + `+0x5c` (0). The port keeps `mainloop` on its invented menu until the screens are ported.
- Open points:
  - Compare the channel behaviour and the bonus music switch with the original.
  - `0x418c50`/`0x42a710` are the WAVE loader and the MCI/wave open; they do not choose effects.

### Screens and menu (traced 2026-12-12; widget framework, panel, app events and phase-1 screen framework data ported; screen switching not ported)

Ported on 2026-12-12: the widget framework and button state machine live in `include/poolup/game/widget.h` and `src/core/game/widget.cpp` (widget tree with relative rects summed over the ancestors as `0x419fb0` does, layer-ordered insert `0x41a200`, paint traversal `0x419600` visiting equal layers in reverse insertion order, hit test `0x41a480`, `ButtonState` from `0x42b7e0`/`0x42b9c0`/`0x42ba60`/`0x42bad0`/`0x42bbc0`/`0x42bf30`); the panel lives in `include/poolup/game/menu.h` and `src/core/game/menu.cpp` (`0x413460`, `0x413eb0`, the Menu tab 0x311c and the catcher 0x3118 of `0x410c20`). `poolup_widget` covers them. The generic screen-manager order from `0x42af50`/`0x42b0a0` is now translated in `screens::ScreenManager` and covered by `poolup_screen_manager`; since 2026-12-19 that suite also checks the real target catalog (`screens::kScreenClasses` in `screen_catalog.h`), the `0x40a4a0` event and item routing tables (`app::kEventRoutes`/`kItemRoutes` in `app_events.h`) and the generic activation `0x409e40` (`ScreenObject::activate`/`first_activation` with the `0x46ab18` context). The manager now owns the core's screens: `GameCoreStub` keeps a `screens::ScreenManager` and each port screen is a `StubScreen` carrying the prototype content, requested through `0x42af50`'s open/reuse path (the idle menu maps to the real screen `0x200a`). The event effects are ported in `app::AppState` and the stub dispatches panel items through it. Per-screen classes, widget-tree invalidation and the widget event chain (`0x419330`/`0x419390`/`0x4192c0`) remain open. `game_core_stub` still draws its menu furniture and dispatches the mouse-reachable menu actions. Player selection keeps app setting `+0xe4` separate from the active match. The x86 calls `0x42af50` for player choices even when screen 0x2000 is current; the manager reuses that object but still runs same-screen activation/show/paint callbacks. The current stub only avoids resetting its own match and does not implement those callbacks (`0x409e40` → game target `+0xa0` at `0x407ad0`). See [menu action note](reverse-engineering/0x40a4a0-menu-actions.md). The target screens 0x2000 as a class, 0x2001, 0x2006, 0x2007, 0x2008, 0x2009 and 0x200a remain unported.

- Start: `0x40c3d0` (InitInstance) loads `Media\PoolEmUp.MSF`, creates the main window `0x409e80` (id 0x1000, 640 × 480, centred) and posts 0x401. The message map at `0x451d70` sends 0x401 to `0x40b380`, which checks for 640 × 480 at 8 bpp or more and opens screen 0x2007 through `0x42af50(class, id, 0)`. `0x42af50` creates the screen when missing (cursor `IDC_WAIT` 0x7f02 meanwhile, `0x42ad30`) and shows it (`0x42b0a0`). Before any of that, if opening `Media\PoolEmUp.MSF` relative to the current directory fails, `0x40c3d0` falls back to a *different* profile file — the default MFC-style `<exe-basename>.ini` built by `0x42dc10` (it appends `.ini` to a string at `[AfxGetApp()+4]+0x88`, not to a literal "poolemup.ini") — and reads `[Paths] MediaPath` from it to locate `PoolEmUp.MSF` elsewhere. **This is the only file read in this whole startup/settings path that is not `poolemup.ini`, and it is not the Windows registry** — correcting an earlier wrong claim in this document and in `tasks.md`/T021 that `0x409e80` reads "the registry": it does not; every key `0x409e80` reads (below) is `poolemup.ini`, and the file `0x40c3d0` falls back to is a second local `.ini`, read only when the game is not run from its own install directory. If single-instance detection (`FindWindowA` for the main window's own title/class) finds the game already running, `0x40c3d0` activates that window and calls `PostQuitMessage(0)` instead of creating a second instance — native-only Win32 app boilerplate, not ported and not planned (irrelevant to the WASM target; a native host could add it later as a pure host concern).
- `0x409e80` sets `+0xe4/+0xe5/+0xe6 = 1` (one-player flag, sound track, sound effects) then reads `poolemup.ini [Settings]`: `SoundTrack` → `+0xe5`, `SoundEffects` → `+0xe6`, and a third key, confirmed 2026-12-19 to be literally named `"Lost"` → `+0xf4` (a bool; its purpose is still untraced — nothing else references app `+0xf4` in what has been read so far, and it is unrelated to the GameScreen's own `+0xf4` "music index" field documented under [Music](#music-ported-2026-12-18), a different class). It also reads `[Paths] UploadPath` → the `+0x2ac` CString (falls back to the literal `"Upload\"` when the key is absent or empty) — this is the exact directory the Hall-of-Fame "Upload" button (`0x3145`, not a back button — see its own section) writes `PoolHighscore.html` into; `UploadPath` is configurable, `"Upload\"` is only its default. `0x40a2a0` writes the `[Settings]` keys back.
- App events (`0x40a4a0`, byte table `0x40ad94`, jump table `0x40ad44`, event − 0x12):
  - 0x59 → screen 0x2000; 0x4e and 0x5d → 0x2006; 0x5e → 0x2008; 0x5f → 0x2009; 0x60 → 0x2001; 0x61 → 0x200a.
  - 0x15 (button click, id − 0x3144, byte table `0x40ae18`): 0x3144 → event 0x61; 0x314c New Game → screen 0x2000; 0x314e Hall of Fame → 0x5d; 0x314f Wedstrijd → 0x5e; 0x3150 Controls → 0x5f; 0x3151 1 Player → `+0xe4 = 1` and screen 0x2000; 0x3152 2 Players → `+0xe4 = 0` and screen 0x2000; 0x3153 Soundeffects and 0x3154 Music toggle `+0xe6`/`+0xe5` (then `0x409330` on the game screen); 0x3155 About → 0x60; 0x3156 Quit → app vtable `+0x9c`. Each screen switch is skipped when the current screen already has that tag.
  - 0x12 with id 0x311c (the Menu button): create panel 0x311d (`0x413460`) on the current screen if missing, toggle it and the catcher 0x3118 (vtable `+0x7c`), refresh it with `0x413eb0`. 0x1a with id 0x3118 hides both.
  - 0x56/0x57 count `ShowCursor` hides (`+0x60`); 0x57 at zero calls `ShowCursor(1)` and cursor 0 (`0x40abb1`).
- Screens: 0x2000 game (class `0x46a880`, constructor `0x407a10`); 0x2007 intro (`0x46a858`, `0x414800`, tag 0x6950: black 640 × 480 then bitmap 801 with timer-driven animation at `0x414b80`, sends 0x56 and 0x57); 0x2001 About (tag 0x6372, `0x40d080`); 0x2006 Hall of Fame (tag 0x7350, `0x417450`); 0x2008 Wedstrijd (tag 0x696e, `0x414260`/`0x4142c0`); 0x2009 Controls (tag 0x6350, `0x410800`); 0x200a (tag 0x7550, `0x410b00`). The intro's next screen is not traced.
- Every screen except the game screen and the intro creates: background 5100 (`menu8grn`) at (0, 0); the Menu button 0x311c (`0x41af70`, bitmap 5000, (0, 0x1cd), layer 0x4e21); the catcher 0x3118 (`0x42fa80`, 640 × 480, layer 0x4e1f); the panel 0x311d (`0x413460`, (0, 0x6e), layer 0x4e20), hidden.
- Panel `0x413460`: 0xaf × 0x1c1, bitmaps 5001 menuoffu, 5002 menuoffh, 5003 menuonup, 5004 menuonhi. Twelve items 0x314c..0x3157 (`0x42b7e0`, width 0xaf) at y = 0, 26, 66, 89, 110, 152, 170, 213, 233, 275, 300, 345 (`0x4530f0`, item 0 height forced to 0x1a because the table holds 4098). Each item's source row equals its y offset, so the items paint horizontal slices of the 175 × 449 menu art. Constructor bitmap sets (`0x41393e`): 5001/5001/5002 up/pressed/highlight when unchecked and 5003/5002/5004 when checked; only 0x3153 (effects) and 0x3154 (music) start checked. After a check-state change through `0x42ba60` (`0x413eb0` refresh): unchecked 5001/5004/5002, checked 5003/5002/5004. 0x314d (Pause) is reset unchecked by `0x413eb0`.
- Open points after porting: the panel children are created at the panel's own (x, y) (`0x41b070` call), so the background child 0x3131 lands at absolute y 220 while the items use relative offsets; the port reproduces this literally and hides nothing. The Menu-tab `0x12` sender is now resolved: the tab is a bitmap widget and its mouse-up slot `+0x88` (`0x41b4e0`, vtable base `0x454390`) sends event `0x12` with the widget id; `+0x84` (`0x41b460`) sends `0x11`. The catcher `0x42fa80` sends `0x19` on `+0x84` and `0x1a` on `+0x88` (`0x42fb20`/`0x42fb60`). The stub now toggles the panel and dismisses it on mouse up, matching those slots. The items have no hover bitmap and no recovered cursor ids, so the port shows the arrow over items; only the tab carries cursor 0x6b. Item 0x3157 (y 345, height 55, no art) cannot be dispatched: `0x3157 - 0x3144 = 0x13` is above the `0x40ae18` switch bound `0x12`, so it always falls to `0x40ad2d` (no-op). The game screen's own Menu entry and key handling (labels show N, P, Q) and the intro animation and its successor remain untraced, as do the contents of the five other screens.

### Single-player gaps reported by the user (2026-12-12 report; first two fixed 2026-12-12)

The user played solo mode in the browser and reported three behaviors of the original that the port lacks.

- **Explosion visual — fixed.** When the player pots a ball of their own group in solo mode, one ball of the opposite group is removed (`Simulator::pot_ball(number, false)`, `0x40f150`, called from the solo branch of `0x404ac0`). `0x40f150` itself only stops the ball (state 0); it does not hide it or move it. The game screen's handler for event `0x48` was traced to `FUN_004100a0` (catalog: uses MSF resource `3400:jexplosi`, called with `param_2` = the same respot flag as `0x40f150`'s argument): it always creates/plays a 7-frame explosion sprite (RIW 3400 "jexplosi", RAX mask 3410, 55 × 56 per frame, bottom-up) centered on the ball's widget position minus (0x15, 0x15); when `param_2 == 0` (not respotted) it additionally hides the ball, its shadow and its highlight widgets (`FUN_0041b7b0`). Ported: `Ball::exploded` (physics.h) is set by `Simulator::pot_ball(number, false)` and honoured by the renderer the same way as `pocket > 0`; `GameCoreStub::trigger_explosion`/`update_explosion` play the 7-frame animation (layer `0x59`, between the balls and the rails) for every `PocketResolved` event, respotted or not. Covered by `poolup_physics` and `poolup_rules`. Open point: `this_01[0x27] = 0x7d` (125) is treated as a per-frame duration (7 × 125 ms = 875 ms total); its exact role (per-frame vs. total) is not traced.
- **Called pocket for the 8-ball in solo mode — fixed.** `on_shot_ended` (`0x404280`) already set `PlayerPanel::called_pocket` for both mode 0 and solo (the preamble only excludes diamond mode), and `game_panel.cpp` already showed message `0x13a1` for it; what was missing was the on-table marker. Traced to `FUN_00410630` (called from `0x4094f9`, itself called by the panel refresh, per the existing comment in `game_panel.cpp`): it shows bitmap `0xed8`/`0xed9` (3800/3801 "aim-8-ch", 20 × 20, no RAX mask) at a position from `DAT_004528fc`/`DAT_00452914` indexed by the called-pocket number (1..6), layer `0x7fff` (always on top). "aim-8-ch" has no RAX mask in the MSF, the same shape as the ball sprite's mode-1 bitmaps (`0x401910`), so the port treats it as mode 1 with color key index `0xfd` and synthesizes a mask from it. Ported: `GameCoreStub::called_pocket_markers_` (`0x410630`), drawn at the exact position from `kCalledPocketMarkerPosition` (pocket numbers 1..6 map 1:1 onto `kTablePockets` index 0..5, confirmed against the corner/mid-pocket numbering in `Simulator::substep`'s rail handler). **Position fixed 2026-12-12 (later session)**: the first pass centered the 20 × 20 marker on the bounding box of the matching pocket bitmap in `table_pieces_`, which the user reported sitting visibly outside the hole on the native build; the pocket mouth is not centered in its own 22 × 22 (corner) or 30/33 × 16 (mid) art — it sits shifted toward the table's interior. `DAT_004528fc`/`DAT_00452914` (the widget's own x, y per pocket, 1-based) were read directly from `Pool 'm Up.exe` (file offset = VA − `0x400000`, per [Practical notes](#session-notes-2026-12-12)) and hardcoded as `kCalledPocketMarkerPosition` in `game_core_stub.cpp`; this is the exact traced position, not a bounding-box estimate.
- **Bonus round ("every ball is a rock") — re-traced 2026-12-18; event 0x41/0x4f is not it.** Disassembling both addresses (no pseudocode is exported for either; `objdump` on `Pool 'm Up.exe`) shows event 0x41 (`GameOver`) only plays `bonusove`, shows an end-of-game message and arms a one-shot timer; the timer's event 0x4f only switches the music track to `bonusloo`, re-reads the music/effects settings (already-ported logic) and **hides the table and disables the cue** — it does not touch the rack, the simulator or any ball state. There is no "new rack with rock balls" anywhere in this path. The actual "rock" balls are `Match::assign_special_ball` (`FUN_0040f2f0`, already ported byte-for-byte in `rules.cpp:479`) driving `BallState::SpecialPot/Magnetic/Impulse`, whose physics (`0x40e740`, `0x40e160`) are also already ported — this is the bonus-hunt mechanic (`Match::new_rack`'s three `bonus_` pockets), not an event-0x41/0x4f mode. The real gap: nothing in the current code ever calls `assign_special_ball`, and nothing ever sets `BonusPocket::ball`, so the mechanic is dead code today. Its only caller in the executable is inside event 0x3c's dispatcher (`0x404091`, HANDOFF's existing "joker path after `+0xf0`"), and the ball-picking UI (`0x40c038`, provisionally `Table::pick_joker_ball`) is traced but not ported: its ball-under-cursor filter excludes `BallState::Stopped`/`Pocketed`, which is unresolved, and its caller/trigger (which state, which event sends 0x3c) is not located. See [0x40c038-joker-ball-pick.md](reverse-engineering/0x40c038-joker-ball-pick.md) for the full trace of both addresses and open questions. Do not port the picking UI until the state-filter question is resolved — guessing it would invent behavior the constitution prohibits. **Superseded the same day (second pass):** the live chain is `0x40c170` → buttons `0x30fb`/`0x30fc` → `0x40c190` → `0x40c1d0` → event `0x3b` → dispatcher case `0x40406e` → `assign_special_ball`. It is ported in `Match`. `0x40c038` is the cue update's state-3 hover preview (live, unported), and the filter matches `can_place`. See parity item 8.

## Intro screen 0x2007 (traced 2026-12-19, continuation; not ported)

Full trace of the intro's own constructor (`0x414800`/`0x4148f0`) and its event handler
(`0x414b80`, no Ghidra pseudocode exported — read from `objdump -d -M intel`, file offset
= VA − `0x400000`). This replaces the earlier placeholder note ("bitmap 801 with timer-driven
animation") with the actual state machine.

- **Construction (`0x4148f0`)**: hides the cursor (event `0x56`), clears the screen to black
  through a fresh in-memory 640×480 8 bpp bitmap (`0x41d230`/`0x425890`/`0x425a30`/`0x425970`,
  a plain GDI fill, not an MSF asset), then creates bitmap widget `0x3001` at `(0,0)` showing
  MSF id `0x321` = **801**, and sets the screen's own state field `+0x7c` (word) to `0x321`.
  It loads that same id into a second internal object at `+0x70` and zeroes two counters at
  `+0x80`/`+0x84`.
- **MSF ids are confirmed, not guessed**: `_extracted\full\inventory.csv` names them exactly
  `intro1` (801), `intro2` (802), `intro5` (804, all three 640×480 RIW, bottom-up), `intro31`
  (831, 130×12), `intro32` (832, 194×220), `intro41` (841, 130×12) and `intro42` (842, 194×220).
  This confirms the field names `intro1_`/`intro2_`/`intro5_`/`intro31_`/`intro32_`/`intro41_`/
  `intro42_` already declared (but unused) in `game_core_stub.h` were correct guesses from an
  earlier session — nobody needs to re-derive them.
- **Event dispatch** (byte table `0x415328`, dword table `0x415314`, index = event − 2, range
  2..0x55): only four events are handled, everything else returns false:
  - Event `2` (first activation, guarded by a one-shot flag at `+0x28`) → `0x414bbc`: emits
    event `0x58` once, then sets the state field `+0x2c` to `0x1002` and immediately re-enters
    this same handler with event `0x22` and that state as argument.
  - Event `0x22` ("advance/render current state") → `0x414c0a`: the real state machine, below.
  - Event `0x12` → `0x4152ce`: while `+0x2c <= 0x1012`, looks up the active message-loop frame
    (`0x42abe0(1)`) and sets a flag at **its** `+0x18`, then re-enters with event `0x22` and
    argument `(0, 0)` (advance without resetting the state). `0x12` is also the id the app-level
    dispatcher (`0x40a4a0`) uses for the Menu-tab click, so this is almost certainly the generic
    "mouse click / key press" notification forwarded to the active screen — i.e. **click (or
    any key) skips to the next intro step**. UNRESOLVED: how the flag set on the `0x42abe0(1)`
    frame object is later read back as `byte[+0x3c]` of the intro screen itself (see the
    duration formula below) — the two offsets may alias through multiple inheritance, but the
    class layout needed to confirm that was not traced.
  - Event `0x55` (a fired one-shot timer, same timer class `0x451cd4` used elsewhere in the
    engine, e.g. the Hall of Fame's `0x3109`) → `0x4152fd`: re-enters with event `0x22` and the
    *current* `+0x2c` as argument (does not change the state itself; the state machine below
    does that).
- **The state machine** (event `0x22` handler, `0x414c0a`..`0x41529e`): every call first
  increments `+0x2c` by one, then two unconditional redirects apply (`+0x2c == 0x100c` →
  `0x100d`; `+0x2c == 0x1010` → `0x1011` — states `0x100c`/`0x1010` exist only to let the
  cleanup code right before the redirect release the *previous* state's widget/sound, identified
  by widget id `0x100b` or the literal state id), then dispatches on the (possibly redirected)
  `+0x2c` through a 16-entry jump table (`0x41537c`, states `0x1003`..`0x1012`). Five distinct
  code bodies are reused across those 16 slots:
  - `0x414dc6` (states `1003,1005,1007,1009,100d,1011` — six pure-delay steps, no visual change):
    allocates a one-shot timer (`0x44748b(0x30)`, vtable `0x451cd4`, posts event `0x55` on fire)
    with a duration read from `table[+0x34]` (`0x453594`, an array of dwords) and `+0x34`
    post-incremented. Read from the exe: `{0, 1500, 1500, 1500, 1000, 1000, 1000, 50}` ms — only
    the first six entries are consumed by this sequence (indices 0..5); entries `[6]`/`[7]` are
    unused here and may belong to a different, untraced caller of the same table/counter.
  - `0x4151fa` (states `1004,1008`) and `0x415162` (state `1006`, a longer variant of the same
    pattern): build a positioned text/graphic element from four parallel tables (`0x453540`,
    `0x453578`, `0x453524`, `0x45355c`, each indexed by a *second*, separately-incrementing
    counter at `+0x38`) plus a string/length pair from two more tables (`0x4535b8`, `0x4535d8`),
    then call `0x42eb80`/`0x42e700` to create the element. These are almost certainly the
    credits text lines (something like "Presents" / the game title / a second credit line); the
    exact strings, positions and the `+0x38` counter's exact value at each visit are **not
    resolved** — the three states share one running counter with the logo states below, and
    getting the per-state index wrong would mean inventing pixel positions, which the
    constitution forbids. Not ported.
  - `0x414e40` (states `100a,100e,1012` — single full-screen bitmap): sets the "current bitmap"
    word at `+0x30` to `0x322` (802, `intro2`) by default, and to `0x324` (804, `intro5`) only
    when the *post-redirect* state is `0x1012`; loads it with `0x41d190` and releases the
    previous bitmap object (`+0x24`) first. Also computes the next one-shot-timer duration from
    `byte[+0x3c]` (the still-unresolved "skip" flag): **30000 ms** if clear, **2000 ms** if set —
    i.e. each full-screen splash normally waits up to 30 s unless the player has already clicked
    once (event `0x12`), in which case later splashes only hold for 2 s. This is the "click (or
    any key) to skip the intro, but not instantly" behavior typical of these splash screens.
  - `0x414fa9` (state `100b`) and its continuation `0x4150a3`-ish block (state `100f`, same
    code body reached because both are in the jump table range, the two states differing only
    in the index arithmetic): loads a **pair** of bitmaps per state —
    state `100b` loads `0x33f`/`0x340` = **831/832** (`intro31`+`intro32`, the publisher credit)
    and state `100f` loads `0x349`/`0x34a` = **841/842** (`intro41`+`intro42`, the "coding/design"
    credit) — confirmed by the index formula `((state − 0x100b) != 0 ? 0xa : 0) + {0x33f, 0x340}`
    evaluated for literal states `0x100b` and `0x100f`. Their on-screen position again comes
    from the shared `+0x38`-indexed tables above and is **not resolved** for the same reason.
  - Falling off the end (`+0x2c` leaves the `0x1003..0x1012` range, i.e. after `0x1012`) reaches
    `0x41529e`: if `+0x2c >= 0x1012`, emits event `0x59` **twice** through the screen's own
    `+0xc` ("own handler then parent") slot. `0x59` is exactly the app-level event that opens
    screen `0x2000` (`0x40a4a0`'s byte table — see the Screens and menu section) — i.e. **the
    intro's own natural end is what starts the new game**, the same transition `init()` already
    performs immediately today, just without the preceding ~10–12 s of splash screens.
- **Confirmed overall order** (bitmaps only, omitting the unresolved text positions):
  `intro1` (shown by the constructor, hold time not separately timed — the first delay step
  right after it is 0 ms) → short delay → credits text A (`1004`) → delay (1500 ms) → credits
  text B (`1006`) → delay (1500 ms) → credits text C (`1008`) → delay (1500 ms) → `intro2`
  (`100a`, long hold, click to shorten) → `intro31`+`intro32` publisher credit (`100b`) →
  cleanup/delay (1000 ms) → `intro2` again (`100e`, long hold) → `intro41`+`intro42`
  "coding/design" credit (`100f`) → cleanup/delay (1000 ms) → `intro5` (`1012`, long hold) →
  event `0x59`, new game.
- **Why this is not ported yet**: the full-screen bitmaps, their order, and five of the six
  delay durations are solid evidence and could be ported now; the three text/logo position
  tables and the exact `+0x38` indexing are not, and the credits text content itself (states
  `1004`/`1006`/`1008`) is not traced at all. Porting only the resolved parts would show the
  splash bitmaps at the right times but with the credits frames blank or misplaced, which is a
  worse approximation than the current explicit skip. `init()` keeps going straight to the
  1-player table (already verified against the real executable) until this is finished.
- How to verify/continue: decode `0x42eb80`/`0x42e700` (`_analysis\decompiled\functions\` has
  neither — read from disassembly) to learn what the four-table "rect" actually means for a text
  element versus a plain bitmap element, then read `0x453540`/`0x453578`/`0x453524`/`0x45355c`/
  `0x4535b8`/`0x4535d8` as dword arrays (same technique used above for `0x453594`) once the
  exact per-state index is known; the index requires counting `+0x38` increments across
  `1004,1006,1008,100b,100f` precisely (`0x415087`/`0x4150a3`-area code increments it by one per
  visit for the logo states — confirm the same for the text states before trusting any index).

- **About accepted visually 2026-12-20**: the project owner tested screen 0x2001 and says it looks right (by eye only). Wedstrijd 0x2008 and the credits with intro31/32/41/42 remain open; Controls 0x2009 was also reported by the owner as looking right (by eye only). See `docs/porting-guide/04-other-screens.md`.

- **Cursors missing on the published page (owner report 2026-12-20)**: the original cursors are read from `Pool 'm Up.exe`, which the site never hosts. They load when the player chooses the preinstalled ZIP (it carries the exe; checked with the hash-verified ZIP, console *Cursors loaded from the executable: 4*), or when the exe is selected together with a bare `PoolEmUp.MSF`. With the MSF alone the port uses the default arrow. The page now says so when only an MSF is chosen. Before the ZIP reader fix the ZIP failed to load at all.

- **ZIP reader bug, fixed 2026-12-20 (found on the published site)**: `inspect_zip` read every entry name from the first central directory record (`cd_offset + 46`) instead of the current one, so any ZIP with more than one entry failed (the browser answered *code -2*). The tests only used one-entry ZIPs, which hid it. `tests/security/zip_reader_tests.cpp` now builds a five-entry ZIP (directory, MSF, exe with an extra field, a commented entry, upload file) and a real duplicate-name ZIP; the reader also rejects a record that runs past the central directory. Checked with the owner's `Pool-m-Up_Win_EN_Pre-installed.zip` (md5 `e30f3fd0...`, same as the Internet Archive item `PoolmUp_1020`): 15 entries parse, the WASM loader returns 0. The published `web/poolup.wasm` must be rebuilt and pushed to carry the fix.
- **Game link on the page**: the link field and *Download and play* button were removed because `archive.org` blocks cross-origin downloads (CORS, tested). The page now shows a plain link to `https://archive.org/download/PoolmUp_1020/PoolEmUp.zip` that the player downloads and chooses in the file picker; `?msf=<url>` still works for hosts that allow CORS.

- **Download from a link (owner request 2026-12-20)**: the owner keeps the MSF out of this repository and wants the page to fetch it from another site. `web/index.html` has a link field (also `?msf=<url>`, remembered in `localStorage`) that downloads the file with a progress status, loads it and saves it in IndexedDB. The other host must send CORS headers; the page and the repository do not host or name any source. Checked locally with a copy served by the dev server (`?msf=dltest.bin`, the copy was deleted afterwards). Whether the owner's source may redistribute the file is the owner's responsibility and was not verified.

- **Saved game and GitHub Pages (owner request 2026-12-20)**: `web/index.html` keeps the player's own `PoolEmUp.MSF`/ZIP (and optional `Pool 'm Up.exe` for the cursors; the file input is now `multiple`) in IndexedDB after a successful start and reloads it on the next visit; a *Forget saved game* button clears it. Load order: bundled files next to the page, then the saved copy, then the file picker. `.github/workflows/pages.yml` deploys only `index.html`, `poolup.js` and `poolup.wasm` (it fails if an `.msf`/`.exe` ends up in the site); the MSF and exe stay git-ignored and are never published. Checked locally by saving the MSF, hiding the bundled files and reloading: the game started from the saved copy. **UNVERIFIED**: the workflow has not run (the owner must enable Pages with source *GitHub Actions* in the repository settings); the site serves the committed `web/poolup.wasm`, so rebuild with `ninja -C build-wasm` and commit it after core changes.

- **Display filters (owner request 2026-12-20)**: two checkboxes in `web/index.html`, saved in `localStorage`: *Smooth scaling* (`image-rendering: auto`) and *CRT scanlines* (CSS overlay with a vignette). They only change how the browser shows the canvas; the core framebuffer and game rules are untouched, so they do not count as the AI enhancement package (T026-T030). Four more were added the same day: *Pixel grid (LCD)*, *Bloom glow* (a 160x120 blurred copy of the canvas blended with `screen`), *Vivid colors* and *Black and white*. Checked in the browser pane that the classes apply and the bloom copy receives pixels; the look was not judged by the owner yet.

- **Browser scaling (owner request 2026-12-20)**: `web/index.html` sizes the canvas to the largest 4:3 rectangle that fits the window (`fitCanvas`, on load and resize) and hides the file controls once the game runs (`body.playing`). The framebuffer stays 640x480; pointer input already maps through `clientWidth/clientHeight`. Checked in the browser pane at 1024x768 and 1000x500 (canvas ratio 4:3, no scrollbar).

- **Intro music silent in the browser (owner report 2026-12-20)**: the core does start 6001 `introloo` at `start_intro()` and the game track again when the intro ends (new asserts in `game_render_tests.cpp`, `NullAudio::last_music_size`). Likely cause: the game starts at page load, so the `AudioContext` is created before any user gesture and stays *suspended*. `wasm_host.cpp` now calls `resume()` in `play_sound`/`play_music` and `web/index.html` resumes it on the first `pointerdown`/`keydown`. Checked only that the context is `running` and `poolupMusicSource` exists in the Claude browser pane; the sound itself was not heard. If it is still silent, check the browser console and the `M` (music) toggle.

- **Cue went under the score panel, fixed 2026-12-20 (owner report)**: the port drew the cue before `draw_panel`, so the black score area covered the stick when it pointed down. Static check of the original: the table object `0x301c` is created at `0x407bb2`..`0x407bcb` (`0x403c00`) with layer `0x18`, above every game-screen panel widget (layers 5..0x17 in `game_panel.h`), and the cue widget (`0x40b730` -> `0x42fbc0`) uses layer `0x7fff` inside the table, so the cue is the topmost thing of the screen. `render_table` now draws the cue after `draw_panel` and does not clip it. **UNVERIFIED**: whether the original clips the cue to the table widget rectangle (the owner remembers it always on top, which fits no clip), and the port still draws the panel after the table pieces although the original paints the table (layer 0x18) after the panel widgets; this only matters where they overlap. No automated test; the frame hashes did not change.

- **Bug found by the owner, fixed 2026-12-20 (diamond round points kept dropping after the last ball)**: in the bonus (diamond) round the points are time based ( x4050f0 mode 2) and the display is refreshed by the repeating 500 ms timer  x3142 (event  x51). The original event  x4a handler ( x408f1f,  x408f42.. x408f53) looks that timer up with  x42abe0 and sets its +0x18 = 1, which kills it. The port never stopped it (onus_refresh_at_ in game_core_stub.cpp), so the number kept counting down after every ball was pocketed. Fix: on_diamond_game_over() now resets onus_refresh_at_. Native CTest 22/22 and WASM relinked, but **there is no automated regression test** (the private diamond-clear flow is not reachable from the public GameCore API) and it was not replayed against the original: replay a cleared diamond round in the browser and check the points freeze. Related check still open: the pause flag +0x95/+0xec/+0xe8 of  x404890 (pause and resume, called from  x4092d2/ x409306) is modelled only as 
ow_ms stopping while paused.

- **Hall of Fame accepted visually 2026-12-20**: the project owner tested screen 0x2006 and says it looks right (by eye only; no ini or frame comparison with the original). See `docs/porting-guide/03-hall-of-fame.md`.

- **Intro wired 2026-12-19 (phase 2, T022 still open)**: `GameCoreStub::start_intro()` (new virtual on `GameCore`, called by the native and WASM hosts after `init()`) opens screen 0x2007 and runs `IntroStateMachine` + `ElementTimeline` on `now_ms_`: timers (event 0x55), element finish (event 0x22), click = mouse-up on widget 0x3001 (event 0x12, kills the timer and advances), 0x100a/0x100e/0x1012 swap the canvas to intro2/intro5, the end (event 0x59) requests screen 0x2000. `init()` itself still creates the table; tests in `game_render_tests.cpp` cover black canvas, slide inside its rect, canvases and the hand-off to the table. **UNVERIFIED against the running original**: which surface the elements draw on, the alpha 0 shortcut, the fade source/destination order of mode 4, the slide/fade timing feel, and whether 0x100e's 0 ms timer matches. **2026-12-20: the project owner played the original and this port and reports the intro looks right** (visual check by eye, after the 0x86 colour key fix for logos 831/832/841/842). That closes phase 2 of the porting guide as "visually accepted"; it is not a frame-level comparison, so the points above stay recorded as unverified. T022 itself stays open because it also covers the other screens.

- **Third pass 2026-12-19 (phase 2, supersedes the "credits text" reading above)**: the elements
  are not text. `0x42eb80` slides and `0x42e700` fades a region (or whole logo bitmap) of the intro1
  object loaded at screen `+0x70`, onto a black 640 x 480 canvas (widget `0x3001`). The earlier rect
  table had wrong widths: the real rects are `(248,0,388,94)`, `(273,108,361,124)`,
  `(0,162,478,287)`, `(282,78,412,90)`, `(229,148,423,352)`, `(264,78,394,90)` and
  `(238,148,432,368)`. `0x4535b8` is a duration in ms, `0x4535d8` the slide alignment. The skip flag
  is never written after the constructor, so `0x1012` always holds 30000 ms; a click cancels the
  pending timer (`0x42abe0(1)` `+0x18 = 1`) and advances. Event `0x22` has no argument filter, so a
  finishing element advances the machine (the 800 ms logo ends the pair state early). Ported without
  drawing: `ElementTimeline`, `slide_offsets`/`slide_paint`, `fade_alpha`, element plans per state and
  the corrected tables (`poolup_intro`, native CTest 22/22, WASM relinked). Still open: the mode-4
  blit's source and destination surfaces, whether the elements draw on the window or the widget
  bitmap, and the `IntroScreen` object; `init()` still starts at the table. See
  [0x414b80-intro-state-machine.md](reverse-engineering/0x414b80-intro-state-machine.md).
- **Progress 2026-12-19 (phase 2 note)**: the state machine, jump table, event table and element-index schedule are decoded in [0x414b80-intro-state-machine.md](reverse-engineering/0x414b80-intro-state-machine.md). Corrections to this trace: the hold is 2500 ms for state `0x100a` and 0 ms for `0x100e`; only `0x1012` uses 30000/2000 ms from `+0x3c`. The end sends `0x59` once per advance after `0x1012`, not twice. The four "parallel" tables are one array at `0x453524` read at 7-dword offsets. `+0x38` is 0 at `0x1004`, 1 at `0x1006`, 2 at `0x1008`, 3+4 at `0x100b` and 5+6 at `0x100f`. The `0x4535b8` values (500..1200) are not string pointers; their meaning and the element classes (`0x42e040`/`0x42e700`/`0x42eb80`) remain open, as does the `+0x3c` skip flag. The state machine is now ported as `intro::IntroStateMachine` (`intro.h`/`intro.cpp`, covered by `poolup_intro`); the screen is not instantiated until the element classes are ported.
## Parity checklist (everything left before we start on improvements)

Per the constitution, enhancements (AI upscaling, a renderer change, etc.) come only after parity. This is every open item recorded above, gathered in one place so the next session can pick any of them without re-reading the whole file. Each links back to its traced detail.

### Main loop, screens and menu (biggest remaining area)

1. Replace `game_core_stub.cpp`'s invented shell with the real main loop and window recovered from `0x40c3d0`/`0x409e80`.
2. Port the [intro screen](#intro-screen-0x2007-traced-2026-12-19-continuation-not-ported) (0x2007). Traced and partly ported 2026-12-19: the state machine, the full-screen bitmap order and ids, every delay and duration, the element tables (corrected: there is no credits text, the elements slide or fade regions of intro1 and the logo bitmaps), the element timing, slide geometry and fade alpha (`poolup_intro`), the skip flag (never set; `0x1012` holds 30000 ms) and the natural end (event `0x59`). Still open before the screen can replace `init()`'s direct start: the mode-4 blit's source and destination surfaces (`0x41f350`), the draw-surface model of the elements (window vs widget bitmap, previous-rect restore through `0x403a80`), and the `IntroScreen` object on the `ScreenManager`.
3. Port the target screens as their own classes: 0x2000 (game, beyond its menu furniture), 0x2001 About, 0x2006 Hall of Fame, 0x2008 Wedstrijd, 0x2009 Controls, 0x200a.
4. Wire `screens::ScreenManager` (`0x42af50`/`0x42b0a0`) into the core; resolve factory/cleanup details and widget-tree invalidation (see [screen lifecycle note](reverse-engineering/0x42af50-screen-switch.md)).
5. Trace the untraced Menu-tab event-0x12 sender and the purpose of panel item 0x3157 (no table entry in `0x40ae18`).
6. Trace the game screen's own Menu entry and key handling (labels show N, P, Q; only P and Q are recovered so far).
7. (Merged into item 8. The rules side of the joker choice and event 0x3c is ported. Shot-control state 3, `0x40c038`, is the live hover preview of the ball pick; it is listed under item 8.)
8. Bonus-hunt "rock" balls: the rules side is closed (2026-12-18), the offer UI is open. The full chain is traced and ported in `Match`. The pieces are:
   - At a turn-switching foul, if the player holds a bonus, the switch is deferred and `begin_bonus_choice` runs (`0x40478e`).
   - The offer buttons `0x30fb`/`0x30fc` (GameScreen event `0x15`, `0x409112`/`0x409166`) map to `accept_bonus_offer`/`decline_bonus_offer`.
   - Type and pick run through `0x40c190`/`0x40c1d0`; the pick releases the held bonus.
   - Event `0x3b` reaches the table dispatcher's case `0x40406e` (mode 0 gate, then `assign_special_ball`), which falls through to case `0x3c` (`0x404096`, the deferred switch).
   - Routing proof: the player node's parent is the table node (`0x42afe0`), the same path the shot's `0x2f` takes.
   **Ported 2026-12-18 (offer UI, uncommitted at the time of writing)**: event `0x4d` dialog (bitmap `0xe10` at `(0xe5,0x122)`, buttons `0x30fb` `0xe1a/0xe1c/0xe1b` at `(0x147,0x171)` and `0x30fc` `0xe24/0xe26/0xe25` at `(0x105,0x171)`), event `0x15` routing, message `0x139b`, joker buttons `0x30f6`..`0x30f8` as draggable buttons in player states 3/4 (bitmaps `0x451bb0` up / `0x451bb8` pressed), drag events `0xc`/`0xe`, the state-3 hover `0x40c038` with marker `0x30fe` (event `0x46`), event `0x4c` panel refresh, and `GameCoreStub` gating the cue in states 2/3/4. The `0x4d` decline stopgap is removed. Code: `GamePanel::press/drag_to/release/click_targets`, `Match::hover_bonus_ball/drop_bonus_ball`. Tests: `game_panel_tests.cpp` (dialog and drag flow) and `rules_tests.cpp` (hover).
   **Still open (T020 stays open until compared with the original running)**:
   - Frame animation of the joker buttons (`0x42b570` `+0x83` frame mode) is not ported: the port shows the up bitmap, and the pressed bitmap while dragged.
   - The drag clamp rectangle (`0x419cc0`, widget `+0x24..+0x30`) is not ported, so the dragged joker is not clamped.
   - The ball picked by event `0xe` is the hover candidate (`+0xc4`), as in `0x40c1d0`; the exact pixel offset of `find_ball_near` at the cursor is the one traced in `0x40f0c0`.
   - Whether `0x30fd` (hidden by the refresh at `0x4097b2`) is ever created is untraced.
   - Nobody has played the offer against the original; verify: in 2 players, hold a bonus, scratch or pot an opponent ball, compare the dialog, drag and turn order.
   Event 0x41/0x4f is unrelated (game-over cleanup only). See [0x40c038-joker-ball-pick.md](reverse-engineering/0x40c038-joker-ball-pick.md).

### Ball renderer

9. Confirm the alpha blit's destination layer — same frame vs. a clean background layer (trace the arguments `0x41f100` passes to `0x41f350`).
10. Port the palette-remap branch of `0x401400` (sprite dirty flag `+0xb1`, 4-5-4 inverse colour table).
11. Runtime-compare the pocketed-ball reparent/hide path against the original; trace the caller of `0x40f8e0`.

### Cue sprite

12. Trace the cue widget's draw layer (currently drawn after the rails, not confirmed) and its hide rule (vtable `+0x7c(0)`).

### Game panel

13. Trace the bounce-clip rectangle passed to the digit-widget draw at `0x417190`.
14. Port the animated joker buttons (player states 3/4, `0x42b570`, bitmaps 3501/3511/3521), event 0x46 (slot ball marker `0x30fe`), the diamond-mode panel branches (mode 2 points from time, panel index 0), and the Hall of Fame object created by event 0x41.
15. Trace when `+0xb4` bonus slots are released, and whether `0x404950` resets the player objects' counters on every new rack (the port resets both unconditionally).

### Cursors

16. Resolve the PROVISIONAL assumption that the cue widget covers the whole framebuffer; apply 0x6b/0x69/0x6a once the menu buttons (`0x413460`) and ball-in-hand/`+0x3b` button widgets they depend on are ported.
17. Trace the remaining untraced callers of `0x42df80`/`0x419e30` (list in [Cursors](#cursors-ported-2026-12-12-not-yet-compared-with-the-original)).

### Sound

18. Compare channel arbitration and the bonus-music switch against the running original (not just the recovered formulas).

### Rules / input

19. Recover how the original turns mouse input into shot angle and force for event 0x2f — the cue widget's own state machine (`0x40bbf0` etc.) is ported and verified, but the deeper `0x404190` jump-table note still flags this mapping as "not recovered".

### Settings

20. **Corrected 2026-12-19: there is no registry read in `0x409e80`** — it is `poolemup.ini`-only (`SoundTrack`, `SoundEffects`, the key literally named `"Lost"`, and `[Paths] UploadPath`). The one non-`poolemup.ini` file in this whole path is the exe-basename `.ini` that `0x40c3d0` falls back to for `[Paths] MediaPath` when the relative `Media\PoolEmUp.MSF` path fails to open — port that fallback (and the `"Lost"`/`UploadPath` keys) if settings fidelity needs to go further; see the corrected note under "Screens and menu".

### Setup / installer

21. Import the setup installer: T005, T006, T008 and T009. Blocked by the empty `input/` directory and the unknown setup format.

### Cross-cutting (applies to everything marked "translated, not yet compared" in the table above)

22. Capture reference scenarios on the real original and compare each target (native and browser) under FR-027. A passing CTest suite is not parity: nothing in the [Honest status](#honest-status) table has been runtime-compared with the original yet.
23. Write the per-function notes required by the [translation guide](cpp-translation-guide.md#4-compulsory-form-by-function) in `docs/reverse-engineering/`. None exist yet.
24. Confirm the recovered equal-layer paint order (table pieces, balls/shadows/highlights) against the original's visible stacking.
25. Determine the exact role of `this_01[0x27] = 0x7d` (125) in the joker explosion animation — per-frame duration (as ported) or total duration.

## Reference data

- MSF version 3 with 197 entries: RCX 1, RIW 127, RAX 21, RDX 1, RWAV 20 and 27 of unknown type.
- EXE SHA-256: `efc7b17fcc565e9929986f5d12167f494a04bd74304b8dee83843b5bd16b5ce8`.
- MSF SHA-256: `33441825bb32b3aa86b0a373fa70d8b5222c9c20b4ed27cc18200b644452ef5d`.
- `_extracted/full/` is a local analysis aid. The runtime reads only the user's MSF.
- Distribution: the port ships without game data. The player supplies `PoolEmUp.MSF`. `POOLUP_WASM_BUNDLE_GAME` can bundle a local copy for personal use, outside git.
- Configure remotes, commit or publish only when the user explicitly asks.

## Bonus round (event 0x4f) and called-pocket marker (2026-12-18)

- Traced: GameScreen case `0x41` plays `bonusove` and arms a 3010 ms timer; case `0x4f` (`0x408a7b`..`0x408cf8`) then switches to `bonusloo`, reads the current player's points (`vtable+0xbc(1)`), builds a NEW table with mode 2 (diamond) at the same rectangle (`0x403c00(0x310b, 2, 0x33, 0x14, 0x18, 0x220, 0x12f)`), sets player 0's `+0xc8` = points and `+0xcc` = 0 (`0x40b8c0`), shows message `0x1397` (priority 5), hides the pocketed row, and arms a 500 ms timer that posts `0x51` (numbers-only refresh, `0x4090a1`).
- Ported: `GameCoreStub::start_bonus_round`, `GamePanel::begin_bonus_round`, mode-2 timed points (`0x4050f0`: points − elapsed × 11.111 × 0.001, clock starts when the table is built). Test: `game_panel_tests.cpp`.
- The numbers refresh every 500 ms during the diamond round: the timer `0x3142` created by event `0x4f` has interval `0x1f4` (`0x408c87`) and its repeat flag `+0x28` is set to 1 (`0x408ca6`), posting `0x51` (`0x4090a1` -> `0x4094b0(0,0,1,0,0,-1,0)`). Diamond points therefore visibly count down while the clock runs. Ported: `bonus_refresh_at_` re-arms every 500 ms until the next table.
- UNVERIFIED: where the original builds the diamond rack (`0x404950`) after `0x403c00`; the port builds it at once. The `0x4f` path has no one-player gate in the disassembly, so a two-player game also enters it. Whether the clock stops at the diamond game over is not traced (the repeating refresh keeps computing the lower value). Compare with the original running.
- Fixed: the called-pocket cross (`0x410630`) is a child of the table widget, so its `0x4528fc`/`0x452914` coordinates are relative to the table origin (add `kTableX`/`kTableY`); it was drawn 51 px left and 20 px up.

## End of the diamond round, event 0x4a (2026-12-18)

- Traced `0x408f1f`: final points `0x4050f0(0)` go to the Hall of Fame object (`0x409c90` -> `0x412270`, posts events `0x63`/`0x62`); the table creates bitmap widget `0x310c` (bitmap `0x145a` at `(0xbc, 0x29)`, layer 3, `0x4103a0`) and a timer widget `0x3109` (event `0x55`, not traced); channel 0 stops and music index `0xe` (RWAV 6016) starts; a 6000 ms timer (`0x3117`) posts `0x4e`, which hides `0x3109` and sends `0x5d` = screen `0x2006` (Hall of Fame).
- Ported: banner, music change and the 6000 ms timer (`GameCoreStub::on_diamond_game_over`).
- Still open: the Hall of Fame screen `0x2006` itself (`0x417580`, not `0x417450`, which does not exist; `0x417450` is inside another function). At event `0x5d` the port logs a warning and stays on the table. The high-score object is now ported (next section).
- `0x3109` timer and event `0x55` (traced 2026-12-19): `0x4103a0` creates the banner `0x310c`, enables widget `0x3109` (`0x4104b0` does the same) and arms a 0x46 ms timer that posts `0x55` to the game screen's event node. Nothing handles `0x55`: the game screen switch covers events `0xc..0x52` only (bound `0x46` at `0x40854f`) and the app switch (`0x40a4a0`, events `0x12..0x66`) maps it to the default handler `0x40ad2d`, which returns false. The timer is effectively a no-op; no port is needed unless a later trace finds another handler.

## High scores / Hall of Fame table (2026-12-19)

- Object layout (`0x411940`): eight 0x14-byte MSVC6 `std::string` names at `+0x00`, eight scores at `+0xa0`, eight "Dommelsch" counters at `+0xc0` and eight code strings at `+0xe0`. Every slot starts as name "Lost Boys", score 0, games 0 and the matching code. `0x411b50` reads `poolemup.ini [HighScores]` `Name/Score/Dommelsch/Code/Count` and keeps an entry only when the stored code equals the computed one (`0x42c940`). `0x411fc0` writes those keys back.
- Insert (`0x412270`): the search at `0x4122a3` skips while `games >= entry.games`, or `games` equal and `score >= entry.score` (signed). Rank 8 returns -1 (`0x4122c9`). Entries `rank..6` shift to `rank+1..7` (name, code, score, games) and the new entry is written at `rank`, with a fresh code. The `param_4 != 0` branch renumbers the `Games\HighNN.game` files: the shift loop removes `High(i+1)` and renames `High(i)` to `High(i+1)` for i = 7 down to rank+1, then (after `0x411fc0` saves the ini) removes `High(rank+1)` and renames the new replay to it. `0x424600` is a file delete (`OpenFile` `OF_DELETE`) and `0x424650` is `MoveFileA`. Ported as `replay_file_name`/`replay_insert_ops` (path operations only; the host file calls are not wired). `0x409c90` passes 0, so gameplay does not use it.
- Code (`0x4154d0` -> `0x4160c0`/`0x4160f0`/`0x4161b0`/`0x416270`): the text `name + decimal(score) + decimal(games)` is XORed with `0x51` and hashed with MD5 whose initial state is A `0x76452301` and D `0x10325467` (the other two words and all 64 round constants are standard MD5). Each digest byte becomes `byte % 26 + 'A'`, 16 letters.
- Game over (`0x409c90`, called at `0x408f1f` after `0x4050f0(0)`): when the final points are positive, insert `("Player", points, 1)` and post event `0x63` with the rank, then `0x62` when the rank is valid.
- Ported: `high_score.h`/`high_score.cpp` (`Table`, `insert`, `insert_verified`, `make_code`, `md5_digest` with a configurable state), covered by the new `poolup_high_score` suite (18th). The MD5 transform is checked against standard MD5 vectors with the standard state; the code values are checked against the traced algorithm. `GamePanel::points_for` now holds the `0x4050f0` formula shared by the panel refresh and the game over, and `GameCoreStub::on_diamond_game_over` inserts the final diamond points into `high_scores_`.
- Ini keys are ported too: `Table::load_ini` (`0x411b50`: `Count`, then `Name/Score/Dommelsch/Code<i>`, strings truncated to `0x7f` by the `0x80` profile buffer of `0x42dd20`, integers parsed like `atoi` by `0x42ddb0`, an entry kept only when its code matches) and `Table::save_ini` (`0x411fc0`: entries while games > 0, then `Count`).
- Persistence is wired through `platform::Storage`: `GameCoreStub::load_high_scores` at init (`0x411940` -> `0x411b50`), `save_high_scores` at shutdown (`0x411ae0` -> `0x411fc0`) and when leaving the Hall of Fame screen (the back-button case `0x4180ea` reaches the `0x412d70` file family), keeping the section text under `poolemup.ini/HighScores` (`format_ini_section`/`parse_ini_section`). `poolup_game` checks a verified entry survives a round trip and that a wrong code is dropped.
- Both hosts now persist: `Win32Storage` reads and writes sections of `poolemup.ini` in the working directory (the same relative file the original opens), keeping other sections; `WasmStorage` stores each key in `localStorage` under `poolup:`.
- Settings use the original `[Settings]` keys too: `0x409e80` reads `SoundTrack` (into `+0xe5`), `SoundEffects` (`+0xe6`), `Lost` (`+0xf4`) and `[Paths] UploadPath`, each defaulting to 1 (or 0 for `Lost`) when absent; `0x40a2a0` writes them back. The port maps `SoundTrack`/`SoundEffects` through `ini::Section` (old 2-byte blob still read as a migration) and does not model `Lost` or `UploadPath` yet.
- Open: events `0x62`/`0x63` are not routed (traced, see [Name entry on the Hall of Fame screen](#name-entry-on-the-hall-of-fame-screen-traced-2026-12-19-not-ported): `0x63` stores the rank that makes the Hall of Fame screen open a name edit field, which the port lacks), the Hall of Fame screen `0x2006` is only partly ported (see its section), and the insert has not been compared with the running original.

## Font and text (2026-12-19)

- Font object (`0x4310d0`): the glyph atlas is MSF `0x164e` (5710 "letters") or `0x164d` (5709 "letterss"), both RIW 880 × 16. The metrics come from `0x164f` (5711 "fontdata"): a ushort at `+0x130`, a ushort at `+0x132`, then 256 ushort advances. `+0x30` holds the low byte of each advance (byte store) and `+0x144` holds their prefix sums, which are the glyph x positions in the packed atlas. `0x425490` is the MSF entry lookup (22-byte records: id, type fourcc, offset at `+0xe`, size at `+0x12`); `0x424b20` is the 16-bit stream read.
- Data check: the 256 advances of the original `fontdata` add up to exactly 880, the atlas width, and the second word is 16, the atlas height. Widths: space 11, '0' 14, 'A' 16, 'm' 19; x: '0' 65, 'A' 216, 'm' 692.
- Text width (`0x431800`, font vtable `+0x10`, called by the text object's `0x426500`): sum of `+0x30[byte]` until a NUL or the length runs out.
- Text draw (`0x426340`, DC-wrapper vtable `+0x10`): the bitmap-font path calls the font's `0x431840`, which locks the atlas (`0x41e8d0`), walks the string, and for every glyph with width > 0 blits the atlas columns `[+0x144[c], +0x144[c] + +0x30[c])` through `0x41f300`, advancing the pen by the width, then unlocks (`0x41e900`). The GDI branch uses `0x431ae0`/`0x431b90` and `TextOut`-style DC calls.
- Vertical geometry of `0x431840`: the source rect is the glyph columns x all rows `[0, +0x1c)`, where `+0x1c` is the bitmap height (16, set from the atlas object in `0x4310d0`). The destination top is `y + +0x132 - +0x1c` and its bottom is `y + +0x132`. `0x430f80` overwrites `+0x130`/`+0x132` with the ascent/descent of the text object (`0x4265a0`/`0x426620`, GDI `GetTextMetricsA`), so once that runs `y` is the baseline (top = y - ascent). Before it, `+0x132` is 16 and `y` is the top. The exact descent value is not recorded yet.
- Blit evidence (not yet proven against the original): the RIW of each atlas has no RAX mask (header byte `0xe` bit 3 clear), so the mask branch of `0x41edb0` does not apply. The atlas backgrounds are exactly the two UI background colours: 125 (55,59,68 dark grey) for "letterss" and 203 (black) for "letters", and `menu8grn`/`hof8grnd` are dominated by 203. Palette index 0 is white, so a colour key on 0 would erase the bright glyph edges. This points to an opaque copy with an atlas chosen to match the destination background, but the bitmap object's draw mode (`+0xbc`) and the vertical span are still not traced.
- Ported: `font.h`/`font.cpp` (`font::Metrics::parse`, `text_width`, `layout_text`, `extract_glyph`, `draw_text` into an indexed top-down `Surface` with the bottom-up mapping and clipping), covered by the new `poolup_font` suite (19th). The tests check the atlas dimensions, the glyph columns, that all 256 glyph cells tile both original atlases row by row, and the upright blit with clipping. `draw_text` copies every pixel (opaque) and is marked UNVERIFIED for that mode.
- Not ported yet: the text object (`0x431ae0`), the extent function (`0x430f80`) and the GDI fallback (`0x4265a0`/`0x426620`), so the ascent/descent are unknown and callers place text by cell top.

### Hall of Fame screen 0x2006 (traced and partly ported 2026-12-19)

- The screen class is tag `0x7350`, constructor `0x417440` (the earlier `0x417450` is inside it). Its content constructor `0x417580` is referenced from the target table at `0x453d3c`; the event handler is `0x417c40` (event switch over `0xf..0x5c`, tables `0x4183c8`/`0x4183b0`), and `0x417b80` is the destructor.
- Screen fields: `+0x8c` holds eight name-bitmap objects, `+0xb4` the selected rank, `+0xb8` the previous one, `+0xc0` the valid count. The hi-score table is child 5 of `+0x5c`; `0x4132e0` reads entry i (name, score, games).
- Content (`0x417580`): bitmap `0x3001` = 1000 at (0,0) layer 1; `0x3123` = `0x13f6` at (0x86,0x11) layer 2; `0x3124` = `0x13ec` at (0,0) layer 2; the menu tab/catcher/panel furniture; button `0x3145` (`0x1b94`/`0x1b95`/`0x1b96`) at (0xbf,0x130); bitmap `0x3127` = `0x165a` at (0x5d,0x193) layer 5, hidden. For each entry with score > 0 it builds a name bitmap with the font and a 4-digit number widget `0x313e+i` at x = `0x453c28[i]` (88, 114, ..., 270), y 0x15e.
- Selection (`0x417c40`, events `0x22` and `0x5a`, widget `0x1013`): if selected < count, show name widget `0x3147+rank` at (x[rank], 0xb4) layer 3, a text widget `0x1013` at (x[rank], 0x64) size 0x82 x 0x10, set the rank's number widget, then advance the selection. The constructor ends by emitting `0x5a` with argument `0x1013` (`0x417b44`), so the first entry is shown once. The `0x42eb80` call in the same case gets `0xc8` among its arguments and creates the `0x1013` object the destructor later finds; the port reads this as a 0xc8 ms timer that posts `0x22` (INFERRED), so one entry is revealed per tick.
- Event map of `0x417c40` (byte table `0x4183c8`, jump table `0x4183b0`, events `0xf..0x5c`): `0xf`/`0x10` -> `0x417deb`; `0x15` (button click) -> `0x4180ea`; `0x22`/`0x5a` -> `0x417c83`; `0x54` -> `0x417e4b`; `0x5c` -> `0x417e91`; everything else returns.
- Ported (`GameCoreStub::enter_hall_of_fame`/`render_hall_of_fame`): the screen is reachable from the Menu item 0x314e and from event 0x5d after the diamond round, and draws bitmap 1000, then 5100, then 5110 at (0x86,0x11), then for every revealed entry with score > 0 its name at x 0xb4 through the font (`draw_text`, opaque blit) and its 4-digit score as a real `panel::NumberWidget` (0x313e+i, x 0x15e, row y = `0x453c28[rank]`, count-up with the 0x32 ms timer), then the menu furniture. Entries are revealed one per 0xc8 ms (`hof_shown_`, `hof_reveal_at_`). The Menu tab/panel works on this screen too (the app events 0x12/0x15/0x1a are screen independent). Escape returns to the menu (port behavior; widget 0x3145 is the Upload export, not a back button).
- INFERRED, not confirmed: the name column x 0xb4 shares the score row y (the widget constructor's argument order was decoded but not cross-checked), the return path to the menu, and the opaque blit.
- `poolup_game` reaches the screen through the menu with two entries (`Player 1000`, `Rival 500`), asserts that the frame changes, that the second entry appears after 200 ms and that nothing changes afterwards, and that Escape returns.
- Still unknown: the exact paint composition, what the `0x1013` edit/text shows, and how the selection advances precisely. A reference screenshot of the original screen is needed to settle the layout.

#### Widget `0x3145` is not a back button — it is "Upload" (local HTML export, traced 2026-12-19)

An earlier note in this file and in `tasks.md`/`FOLLOWUP-FOR-NEXT-AI.md` assumed `0x3145` was a
"back" button that returns to the menu. Disassembling its handler (`0x4180ea`, no Ghidra
pseudocode exported; read with `objdump -d -M intel`, file offset = VA − `0x400000`) shows this is
wrong: there is no screen switch anywhere in `0x4180ea`. Full trace:

- `0x4180ea` fires only for widget id `0x3145` inside the `0x417c40` event-`0x15` case. It looks up
  the hi-score table (child 5 of `+0x10` via `0x419430`, the generic widget-list search helper also
  used at `0x417c94`/`0x417db2` for the reveal/hide loops) and, for ranks 4..0xb (all 8 entries),
  formats each entry's `CString` through `0x42c200` (a bounded-length string formatter/copy,
  `s_` label `d`, used elsewhere for plain `%s`-style copies).
- It then calls `0x412d70(table_handle, name_or_null, …8 formatted strings…)`. `0x412d70` (fully
  decompiled, `_analysis\decompiled\functions\0x412d70.c`) builds an HTML document in memory
  (`0x4128a0` fills the body, `0x424480` builds the path object from the exe's module filename
  directory, `s_PoolHighscore_html_0045f48c` = the literal string `"PoolHighscore.html"`, joined
  under a subdirectory whose name is the literal string `s_Upload__0045f258` = `"Upload\"`), deletes
  any existing file at that path (`0x424600`, `OpenFile`/`OF_DELETE`), writes the HTML
  (`0x425190`), closes it (`0x4247c0`), and — only if the write produced more than zero bytes —
  calls `0x425640(0x46a9f8)` with the same path.
- `0x425640` (fully decompiled) is exactly `ShellExecuteA(GetDesktopWindow(), NULL, path, NULL,
  NULL, SW_SHOWNORMAL)`: it opens the freshly written `Upload\PoolHighscore.html` with whatever
  the OS associates with `.html` (the user's default browser), entirely offline — there is no
  network call, no upload to a server, and no `http://`/`https://` URL anywhere in this chain.
  "Upload" is just the subdirectory name the original author chose.
- Back in `0x4180ea`, if the write/open failed (`0x412d70` returned 0, i.e. `ShellExecuteA` was
  never reached or returned ≤ 32), the handler allocates and shows an error bitmap widget `0x3140`
  (bitmap id `0x16c6`) at `(0x61, 0xcc)` plus a full-screen catcher `0x3141` behind it — presumably
  "could not export" feedback. Nothing in `0x4180ea`, on success or failure, switches screens or
  returns to the menu.
- The button's own bitmaps (`0x1b94`/`0x1b95`/`0x1b96` = ids `7060`/`7061`/`7062`) do **not** exist
  in the FR-005 MSF (`_extracted\full\manifest.json` has no entry `7060`), so this button cannot be
  drawn with the data the port has, and `0x16c6` (the failure bitmap) was not checked either.
  Either this MSF ships without those resources, or they load from somewhere other than the MSF
  catalog for this one button; the loader used elsewhere (`0x41d190`/`0x41d560`) does not show an
  exe-resource fallback, so this is unresolved, not assumed.
- **Decision (not a gap to fill blindly): do not port the Upload/ShellExecute feature.** It writes
  to a relative `Upload\` directory next to the executable and shells out to the OS's default
  `.html` handler — both are native-desktop-only side effects with no web equivalent, the exact
  HTML byte layout (`0x4128a0`/`0x424480`) is not traced, and the button cannot currently be drawn
  at all (missing bitmaps, above). Reproducing it would mean inventing the parts that are missing
  (the bitmaps) while the parts that are traced (file write + shell-open) have no WASM target and
  no gameplay value. This is a recorded, evidenced decision per the constitution's "evidence-based
  fidelity" principle, not an invented or skipped behavior — a future session can still port the
  HTML body (`0x4128a0`) as a native-only feature if the missing bitmaps are ever located.
- **The real return-to-menu path is unaffected**: it was never implemented by `0x3145` in the
  original, so the Menu tab/panel (already ported, screen-independent) and Escape (already ported
  in `GameCoreStub`) remain the only traced ways out of this screen. No port change was needed here.
- The `0x417dad` branch of `0x417c40` (taken once every entry has been revealed, i.e.
  `shown >= valid_count`) calls vtable `+0x7c(1, 0)` and then `+0x20(0,0,0)` on widgets
  `0x3157`..`0x315a`. **Corrected 2026-12-19 (later): `+0x7c(1, …)` is "show", not "hide"** (the
  `0xf`/`0x10` hover cases at `0x417e06` pass `event == 0xf` as the same first argument, and the
  constructor creates the name editor with `+0x7c(0, 0)` to start hidden). So the earlier
  "loading/spinner" reading was wrong: `0x3157` is the **name edit field** described in the next
  section, shown once the reveal ends. What `0x3158`..`0x315a` are is still untraced.

#### Name entry on the Hall of Fame screen (traced and ported 2026-12-19; not compared with the original)

**Ported 2026-12-19:** 
ame_entry.h/.cpp (`NameEdit`: selected-first-key replace, backspace, Enter, font-advance filter, one-line width cut), `highscore::Table::rename` (`0x412850` + code `0x413350`), `platform::Input::take_typed_chars` (Win32 `WM_CHAR`, browser `poolup_text_input`), and the screen wiring in `GameCoreStub` (pending rank from the game over, field shown after the reveal, drawn with the letterss atlas 5709, Enter saves the ini; the global Q quit is off while the field is visible). Tests: `poolup_name_entry` (21st suite). Native CTest 20/20, WASM relinked. Not covered by a test: the screen wiring (reaching the game over needs a full diamond round) — verify by playing. UNVERIFIED parts: the width rule (the original uses the rich-text layout `0x433f70`), caret/selection colours, event 8 handler (the port keeps the rank until the next game over), event `0xc` as the pending-rank reset, widget `0x3158` shown after the commit (`0x4180a1`), and the empty-name case.

The user noticed the port does not let the player change the name after a round. **The original
does.** The port inserts `("Player", points, 1)` (`0x409c90`) and the name can never change. Trace:

- `0x409c90` sends, through `this+0x4c` vtable `+0xc` (event up the tree), event `0xc` (cleanup),
  then `0x63` with the rank and, when valid, `0x62` with the rank.
- App handler `0x40a4a0`: event `0x63` (`0x40aa0a`) stores the rank in app `+0x204`. Event `0x62`
  (`0x40a9ad`) keeps a list at app `+0x1f0` (count) / `+0x1f4..` (ranks): every stored rank `>=` the
  new one is incremented, then the new rank is appended (bookkeeping for the `GamesHighNN.game`
  replay files that `0x412270` renumbers).
- Hall of Fame constructor `0x417580` ends by sending event `8` up the tree
  (`FUN_00419430(this+0x5c, 8, 0, &rank)`). The result is stored in screen `+0xb4` and `+0xb8`
  ("editing rank"; -1 when the player did not enter the table). UNVERIFIED: the handler of event 8
  (presumably returns app `+0x204`) was not located.
- When the rank is `>= 0` the constructor (`0x417a54`..`0x417b3d`) builds a `0x80`-byte CString (the
  entry's current name, `0x413320`) and creates an **edit widget** with `0x418450` (class tag
  `0x7345`, base `0x4333c0`): id `0x3157`, x `0xb4`, y `0x453c28[rank]`, layer `0x64`, size
  `0x82 × 0x10`, font `0x164d`/`0x164f` (`letterss`) and the CString. It copies three words from
  `0x46aa28..0x46aa2c` into `+0xe4/+0xe6/+0xe8` (colours, UNVERIFIED), calls vtable `+0x80(1)`
  (focus/enable, UNVERIFIED) and `+0x7c(0, 0)` (hidden). The reveal branch `0x417dad` then shows it.
  `0x418450` fields: `+0x138 = 0x7fffffff`, `+0x13c = 1`, `+0x140 = 1`, caret `+0x144 = 0`, text
  CString `+0x78`; its key handler (`0x4185a0`..`0x4187d0`) moves the caret, deletes, and posts event
  `0x54` to its parent. The only other creator of this class is the two-player screen `0x410c20`
  (ids `0x3128 + i`), so it is the generic name-entry control of the game.
- Screen handler `0x417c40`: event `0x54` whose key record has byte `+2 == 0x0d` (Enter) sends event
  `0x5c` with the edit widget (`0x417e4b`). Event `0x5c` (`0x417e91`) reads the text through vtable
  `+0xa4` (`0x417ee2`), deletes the old name bitmap widget `0x3147+rank` (`0x41b7b0`), rebuilds the
  name bitmap from the new text with the font (`0x431070` width, `0x4264b0` draw, as the constructor
  does), calls `0x412850(table, rank, text)` (assigns the name and recomputes the entry code with
  `0x413350`), saves the ini (`0x411fc0`), sets `+0xb8 = -1`, and shows widget `0x3147 + …`
  (`0x4180a1`..`0x4180c6`: clears `+0x3a`, vtable `+0x80(1)`, `+0x7c(0,1)`, redraw).
- Open before porting (do not invent): the edit widget's full key handling (`0x4185a0`..`0x418840`
  and its base `0x4333c0`: which keys, the length limit, how `+0x13c = 1` evolves, caret drawing and
  blink), its text getter `+0xa4`, the exact handler of event 8, the colours at `0x46aa28`, and
  whether the default `"Player"` is pre-selected. The host must also forward keyboard characters,
  which the platform input interface does not carry today. Port plan: `font::draw_text` already
  renders the name; add a core text-entry widget, route key events, wire `0x5c` to
  `high_score::Table` (rename + `make_code`) and `save_high_scores`, with tests first.

## Session notes (2026-12-19, implementation continuation)

Short index of what was ported after the documentation-only traces above; the details are in each
section.

- `widget.h`/`widget.cpp`: the event chain slots `0x4192c0`/`0x419330`/`0x419390`
  (`event_down`/`event_up`/`event_dispatch`) and the mouse slots of the bitmap
  widget (`0x11`/`0x12`), button (`0x15`) and catcher (`0x19`/`0x1a`) are
  ported and covered by `poolup_widget`. The menu is wired through them: the
  sink subobjects form a parallel tree (`0x42afe0` links `child+0x4c` under
  `parent+0x4c`), so `event_dispatch` climbs the parent chain to the app
  handler at the root. `Widget::request` ports `0x419430` (own handler,
  previous sibling, parent) and the root answers request kinds 5 and 8. The
  app music object (`+0x58`) is attached: a screen change dispatches event
  `0x58` (RWAV 6001 on the intro, 6000 otherwise), the game screen releases
  it, and the arbitration of the shared music channel is UNVERIFIED. See
  [App event routing](reverse-engineering/0x40a4a0-app-events-and-screen-catalog.md).
- About screen `0x2001` content ported in the stub: the `+0xa0` hook `0x40d110` creates bitmap
  widgets `0x3001` (bitmap 1000, layer 1), `0x3123` (5110 at (0x86,0x11), layer 2), `0x3124`
  (5100 at (0,0), layer 2, created after 0x3123 so it paints first), `0x3125` (1800 `aboutpoo`
  at (0x5e,0xc), layer 3), the Menu tab `0x311c` (cursor 0x6b), catcher `0x3118` and panel
  `0x311d`; `render_about` draws them and the menu furniture. The About constructor is
  `0x40d090`, not `0x40d080` (that value is the shared last argument of every `0x42ff90`
  registration; see the phase 1 note). Item `0x3155` opens it (guard: active tag `0x6372`),
  Escape returns to the idle menu (port behavior; `0x410aa0` handles no keys). Covered by
  `poolup_game`.
- Controls screen `0x2009` content ported in the stub: the `+0xa0` hook `0x410880` creates
  `0x3001` (bitmap 1000, layer 1), `0x3123` (5100 at (0,0), layer 2), `0x3124` (5105
  `controls` at (0x60,0xd), layer 3), the Menu tab `0x311c` (cursor 0x6b), catcher `0x3118`
  and panel `0x311d`, and sends event `0x56` (hide cursor, not modelled); `render_controls`
  draws them. Item `0x3150` opens it (guard: active tag `0x6350`). Covered by `poolup_game`.
  The Wedstrijd screen `0x2008` (`0x4142e0`) is larger (buttons `0x3122`/`0x311b` through
  `0x42b570`) and is not ported.
- Screen `0x200a` (`0x410af0`, tag `0x7550`) is the plain furniture screen: its `+0xa0` hook is
  exactly `0x410c20` (background 5100, Menu tab, catcher, panel). The port's idle menu now maps
  to this real screen (id `0x200a`) instead of an invented id 0; using it as the post-Escape
  idle screen stays port behavior until each screen's key handling is traced.

- `high_score.h`/`high_score.cpp` + `poolup_high_score`: 8-slot table (`0x411940`), sorted insert
  (`0x412270`), modified-MD5 code (`0x4154d0`), ini keys (`0x411b50`/`0x411fc0`), replay file names
  and renumbering ops, section text codec.
- `ini.h`/`ini.cpp`: shared `Key=Value` section text and `atoi` semantics for the profile API.
- `font.h`/`font.cpp` + `poolup_font`: width table from 5711 (prefix sums = atlas x), text width
  (`0x431800`), glyph run, glyph cells, indexed text blit with the bottom-up mapping (`0x431840`;
  opaque mode UNVERIFIED). Text object `0x431ae0` and extent `0x430f80` still open.
- Hall of Fame screen `0x2006` partly ported: backgrounds 1000/5100/5110, names through the font,
  4-digit scores as real `NumberWidget`s (count-up), one entry revealed per 0xc8 ms, menu
  furniture, Escape to the menu. Upload button `0x3145` deliberately not ported.
- Settings now use `poolemup.ini [Settings] SoundTrack`/`SoundEffects` (old blob read as
  migration). `Lost` (`+0xf4`) and `[Paths] UploadPath` are traced but not modelled.
- Persistence: `Win32Storage` reads/writes sections of `poolemup.ini`; `WasmStorage` uses
  `localStorage`. High scores load at init and save at shutdown.
- Fixed: `NumberWidget::render` stored the divided local in `drawn_` (bounce never settled;
  `0x416db0` ends with `+0xa8 = +0xa4`); the diamond `0x51` refresh timer repeats every 500 ms
  (`0x408c87`, repeat flag `0x408ca6`).
- Verified: native CTest 19/19, Emscripten build relinked. Nothing here was compared with the
  running original; the Hall of Fame layout keeps inferred parts listed in its section.
