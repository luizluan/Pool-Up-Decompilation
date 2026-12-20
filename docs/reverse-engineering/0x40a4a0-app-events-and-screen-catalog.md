# App event routing (0x40a4a0) and the screen target catalog (0x42ff90 / 0x4302b0)

Address: `0x40a4a0` (app event handler), `0x42af50`/`0x42b0a0` (screen manager),
`0x42ff90` (descriptor registration), `0x4302b0`/`0x4300f0` (registry lookup and
creation), `0x409e40` (generic activation `+0xb4`), `0x41b460`/`0x41b4e0`
(bitmap widget mouse down/up), `0x42fb20`/`0x42fb60` (catcher mouse down/up).

New names: `app::kEventRoutes` / `app::kItemRoutes` (routing data),
`screens::kScreenClasses` (target catalog), `ScreenObject::activate` /
`first_activation` (generic activation).

Category: game engine / MFC replacement boundary.

Original signatures: `0x40a4a0` receives `(event, arg1, arg2)` through the widget
event path and returns a bool (`al = 1` handled, `al = 0` not handled at
`0x40ad2d`). `0x42ff90(this, tag, size, vtable_array, size_array, create,
serialize_a, serialize_b)` builds one class descriptor.

## Callees and callers

- `0x40a4a0` is reached through the main window event sink. It calls
  `0x42af50` for screen requests, `0x418940`/`0x418ef0`/`0x418e60` for music,
  `0x409330` when a sound setting changes while the game screen is active,
  `0x42df80` for cursors and the application vtable `+0x9c` for Quit.
- `0x42af50` looks a class key up with `0x4302b0`, creates through `0x42ad30`
  (`0x4300f0` calls descriptor `+0x14`), then delegates to `0x42b0a0`.
- `0x42b0a0` calls screen vtable `+0x7c` (show), `+0xb0` (prepare to leave),
  `+0xb4` (activate), `+0x20` (invalidate) and `+0x50` (paint).
- `0x409e40` (`+0xb4`) runs `+0xa0` only when `+0x6d` and `+0x6e` are both set,
  clearing `+0x6e` and publishing the screen at global `0x46ab18` during the
  call. The screen base constructor `0x42acb0` starts `+0x6d = 0` and
  `+0x6e = 1`; no screen class was found setting `+0x6d` to 1 (only the cue
  hover path `0x42fcb7` does, on the cue widget), so which activation reaches
  the game screen's `+0xa0` (`0x407ad0`) is still open.
- Bitmap widget `+0x84` `0x41b460` sends event `0x11`; `+0x88` `0x41b4e0`
  sends `0x12`. Vtable base `0x454390` (`+0x7c` = `0x41a8c0` set visible).
- Catcher `0x42fa80` (tag `0x4873`, vtable `0x455900`) `+0x84` `0x42fb20`
  sends `0x19`; `+0x88` `0x42fb60` sends `0x1a`.

## The screen target catalog

Each static initializer (`0x40c8b0`, `0x40c9b0`, `0x40caa0`, `0x40cb90`,
`0x40cc80`, `0x40cd70`, `0x40cea0`, `0x40cf90`) pushes
`(tag, size, vtable array, size array, create, serialize, serialize)` and
registers a descriptor object in the registry `0x471450`. The registry lookup
`0x4302b0` binary-searches the low 12 bits of each descriptor's first dword,
which is the tag.

| Tag | Descriptor | Size | Create | Screen constructor | Screen id | Screen widget tag |
| --- | --- | --- | --- | --- | --- | --- |
| 0x800 | 0x46a880 | 0x114 | 0x40c920 | 0x407a10 | 0x2000 game | not read (id compared at `+0x44`) |
| 0x801 | 0x46a8e8 | 0xc8 | 0x40ca10 | 0x417440 | 0x2006 | 0x7350 |
| 0x802 | 0x46a948 | 0x70 | 0x40cce0 | 0x40d090 | 0x2001 | 0x6372 |
| 0x803 | 0x46a858 | 0x8c | 0x40cb00 | 0x414800 | 0x2007 | 0x6950 (pushed at `0x414808`) |
| 0x804 | 0x46a8c8 | 0x74 | 0x40cbf0 | 0x414260 | 0x2008 | 0x696e |
| 0x805 | 0x46a8a0 | 0x70 | 0x40cdd0 | 0x410800 | 0x2009 | 0x6350 |
| 0x806 | 0x46a928 | 0x94 | 0x40cf00 | 0x410af0 | 0x200a | 0x7550 |
| 0x807 | 0x46a908 | 0x70 | 0x40cff0 | 0x411820 | none requested by 0x40a4a0 | not read |

