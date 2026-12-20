# Ball bitmap draw mode setup at 0x401910

Address: `0x401910` (`FUN_00401910`)
New name: `set_ball_draw_mode` (provisional)
Category: game / rendering
Original signature: `void __thiscall FUN_00401910(void *this, uint mode)`; object type remains provisional.
Callees and callers: Calls `0x423e00` for color-key mode, `0x41e930` for alpha mode, and is called by the ball sprite constructor `0x401160` with mode 8.
Globals, assets, and strings: Shared 15 × 15 bitmap/mask at `0x62694`; row-bound arrays loaded by `0x401b10` from MSF blocks 3220, 3230, 3240 and 3250; fill/color values at `0x62684`, `0x62688`, `0x6268c` and `0x62690`.
Identified types and offsets: The sprite's `+0x6c` points to its bitmap wrapper. Fields `+0xa4` and `+0xa8` receive row-bound pointers; exact struct types are not established.
Observed behavior: If the bitmap exists, low byte `mode == 1` configures color-key drawing, sets key `0xfd`, selects row bounds from blocks 3240/3250, and stores `0x62688`/`0x62690` at `+0xa4`/`+0xa8`. Low byte `mode == 8` configures alpha drawing with `0x62694`, uses blocks 3220/3230 as row bounds, and stores `0x62684`/`0x6268c`. Both branches store the high bytes of `mode` in bitmap fields `+0x42`/`+0x43` and set its mode byte.
Uncertainties and warnings: This routine selects draw mode and row bounds; it does not establish the missing palette-remap branch in `0x401400` or the screen destination/layer. The pseudocode alone does not resolve any x86/decompiler ambiguity in those other functions.
Comparable inputs and initial state: Construct a ball sprite through `0x401160`, which passes mode 8, and inspect the bitmap wrapper configuration. Mode 1 is only a secondary path here.
Reference evidence and expected result: `_analysis/decompiled/functions/0x401910.c` and `_analysis/decompiled/functions/0x401b10.c`. Expected mode-8 bounds are the 3220/3230 arrays and the alpha mask object; expected mode-1 bounds are 3240/3250 and color key `0xfd`.
C++ symbol and test: `sample_ball_sprite` in `src/core/game/ball_sprite.cpp` handles the known mode-8 sampling bounds. No code or test change was made by this analysis.
Windows comparison result: Not run.
Browser comparison result: Not run.
Open differences or unexamined branches: Recover `0x401400` including the `+0xb1` palette-remap path, establish the source of its palette lookup tables, and compare the mode-8 ball render against the original on both targets.
Status: translated mode-8 sampling exists; setup routine analyzed; original parity pending.
