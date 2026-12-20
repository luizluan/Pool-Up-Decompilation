# Phase 1: real screen framework (replaces the invented shell)

Goal: stop using `GameCoreStub::Screen { menu, table, hall_of_fame }`. Run the original screen manager and app event chain so that every later screen is a real class created by the same path as the original.

## What already exists

- `screens::ScreenManager` (`include/poolup/game/screen_manager.h`, `poolup_screen_manager`) translates `0x42af50` (create or show) and `0x42b0a0` (switch). It is not wired in.
- Widget tree, paint order, hit test, button state machine: `widget.h/.cpp`. Menu tab/panel and the app events 0x12/0x15/0x1a: `menu.h/.cpp`.
- Notes: `docs/reverse-engineering/0x42af50-screen-switch.md`, `0x40a4a0-menu-actions.md`.

## Steps

1. **Startup chain.** Port `0x40c3d0` (InitInstance) and `0x409e80` (main window, 640 × 480, id 0x1000): `+0xe4/+0xe5/+0xe6 = 1`, then the ini reads (phase 7). `0x40b380` (message 0x401) opens screen 0x2007 through `0x42af50(class, id, 0)`. Native-only single-instance code (`FindWindowA`) is not ported.
2. **Screen factory table.** Build the target-class table that `0x42af50` uses: tag/class per id (0x2000 game `0x46a880`/ctor `0x407a10`, 0x2007 intro `0x46a858`/`0x414800`, 0x2001 About tag 0x6372/`0x40d080`, 0x2006 Hall of Fame tag 0x7350/`0x417440`, 0x2008 Wedstrijd tag 0x696e/`0x414260`, 0x2009 Controls tag 0x6350/`0x410800`, 0x200a tag 0x7550/`0x410b00`). Read each `.rdata` class record, do not guess the order.
3. **Lifecycle callbacks.** `0x42b0a0` runs activation, show, paint and delete callbacks. Find which vtable slots they call (`HANDOFF.md`: "same-screen activation/show/paint callbacks … `0x409e40` → game target `+0xa0` at `0x407ad0`"). Port them as real methods on a `Screen` base class with `on_event(event, a, b)`.
4. **App event dispatcher.** Port `0x40a4a0` completely: events 0x12..0x66. Already known: 0x59/0x4e/0x5d/0x5e/0x5f/0x60/0x61 (screen switches), 0x15 (button click), 0x12/0x1a (menu), 0x56/0x57 (cursor hide count), 0x62/0x63 (hall-of-fame ranks, see phase 3). Decode the remaining entries of byte table `0x40ad94` that are still unnamed.
5. **Message bubbling.** Implement `0x419430` (request up the tree) and `+0xc` (send up) in the widget tree so a child can ask the app for data (kinds 5, 8, 0xc, and any other kind you meet). Each kind's handler is in the ancestors' `+0x20` methods; decode them one by one.
6. **Per-screen music.** `0x40aa2a..0x40aaf9`: screen 0x2007 plays RWAV 6001 `introloo`, every other screen plays `6000 + app+0x5c`. Replace the "keep mainloop on the menu" shortcut.
7. **Remove `Screen::menu` idle screen.** The original has no idle menu: the Escape/"idle menu" is a port invention. Trace what Escape does in each screen's key handler (phase 4/5) and replace it. Until traced, leave it and mark it.
8. **Open items from the checklist to close here:** the Menu-tab event 0x12 sender (which widget's click maps to 0x12 — read the tab's vtable `+0x84/+0x88` slots), and panel item 0x3157 (no entry in `0x40ae18`; read the byte table index for the id and the neighbouring cases).

## Verification

- Extend `poolup_screen_manager` with the real target table (assert tags and ids read from the exe).
- Test: app event sequence 0x401 → intro creation → event 0x59 → game creation, checking the order of lifecycle calls.
- Existing suites (`poolup_widget`, `poolup_game`) must keep passing; the menu frame hashes in `game_render_tests.cpp` will change when the idle screen goes away: update them with the reason in the commit note.
