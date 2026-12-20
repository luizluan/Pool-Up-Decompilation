# Intro screen 0x2007 state machine (0x414b80)

Address: `0x414b80` (event handler), constructor `0x414800`/`0x4148f0`.
New name: `intro::IntroScreen::on_event` (provisional).
Category: game / screen.
Original signature: widget event handler `(this, event, arg1, arg2)` returning a
bool; `this` is the intro screen object.

## Callees and callers

- Reached through the screen widget event chain (`0x419390` dispatch). The app
  handler `0x40a4a0` forwards `0x12` (menu/click) and `0x59` opens the next
  screen.
- Calls `0x42e610(0)` (release registered objects), `0x42e6d0(id)` (find a
  registered element), `0x42e700` (bitmap element constructor), `0x42eb80`
  (text element constructor), `0x41d190` (load MSF bitmap), `0x41b1a0`
  (bitmap widget frame), `0x42aa60` (register an element by id), `0x44748b`
  (allocate), `0x425970`/`0x425800` (GDI helpers).
- Sends `0x56` (hide cursor), `0x58` (music), `0x59` (next screen), and
  re-enters its own `+0x20` handler with `0x22`.

## Globals and tables

All read from `Pool 'm Up.exe` (file offset = VA − 0x400000):

- Event table: byte table `0x415328` (index = event − 2, range 2..0x55) into
  dword table `0x415314`. Only four events are routed:
  `2 → 0x414bbc`, `0x12 → 0x4152ce`, `0x22 → 0x414c0a`, `0x55 → 0x4152fd`;
  every other event uses case 4 `0x414bed` (return false).
- State jump table `0x41537c`, index = state − 0x1003, states 0x1003..0x1012:

  | State | Target | Body |
  | --- | --- | --- |
  | 0x1003 | 0x414dc6 | pure delay |
  | 0x1004 | 0x4151fa | text element (0x90 bytes) |
  | 0x1005 | 0x414dc6 | pure delay |
  | 0x1006 | 0x415162 | text element (0x7c bytes) |
  | 0x1007 | 0x414dc6 | pure delay |
  | 0x1008 | 0x4151fa | text element (0x90 bytes) |
  | 0x1009 | 0x414dc6 | pure delay |
  | 0x100a | 0x414e40 | full-screen bitmap |
  | 0x100b | 0x414fa9 | bitmap pair |
  | 0x100c | 0x41529e | (redirected to 0x100d first) |
  | 0x100d | 0x414dc6 | pure delay |
  | 0x100e | 0x414e40 | full-screen bitmap |
  | 0x100f | 0x414fa9 | bitmap pair |
  | 0x1010 | 0x41529e | (redirected to 0x1011 first) |
  | 0x1011 | 0x414dc6 | pure delay |
  | 0x1012 | 0x414e40 | full-screen bitmap |

- Delay table `0x453594`: `{0, 1500, 1500, 1500, 1000, 1000, 1000, 50}` ms,
  read with counter `+0x34` which starts at 0 and is post-incremented on every
  delay state. Entries 6 and 7 are not reached by this sequence.
- Element tables: `0x453524`, `0x453540`, `0x45355c`, `0x453578` are the
  *same* array read at 7-dword offsets (0, 7, 14, 21); `0x4535b8` and
  `0x4535d8` continue it at 36 and 44 dwords.

## Identified types and offsets

Intro screen (`this`):

- `+0x24` current full-screen bitmap object.
- `+0x28` first-activation flag (event 2 runs once).
- `+0x2c` state word (0x1002 at start).
- `+0x30` next bitmap id (word).
- `+0x34` delay-table index.
- `+0x38` element-table index (starts 0, post-incremented per element).
- `+0x3c` "skip" byte read by the hold computation.
- `+0x70` second bitmap object, `+0x7c` current bitmap id (word).
- `+0x80`/`+0x84` counters zeroed by the constructor.

Screen base (`0x42acb0`): `+0x6c = 0`, `+0x6d = 0`, `+0x6e = 1`, `+0x38 = 0`
(hidden at construction).

Element objects:

- `0x42e040(this, parent, rect, byte, value_2c, value_30, id, flag)`:
  registers itself with `0x42aa60(id, 0)`, stores the rect at
  `+0x48..+0x54`, `value_2c` at `+0x2c`, `value_30` at `+0x30`.
