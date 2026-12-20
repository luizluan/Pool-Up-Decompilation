#ifndef POOLUP_GAME_AIM_MATH_H
#define POOLUP_GAME_AIM_MATH_H

// ============================================================================
// Starters of cue angle — port of FUN_004026f0 / FUN_00402420.
//
// The original game represents the direction of the bat in a system of its own
// "Game grades" that covers 360° with four pre-rotated bitmaps of
// 90° (vector in this+0x94 of FUN_004026f0).
// angle at [-45, +45] plus a quadrant index 0.3, which allows
// draw any matching direction (bitmap of quadrant) + (rotation
// up to ±45° inside it).
//
// References:
// FUN_004026f0 @0x4026f0 — normalization + rotated blit
// FUN_00402420 @0x402420 — Radian conversion -> cue angle
// docs/decompilation/01-catalog-and-naming.md
// ============================================================================

namespace poolup::game::aim {

// Result of angle decomposition of the original.
struct AngleParts {
    float angle = 0.0f;  // ? [-45, +45] (same FUN_004026f0 system)
    int quadrant = 0;    // {0,1,2,3} — pre-rotated bitmap index
};

// FUN_004026f0 prefix port @0x4026f0:
// if (315.0 < a)  { do a -= 360.0; } while (315.0 < a);
// if (a < -45.0)  { do a += 360.0; } while (a < -45.0);
//   quadrant = 0; if (45.0 < a) { do a -= 90.0; ++q; } while (45.0 < a);
// Double arithmetic to play the x87 (80-bit) of binary.
[[nodiscard]] AngleParts normalizar_angulo(float angulo);

// Port de FUN_00402420 @ 0x402420:
// FUN_004026f0(this, 45.0 - (rad * 180.0) / 3.1415927f);
// The literal 3.1415927f is a simple precision float(π) and is maintained
// exactly as in binary (do not exchange for M_PI).
[[nodiscard]] float radianos_para_angulo_taco(float radianos);

} // namespace poolup::game::aim

#endif // POOLUP_GAME_AIM_MATH_H
