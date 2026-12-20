# Catalogue and nomenclature of the port

How we turn pseudocode Ghira into C++20 understandable, without inventing
comportamento.

## 1. Rules

1. **All ported function declares its original address** in the comment of
    header (`Original function: FUN_004026f0 @ 0x4026f0`).
2. **Descriptive name in C++**, derived from what the function does (
   Assets, APIs and maths are proof).
   `FUN_004026f0` → `aim::blit_rotacionado_por_quadrants`.
3. **literal torque counters are maintained as appear**
   (e.g. `3.1415927f`, `0.0055555557`, `315.0`).
   `float`, we used `f` suffix; x87 80-bit is approximate by `double`
   (same accuracy of 53 bits of x87 in standard mode).
4. **No OS dependency on core**: if the original function calls GDI,
   the port separates drawing calculation (core) from rendering (host).
5. Each ported function enters the table in §3 of this document.
6. C++ tests validate semantics (properties and borders), not the
   Machine code.

## 2. Naming heuristics

| Pista |  Conclusion |
|---|---|
| References an MSF asset ID | Name based on the screen or object (e.g. `newcue1` → cue) |
| Math only, no API | motor/regras |
| Cria DIB/BitBlt | render |
| `GetKeyState`/mouse |  entry |
| `GetPrivateProfileString` |  configuration |

## 3. Ported / Analyzed Functions

| Address | Port name |  Module | Estado |
|---|---|---|---|
| `FUN_004026f0` | `aim::normalizar_angulo` (+ quadrant) | `src/core/game/aim_math` | ✅ portado (T018) |
| `FUN_00402420` | `aim::radianos_para_angulo_cue` | `src/core/game/aim_math` | ✅ portado (T018) |
| `FUN_00402050` |  drawing of the bat on the table | — | 🔜 T019/T022 |
| `FUN_004099d0` | enpocketda/falta ball messages | — | 🔜 T020 |
| `FUN_00413460` | menu construction (5001–5004) buttons | — | 🔜 T022 |
| `FUN_00401650` |  direction update (fpatan) | — | 🔜 T019 |

### Ball texture recovery

The supported PE contains a virtual table at `0x451620`. Its entry at `0x451644` points to the ball drawing method at `0x401400`. The bulk function export omits that method. To recover it in Ghidra, open the reference PE from FR-005, navigate to `0x401400`, disassemble and define the function if necessary, then open the decompiler. The method ends with `ret 8` at `0x40164a`.

| Original address | Evidence relevant to the recompilation |
| --- | --- |
| `0x401a10` | Loads the ball texture selected by the ID table at `0x45157c`. Group 5 selects ID 3160. The texture allocation is 0x8100 bytes. |
| `0x401b10` | Loads shared transformation, per-pixel, row-bound and mask data using MSF IDs 3200 through 3260 in steps of ten. IDs distinguish same-name entries. |
| `0x401910` | Selects the row tables and bitmap flags for the drawing mode. The ball constructor at `0x401160` selects mode 8. |
| `0x401400` | Updates a 15 × 15 indexed bitmap when dirty. The loop beginning at `0x401593` uses row limits, two transformation lookups and the orientation fields to sample the texture. A separate branch remaps colors through the palette. The method then calls `0x41b260` to draw the bitmap. |

For a local comparison, the normal drawing loop from the new Ghidra export was compiled as 32-bit C++ with Clang at `-O2`. A test adapter supplied its object fields, table pointers, destination and stride. Unicorn 2.1.4 ran the compiled loop and the original x86 block from `0x401593` up to, but excluding, `0x40161b` on the same inputs.

- Use MSF texture IDs 3000 through 3160 in ascending steps of ten, transformation table 3200, per-pixel table 3210 and mode-8 row bounds 3220 and 3230.
- For each texture, set the fields at offsets `0x88`, `0x8c` and `0x90` to `(128, -1, 64)`, then `(0, 0, 0)`, `(73, 113, 219)` and `(255, 255, 255)`.
- Start each destination with 15 rows of 16 bytes filled with `0x55`. Compare the entire 240-byte buffer, including untouched pixels and stride padding. All 68 buffers matched byte for byte. Concatenated in the order above, their SHA-256 was `f8fde6fc56e02274349df980bd6a0c93fbd2f23bee29c817cbd9222b651d5086`.

This comparison covers texture sampling in the normal branch. Palette remapping, orientation updates, mask composition and final frames need separate comparisons. The runtime prototype still draws circles. Game integration and end-to-end comparisons on both platforms remain open.

## 4. Exact semantics that port needs to preserve

### `FUN_004026f0` — angle normalisation (function prefix)

```c
// Original pseudocode (Ghidra):
if (315.0 < param_1) { do { param_1 -= 360.0; } while (315.0 < param_1); }
if (param_1 < -45.0) { do { param_1 += 360.0; } while (param_1 < -45.0); }
quadrant = 0;
if (45.0 < param_1) {
    do { param_1 -= 90.0; ++quadrant; } while (45.0 < param_1);
}
// resultado: param_1 ∈ [-45, +45], quadrant ∈ {0,1,2,3}
```

Exact borders: `45.0` is in `45.0` (does not enter the loop, quadrant 0);
`45.000001` turns `-44.999999` (quadrant 1). `315.0` gets `315.0`;
`315.000001` vira `-44.999999`.

### `FUN_00402420` — conversion of radians to bat angle

```c
// Original pseudocode (Ghidra):
FUN_004026f0(this, 45.0 - (*(float*)(p+0xc) * 180.0) / 3.1415927);
// The port retains 3.1415927, the original single-precision value of pi.
```

### `FUN_004026f0` — corpo (resumo)

- Choose the pre-rotated bitmap: `this + quadrant*4 + 0x94`.
- Convert to game radians: `ang * 4.0 * 0.0055555557`
  (= `ang/45` rad — block 45° covers half quadrant).
- Remap pixels with `fptan(a/2)`, `fsin(a)`, `fcos(a)` and `__ftol`
  (truncation to zero), allocating buffer proportional to the booming box.
