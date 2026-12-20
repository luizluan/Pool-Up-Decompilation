# Follow-up for the next AI session

This note is a self-contained briefing for an AI (or person) taking over the Pool 'm Up
decompilation/port. It complements `docs/HANDOFF.md` (long, factual, per-address) and does not
replace it. Read this first, then the sections of `HANDOFF.md` it points to.

Last pushed commit when this was written: `ce6682e` on `main`
(`origin` = `https://github.com/luizluan/Pool-Up-Decompilation.git`).
Do not commit or push unless the user explicitly asks (AGENTS.md).

The user speaks Portuguese. Talk to them in Portuguese. Write code, comments, docs and commit
messages in English.

## 1. Rules you must follow (summary of AGENTS.md and the constitution)

- Sources of truth: `specs/001-cross-platform-port/{spec,plan,tasks}.md`,
  `.specify/memory/constitution.md`, `docs/cpp-translation-guide.md`. Read the constitution before
  changing code. Read `tasks.md` and `docs/HANDOFF.md` when starting or closing a task.
- Goal: classic recompilation. Behaviour must come from the original pseudocode and x86
  instructions, never from guesses. If evidence is missing, write down the original address, the
  unresolved behaviour and how to verify it, and leave the task open. Never invent controls,
  physics, art, timing or rules.
- The C++ core (`src/core`, `include/poolup`) must not depend on Win32, MFC, SDL, browsers or
  absolute paths. Host code lives in `apps/` and `web/`.
- C++20 + CMake only. No Python tests or reference checks of game behaviour. (Python exists only
  in `scripts/analysis/scan_functions.py`, an offline catalog helper, and inside Emscripten.)
- Write the test first whenever the expected behaviour can be derived from the original. Keep the
  original address in comments and tests.
- Mark a task `[x]` only after its stated verification passes. T020 stays `[ ]`: nothing has been
  compared with the running original yet.
- Never commit the game, installers, MSF files, extracted/derived assets, downloaded tools or
  models. `.gitignore` already excludes `Pool 'm Up/`, `_analysis/`, `_extracted/`, `_tools/`,
  `input/`, `build/`, `build-wasm/`, `*.exe`, `*.msf`. Never run the installer.
- AI upscaling and enhancements come only after parity.

## 2. Where things are

