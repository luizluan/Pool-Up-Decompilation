# Menu actions and same-screen requests at 0x40a4a0

Address: `0x40a4a0` (`FUN_0040a4a0`, event handler; body is not present in the local Ghidra function export)
New name: `App::dispatch_menu_action` (provisional)
Category: game / screen routing
Original signature: Unresolved; handler receives the event and two arguments through the app event callback.
Callees and callers: Menu button events reach this handler through the shared widget event path. Event 0x15 dispatches item IDs using byte table `0x40ae18`; screen requests go through `0x42af50`/`0x42b0a0`.
Globals, assets, and strings: Player selection is stored in app field `+0xe4`; target game screen ID is `0x2000`. Item IDs are 0x314c (New Game), 0x3151 (1 Player), and 0x3152 (2 Players).
Identified types and offsets: `+0xe4` is the configured one-player flag (1 for one player, 0 for two players). It is distinct from the active game screen's constructed match mode. The app event table selects screen `0x2000` after setting the flag for 0x3151/0x3152.
Observed behavior: Event 0x15 maps 0x314c to screen 0x2000; 0x3151 sets `+0xe4=1` then requests 0x2000; 0x3152 sets `+0xe4=0` then requests 0x2000. The x86 at `0x40a6fa` and `0x40a729` calls `0x42af50` for those player choices without checking whether 0x2000 is already active. The manager finds the existing object rather than constructing a replacement, so it does not reset that screen's match/rack through construction. These calls pass force 0; `0x42af50` chooses its transition argument from manager flag `+0x70` and invokes `0x42b0a0` either way. `0x42b0a0` skips its outgoing-screen branch when IDs match, but still writes the active pointer, invokes target `+0xb4`, shows it with `+0x7c(1,0)`, conditionally invalidates it through `+0x20`, and paints through `+0x50`. Generic target `+0xb4` at `0x409e40` can call target `+0xa0` when flags `+0x6d/+0x6e` are set. Thus a same-screen request preserves the existing object but is not ignored.
Uncertainties and warnings: The full handler pseudocode is unavailable in the export. The game target's `+0xa0` callback is `0x407ad0`; its activation side effects have not been ported or compared. The current core only avoids reconstructing its own match state for an already active table and does not reproduce `0x42b0a0`'s activation/show/invalidate/paint callbacks. Other item destinations are not implemented here.
Comparable inputs and initial state: On a non-game screen, click each of 0x314c, 0x3151 and 0x3152; on screen 0x2000, repeat those clicks and observe that the active match is not reconstructed by the screen request.
Reference evidence and expected result: x86 at `0x40a6fa`/`0x40a729`, `_analysis/decompiled/functions/0x42af50.c` / `0x42b0a0.c`, and x86 at `0x409e40` (target `+0xb4`). Expected distinction: configured player option changes immediately; requesting an already existing game screen does not construct a replacement, but does run its same-screen activation/show/paint path.
C++ symbol and test: `GameCoreStub::activate_menu_item` and `configured_players_`. No new test is included in this increment.
Windows comparison result: Not run.
Browser comparison result: Not run.
Open differences or unexamined branches: Recover the full handler `0x40a4a0`, `0x407ad0` activation effects, distinguish every menu event from a new-rack event, and compare the observed state transitions against the running original.
Status: partially translated from event-table evidence; original comparison pending.
