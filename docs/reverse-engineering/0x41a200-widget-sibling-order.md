# Widget sibling insertion and paint order at 0x41a200

Address: vtable slot `+0x10` for widget classes constructed by `0x401160`, `0x41af70` and `0x41b620`; x86 target `0x41a200`
New name: `insert_widget_by_layer` (provisional)
Category: game engine / widget tree
Original signature: `void __thiscall FUN_0041a200(void *this, Widget *anchor)` inferred from the x86 call sequence.
Callees and callers: Called indirectly by `0x41a260` through widget vtable slot `+0x10`; calls `0x419200`. The table constructor `0x40f4d0` creates table pieces before calling `0x40f760` to create ball widgets. `0x419600` recursively paints the widget tree.
Globals, assets, and strings: None.
Identified types and offsets: Widget layer at `+0x34`; sibling links at `+0x4` and `+0x8`; container child-list endpoint at `+0xc` in the observed insertion path. The exact field names remain provisional.
Observed behavior: `0x41a260` compares the new widget layer with the layer of the container's `+0xc` child. When that layer is less than the new layer, it calls the new widget's vtable slot `+0x10` with the old child as the anchor; otherwise it calls `0x419240` to prepend the new child at `container+0xc`. The x86 body at `0x41a200` follows the anchor's `+0x8` link while the encountered layer is less than the new layer, then calls `0x419200` to insert after the last encountered node. At equal layers the comparison stops at the existing equal-layer node, so the newly inserted node is placed before that existing node in the container's traversal starting at `+0xc`.
Paint traversal: `0x419600` paints the node itself, then calls the child at `+0xc`; for a child traversal it follows sibling `+0x8` when the recursion flag is set. Therefore, for equal-layer siblings, the newest inserted sibling is visited first and older siblings are painted later, appearing on top when their pixels overlap. This establishes static traversal order, not a capture comparison.
Reference evidence and expected result: Original executable `Pool 'm Up.exe`, SHA-256 recorded in `docs/HANDOFF.md`; `objdump -d -M intel` at `0x41a200` and `0x41a260`; pointer values at vtables `0x451620` (ball sprite) and `0x454390` (bitmap widget), where slot `+0x10` is `0x41a200`; Ghidra pseudocode at `0x419600`, `0x419200`, `0x419240`, and `0x41a260`. Expected: same-layer draw traversal visits siblings in reverse insertion order. For the layer-11 tie, ball 0 shadow is visited before pocket 2045, so the pocket paints over it where pixels overlap.
C++ symbol and test: Renderer layer traversal is in `src/core/game/table_layout.h`; no implementation or test change was made.
Windows comparison result: Not run.
Browser comparison result: Not run.
Open differences or unexamined branches: Confirm the actual overlapping pixels and visual stacking against the supported original; verify that the relevant root invokes `0x419600` with the expected recursion flag; recover any class-specific override of these virtual slots that applies to other widget types.
Status: under analysis; static ordering recovered from x86 and pseudocode, visual parity not verified.