The About constructor is `0x40d090`, not `0x40d080`: `0x40d080` is the last
argument passed to every `0x42ff90` registration (a shared function), while
`0x40cd0c` calls `0x40d090`.

## App event dispatch

`0x40a4a0` maps `event - 0x12` through byte table `0x40ad94` into jump table
`0x40ad44` (events `0x12..0x66`). Events not listed fall to `0x40ad2d`, which
returns false:

| Event | Case | Effect |
| --- | --- | --- |
| 0x12 | 0x40a865 | id must be `0x311c` (Menu tab). Creates panel `0x311d` (`0x413460`) if missing, toggles panel and catcher `0x3118` visibility through `0x40b5a0`/`+0x7c`, refreshes with `0x413eb0`, invalidates the panel rect and pokes the app `+0x20(0)`. |
| 0x15 | 0x40a5ec | Item dispatch, below. |
| 0x1a | 0x40ac05 | id `0x3118`: hides catcher and panel with `+0x7c(0,1)` and invalidates `{0,0,640,480}`. id `0x3141`: hides widgets `0x3140`/`0x3141` and invalidates their rect. |
| 0x4e, 0x5d | 0x40a512 | Opens screen `0x2006` with tag `0x801`. |
| 0x50 | 0x40aa8d | Releases music object `+0x58`; if music is enabled, creates one and plays the requested track (`0x418940`), loops it (`0x418ef0(1)`) and starts it (`0x418e60(0,0,0)`). |
| 0x56 | 0x40abcf | Cursor hide counter `+0x60`: when it was 0, calls `ShowCursor(0)` (`0x451450`) and `0x451454(0)`; then increments. |
| 0x57 | 0x40ab9a | Decrements `+0x60`; at 0 calls `0x451454(1)` and cursor `0` (`0x42df80`). |
| 0x58 | 0x40aa2a | If music is enabled and no music object exists: creates one; screen `0x2007` plays RWAV `0x1771` (6001 `introloo`), every other screen plays `0x1770 + [app+0x5c]` (6000 + index). Starts it like 0x50. |
| 0x59 | 0x40a4dc | Calls `0x42e610(0)`, then opens screen `0x2000` with tag `0x800`. |
| 0x5b | 0x40a98d | Clears the pending high-score rank list: `+0x1f0 = 0`. |
| 0x5e | 0x40a53d | Opens screen `0x2008` with tag `0x804`. |
| 0x5f | 0x40a569 | Opens screen `0x2009` with tag `0x805`. |
| 0x60 | 0x40a595 | Opens screen `0x2001` with tag `0x802`. |
| 0x61 | 0x40a5c0 | Opens screen `0x200a` with tag `0x806`. |
| 0x62 | 0x40a9ad | Inserts the argument into the rank list `+0x1f4`: every stored rank `>= argument` is incremented, then the argument is appended at `+0x1f0` and the count is incremented. |
| 0x63 | 0x40aa0a | Stores the argument as the pending hall-of-fame rank `+0x204`. |
| 0x64 | 0x40ab14 | Releases the music object, resets `+0x58 = 0`; when `0x46aa90 < 4` calls `0x418fd0()` and `0x418f20(4,0)`. |
| 0x65 | 0x40ab60 | Stores the argument at app `+0x68`. |
| 0x66 | 0x40ab7d | Stores the argument at app `+0x6c`. |

## Item dispatch (event 0x15)