| What | Where |
| --- | --- |
| Original game (local, untracked) | `Pool 'm Up\Pool 'm Up.exe` (x86 PE, image base `0x400000`) |
| Ghidra 12.2 pseudocode, one file per function | `_analysis\decompiled\functions\0xADDR.c` (2261 functions; `0x436852` failed to decompile) |
| Decompile index/journal | `_analysis\decompiled\decompile-index.json`, `decompile-journal.jsonl` |
| Function catalog (callers, callees, APIs, MSF ids, strings) | `_analysis\catalog\functions.csv`, `callgraph.json`, `clusters.json`; docs in `docs\decompilation\` |
| Raw x86 disassembly (regenerable, see below) | `C:\Users\Luiz Luan\AppData\Local\Temp\poolup_disasm.txt` |
| Reverse-engineering notes | `docs\reverse-engineering\*.md` |
| Core | `src/core/**`, `include/poolup/**` |
| Tests (CTest, 17 suites) | `tests/**` |
| Native host / web host | `apps/native/`, `web/` (`web/poolup.js` and `web/poolup.wasm` are committed build outputs) |
| Toolchain | `C:\Users\Public\poolup-toolchain` (mingw64, ninja, cmake, emsdk, ghidra, jdk, rea) |

`_analysis\` is ignored by git: if the folder is missing on a new machine, the pseudocode has to
be regenerated with Ghidra (the `rea` tooling in the toolchain folder produced it; the manifest
`_analysis\decompile-manifest.json` records the exact operation).

## 3. How I extract game behaviour (the method)

For every behaviour I port, I follow the same loop:

1. **Find the function.** Search the catalog and pseudocode for the event id, string, MSF/bitmap
   id or global I care about:
   ```powershell
   Select-String -Path _analysis\decompiled\functions\*.c -Pattern '0x4f' -SimpleMatch | Select-Object -First 20
   Select-String -Path _analysis\catalog\functions.csv -Pattern '0x40c038' | ForEach-Object Line
   ```
   `functions.csv` has `called_by` and `calls`, which gives a cheap call-graph walk.
2. **Read the Ghidra pseudocode** (`_analysis\decompiled\functions\0xADDR.c`). It is a good
   guide but not trustworthy for details: jump tables (event switches) are often wrong or
   missing, `this` offsets are anonymous, float/ftol sequences are mangled, and some functions
   have no pseudocode at all (event handlers inlined into big switch functions).
3. **Confirm in the x86 disassembly** whenever the pseudocode is missing, odd, or the exact
   constants/branches matter. Generate the disassembly once:
   ```powershell
   . docs\toolchain-env.ps1
   objdump -d -M intel "Pool 'm Up\Pool 'm Up.exe" > "$env:TEMP\poolup_disasm.txt"
   ```
   File offset = VA - `0x400000`. A reliable lookup (plain `Select-String -SimpleMatch` with the
   address often misses; use an exact instruction start and a regex):
   ```powershell
   $lines = Get-Content "$env:TEMP\poolup_disasm.txt"
   $i = 0..($lines.Count-1) | Where-Object { $lines[$_] -match '^\s*40c038:' } | Select-Object -First 1
   $lines[$i..($i+80)]
   ```
   Addresses must be instruction starts (some "addresses" from notes, e.g. `4050f0`, are not).
4. **Read constants and tables straight from the exe**, not from the pseudocode: jump tables,
   byte index tables, float constants, coordinates, bitmap ids.
   ```powershell
   $b = [System.IO.File]::ReadAllBytes("Pool 'm Up\Pool 'm Up.exe")
   function Get-Dw($va) { [BitConverter]::ToUInt32($b, $va - 0x400000) }   # do NOT name it `rd`
   function Get-Wd($va) { [BitConverter]::ToUInt16($b, $va - 0x400000) }
   ```
   (`rd` is a PowerShell alias for Remove-Item, and a function with that name silently loses.)
   Remember the exe's `.data` section may be file-backed at a different offset than VA - base;
   check the section table if a value looks wrong.
5. **Trace the dispatcher, not just the leaf.** Most game behaviour is an event. The model:
   each widget has an event node at `+0x4c`; emit is `0x419390` (own handler at `+0x1c`/`+0x20`,
   then the parent's `+0xc`). The Match dispatcher is `0x403f50`; the GameScreen handler uses byte
   table `0x40923c` and jump table `0x4091bc`, indexed by `event - 0xc`. Find who emits an event
   (callers of `0x419390` with that id) and who handles it.
6. **Write a test first** (`tests/game/*.cpp`) that encodes the traced behaviour with the original
   address in a comment, then port. Core logic goes in `src/core/game/rules.cpp`,
   `game_panel.cpp`; screen/UI wiring that is not yet in the core lives in
   `src/core/game/game_core_stub.cpp` (a host-facing stub that is progressively being replaced).
7. **Record it.** Add to `docs/HANDOFF.md` (what was traced, what is still unverified) and, for
   big topics, a note in `docs/reverse-engineering/0xADDR-topic.md`. Open questions get an address
   and a "how to verify" line.

Rule of thumb I used: pseudocode to understand intent, disassembly to confirm numbers, exe bytes
for data. When a trace contradicts an earlier note, fix the note (this happened with event
`0x4f`: the earlier "game-over cleanup" reading was wrong, it is the diamond bonus round).

## 4. Build, test, run

```powershell
. docs\toolchain-env.ps1
ninja -C build
ctest --test-dir build --output-on-failure      # expect 19/19
```
WebAssembly (same core, Emscripten):
```powershell
$env:EMSDK_QUIET=1; . C:\Users\Public\poolup-toolchain\emsdk\emsdk_env.ps1; ninja -C build-wasm
```
The Binaryen 134/133 warning is harmless. Shell state does not persist between tool calls in the
Claude Code PowerShell tool, so source the environment in the same command.

Web preview: `.claude/launch.json` has a `web` server (python `http.server`, port 8765). Open
`http://localhost:8765/web/` and hard-reload (Ctrl+F5) after rebuilding `web/poolup.wasm`. Stop
only servers you started. The page needs a local copy of the game's MSF (`web/PoolEmUp.MSF`,
untracked).

Git on this machine:
`C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe`.
Use `git commit -F <file>` with a temp message file (multi-line messages through PowerShell are
fragile). In PowerShell strings, `\n` is literal inside single quotes; use backtick-n in double
quotes. PowerShell 5.1: no `&&`, and `[string]::Replace` takes two arguments only.

## 5. What is done (recent work)

- `a66d615`: bonus offer rules (events `0x3b`/`0x3c`, `this+0x20` gate).
- `10651f6`: 2-player joker offer UI (dialog `0xe10`, accept/decline buttons, drag of the three
  joker buttons, hover marker, `0x40c038` ball pick via `Match::hover_bonus_ball`/
  `drop_bonus_ball`), diamond bonus round start (`0x4f`: music `bonusloo`, message `0x1397`,
  mode-2 timed points `0x4050f0`, 500 ms `0x51` refresh), and the called-pocket cross fix
  (marker coordinates are relative to the table widget, so add `kTableX`/`kTableY`).
- `ce6682e`: end of the diamond round (event `0x4a`): banner bitmap `0x145a` at table-relative
  `(0xbc,0x29)` layer 3, music index 14 (RWAV 6016), 6000 ms timer that requests the Hall of
  Fame screen `0x2006` (app event `0x5d`). The port only logs a warning at that point and stays on
  the table.
- Uncommitted (2026-12-19): the Hall of Fame hi-score table (`0x411940`, `0x412270`,
  `0x4154d0` modified MD5, `0x411b50` load, `0x411fc0` save) ported as
  `high_score.h`/`high_score.cpp` with the `poolup_high_score` suite, the ini key mapping
  (`Table::load_ini`/`save_ini`), and the diamond game over (`0x409c90`) inserting the final
  points. The section text is loaded at init and saved at shutdown through `Storage`; both hosts
  now persist (`poolemup.ini` natively, `localStorage` on the web). Screen `0x2006` is partly ported (backgrounds, names, scores); its Upload
  button (0x3145) is deliberately not ported and the `0x3157`..`0x315a` widgets remain open.

## 6. What is open (ordered by my recommendation)

1. **Hall of Fame / hi-score** (the direct continuation; the table itself is ported).
   - Done 2026-12-19: the hi-score object (`0x411940` layout, `0x412270` insert, `0x4154d0`
     modified-MD5 code, `0x411b50` ini load, `0x411fc0` ini save) is in `high_score.h`/`.cpp`,
     covered by `poolup_high_score`, and the diamond game over (`0x409c90`) inserts into it.
   - Ini keys are ported as `Table::load_ini`/`save_ini`, and both hosts persist them
     (`poolemup.ini [HighScores]` natively, `localStorage` on the web). Still open: events
     `0x63`/`0x62`, the host file calls of the `Games\HighNN.game` branch
     (`replay_file_name`/`replay_insert_ops` are ported), table widget `0x4103a0`/`0x4104b0`.
   - Traced 2026-12-19 (this session): widget `0x3145` on screen `0x2006` is **not** a back
     button — an earlier note in this file, `HANDOFF.md` and `tasks.md` was wrong. Its handler
     `0x4180ea` → `0x412d70` → `0x425640` writes `Upload\PoolHighscore.html` next to the exe and
     opens it with `ShellExecuteA` (no network call; "Upload" is just a folder name). **Decided
     not to port it**: it is native-only (no web equivalent), the exact HTML body (`0x4128a0`) is
     untraced, and the button's own bitmaps (ids 7060-7062) do not exist in the MSF, so it cannot
     even be drawn today. See HANDOFF's "Widget 0x3145 is not a back button" note for the full
     trace and the reasoning — read it before touching this again so the work isn't redone.
     Also found: the `0x417dad` branch of the selection-advance handler `0x417c40` hides four
     widgets `0x3157`..`0x315a` once every entry has been revealed; their creation site and bitmaps
     are still untraced, so the port still shows nothing for them (correct per the constitution —
     don't invent the animation). The real return-to-menu path stays the Menu tab/Escape, already
     ported and unaffected by this finding.
   - Timer widget `0x3109` with event `0x55`: traced 2026-12-19, `0x55` is handled by nobody
     (game switch bound `0xc..0x52`, app default `0x40ad2d` returns false); it is a no-op.
   - Font/text: `font.h`/`font.cpp` decode the width data of `0x164f` fontdata (256 advances,
     prefix sums = atlas x), measure text (`0x431800`), lay out glyphs and draw them into an
     indexed surface (`0x431840`, opaque blit marked UNVERIFIED); covered by `poolup_font`;
     atlases `0x164d`/`0x164e` are RIW 880 × 16. Still open: the text object `0x431ae0`, the
     extent `0x430f80` and the exact blit mode.
   - Hall of Fame screen `0x2006`, class tag `0x7350`, constructor `0x417440`/`0x417580`
     (the earlier `0x417450` is inside another function), entered via app event `0x5d`.
     `GameCoreStub::render_hall_of_fame` draws the backgrounds, the names through the font and
     the 4-digit scores; the Upload button (0x3145) is deliberately not ported and the
     `0x3157`..`0x315a`/`0x1013` widgets are not created.
     Screen switching framework notes: `docs/reverse-engineering/0x42af50-screen-switch.md`.
   - Event `0x4e` handler is at `0x40906c`.
2. **Main loop, window, intro and screens** (`0x40c3d0`, `0x409e80`, intro `0x2007`, screens
   `0x2001`, `0x2006`, `0x2008`, `0x2009`, `0x200a`) and ScreenManager wiring. See the "Parity
   checklist" in `HANDOFF.md`.
   - Traced 2026-12-19 (this session, documentation-only — no code changed): `0x40c3d0`/
     `0x409e80` fully read (confirmed there is **no registry access** anywhere in this path —
     an earlier note in this file/`HANDOFF.md`/`tasks.md` was wrong; it's `poolemup.ini` plus one
     exe-basename `.ini` fallback for `MediaPath` only). The intro screen `0x2007`
     (`0x414800`/`0x4148f0`/`0x414b80`) is now fully traced: its event-driven state machine, the
     full-screen bitmap order (`intro1`→credits→`intro2`→publisher credit→`intro2`→"coding"
     credit→`intro5`→new game), most delay durations, the click-to-skip event, and that its own
     natural end already fires the same "start new game" event `init()` performs immediately
     today. **Not ported**: three shared position tables that place the credits text and the two
     logo pairs (`intro31`+`intro32`, `intro41`+`intro42`) are referenced by a counter whose exact
     per-state value isn't nailed down, and the credits text content itself isn't traced at all —
     porting only the resolved half would show the splash bitmaps right but the credits frames
     blank/misplaced, worse than today's explicit skip. Read HANDOFF's "Intro screen 0x2007"
     section before touching this — it has every address, table and open question needed to
     finish it, so don't re-derive them.
3. **Game screen's own menu and keys** (N/P/Q) and unported table-widget calls (`0x410630`,
   `0x4105d0`, `0x410210`), sound routine `0x4093c0`.
4. **Joker details not yet traced**: button frame animation (`0x42b570`), drag clamp rectangle
   (`0x419cc0`), widget `0x30fd`, where the original builds the diamond rack (`0x404950`) after
   `0x403c00` (the port builds it immediately), whether 2-player also enters the diamond round
   (disassembly shows no gate on `0x4f`; unverified against the running original), and the diamond
   clock not stopping at game over.
5. **Comparison with the original** (T020 and the whole "cross-cutting" checklist): capture
   reference screenshots/frames/audio of the real `Pool 'm Up.exe`, compare each target. The user
   reported the ball icons under the panel (`0xd16+n`, 24 bpp dithered to the 256-colour palette
   through `0x41d670` -> `0x4230a0`) look low resolution or oddly coloured on the web build; this
   is unverified because no reference screenshot of the original has been compared yet.
6. Open tasks in `tasks.md`: T005, T006, T008, T009, T013-T022, T024-T031.
7. Enhancements (AI upscaling etc.): only after parity, and only the inclusion/activation of the
   package may be configurable.

## 7. Pitfalls that cost me time

- Event id vs. widget id vs. bitmap id are three different number spaces. Widget ids look like
  `0x30fe`; bitmap ids like `0xed8`; events like `0x4f`. Mixing them is the usual mistake.
- Child widget coordinates are relative to the parent (the called-pocket marker is a child of the
  table widget at `(0x33, 0x14)`).
- Player `+0x8c` state is shared by the cue and the bonus offer (2 pending, 3 picking ball,
  4 choosing type; the cue acts only in 5/6/1).
- The bitmap row order and 24 bpp dithering are original behaviours, not bugs; see
  "Bitmap row order" in `HANDOFF.md`.
- Native-only rendering bugs (flicker, colour speckles, click offsets) were host problems in
  `apps/native/main.cpp`, fixed with a back buffer, HALFTONE stretch mode and inverse letterbox
  mapping; the web build never had them.
- `Match` (rules) is pure core; `GameCoreStub` is host glue that still contains game-screen
  behaviour. When you port a screen's behaviour, prefer moving logic into the core with tests.
- `0x409e80` sets application flag `+0xe4 = 1`; the original starts directly on a 1-player table
  (confirmed by the user against the real exe).

## 8. First steps for the next session

1. Read `.specify/memory/constitution.md`, then `tasks.md` and the end of `docs/HANDOFF.md`
   (sections "Bonus round (event 0x4f)..." and "End of the diamond round, event 0x4a").
2. `git status`, build native, run `ctest` (expect 17/17), build WASM.
3. Regenerate the disassembly if `poolup_disasm.txt` is gone (section 3, step 3).
4. Start item 1 of section 6: read `_analysis\decompiled\functions\0x409c90.c` and
   `0x412270.c`, then the disassembly of `0x412270`, then write a failing test for the hi-score
   insert before porting it.
5. Keep `HANDOFF.md` updated and ask the user before committing or pushing.