- `0x42e700` (bitmap element) and `0x42eb80` (text element) wrap it; the
  `0x42eb80` alignment mode (`1..4`) writes `+0x88`/`+0x8c`.

## Observed behavior

Constructor `0x4148f0` (from the 2026-12-19 trace): sends `0x56`, clears the
screen to black through a fresh 640x480 8 bpp bitmap, creates bitmap widget
`0x3001` at (0,0) showing MSF 801 `intro1`, sets `+0x7c = 0x321`, loads the same
bitmap into `+0x70` and zeroes `+0x80`/`+0x84`.

Event 2 (first activation, once): sends `0x58` (music), sets `+0x2c = 0x1002`
and re-enters with event `0x22` and argument `0x1002`.

Event `0x22` (advance):
1. Increments `+0x2c`.
2. Releases the previous step's elements when the state is `0x100c` or
   `0x1010` (lookup by `0x100b`/`0x100f` through `0x42e6d0`, `0x42e610(0)`),
   then redirects `0x100c → 0x100d` and `0x1010 → 0x1011`.
3. Dispatches through `0x41537c`.

Bodies:

- Pure delay `0x414dc6`: creates a one-shot timer (`0x42aa60(timer, 1, 1)`,
  vtable `0x451cd4`, posts event `0x55`) with `0x453594[+0x34]` ms, then
  increments `+0x34`.
- Full-screen `0x414e40`: `+0x30 = 0x322` (`intro2`, 802); for post-redirect
  state `0x1012` it becomes `0x324` (`intro5`, 804). Releases `+0x24`, loads the
  new bitmap, shows `0x3001`, invalidates, then creates the hold timer:
  - state `0x100a`: **2500 ms** (`0x9c4`);
  - state `0x1012`: **30000 ms** when `+0x3c == 0`, **2000 ms** otherwise;
  - state `0x100e`: **0 ms**.
- Bitmap pair `0x414fa9`: reads table index `i` for the first element, creates
  a bitmap element, increments `+0x38`, creates the second element at `i+1`,
  increments again. The bitmaps are `0x33f`/`0x340` (831/832, `intro31`/
  `intro32`) for state `0x100b` and `0x349`/`0x34a` (841/842, `intro41`/
  `intro42`) for `0x100f`.
- Slide `0x4151fa` (states 0x1004, 0x1008): one 0x90-byte `0x42eb80` element
  (named "text" in earlier notes, wrongly) that slides region `i` of the intro1
  object (`+0x24`) into place; the last two arguments are the duration
  `0x4535b8[i]` and the alignment `0x4535d8[i]`. Element id = state.
- Fade `0x415162` (state 0x1006): one 0x7c-byte `0x42e700` element, same region
  source, fading in over `0x4535b8[i]` ms. Element id = state.

Element index schedule (`+0x38`), in visit order:

| State | Index used | Ends at |
| --- | --- | --- |
| 0x1004 | 0 | 1 |
| 0x1006 | 1 | 2 |
| 0x1008 | 2 | 3 |
| 0x100b | 3 and 4 | 5 |
| 0x100f | 5 and 6 | 7 |

Rectangles (left, top, right, bottom) built as
`{0x453524[i], 0x453540[i], 0x453524[i] + 0x45355c[i], 0x453540[i] + 0x453578[i]}`
(`0x414fcd`..`0x414fd9`). **Corrected 2026-12-19 (third pass)**: the previous
version of this table used wrong widths (12, 125, 204, ...). The raw arrays,
read from the exe, are X `{248,273,0,282,229,264,238}`, Y `{0,108,162,78,148,78,148}`,
W `{140,88,478,130,194,130,194}` and H `{94,16,125,12,204,12,220}`:

| i | Rect | Width x height | Used by |
| --- | --- | --- | --- |
| 0 | (248, 0, 388, 94) | 140 x 94 | slide, state 0x1004 |
| 1 | (273, 108, 361, 124) | 88 x 16 | fade, state 0x1006 |
| 2 | (0, 162, 478, 287) | 478 x 125 | slide, state 0x1008 |
| 3 | (282, 78, 412, 90) | 130 x 12 | intro31 (831), state 0x100b |
| 4 | (229, 148, 423, 352) | 194 x 204 | intro32 (832, 194 x 220), state 0x100b |
| 5 | (264, 78, 394, 90) | 130 x 12 | intro41 (841), state 0x100f |
| 6 | (238, 148, 432, 368) | 194 x 220 | intro42 (842), state 0x100f |

