# Phase 8: proving parity without per-feature screenshots

CTest passing is not parity (`HANDOFF.md`, item 22). But parity is also not "ask the user for pictures". Use these levels in order.

## Level 1: static equivalence (the agent does this)

- Every constant the port uses is asserted against the exe or MSF bytes in a test (positions, ids, tables, delays). This is how `poolup_table_layout`, `poolup_font` and `poolup_resources` work.
- Every state machine has a test derived from its jump table: events in, events out, same order.
- Every drawn element is a decoded MSF bitmap placed at a traced rectangle. Assert the placed pixels equal the decoded pixels (not only a frame hash).

## Level 2: deterministic traces

Where logic is numeric (physics, rules, number widgets, rack), compare against the original's own algorithm by re-deriving it from the x86 (done for the rack, the force table and the number count-up). For random sequences use the CRT LCG (`214013`, `2531011`) with a seed, and record the exact expected values as constants.

## Level 3: recorded reference scenarios (one batch, at the end)

When all phases are ported, ask the user once to run the original on a script of actions (a fixed list written by the agent: launch, click X, break the rack with the cue at a given point, and so on) and provide the frame dumps or a screen recording. The agent provides:

1. A numbered scenario list with exact inputs and the expected facts from the code (what should appear at each step).
2. A C++ comparison tool (no Python) that loads a reference frame and a port frame and reports differing pixels and rectangles.
3. A rule for tolerance: none for indexed pixels; document any difference and its cause.

Only items that stay UNVERIFIED after levels 1 and 2 enter the scenario list. Do not interrupt the user per feature.

## Closing a task

A task is complete only when its stated verification passes (`AGENTS.md`). For parity claims name the reference (exe address, MSF id, or recorded scenario) and the comparison result. If a result is only self-consistency (a frame hash of the port itself), say so.

## Final checklist

- All checklist items in `HANDOFF.md` are closed or have an address and a verification plan.
- `docs/reverse-engineering/` has a note for every ported function family (item 23).
- Native CTest and the Emscripten build pass; both targets run the same core.
- Then, and only then, start the enhancement package (phase 7.3).
