# Porting guide: how to work (read this first)

This guide splits everything still missing from the port into phases. Each phase file lists what to port, where the evidence is, the exact steps, and how to verify. The order matters: later phases reuse earlier ones.

| Phase | File | Content |
| --- | --- | --- |
| 1 | [01-screen-framework.md](01-screen-framework.md) | Replace the invented shell with the real screen manager and app event chain |
| 2 | [02-intro-screen.md](02-intro-screen.md) | Intro screen 0x2007 |
| 3 | [03-hall-of-fame.md](03-hall-of-fame.md) | Finish Hall of Fame 0x2006 |
| 4 | [04-other-screens.md](04-other-screens.md) | About 0x2001, Wedstrijd 0x2008, Controls 0x2009, 0x200a |
| 5 | [05-game-screen.md](05-game-screen.md) | Game screen 0x2000 leftovers (keys, pause, jokers, panel) |
| 6 | [06-rendering-cursors.md](06-rendering-cursors.md) | Ball/cue rendering and cursor leftovers |
| 7 | [07-settings-import.md](07-settings-import.md) | Settings keys, MediaPath fallback, installer import |
| 8 | [08-verification.md](08-verification.md) | Proving parity without screenshots |

## The rule that matters most: do not ask for screenshots

**Everything needed is already on this machine.** The original executable `Pool 'm Up\Pool 'm Up.exe` contains the code, the layout tables, the strings and the event wiring. The MSF `Pool 'm Up\Media\PoolEmUp.MSF` contains every image, mask, sound and font. A screen's positions, sizes, layers, bitmap ids, timings and text are constants in the code or in `.rdata` tables. If a value looks missing, it is in a table you have not decoded yet. Asking the user for a screenshot, a video or "what does it look like" is the wrong move. Read the x86.

Only two things cannot come from static reading, and both are recorded as `UNVERIFIED` instead of guessed:

1. A value computed by code you have not traced (trace it; if truly impossible, record the address and leave the task open).
2. Final pixel-for-pixel comparison against the running original (phase 8; this is the user's job at the very end, with a script, not a screenshot request per feature).

Never invent controls, positions, timings, art, or rules (constitution principle III, `AGENTS.md`).

## Documents to read before each kind of work

- Any change: `.specify/memory/constitution.md`.
- Starting or closing a task: `specs/001-cross-platform-port/tasks.md` and `docs/HANDOFF.md`.
- Porting behavior: `docs/cpp-translation-guide.md` and the classic recompilation requirements in `spec.md`.
- Write all repository text in English. Python is not allowed for tests or checks. Commit nothing unless the user asks.

## Tools and where the data is

| Need | Where |
| --- | --- |
| Toolchain | `C:\Users\Public\poolup-toolchain` (load with `. .\docs\toolchain-env.ps1`; Emscripten via its `emsdk_env.ps1`) |
| Ghidra pseudocode | `_analysis\decompiled\functions\0xADDRESS.c` (2,261 functions). Some functions have no file: read the disassembly |
| Disassembly | `objdump.exe -d -M intel [--start-address=0x... --stop-address=0x...] "Pool 'm Up\Pool 'm Up.exe"` (in `mingw64\bin`). Dump the whole text once to a file in the scratchpad and `Select-String` it |
| Static data | file offset = virtual address − `0x400000` for `.rdata`/`.data` of this PE (verified for the tables below). Read with `[IO.File]::ReadAllBytes` and `[BitConverter]::ToUInt32` |
| Asset catalog | `_extracted\full\inventory.csv` and `manifest.json` (id, name, size). MSF ids are decimal in the catalog and hex in the code (`0x321` = 801 = `intro1`) |
| Existing notes | `docs/HANDOFF.md`, `docs/reverse-engineering/*.md`, `docs/decompilation/` |

## Recipes (all used successfully in earlier sessions)

**Read a dword array** (for example a position table at `0x453c28`):

```powershell
$b=[IO.File]::ReadAllBytes("Pool 'm Up\Pool 'm Up.exe"); $o=0x453c28-0x400000
0..7 | % { '{0:x}: {1}' -f ($o+$_*4+0x400000), [BitConverter]::ToInt32($b,$o+$_*4) }
```

**Dump a vtable** (slot offset = index × 4): read dwords from the vtable address; `+0x7c`, `+0x80`, `+0x20` and so on are slot byte offsets.

**Decode a `switch` (event dispatch).** The compiler emits `lea eax,[ebx-BASE]; cmp eax,N; ja default; mov cl,[eax+BYTETABLE]; jmp [ecx*4+JUMPTABLE]`. Read `BYTETABLE[event-BASE]` to get the case index, then `JUMPTABLE[index]` to get the handler address. Example: the app handler `0x40a4a0` uses byte table `0x40ad94` and jump table `0x40ad44`.

**Find who calls or creates something**: `Select-String all.txt -Pattern "call\s+0x41af70"` over the full disassembly dump, and `Grep` the pseudocode folder for `FUN_0041af70(`.

**Find who writes a field**: search the dump for `\+0x13c\]` and look only at the class you are in.

**Find a string**: addresses like `s_Player_0045f250` in the pseudocode are literal strings at that VA.

## Widget framework facts (apply everywhere)

- Widget constructors: `0x41af70(id, bitmapId, x, y, layer, 0, 0, parent)` makes a bitmap widget. `0x41b070` is the same with a bitmap object. `0x42b570(id, up, pressed, hover, ..., x, y, ...)` makes a button, `0x42b7e0` a menu item. `0x416b80` is the number widget. `0x42eb80` is a timer (period in ms, repeat flag, event id; fires event through the parent). Confirm the argument order by reading the call site's `push` sequence in reverse (last pushed = first argument).
- Virtual calls on widgets: `+0x20(event, arg1, arg2)` handle event; `+0xc(event, arg, sender)` send up the tree; `+0x7c(visible, redraw)` show or hide (**1 = show**); `+0x80(flag)` enable or focus; `+0x84/+0x88/+0x8c` mouse down/up/move; `+0x90` key.
- `0x419430(parent, kind, a, out)` is a request bubbled up the widget tree (kind 5 returns the high-score table, 8 the pending hall-of-fame rank, 0xc a reset). `0x41a440(parent, id)` finds a child by id. Objects are often reached through `this - 0x4c` or `this + 0x4c` (multiple inheritance). Subtract the adjustment before reading fields.
- Screens switch with app events (`0x40a4a0`): 0x59 → 0x2000, 0x4e/0x5d → 0x2006, 0x5e → 0x2008, 0x5f → 0x2009, 0x60 → 0x2001, 0x61 → 0x200a.
- Bitmap rows are bottom-up in memory; see `HANDOFF.md` "Bitmap row order". Palette indices are 8 bpp through RCX 100.

## Definition of done for every task

1. Write the test first, from values read out of the exe or MSF (assert the table contents, not your own re-typed numbers where the test can read the exe).
2. Implement in the C++ core only (no Win32, no browser APIs, no absolute paths). Platform needs go through `include/poolup/platform.h`.
3. Keep the original address in comments and tests.
4. Native `ninja -C build` + `ctest --test-dir build --output-on-failure`, then `ninja -C build-wasm`.
5. Update `docs/HANDOFF.md` (status table, parity checklist) and `tasks.md`. Mark `UNVERIFIED` parts honestly.
6. Add a note under `docs/reverse-engineering/` for each new function family (item 23 of the checklist).
