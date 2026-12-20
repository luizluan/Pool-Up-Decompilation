# Phase 4: the other screens (About, Wedstrijd, Controls, 0x200a)

None of these is ported. All are built from the same pattern as the Hall of Fame: background bitmaps, buttons, text and the menu furniture. Take the Hall of Fame (`0x417580`, `0x417c40`) as the worked example of the method.

## Method per screen (identical for the four)

1. Open the constructor pseudocode in `_analysis\decompiled\functions\`. If it is missing, disassemble the address range. Read every widget creation call top to bottom and write a table in `docs/reverse-engineering/`: id, class (by constructor address), bitmap id, x, y, layer, size, initial visibility. Read argument order from the `push` sequence (README recipes).
2. Look up every bitmap id in `_extracted\full\inventory.csv` (decimal) to learn the name and size.
3. Read the event handler (`+0x20` of the screen class): decode its byte table and jump table (README), list each event case and what it does. Handle `0x15` (button click) with the widget id, `0xf/0x10` (hover), `0x22` (timer), key events.
4. Port each constructor into the phase 1 `Screen` class; port each event case. Do not add keys or buttons that the handler lacks.
5. Test first with values read from the exe, then render and compare indexed pixels with the MSF bitmaps.

## About, 0x2001

- Class tag 0x6372, constructor `0x40d080`. Menu furniture plus text and bitmaps. Credits text will use the font object and strings in `.rdata`: read them from the call sites (`0x42e700`/`0x42eb80` family, see the intro phase).
- The menu event 0x3155 (About) opens it through event 0x60.

## Wedstrijd, 0x2008

- Class tag 0x696e, constructors `0x414260`/`0x4142c0`. Created from menu item 0x314f (event 0x5e).
- Contains `0x410c20`-style edit fields? No: `0x410c20` creates the player name edit fields with class `0x418450` at ids `0x3128 + i` (positions from the dword tables `0x452c40`, `0x452c5c`, `0x452c78`, `0x452c94`). Check which screen `0x410c20` belongs to by finding its caller (search the dump for `call 0x410c20` and its vtable references). The same `NameEdit` (`name_entry.h`) applies there, with `+0x13c` = 4 or 2 (`0x410fc9`, `0x410fda`): that is the maximum number of lines for that field, so the one-line rule of the Hall of Fame is not the general rule. Settle the line rule in phase 3 item 4 first.

## Controls, 0x2009

- Class tag 0x6350, constructor `0x410800`. Created from menu item 0x3150 (event 0x5f). Mostly images and text (controls help). Check whether any image id is missing from the MSF catalog (see phase 3 item 7).

## Screen 0x200a

- Class tag 0x7550, constructor `0x410b00`. Reached by event 0x61, sent by button 0x3144 (`0x40a4a0` case 0x15, id 0x3144 → event 0x61). Find which screen contains button 0x3144 (search for `push 0x3144`/`0x3144` in the dump) to learn what 0x200a is for.

## Menu panel item 0x3157

No entry in `0x40ae18`. Read the byte table at `0x40ae18` for every id from 0x3144 to 0x3157 and see which case id 0x3157 falls to (default). Record the result; it probably does nothing.

## Verification

For each screen: a render test composing the whole frame and asserting the hash, plus a test that each button id sends the traced event. The frame hash is a self-consistency snapshot, so also assert each placed bitmap against the decoded MSF pixels at the traced rectangle.

## Acceptance (2026-12-20)

The project owner tested the About screen (0x2001) in the port and reports it looks right (by eye only, no frame comparison with the original). Still open in this step: the Wedstrijd screen 0x2008 (not ported) and the About credits that use intro31/32/41/42. The project owner then also reported the Controls screen (0x2009) looks right (by eye only).

## Wedstrijd ported (2026-12-20)

Screen 0x2008 is ported from the hook `0x4142e0` and the handler `0x414640`: see `include/poolup/game/wedstrijd.h` and the Wedstrijd paragraph in `docs/HANDOFF.md`. Not yet seen by the owner and not compared with the original. Still open in this step: the About credits.
