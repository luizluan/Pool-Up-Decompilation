# Phase 5: game screen 0x2000 leftovers

The rules, physics, cue control, panel and sounds are ported but marked "not compared with the original". This phase closes the traced-but-unported and untraced pieces of the game screen itself. Class `0x46a880`, constructor `0x407a10`, event handler `0x408530` (jump table byte `0x40923c`, dword `0x4091bc`).

## 5.1 Game-screen key handling (labels N, P, Q)

The port has invented keys: Q quits, P pauses, N starts a table, Escape returns to the menu. Replace them with the real handlers:

- Find the game screen's key event case in `0x408530` (the byte table covers events 0xc..0x52; look for the key event number) and decode it.
- Read the Menu tab / "Pause" path: menu item 0x314d (Pause) is reset unchecked by `0x413eb0`; find what event the item sends and what the game screen does with it (`0x40a4a0` case 0x15 → 0x314d). Port the pause as the original does (timers, cue, simulator, music).
- Remove the port-only keys when each real behaviour is in. Keep a key only if the original has it.

## 5.2 Joker buttons (player states 3/4)

Constructor `0x42b570` with frame mode `+0x83`. Bitmaps 3501/3511/3521 are the animated frames (inventory). Steps:

1. Read `0x42b570` and its paint (`+0x2c`/`0x419600` path for buttons) to find the frame sequence and timing.
2. Read the drag clamp `0x419cc0` (widget `+0x24..+0x30`): the rectangle is a widget field set at construction; find the setter call in the game screen constructor (`0x407d0a..0x407e3b`).
3. Port the animation and the clamp in `GamePanel`; test with the traced rectangle.

## 5.3 Panel leftovers

- Bounce clip rectangle of the number widget (`0x417190` passes it to the bitmap draw): read the call's pushed arguments.
- Diamond mode: mode 2 points from time, panel index 0 (`0x4050f0` is ported; check the panel refresh branches in `0x4094b0` for mode 2).
- Slot ball marker `0x30fe` and event `0x46` (partly ported with the hover); when widget `0x30fd` is created (search `push 0x30fd`).
- When `+0xb4` bonus slots are released, and whether `0x404950` resets the two player objects on every rack (the port resets both unconditionally): read `0x404950` for writes to the player objects, and the player constructor `0x40b730`.

## 5.4 Table widget calls not ported

`0x410630` (called pocket marker, done), `0x4105d0` and `0x410210`: decode both, find their callers in the table widget, port with tests.

## 5.5 Bonus round / diamond (event 0x4f, 0x4a)

UNVERIFIED items from `HANDOFF.md`: where the diamond rack is built (`0x404950` after `0x403c00`), whether a two-player game also enters the bonus round, and whether the clock stops at the diamond game over. Read `0x408a7b..0x408cf8` and `0x408f1f` again and answer each with the exact instruction.

## 5.6 Shot angle and force

Checklist item 19: the cue widget state machine is ported and the mouse → angle/force mapping is in `0x40bbf0`. The "not recovered" note refers to an older view. Re-read `0x403f50` jump table `0x404190` case 0x2f and confirm the force formula `(P − 12) × 14` and the angle path end to end; close the item with a test that feeds a recorded input sequence through `cue_control` into `Match`.

## 5.7 Joker explosion duration

Item 25: `this_01[0x27] = 0x7d`. Trace `FUN_004100a0` and the animation timer class to see whether 125 ms is per frame or total; port accordingly.

## Verification

Tests-first from the traced values. Do not rely on the browser for correctness; use it only to confirm nothing crashes.
