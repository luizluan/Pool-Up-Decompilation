# Phase 6: rendering and cursor leftovers

All items are answered by reading code. None needs a screenshot.

## 6.1 Alpha blit destination (checklist item 9)

The ball sprite blit (`0x41f350`, case 8) reads the destination from one pointer and writes through another. Trace the arguments `0x41f100` passes to `0x41f350` and where they come from (`0x41f300` → `0x41e090`). Determine whether the destination read is the live frame or a clean background layer. If it is a clean layer, balls overlapping at the rim differ from the port. Add a test with two overlapping balls asserting the traced blend.

## 6.2 Palette remap branch of `0x401400` (item 10)

Runs when sprite dirty flag `+0xb1` is set; maps texels through the 4-5-4 inverse colour table of the palette object `0x41ca60`. Steps: find the setter of `+0xb1` (search the dump for `+0xb1\]` writes), the call chain that triggers it (probably a palette change or screen fade), and port the mapping with the inverse table already available (`palette+0x1c` is 5-6-5; the 4-5-4 table is a different object: find its builder in `0x41be40`/`0x41bf90`).

## 6.3 Pocketed ball visibility (item 11)

`0x40f8e0` reparents a pocketed ball under `0x3074`. Trace the caller of `0x40f8e0` (search `call 0x40f8e0`) and confirm when it runs (per frame or on the pocket event). The behaviour is already mirrored in `render_table`; add a test for the frame in which a ball is pocketed.

## 6.4 Cue layer and hide rule (item 12)

Cue widget ids 0x301d/0x301e are children of table object 0x301c (layer in the constructor call at `0x403d9d`/`0x403e00`: read the layer argument). The hide rule is vtable `+0x7c(0)` on the cue: search for calls to `+0x7c` from the table and the cue state setter `+0xd4`. Replace "shown only in states 5 to 7" with the traced rule.

## 6.5 Equal-layer paint order (item 24)

Already derived statically (`0x41a200` insertion, `0x419600` traversal). The remaining check is arithmetic: write a test that builds the exact widget list of the table constructor in creation order and asserts the traversal order from the algorithm. This closes the item without a screenshot.

## 6.6 Cursors (items 16, 17)

- The PROVISIONAL assumption "the cue widget covers the whole framebuffer": the cue is a child of 0x301c at (0, 0) with size 0x220 × 0x12f (HANDOFF "Widget rectangle"); the hit test `0x4053a0` already gives the rectangle (51, 20)–(595, 323). Apply `WM_SETCURSOR` logic (`0x419dd0`) with that rectangle instead of the whole window.
- Cursors 0x69/0x6a/0x6b: apply them to the menu items and buttons now that `0x413460` and the button widgets exist (button vtable `+0x98` = `0x41b570`).
- Untraced callers of `0x42df80`/`0x419e30` are listed in `HANDOFF.md`. For each address, disassemble ten lines around it and record the screen and condition. Port the ones on screens that now exist.

## 6.7 Text draw mode (UNVERIFIED in `font.h`)

`font::draw_text` copies every pixel opaque. Decide the real mode: trace `0x431840` → `0x41f300` with the bitmap object's draw mode field `+0xbc` (set where the font atlas bitmap is created in `0x4310d0`/`0x41d230` mode argument). If the mode is a colour key or a mask, the atlas backgrounds (125 for `letterss`, 203 for `letters`) show it. Port the real mode and update `font_tests.cpp`.

## Verification

Each item gets a unit test with values from the exe. Update `HANDOFF.md` to remove the item from "Open".

## Acceptance (2026-12-20)

The project owner played the port and reports the drawing and the cursors look right (by eye only). This is not a frame-level or cursor-by-cursor comparison with the original; the ball-in-hand cursors 0x69/0x6a still wait for their widgets (see docs/HANDOFF.md).