Rects 3, 5 and 6 and the width of 4 agree with the RIW sizes in
`_extracted\full\inventory.csv`, which confirms the corrected table. Rect 4 is 16
rows shorter than 832; the constructor clamps the destination to
`min(src, dest)` (`0x42eb80` tail and the same pattern in `0x42e700`).

Duration table `0x4535b8`: `{500, 800, 1000, 800, 1200, 800, 1200, 0}` ms.
Alignment table `0x4535d8`: `{3, 0, 1, 0, 0, 0, 0}`.

End: after `0x1012`, the next advance sets `+0x2c = 0x1013`; `0x41529e`
compares it with `0x1012` and sends event `0x59` through `+0xc` once per
advance. `0x59` is the app event that opens screen `0x2000`. The missing-widget
path at `0x414c1d` sends `0x59` too.

## Element family (traced 2026-12-19, continuation)

The intro creates "element" objects through `0x42e700` (bitmap) and `0x42eb80`
(text), both derived from the base built by `0x42e040`:

| Class | Constructor | Vtable |
| --- | --- | --- |
| base element | 0x42e040 | 0x455698 |
| bitmap element | 0x42e700 | 0x4556c4 |
| text element | 0x42eb80 | 0x4556f4 |

- Every element registers a subobject in the global list `0x4713a8`
  (`0x42aa60(id, 0)`; the list is returned by `0x42aa10`). `0x42e6d0(id)` and
  `0x42abe0(id)` find it again. The id is the state number (`0x1004`,
  `0x100b`, ...), which is why the `0x100c`/`0x1010` cleanup can release the
  elements of `0x100b`/`0x100f`.
- Fields: `+0x24` current bitmap object, `+0x2c` target value, `+0x28` current
  value, `+0x30`/`+0x34` counters, `+0x44` parent widget, `+0x48..+0x54` rect,
  `+0x68..+0x74` second rect, `+0x88`/`+0x8c` alignment offsets.
- `+0x2c` receives the `0x4535b8[i]` value (500..1200). The intro's advance
  calls vtable `+0x1c(target)` while `+0x28 < +0x2c`, then asks the parent to
  invalidate the element rect. For the bitmap and text elements `+0x1c` is
  `0x42f090`: if `+0x24 == 0` and `+0x20 != 2` it sets `+0x28 = +0x2c`,
  otherwise `+0x28 = 0` (loop). The value is therefore an animation target in
  the element's own update, not a string pointer.
- vtable `+0x10` (`0x42e200`) is the element tick: it reads `GetTickCount`,
  updates `+0x34` from `+0x28`/`+0x2c` and sends event `0x21` to the parent
  widget when it finishes.
- `0x42ac20` runs every frame over the same global list: an object whose
  `+0x18` is 0 and whose `+8` flag or vtable `+4` asks for it is destroyed
  through vtable `+0`. This is the frame object event `0x12` writes `+0x18`
  on.

The element paint path is now identified: the bitmap element's vtable `+0x10`
is `0x42e890`, which blits from the source bitmap object (`+0x64`) into the
parent widget's bitmap (`[parent+0x6c]`) with a GDI stretch call (`0x425a10`)
and a dither/alpha byte derived from `+0x78`/`+0x79` and the animation counters;
the text element's equivalent entry is `0x42ed70`. The exact animation formula,
alignment modes and clipping have not been translated.

## Resolved 2026-12-19 (third pass: element classes, skip flag, event 0x22)

Read from `objdump` of `0x42e250..0x42e700`, `0x42e810..0x42eb64`,
`0x42ecf0..0x42f110`, `0x414800..0x414b80` and `0x42aa10..0x42ad30`.

- **There is no text.** `0x42eb80` ("text element" in the earlier notes) stores a
  bitmap object at `+0x64`, a destination rectangle (`+0x48..`) and a source
  rectangle (`+0x68..`). At `0x41527e`/`0x415286` both rectangles are the same
  copy of table rect `i`, and the bitmap is the intro1 object that the
  constructor loaded at screen `+0x70` (handler `+0x24`). So states `0x1004` and
  `0x1008` slide a region of intro1 into place; state `0x1006` (`0x42e700`) fades
  a region of intro1 in; the pair states fade in the logo bitmaps 831/832 and
  841/842. `0x4535b8[i]` is the animation duration in ms (element `+0x2c`) and
  `0x4535d8[i]` the slide alignment. No credit strings exist.
