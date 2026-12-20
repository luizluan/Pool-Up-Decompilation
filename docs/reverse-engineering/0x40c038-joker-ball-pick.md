# Special-ball ("joker") picking and the true meaning of event 0x41/0x4f

This note corrects the "bonus round after the 8-ball" entry recorded earlier in
`docs/HANDOFF.md` under [Single-player gaps](../HANDOFF.md#single-player-gaps-reported-by-the-user-2026-12-12-report-first-two-fixed-2026-12-12).
That entry assumed event 0x41 (`UiEvent::GameOver`) and the timer event 0x4f it
schedules start a new "every ball is a rock" mode. Tracing both addresses in
the x86 disassembly (no pseudocode is exported for either, so this comes from
`objdump -d -M intel` on `Pool 'm Up.exe`, file offset = VA − 0x400000) shows
they do not touch the rack or any ball at all.

## Address: 0x408530 case for event 0x41 (0x40895e) and the 0x4f timer it posts

New name: none yet (still inside the large, unnamed event handler at `0x408440`–`0x409299`; no Ghidra pseudocode is exported for this range)
Category: game (UI/audio orchestration only)
Original signature: handler case, `this` in `esi` = game-screen object, argument in `[esp+0x24]`
Callees and callers: reached through the jump table at `0x4091bc` indexed by the byte table at `0x40923c` (`case = table[event − 0xc]`); event `0x41` → case `0x11` → `0x40895e`; event `0x4f` → case `0x1c` → `0x408a7b`
Globals, assets, and strings: timer vtable `0x451cd4`; delay `0xbc2` (3010 ms, matches the already-recovered "bonus timer" constant); message ids `0x139c`–`0x139f`
Identified types and offsets: timer object fields `+0x1c` (owner/flag), `+0x20` (delay), `+0x24` (base tick), `+0x28` (fired flag), `+0x2c` (event to post, `0x4f`); game-screen `+0xf4` (music index, confirmed), `+0xf8`/`+0xf9` (music-on/effects-on flags, confirmed against the already-ported settings re-read)
Observed behavior:
- `0x40895e` (event 0x41): plays effect 13 (`bonusove`, priority 5 — `0x4094b0`/`0x4093c0`), allocates a one-shot timer (`operator new`, size `0x30`) with vtable `0x451cd4`, delay `0xbc2` and posted event `0x4f`, then shows one of messages `0x139c`–`0x139f` and the opponent's group icon. **No call touches the simulator, the rack, or any ball state.**
- `0x408a7b` (event 0x4f, fired ~3010 ms later): sets `+0xf4 = 0xc` (`bonusloo` track id), re-reads the music/effects settings through `0x419430` (ids `0xe`/`0xf`, exactly the already-ported settings call), starts/stops channel 0 accordingly and stops channels 1–3 when effects are off (already-ported channel logic, confirmed byte-for-byte). It then **disables the cue widget `0x301c`** (`+0x18 = 1`, the same disable flag the destructor at `0x408440` sets on shutdown) **and hides the table widget `0x301f`** (`FUN_0041b7b0(0x301f, 1)`, the same hide helper used for the pocketed-ball/explosion visuals). Finally it reads the current player's panel accessor (vtable `+0xbc`) and caches the result on the game screen (`+0x48`).
Uncertainties and warnings: `FUN_0041b7b0` and the vtable `+0xbc` accessor are not independently traced in this note (both are already used/ported elsewhere for other purposes). No branch in either case allocates a new rack, changes a ball's state, or reads/writes the bonus-pocket array.
Comparable inputs and initial state: finish a game (mode 0 or solo) so a winner is decided; watch for the end-of-game message, then wait ~3 seconds for the music to switch while the table visually disappears.
Reference evidence and expected result: `objdump` listing lines for VA `0x40895e`–`0x408a76` (event 0x41) and `0x408a7b`–`0x408b14` (event 0x4f, music/channel part only); expected: end-of-game message and `bonusove`, then after 3010 ms `bonusloo` plays and the table/cue hide. No new rack starts.
C++ symbol and test: not ported in this session; existing `GameOver`/music code is unaffected.
Windows comparison result: not run.
Browser comparison result: not run.
Open differences or unexamined branches: the message selection (`0x139c`–`0x139f` by argument and `1 − argument` group icon) duplicates logic already described under [Game panel](../HANDOFF.md#game-panel-ported-2026-12-12-not-yet-compared-with-the-original) event `0x41`; porting it only needs confirming it matches the existing `game_panel.cpp` event-routing table.
Status: traced; corrects a prior misreading, nothing new to port here.

## Where the real "special ball" mechanic lives

`FUN_0040f2f0` ("apply special ball", ported as `Match::assign_special_ball`)
turns a bonus-hunt ball into a "rock": type 0 → state 3 (`SpecialPot`), type 1
→ state 4 (`Magnetic`), type 2 → state 5 (`Impulse`). The physics for the three
states (`0x40e740`, `0x40e160`) were already ported. This is the **bonus-hunt**
mechanic (`Match::new_rack`'s three `bonus_` pockets). It is not tied to event
0x41/0x4f.

The complete chain from "a player holds a bonus" to "the ball becomes special"
is now traced (2026-12-18, second pass) and ported in `Match`. The first pass of
this note had two errors, corrected below. It labelled the case at `0x40406e`
as event `0x3c` when it is event `0x3b`. It also concluded that `0x3b` never
reaches `FUN_0040f2f0`, because it had read only the GameScreen's `0x3b` case.

## Address: 0x403f50 — the table's event dispatcher, cases 0x3b and 0x3c

New name: `Match` dispatcher. Each case is ported as a `Match` method.
Category: game (rules)
Original signature: `__thiscall (int event, int arg1, int arg2)`, `ret 0xc`. `this` (`esi`) is the table's event node at `table+0x68`, and `lea ecx,[esi-0x68]` at `0x40400f`/`0x404034` recovers the table. After `sub esp,8; push esi`, `arg1` is `[esp+0x14]`.
Callees and callers:
- The node at `table+0x68` has vtable `0x45195c`: `+0xc` = `0x419390` (emit), `+0x1c` = `0x401ee0` (forwards to own `+0x20`), `+0x20` = `0x403f50`.
- The byte table `0x4041b0` indexes the jump table `0x404190` with `event − 0x2f` (range check `≤ 0x13`). It sends `0x2f` → `0x403f75`, `0x30` → `0x403fe8`, `0x35` → `0x403ffe`, `0x37` → `0x404020`, **`0x3b` → `0x40406e`**, **`0x3c` → `0x404096`** and `0x42` → `0x404045`. Every other event in the range goes to `0x404185` (return 0).
Identified types and offsets (relative to the node, table offset in brackets):
- `+0x20` [`0x88`]: match **mode**. It is written once, by the constructor argument at `0x403c69`, and compared with 2 in many places. So the gate `this+0x20 == 0` means "mode 0, two players". No other setter exists.
- `+0x24` [`0x8c`]: `Simulator*` (`0x403d3d`).
- `+0x2c` [`0x94`]: shot in progress.
- `+0x34`/`+0x38` [`0x9c`/`0xa0`]: player widgets.
- `+0x3c` [`0xa4`]: current player.
- `+0x40` [`0xa8`]: phase.
- `+0x4c` [`0xb4`]: the 3 × 16-byte bonus array.
Observed behavior:
- Case `0x3b` (`0x40406e`): if mode 0, `0 ≤ arg1 < 3` and a simulator exists, it calls `FUN_0040f2f0(this + 0x4c + arg1·16)` (`0x404091`, the only call site of `0x40f2f0` in the executable). It then falls through into case `0x3c`.
- Case `0x3c` (`0x404096`): if the current player exists, it branches on the phase:
  - Phase 7 (`0x404133`): the opponent-ball switch. The outgoing player gets `+0xb4(1)`, `current = 1 − current`, then `0x43(current)` and `0x31`, then the new player gets `+0xb0` and `+0xe0` (aim).
  - Phase 9 (`0x4040ba`): the scratch switch. The outgoing player gets `+0xb4(1)`, `current` flips, then `0x43` and `0x44`, the new player gets `+0xb0` and `+0xdc(0)` (ball in hand on the whole table), and the cue ball is respotted (`[sim+0x14]`: `+0x3c = 2`, `+0x40 = 0`).
  - Any other phase: nothing.
  Both switches repeat, instruction for instruction, the end-of-shot tails at `0x40465e` and `0x404723`.
- Both cases return 0, so the event keeps travelling up the node tree.
Status: translated (`Match::on_bonus_assigned`, `Match::on_bonus_declined`).

## How the events travel: the node tree

Every widget built by `0x41b620` has an event node at `+0x4c` (`+4` parent, `+8` first child, `+0xc` next sibling). `0x42afe0`, which the constructor calls on the parent widget, links the child node under `parent+0x4c` (`0x42b003` → `0x419240`). Emit (`0x419390`) first offers the event to the node's own `+0x1c` → `+0x20` handler. If that returns 0, emit forwards the event to the parent's `+0xc`.

- The table calls `0x41b620` on `table+0x1c` (`0x403c5d`). Its node is therefore `table+0x1c+0x4c = table+0x68`, the dispatcher node above.
- The player widgets (vtable `0x4520ac`, built by `0x40b730`) are created with parent `table+0x1c` (`0x403d9d`, `0x403e00`). A player node's parent is therefore the table node. The player node's own handler `0x40db00` always returns 0.
- The cue fires the shot as `push 0x2f` at `0x40be8b`, emitted on `edi = player+0x4c` (`0x40be0a`/`0x40be35`). `FUN_0040c1d0` emits `0x3b` on the same node (`0x40c29b`). (An earlier search for `push 0x2f` failed only because the regex was anchored before objdump's trailing whitespace.)
- The GameScreen's cases for `0x2f` (`0x408770`) and `0x3b` (`0x408d1d`) both return 1 and consume the event. Strokes do reach `0x403f75`, the only code that turns angle and force into cue-ball velocity. So the table node handles these events before the GameScreen, and the GameScreen then plays the sound (shot; `jokerpla`) and refreshes the panel.

## Addresses: 0x40c170, 0x40c190, 0x40c1d0 and the offer buttons — the complete bonus flow

The `+0xd0`/`+0xd4` accessors are the player widget's `0x40b960`/`0x40b970`, which read and write **player+0x8c**. The cue commands write the same field: `0x40b980` (ball in hand) writes 1 and `0x40b9a0` (aim) writes 5. The constructor (`0x40b776`) zeroes it. The bonus values are 2, 3 and 4. The port keeps them per player in `Match::bonus_choice_state_` and collapses the cue-owned values into `Other`. `Match::command` resets the field because the cue commands overwrite it.

1. **Offer**. The phase is set first (9 at `0x404626`, 7 at `0x4046ef`). Then, when the current player holds at least one bonus (`+0xe8` = `0x40b9d0` counts the non-null `player+0xb4[0..2]`; `0x404647`/`0x404710`), the tail jumps to `0x40478e` and calls `+0xf0` = `0x40c170`. That sets state 2 and emits `0x4d`, and **the turn switch is deferred**. Otherwise the tail switches the turn at once. The GameScreen's case `0x4d` (`0x40879a`) builds the offer: widget `0x30fa` at `(0xe5, 0x122)` and the buttons `0x30fb` and `0x30fc`. This replaces the port's former `keep_turn_on_foul` flag.
2. **Answer**. GameScreen event `0x15` (button release, case `0x4090ba`) first hides `0x30fa`–`0x30fc` (`0x41b7b0(id, 1)`). It then reads the current player (`[table+0xa4]`, `[table+0x9c+i·4]`):
   - `0x30fb` (`0x409112`): if the state is 2, it sets state 4, shows message `0x139b` (`0x409bd0(0x139b, 2)`) and refreshes the panel. Ported as `Match::accept_bonus_offer`.
   - `0x30fc` (`0x409166`): if the state is 2, it calls `table+0x68` vtable `+0x20` with `(0x3c, 0, 0)` (`0x40917c`), which runs case `0x3c`, the deferred switch. The state stays 2 until the next cue command. Ported as `Match::decline_bonus_offer`.
3. **Type** (`0x40c190`, from GameScreen event `0xc`, buttons `0x30f6`–`0x30f8` at `0x408eb2`). The gate is state 4 and `type ∈ [0,3)`. It sets state 3, `+0xc0 = type` and `+0xc4 = −1`.
4. **Pick** (`0x40c1d0`, from event `0xe` at `0x408ef8`). The gates are checked in this order:
   - state 3 (`0x40c1dd`);
   - `+0xc0 ∈ [0,3)` (`0x40c1ec`);
   - **`player+0xb4[type] != 0`** (`0x40c204`: the player holds that bonus);
   - a simulator (`0x40c214`);
   - a ball under the cursor (`0x40f0c0`, `0x40c251`) whose number is > 0 (`0x40c258`);
   - a ball group different from the player's (`0x40c268`).
   On success it writes `slot->ball` (`0x40c282`) and `slot->scorer = −1` (`0x40c292`), **clears `player+0xb4[type]`** (`0x40c29e`), emits `0x3b(type)` (`0x40c2b4`) and then sets `+0xc0 = −1`. The state stays 3. On failure it sets `+0xc0 = −1`, sets state 4 (which reopens the type choice) and emits `0x4c`.
5. **Assignment**. The `0x3b` from step 4 reaches case `0x40406e`, which calls `assign_special_ball(type)` and then performs the deferred switch. The UI therefore sees `0x43`, `0x31`/`0x44` and the cue command before `0x3b`.

`new_rack` (`0x404950`) sets `slot_id` 0/1/2 on the three slots (`+0xb4`, `+0xc4`, `+0xd4`). The player's pointer `+0xb4[type]` (stored at index `slot_id` by `0x40b9f0`) and the table's `this+0x4c + type·16` therefore address the same slot.

C++ symbol and test: `Match::begin_bonus_choice`, `accept_bonus_offer`, `decline_bonus_offer`, `choose_bonus_type`, `try_assign_bonus_ball`, `on_bonus_assigned`, `on_bonus_declined` and `PlayerPanel::held_bonus_count`, all in `rules.h`/`rules.cpp`. The `poolup_rules` tests cover:
- the state gates, and the reset by a cue command;
- the held-bonus gate, own group and cue-ball rejections;
- the deferral on an opponent-ball foul and on a scratch;
- the full pick, which assigns the ball, releases the bonus, switches the turn, and emits `0x43, 0x31, BeginAim, 0x3b` in that order;
- the decline, which switches the turn with `0x43, 0x44, BallInHand(0)`, respots the cue ball and keeps the bonus;
- the mode, range and simulator gates of case `0x3b`.
Native `ctest` passes 17/17 and `ninja -C build-wasm` passes.
Windows comparison result: not run.
Browser comparison result: not run.
Open differences or unexamined branches:
- **Offer UI not ported (T020 stays open).** The GameScreen widgets for `0x4d` (`0x30fa`–`0x30fc` at `0x40879a`), message `0x139b`, the type buttons `0x30f6`–`0x30f8` and the event `0xe` table pick are not built in the host. To avoid a stuck turn, `GameCoreStub` answers every `0x4d` with `Match::decline_bonus_offer()`, the original's own `0x30fc` path. In the running port the turn therefore always switches and the held bonus is kept, which is the same visible flow as before this change. Remove that stopgap when the dialog is ported.
- The player calls `+0xb4(1)`/`+0xb0` on the outgoing and new players (panel visuals, `0x40c310`/`0x40c2f0`) are not modelled, as elsewhere in `rules.cpp`.
- Not verified: whether the original keeps held bonuses across racks. Only the constructor (`0x40b7fb`) and a use (`0x40c29e`) were seen writing `player+0xb4`. `new_rack` calls player `+0xa4(0)` (`0x4305e0`, not traced). The port's `new_rack` resets the whole `PlayerPanel`, including `held_bonus`; this behavior predates this change.
Status: translated (rules side); host UI pending.

## Address: 0x40c038 — cue update state 3: hover preview of the ball to curse (traced, not ported)

New name: `PlayerWidget::update_bonus_hover` (provisional; a case of the cue update, not a separate function)
Category: game (player/cue widget, per-frame update)
Original signature: a case inside the cue's per-frame update `0x40bbf0` (cue vtable `+0x9c`, called with 1 by `0x40b9a0`), which switches on `player+0x8c − 1` through the jump table `0x40c0dc`: 1 → `0x40beab`, 2 → `0x40c0d2` (nothing), **3 → `0x40c038`**, 4 → `0x40c0d2` (nothing), 5 → `0x40bc10`, 6 → `0x40bd58`, 7 → `0x40bdd0`. It shares the update's frame (`ret 0x4` at `0x40c0d9`). An earlier byte-pattern scan for the absolute address found nothing because the jump table holds it in `.text` next to the function, and that scan was the basis of a wrong "dead code" verdict.
Callees and callers: `vtable+0x70` then `0x4256f0` (cursor → client point); `0x40f0c0` (`Simulator::find_ball_near`) on `+0x88`; the player's own `vtable+0xa0` (group); it emits `0x46` from the player node (`+0x4c`).
Globals, assets, and strings: event `0x46` → GameScreen `0x408d47`, which shows or hides the slot ball marker `0x30fe` at `x@0x451b80`/`y@0x451b98` indexed by `scorer·3 + slot_id`.
Identified types and offsets (player fields): `+0x88` simulator, `+0xb4[3]` held bonus pointers, `+0xc0` pending type (set by `0x40c190`), `+0xc4` last hovered candidate (`0x40c190` resets it to −1).
Observed behavior, every update while `+0x8c == 3` (after a type was chosen, until the pick):
- Without a simulator, it does nothing (`0x40c061`).
- Candidate = −1 (`0x40c06f`). If a ball is under the cursor, its group differs from the player's (`0x40c083`) and is not 1, the cue ball (`0x40c087`), then candidate = its number (`0x40c08d`).
- If the candidate equals `+0xc4`, it does nothing (`0x40c096`).
- If `+0xc0 ∈ [0,3)`, it writes `held[+0xc0]->ball = candidate` (−1 when nothing valid is under the cursor, `0x40c0b0`), emits `0x46(held[+0xc0], 0)` and stores the candidate in `+0xc4`.
- No null check on `held[+0xc0]`: unlike `0x40c1d0`, a type the player does not hold would be dereferenced here. Presumably the GameScreen only offers held types; not verified.
Uncertainties and warnings: the filter of `0x40f0c0` (ignore states 0/1) matches `can_place`. The hover writes `slot->ball` before the commit; the commit (`0x40c1d0`) writes it again, so the ball that becomes special is always the clicked one.
Comparable inputs and initial state: in mode 0, hold a bonus, foul, accept the offer, choose a type, then move the cursor over the opponent's balls, your own and the cue ball; the marker `0x30fe` should follow only the opponent's balls.
Reference evidence and expected result: `objdump` lines `0x40bbf0`–`0x40bc09` (switch) and `0x40c038`–`0x40c0d9`; jump table at file offset `0xc0dc`.
C++ symbol and test: none; not ported. It belongs with the offer UI (T020): it needs the per-frame cue update (`CueControl` in the host) and the `0x30fe` marker.
Windows comparison result: not run.
Browser comparison result: not run.
Open differences or unexamined branches:
- Port it with the offer dialog. When it lands, `CueControl` and `Match`'s `bonus_choice_state_` will model the same original field (`player+0x8c`). The cue must not aim in states 2, 3 or 4, since the update switch does nothing in 2 and 4 and only hovers in 3. Today the stopgap hides this only because it declines synchronously.
- Event `0x46`'s marker (`0x408d47`) is reached only from this case.
Status: traced; live, not translated (part of the unported offer UI).

## Port status of the offer UI (2026-12-18)

Ported in `GamePanel` (`press`, `drag_to`, `release`, `click_targets`, events `0x4d`, `0x46`, `0x4c`) and `Match` (`hover_bonus_ball`, `drop_bonus_ball`):

- `0x4094b0` bonus part (`0x4097a2`..`0x40995d`): hides `0x30fe`/`0x30fd`, then per held slot builds a button `0x42b570` (up `0x451bb0[type]`, pressed `0x451bb8[type]`, layer `0x10 + type`, `+0x3b` = 1) when the refreshed player's state is 3 or 4, else the static bitmap `0x41af70`.
- Button mouse down calls `0x419c60` (drag start, vtable `+0x40` = `0x41b7f0`, event `0xc`), mouse move calls `0x419cc0` (follows the cursor), mouse up calls `0x419da0` (vtable `+0x48` = `0x41b8f0`, event `0xe`).
- `0x40c038` writes the slot ball and sends `0x46` only when the candidate changes (`0x40c090`). `0x40c1d0` takes the ball from `+0xc4` (the last candidate).
- Cue `0x40ba50`/`0x40baa0` act only in states 5, 6 and 1, so the port gates cue input while the state is 2, 3 or 4.

Unresolved: the `0x42b570` frame animation, the clamp rectangle at widget `+0x24..+0x30` used by `0x419cc0`, and whether `0x30fd` is ever created. Verify against the running original (2 players, hold a bonus, foul).
