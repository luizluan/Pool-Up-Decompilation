# Phase 2: intro screen 0x2007

The state machine is fully traced in `HANDOFF.md` ("Intro screen 0x2007"). Three tables are not resolved, and they are all in the exe. No screenshot is needed.

## Known (port directly)

- Constructor `0x4148f0`: event 0x56 (hide cursor), clear to black, bitmap widget 0x3001 at (0, 0) showing 801 `intro1`, state `+0x7c = 0x321`.
- Events (byte table `0x415328`, dword table `0x415314`, index = event − 2): `2` first activation → event 0x58 once, state `+0x2c = 0x1002`, re-enter with 0x22; `0x22` advance; `0x12` skip; `0x55` timer fired → re-enter with 0x22.
- Event 0x22 increments `+0x2c`, redirects `0x100c → 0x100d` and `0x1010 → 0x1011`, then jumps through table `0x41537c` (states 0x1003..0x1012).
- Delays (`0x453594`, ms): `{0, 1500, 1500, 1500, 1000, 1000, 1000, 50}`, entries 0..5 used by the pure-delay states.
- Full-screen bitmaps: 802 `intro2` (states 0x100a, 0x100e), 804 `intro5` (0x1012). Pairs: 831+832 (0x100b), 841+842 (0x100f). Hold of a full-screen state: 2500 ms for 0x100a, 0 ms for 0x100e, and 30000 ms for 0x1012 (the skip flag is never set, so 2000 ms never occurs).
- End: event 0x59 once per advance after 0x1012 through the screen's `+0xc` → screen 0x2000.

## Status after the third pass (2026-12-19)

The three items below are largely answered in [0x414b80-intro-state-machine.md](../reverse-engineering/0x414b80-intro-state-machine.md): the 0x42eb80/0x42e700 elements are slides and fades of intro1 regions and logo bitmaps (not text, so no strings and no font), the rect tables are X/Y/W/H arrays of seven dwords (the W array is {140,88,478,130,194,130,194}), and the skip flag is never set. Ported in intro.h: timeline, slide geometry, fade alpha and element plans. Still open: the mode-4 blit surfaces, the window-vs-widget drawing model and the IntroScreen object.

## Unresolved (historical, kept for the method)

1. **Credits text states 0x1004, 0x1006, 0x1008 (text, positions).** The code at `0x4151fa` and `0x415162` builds an element from four parallel tables (`0x453540`, `0x453578`, `0x453524`, `0x45355c`) indexed by a second counter `+0x38`, plus a string/length pair from `0x4535b8` and `0x4535d8`. Steps:
   - Read all six tables as dword arrays (see recipe in the README). They are small; dump 16 entries each.
   - Read the strings at the addresses held in `0x4535b8` (pointers) and the lengths in `0x4535d8`.
   - Trace `+0x38`: it starts at 0 (constructor) and each visit post-increments it. List every state body and count the increments in order (1004, 1006, 1008, 100b, 100f). The disassembly near `0x415087`..`0x4150a3` shows the increments. Write the per-visit index table in a reverse-engineering note before coding.
   - Decode `0x42eb80`/`0x42e700` for what the rect arguments mean (left/top/right/bottom or x/y/w/h). Compare with a bitmap-element call in the same function to confirm.
   - Text is drawn with the font object (`0x430d70(0x164e or 0x164d, 0x164f)`); use `font::draw_text` and the existing atlas loading.
2. **Logo pair positions (0x100b, 0x100f).** Same tables, same `+0x38` counter after the text states. Bitmap sizes: 831 and 841 are 130 × 12, 832 and 842 are 194 × 220 (inventory).
3. **The skip flag.** Event 0x12 sets a flag on the frame object `0x42abe0(1)` (`+0x18`); the hold computation reads `byte[+0x3c]` of the intro. Resolve by reading `0x42abe0` and the class layout: either `+0x3c` is on the same object (multiple inheritance offset) or the code copies it. Search the dump for writes to `+0x3c` inside `0x414b80..0x41537c` and in `0x42abe0`.

## Port steps

1. Write a reverse-engineering note `docs/reverse-engineering/0x414b80-intro-state-machine.md` with the three tables decoded.
2. Test first: a table-driven test asserting the state sequence 0x1002 → 0x1012, the delay list, the bitmap per state, and that after 0x1012 event 0x59 is emitted once per advance. Read the tables from the exe in the test, as `table_layout_tests.cpp` does.
3. Implement `IntroScreen` on the phase 1 `Screen` base (timer via the core clock, input events 0x12 from mouse click and key press).
4. Switch `init()` to start screen 0x2007 (phase 1 step 1) once the end event works. The user confirmed the original ends in a 1-player table; the natural end event 0x59 does that.

## Verification

Unit test for the state machine and timings; a render test that checks each full-screen state draws the right MSF bitmap hash (decode via `decode_bitmap`, compare indexed pixels). Music: 6001 `introloo` for this screen only.

## Acceptance (2026-12-20)

The intro is wired in both hosts (`start_intro()`). The project owner compared it by eye with the original and accepts it. This is a visual acceptance only: the drawing surface, the alpha 0 shortcut and the mode 4 operand order are still unverified at frame level (see `docs/HANDOFF.md`).
