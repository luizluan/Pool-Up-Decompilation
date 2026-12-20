#include <poolup/game/aim_math.h>

// ============================================================================
// Port of FUN_004026f0 (prefix) and FUN_00402420.
// Consulte aim_math.h e docs/decompilation/01-catalog-and-naming.md.
// ============================================================================

namespace poolup::game::aim {

AngleParts normalizar_angulo(float angulo_entrada) {
    // The original loads the parameter float in the x87 (80-bit) stack and makes
    // comparisons and subtractions in this format; we use double, which has the
    // Same accuracy of 53 bits of x87 in standard VC6 mode.
    double a = static_cast<double>(angulo_entrada);

    // if (315.0 < param_1) { do { param_1 -= 360.0; } while (315.0 < param_1); }
    if (315.0 < a) {
        do {
            a = a - 360.0;
        } while (315.0 < a);
    }

    // if (param_1 < -45.0) { do { param_1 += 360.0; } while (param_1 < -45.0); }
    if (a < -45.0) {
        do {
            a = a + 360.0;
        } while (a < -45.0);
    }

    // quadrant: how many 90° are removed until it falls on [-45, +45].
    int quadrante = 0;
    if (45.0 < a) {
        do {
            a = a - 90.0;
            quadrante = quadrante + 1;
        } while (45.0 < a);
    }

    AngleParts partes;
    partes.angle = static_cast<float>(a);
    partes.quadrant = quadrante;
    return partes;
}

float radianos_para_angulo_taco(float radianos) {
    // FUN_00402420 @ 0x402420:
    // FUN_004026f0(this, 45.0 - (*(float*)(p+0xc) * 180.0) / 3.1415927);
    // The multiplication by 180.0 and the division by float(π) occur in x87;
    // the result is float (FUN_004026f0 parameter).
    const double rad = static_cast<double>(radianos);
    const double graus = rad * 180.0 / 3.1415927f;
    const float angulo = static_cast<float>(45.0 - graus);
    return angulo;
}

} // namespace poolup::game::aim