- **Handler `this` is the sink, `screen + 0x4c`.** The 0x22 body does
  `lea edi,[esi-0x4c]` to reach the widget and looks widget `0x3001` up with
  `0x41a440`. Handler `+0x24/+0x28/+0x2c/+0x30/+0x34/+0x38/+0x3c` are screen
  `+0x70/+0x74/+0x78/+0x7c/+0x80/+0x84/+0x88` of the constructor.
- **Widget `0x3001` starts as a black 640 x 480 canvas.** `0x4148f0` creates the
  8 bpp bitmap, fills it black through the GDI helper, builds widget `0x3001`
  from it (`0x41b070`) and loads intro1 (`0x321`) only into screen `+0x70`. The
  intro1 pieces therefore appear on black. State `0x100a` (`0x414e40`) replaces the
  widget bitmap with intro2 through `0x41b1a0`.
- **Skip flag (`+0x3c`, screen `+0x88`) is never set.** The only write is the
  constructor's `mov BYTE PTR [esi+0x88],al` at `0x414850` (zero). Event `0x12`
  writes `+0x18 = 1` on the object returned by `0x42abe0(1)`, which is the pending
  delay timer (`0x42aa60(timer, 1, 1)`): the frame loop `0x42ac20` deletes it
  without firing event `0x55`, and the `0x12` handler calls the 0x22 body itself.
  So a click cancels the current timer and advances the state, and the hold of
  `0x1012` is the constant **30000 ms**.
- **Event 0x22 does not filter its argument.** `0x414c0a` ignores the argument; it
  is sent by timers (`0x55` handler), by clicks (`0x12`) and by every element
  that finishes (`0x42e290`, `0x42e44a`: event `0x22`, argument = element id, sent
  up through `parent + 0x4c`). In the pair states the first element (800 ms)
  finishes first and advances the machine to `0x100c`, whose cleanup completes
  the 1200 ms element at once.
- **Cleanup at `0x100c`/`0x1010` (`0x414c74`..`0x414d82`).** For ids `0x100b` (or
  `0x1010`) and `0x100f` it calls vtable `+0x1c(total)` (`0x42f0b0`: `+0x28 =
  value`) so the element jumps to its final state, invalidates its rect through
  the widget (`+0x20`), then `0x42e610(0)` clears `+0x3c` (disabled) on every
  element. The elements stay in the list and are only disabled.
- **Vtable correction.** The bitmap element constructor installs `0x4556c8`, not
  `0x4556c4`; `0x4556c4` is the vtable of the list node at element `+0x58`
  (registered in the draw list `0x4713a8`). The earlier slot numbers came from
  the wrong table. With `0x4556c8`: `+4` tick `0x42e290`, `+0xc` paint
  `0x42e890`, `+0x10` start `0x42e200`, `+0x14` stop `0x42f070`, `+0x18` set
  total `0x42f090`, `+0x1c` set current `0x42f0b0`, `+0x20` active `0x42f0c0`,
  `+0x24` mode `0x42f0d0`. The slide element uses `0x4556f4` (paint `0x42ed70`).
- **Tick (`0x42e290`, ported as `ElementTimeline`).** `+0x1c = 1` at every intro
  call site (timed). Elapsed = `[0x471378] - +0x34`, clamped to `[0, +0x2c]`
  and stored in `+0x28`; a change calls paint `(dc, +0x28, +0x2c)` (`0x42e3f2`).
  At the total the element stops (`0x42f070`), sets `+0x3c = +0x3c && +0x1d` (0),
  and sends event `0x22` with its id. Start (`0x42e200`) is called by the
  constructor when its last argument is non-zero (all intro call sites pass 1),
  activates the frame object and sets `+0x34 = now - +0x28`. Other branches
  (step mode `+0x30 > 1`, ping-pong, loop) are not used by the intro.
- **Slide paint (`0x42ed70`, ported as `slide_paint`).** Alignment 1/2 gives
  `+0x88 = -width/+width`, 3/4 gives `+0x8c = -height/+height` (`0x42eb80`
  tail). The paint moves the absolute rect (rect + origin from `0x41a1c0`) by
  `off * (total - cur) / total` (signed C division), clips it to the absolute
  rect, and places the source at `(slid.left - src.left, slid.top - src.top)`.