`id - 0x3144` is bounded by `0x12` and mapped through byte table `0x40ae18`
into jump table `0x40adec`:

| Item | Case | Effect |
| --- | --- | --- |
| 0x3144 | 0x40a60e | If active screen tag is `0x7550`, nothing; else sends event `0x61`. |
| 0x314c New Game | 0x40a6fe | `+0xe4 = 1`, opens screen `0x2000`. |
| 0x314e Hall of Fame | 0x40a649 | If tag `0x7350`, nothing; else sends `0x5d`. |
| 0x314f Wedstrijd | 0x40a684 | If tag `0x696e`, nothing; else sends `0x5e`. |
| 0x3150 Controls | 0x40a6bf | If tag `0x6350`, nothing; else sends `0x5f`. |
| 0x3151 1 Player | 0x40a6fa | `+0xe4 = 1`, opens screen `0x2000`. |
| 0x3152 2 Players | 0x40a729 | `+0xe4 = 0`, opens screen `0x2000`. |
| 0x3153 Effects | 0x40a759 | Toggles `+0xe6`; if screen `0x2000` is active, `0x409330`; else restarts/stops app music. |
| 0x3154 Music | 0x40a759 | Toggles `+0xe5`; same follow-up as 0x3153. |
| 0x3155 About | 0x40a806 | If tag `0x6372`, nothing; else sends `0x60`. |
| 0x3156 Quit | 0x40a841 | Application vtable `+0x9c`. |

Ids `0x3145..0x314b` and `0x314d` map to the default case. Item `0x3157`
cannot be dispatched: `0x3157 - 0x3144 = 0x13` is above the switch bound
`0x12`, so it always reaches `0x40ad2d`. This closes the open question about
its missing entry: it is out of range, not a missing case.

## Widget event propagation (0x4192c0 / 0x419330 / 0x419390)

Widget nodes use a first-child/next-sibling list (0x419200 appends at the tail,
0x419240 inserts at the head, 0x41a200 inserts by ascending layer):

- `+8`: the first child when the node has children, otherwise the next
  sibling.
- `+0xc`: the last child.
- `+4`: the parent for the first child, the previous sibling otherwise.
- `0x4191e0`: walks `+4` until a node whose `+0xc` is the walked node; that is
  the owner used by the event chain.

Three propagation slots call each other:

- `+0x04` (`0x4192c0`): own handler `+0x1c`, then last child `+0x04`, then
  first child `+0x04`.
- `+0x08` (`0x419330`): first child `+0x08`, last child `+0x08`, then own
  handler.
- `+0x0c` (`0x419390`): own handler, then owner `+0x08`.

The generic own handler `+0x1c` is `0x41a570` for the bitmap widget class: a
switch over events 5..0xb (and event 0xa with a non-null argument) that uses
jump table `0x41a7dc`.

The port has `Widget::on_event`, `event_down`, `event_up`, `event_dispatch`
and the `mouse_down`/`mouse_up` slots (bitmap `0x11`/`0x12`, button `0x15` on
release over it, catcher `0x19`/`0x1a`), covered by `poolup_widget`. Key point
recovered at `0x42afe0`: every widget links its sink subobject (`+0x4c`) into
a parallel tree under its parent's sink (`0x419240(child+0x4c, parent+0x4c)`,
same for `+0x5c`). `0x419390` dispatches to the owner's `+0x0c`, i.e. the
parent sink's dispatch, so an event climbs the parent chain until the app's
sink runs `0x40a4a0`. The port models that as `event_dispatch` = own handler,
then the parent's `event_dispatch`, and the menu is wired through it: clicks
on the tab, catcher and panel items reach the app handler at the root.
`0x419430` (`Widget::request`) likewise bubbles a request through the `+4`
chain: own `+0x20` handler, previous sibling, then the parent. The port root
answers kinds 5 (high-score table) and 8 (pending Hall-of-Fame rank); kind 0xc
(reset) is not ported.

