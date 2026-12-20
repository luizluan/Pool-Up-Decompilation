// Tests of the primitive cue angle (port of FUN_004026f0 /
// FUN_00402420). Validate the exact properties and boundaries of
// Standardization described in docs/decompilation/01-catalog-and-naming.md.

#include <poolup/game/aim_math.h>

#include <cmath>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    if (condition) {
        std::cout << "PASS: " << message << "\n";
    } else {
        std::cout << "FAIL: " << message << "\n";
        ++failures;
    }
}

bool near(float a, float b, float eps) {
    return std::fabs(a - b) <= eps;
}

} // namespace

int main() {
    using poolup::game::aim::normalizar_angulo;
    using poolup::game::aim::radianos_para_angulo_taco;

    // --- Normalization: result always in [-45, +45], quadrant 0.3 ----
    {
        bool within_bounds = true;
        bool quadrante_ok = true;
        for (int graus = -1080; graus <= 1080; ++graus) {
            const auto p = normalizar_angulo(static_cast<float>(graus));
            if (!(p.angle >= -45.0f && p.angle <= 45.0f)) within_bounds = false;
            if (p.quadrant < 0 || p.quadrant > 3) quadrante_ok = false;
        }
        check(within_bounds, "normalised angle always at [-45, +45]");
        check(quadrante_ok, " quadrant always in 0..3");
    }

    // --- Impotence: normalizing the result returns the angle itself ---
    {
        bool idempotente = true;
        for (int graus = -720; graus <= 720; graus += 3) {
            const auto p = normalizar_angulo(static_cast<float>(graus));
            const auto q = normalizar_angulo(p.angle);
            if (!(near(q.angle, p.angle, 1e-4f) && q.quadrant == 0)) {
                idempotente = false;
            }
        }
        check(idempotente, "normalizing the result is idempotent (quadrant 0)");
    }

    // --- Exact frontiers of torque (while loops (> limit)) ----------
    check(normalizar_angulo(45.0f).angle == 45.0f &&
              normalizar_angulo(45.0f).quadrant == 0,
          "45.0 is 45.0, quadrant 0 (do not enter the 90° loop)");
    {
        // First float above 45 (45,000001f round to 45.0f).
        const float acima = std::nextafter(45.0f, 1e9f);
        const auto p = normalizar_angulo(acima);
        check(near(p.angle, -45.0f, 1e-2f) && p.quadrant == 1,
              " float following 45 turns ~-45.0 with quadrant 1");
    }
    {
        // Real asymmetria of the original: 315.0 DO NOT enter the 360° loop
        // (condition is strict) and falls on 90° three times.
        const auto p = normalizar_angulo(315.0f);
        check(near(p.angle, 45.0f, 1e-6f) && p.quadrant == 3,
              "315.0 -> 45.0 with quadrant 3");
    }
    {
        // But the next float at 315 enters the 360° loop: turn ~-45, q0.
        const float acima = std::nextafter(315.0f, 1e9f);
        const auto p = normalizar_angulo(acima);
        check(near(p.angle, -45.0f, 1e-2f) && p.quadrant == 0,
              " float following 315 turns ~-45.0 with quadrant 0");
    }
    {
        const auto p = normalizar_angulo(-45.0f);
        check(near(p.angle, -45.0f, 1e-6f) && p.quadrant == 0,
              "-45.0 is at -45.0, quadrant 0.");
    }
    {
        const auto p = normalizar_angulo(135.0f);
        check(near(p.angle, 45.0f, 1e-6f) && p.quadrant == 1,
              "135.0 turns 45.0 with quadrant 1");
    }
    {
        const auto p = normalizar_angulo(225.0f);
        check(near(p.angle, 45.0f, 1e-6f) && p.quadrant == 2,
              "225.0 turns 45.0 with quadrant 2");
    }
    {
        const auto p = normalizar_angulo(314.0f);
        check(near(p.angle, 44.0f, 1e-6f) && p.quadrant == 3,
              "314.0 turns 44.0 with quadrant 3");
    }

    // --- Radian conversion (FUN_00402420) ----------------------------
    {
        // Heading right (rad = 0): 45 - 0 = 45 -> quadrant 0.
        const auto p = normalizar_angulo(radianos_para_angulo_taco(0.0f));
        check(near(p.angle, 45.0f, 1e-4f) && p.quadrant == 0,
              " radians 0 -> cue angle 45 (quadrant 0)");
    }
    {
        // Heading up (rad = π/2): 45 - 90 = -45 -> quadrant 0.
        const float meio_pi = 3.1415927f * 0.5f;
        const float ang = radianos_para_angulo_taco(meio_pi);
        check(near(ang, -45.0f, 1e-3f),
              "Radians π/2 -> cue angle -45");
    }
    {
        // Heading down (rad = -π/2): 45 + 90 = 135 -> quadrant 1.
        const float meio_pi_neg = -3.1415927f * 0.5f;
        const auto p = normalizar_angulo(
            radianos_para_angulo_taco(meio_pi_neg));
        check(near(p.angle, 45.0f, 1e-3f) && p.quadrant == 1,
              "Radians -π/2 -> Quadrant 1 (cue pointing down)");
    }
    {
        // Complete turn: rad and rad + 2π produce the same decomposition.
        const float duas_pi = 3.1415927f * 2.0f;
        const auto a = normalizar_angulo(radianos_para_angulo_taco(1.25f));
        const auto b = normalizar_angulo(
            radianos_para_angulo_taco(1.25f + duas_pi));
        check(near(a.angle, b.angle, 1e-3f) && a.quadrant == b.quadrant,
              "2π difference preserves decomposition");
    }

    if (failures == 0) {
        std::cout << "\nAll aim math tests passed.\n";
        return 0;
    }
    std::cout << "\n" << failures << " test(s) failed.\n";
    return 1;
}