- **Fade paint (`0x42e890`, ported as `fade_alpha`).** alpha = `+0x78 + (0x3f -
  +0x78) * cur / total`, kept in a byte; `+0x78` is the type-4 header byte of the
  bitmap (`0x41e2c0`, otherwise 0) and `+0x79` is `0x3f`. The draw flags are
  `(src flags & 1) | 4`, which is mode 4 of `0x41f350`. Mode 4 on an 8 bpp
  target with a plain source (`this+9 == 0`) is, per pixel,
  `inverse[W[0x3f - a][first] + W[a][second]]` (equal indices pass through),
  with `W` the alpha-weighted table of the global palette object, the same one
  draw mode 8 uses; `a == 0` and `a == 0x3f` take shortcut copies through mode
  `0x20`.

## Uncertainties and warnings

- Which pixels are `first` and `second` in the mode-4 blend (the surface under
  the element and the element's source), and whether the original draws the
  elements directly on the window surface (the `0x42ed70` fast path calls the
  bitmap's vtable `+0x14` with a DC wrapper) or into the widget bitmap, is not
  resolved. The `0x42ed70` slow path also invalidates the union of the previous
  rect (`+0x78..+0x84`, helper `0x403a80`) and the new one before drawing, so
  the previous frame is restored from the widget bitmap. The screen is not
  instantiated until this is decided; `init()` still goes straight to the table.
- The 0x42e890 destination rectangle and the animation-frame offset
  (`+0x60`, helper `0x42f0e0`, `0x41b5c0`) are only partly read. The logo
  bitmaps are not animated (no frame strip), so the offset is taken as 0.
- Order of the painted rect against the `0x42e470`/`0x42e560` list repaint
  (only elements with `+0x3c` set and a matching owner at `+0x40` are repainted,
  so a finished element disappears if its area is invalidated later).
- The 2026-12-19 note said every full-screen state holds 30000/2000 ms; the
  x86 shows 0x100a = 2500 ms and 0x100e = 0 ms. Corrected here.
- The 2026-12-19 note said the end emits 0x59 twice; the x86 emits it once per
  advance after 0x1012 (two call sites, one per path).

## Comparable inputs and initial state

Create the intro screen with the constructor, then feed event 2 once and
event `0x22` repeatedly (or event `0x55` after each timer). Expected state
sequence: 0x1002 → 0x1003 → 0x1004 → 0x1005 → 0x1006 → 0x1007 → 0x1008 →
0x1009 → 0x100a → 0x100b → 0x100c→0x100d → 0x100e → 0x100f → 0x1010→0x1011 →
0x1012 → (0x1013) → event 0x59.

## Reference evidence and expected result

`_analysis/disasm/414b80.txt` (objdump of 0x414b80..0x415330), tables
`0x415314`, `0x415328`, `0x41537c`, `0x453524..0x4535d8`, `0x453594`; MSF
inventory names 801, 802, 804, 831, 832, 841, 842.

## C++ symbol and test

`poolup::game::intro::IntroStateMachine` (`include/poolup/game/intro.h`,
`src/core/game/intro.cpp`), covered by `poolup_intro`: the state sequence
0x1002..0x1012 with and without the skip flag, the delay table, bitmap per
state, element indices and the end event, all verified against jump table
`0x41537c` and delay table `0x453594` of the executable. Also covered since the
third pass: the element rect/duration/alignment tables against the exe,
the element plans per state (ids, bitmaps, durations), `ElementTimeline`
(`0x42e200`/`0x42e290`), `slide_offsets`/`slide_paint` (`0x42eb80`/`0x42ed70`)
and `fade_alpha` (`0x42e890`). The blit and the screen object are not ported, so
the intro screen itself is not instantiated.

## Windows comparison result

Not run.

## Browser comparison result

Not run.

## Open differences or unexamined branches

Element semantics, the skip flag, and the element class family
(`0x42e040`/`0x42e700`/`0x42eb80`). The intro's successor is now known:
event 0x59 opens screen 0x2000.

## Status

State machine, timings, bitmap sequence, table index schedule, element timing,
slide geometry and fade alpha recovered from the executable and ported as
tested pure code (native CTest 22/22, WASM relinked). The skip flag is
resolved (never set). Open: the mode-4 blend's source/destination surfaces, the
draw-surface model of the elements and the screen object; the screen is not
instantiated and T-phase 2 stays open.
