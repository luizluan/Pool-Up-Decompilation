# Ball renderer child construction at 0x40f760

Address: FUN_0040f760
New name: `create_ball_renderers` (provisional)
Category: game / rendering
Original signature: `void __fastcall FUN_0040f760(void *table)`; object type and field types are provisional.
Callees and callers: Calls `0x401160` for each ball renderer, `0x41af70` for shadow and highlight bitmap widgets, and `0x41b7b0` to remove prior children. The caller of `0x40f760` has not been established in this note.
Globals, assets, and strings: Bitmap ids `0xcee` and `0xce4`; ball renderers use widget ids `0x303b + n`.
Identified types and offsets: `table + 0x6c` points to a collection; its `+0x54` is the upper bound used by the loop. Entries are read from `table+0x6c + 0x14 + 4*n`. These field types are inferred from accesses only.
Observed behavior: When the collection exists and its `+0x54` value is positive, the function starts with `n = 0` and repeats while `n + 1 < collection[+0x54]` (if the field is a count, the last constructed index is `count - 2`). It removes widget ids `0x303b+n`, `0x3021+n` and `0x3055+n`, then skips construction if the corresponding collection entry is null. For a non-null entry it creates a ball renderer with `0x401160(widgetId=0x303b+n, ballNumber=n, ballGroup=entry[+0x38], x=0, y=0, layer=62-n, parent=table)`. It creates two image widgets using `0x41af70`: id `0x3021+n`, bitmap `0xcee`, x `0`, y `11+n`, layer `0`; and id `0x3055+n`, bitmap `0xce4`, x `0`, y `63+n`, layer `0`.
Evidence for constructor argument roles: `0x41af70` passes x, y and layer through `0x41b620` to `0x419530`; the latter stores x at `+0x14`, y at `+0x18`, layer at `+0x34`, width at `+0x1c` and height at `+0x20`. `0x41af70` passes its third, fourth and fifth arguments as those x, y and layer values. `0x401160` forwards its `param_6` to the base widget constructor as the layer.
Uncertainties and warnings: The bitmap ids' semantic names (shadow/highlight) follow the existing asset analysis and are not established by this function alone. This function establishes construction coordinates and layers, but not clipping, visibility, or the frame's draw destination. Equal-layer sibling traversal and the pocket-2045/ball-0-shadow tie are documented in [the sibling-order note](0x41a200-widget-sibling-order.md), pending visual comparison. It does not establish when pocketed balls are hidden or the palette remap behavior. No x86 instruction comparison or running-original capture was performed for this analysis.
Comparable inputs and initial state: None captured. A comparison needs the supported original executable, the same MSF, a known initialized table with a stationary rack, and frame capture after child construction.
Reference evidence and expected result: Ghidra pseudocode at `0x40f760`, `0x41af70`, `0x41b620`, `0x419530`, and `0x401160`. Expected observable checks are the child ids, coordinates, layer values and resulting paint order; the last item remains unresolved.
C++ symbol and test: Existing renderer code is in `src/core/game/ball_sprite.cpp` and `table_layout.h`; no implementation change or new test was made in this analysis increment.
Windows comparison result: Not run.
Browser comparison result: Not run.
Open differences or unexamined branches: Layer composition relative to rails, pockets and cue; pocketed-ball visibility; palette remap after ball state changes; behavior for empty or null ball entries; x86 verification of the recovered argument mapping.
Status: under analysis; this note records pseudocode evidence only and does not verify parity.