The app music object (`+0x58`) is attached: `GameCoreStub::play_app_music`
plays RWAV 6000 (mainloop) or 6001 (introloo) on the shared music channel,
`stop_app_music` releases it and `restart_app_music` replays it. The screen
music request (`0x58`) is dispatched on every screen change; the game screen
releases the app object because it plays its own track. The exact arbitration
between the two music objects is UNVERIFIED.

## Identified types and offsets

- Main window subobject seen by `0x40a4a0`: `+0x20` active screen widget,
  `+0x54` one-player flag (main `+0xe4`), `+0x55` music (main `+0xe5`),
  `+0x56` effects (main `+0xe6`), `+0x58` app music object, `+0x5c` music
  index, `+0x60` cursor hide counter, `+0x68`/`+0x6c` stored arguments,
  `+0x1f0` rank count, `+0x1f4` ranks, `+0x204` pending hall-of-fame rank.
- Screen object: `+0x40` widget class tag, `+0x44` screen id, `+0x6d`/`+0x6e`
  activation flags, `+0xa0` first-activation hook, `+0xb0` leave, `+0xb4`
  activate, `+0x7c` show, `+0x20` invalidate, `+0x50` paint.
- Screen objects are widgets of the app tree (same `+0x40`/`+0x44`/`+0x7c`
  layout and vtable family). The port currently keeps `ScreenObject` and
  `Widget` as separate types; unifying them is an open architecture item.

## Uncertainties and warnings

- The full side effects of several cases (music restart at `0x40a759`,
  the panel visibility computation at `0x40a8cc`, the `0x3140`/`0x3141`
  overlay at `0x40ac1d`) are only partly modelled by the port.
- The screen widget tag of `0x2000` and the purpose of tag `0x807` are not
  recovered. `0x807` is registered but never requested by `0x40a4a0`.
- `0x40b5a0` returns the visible flag of a widget and its owner chain; the
  port does not yet reproduce it.

## Comparable inputs and initial state

Start with no active screen, post message `0x401` (`0x40b380` checks 640x480
at 8 bpp or more and opens `0x2007`), then send event `0x59`. Expected:
the intro object is created once, then the game screen is created after
the intro's `+0xb0`; requesting `0x2000` again reuses it but still runs
activate/show/invalidate/paint.

## Reference evidence and expected result

`_analysis/decompiled/functions/0x40c3d0.c`, `0x409e80.c`, `0x419430.c`,
`0x42ad30.c`, `0x4302b0.c`, `0x4300f0.c`; byte tables `0x40ad94`/`0x40ae18`
and jump tables `0x40ad44`/`0x40adec`; static initializers
`0x40c8b0..0x40cfb5`; vtables `0x454390` and `0x455900`.

## C++ symbol and test

`poolup::game::screens::kScreenClasses` (`include/poolup/game/screen_catalog.h`),
`poolup::game::app::kEventRoutes`/`kItemRoutes`
(`include/poolup/game/app_events.h`), `ScreenObject::activate`/
`first_activation` (`include/poolup/game/screen_manager.h`) and
`poolup::game::app::AppState` (`include/poolup/game/app_state.h`), which
applies the recovered effects and is wired into `GameCoreStub`.
`poolup_screen_manager` reads the executable and checks every catalog entry
(tag, descriptor, size, constructor), both routing tables, the activation
semantics and the startup/event sequence; `poolup_app_events` checks the
effect of each case.

## Windows comparison result

Not run. Framework data only; no screen class is ported yet.

## Browser comparison result

Not run.

## Open differences or unexamined branches

The port screens are `StubScreen` objects: `GameCoreStub` now keeps them in the real manager, but their content is still the prototype code. The real screen classes of phases 2-4 are not ported. The event chain slots, mouse handlers, the `0x419430` request and the app music object (RWAV 6000/6001 on the shared music channel) are ported, tested, and used by the core.

## Status

Routing tables, target catalog, activation semantics, the event chain, the request bubble and the app music object translated and tested from the executable; the manager owns the core's screen objects (prototype content) and `AppState` drives the event effects. Real screen classes pending.
