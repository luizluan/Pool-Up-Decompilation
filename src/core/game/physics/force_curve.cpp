// ============================================================================
// Contact force table — FUN_004157a0 port (builder) and
// FUN_00415a90 (evaluation), with the scale recorded by FUN_00415470.
//
// The object of the original is a float vector with N+2 inputs:
//
//   table[0] = table[1] (copy made at the end of the builder)
//   table[1..N] = f(r_i), r_i = sqrt(i * (R²/N))
// tabela[N+1] = 0
//
// and the x axis is the square of the contact distance: (distance/2)2 between
// balls and (penetration)2 in the table (FUN_0040e740 / FUN_0040e4a0).
//
// Identifiers in English, comments in Portuguese.
// ============================================================================

#include <poolup/game/physics.h>

#include <cmath>

namespace poolup::game::physics {

ForceCurve::ForceCurve() {
    const float radius = kBallRadius;
    const float radius_sq = radius * radius;
    const int samples = kForceCurveSamples;

    // this+0x1c — 7.5 / pow(2, 1/6), calculated as FUN_0040d930 via FUN_00436830
    // (pow) and rounded to float before being recorded on the object.
    const float ratio = static_cast<float>(7.5 / std::pow(2.0, 1.0 / 6.0));

    // this+0xc — samples / radius2 (FUN_00415470 records the scale in the object).
    scale_ = static_cast<float>(static_cast<double>(samples) /
                                static_cast<double>(radius_sq));
    maximum_ = radius_sq;

    table_.assign(static_cast<std::size_t>(samples) + 2, 0.0f);

    // The original divides R2 by N into float before the loop
    // (fVar1 / fVar2 = this+0x18 / (float)N).
    const float step = radius_sq / static_cast<float>(samples);

    for (int i = 1; i <= samples; ++i) {
        // fVar3 = sqrt(i *step): multiplication in float, root in x87.
        const float r = std::sqrt(static_cast<float>(i) * step);
        if (!(r < radius)) {
            // Samples with r >= 7.5 are out of spring range: 0.
            table_[static_cast<std::size_t>(i)] = 0.0f;
            continue;
        }
        // FUN_004157a0 "min <= r" path (this+0x24 = 0, then the other
        // path — divide by min — is never taken by the original game).
        // Intermediaries run extended in the original; here in double
        // (difference <= 1 ulp at final value stored as float).
        const double u = static_cast<double>(ratio) / static_cast<double>(r);
        const double p = std::pow(u, 6.0);
        const double value =
            ((p * 12.0 - 6.0) * 1000000.0 * p) / static_cast<double>(r) /
            static_cast<double>(r);
        table_[static_cast<std::size_t>(i)] = static_cast<float>(value);
    }
    table_[0] = table_[1];
    table_[static_cast<std::size_t>(samples) + 1] = 0.0f;
}

float ForceCurve::evaluate(float x) const noexcept {
    // FUN_00415a90: x above domain (R2) returns 0.
    if (x > maximum_) {
        return 0.0f;
    }
    const double t = static_cast<double>(x) * static_cast<double>(scale_);
    // Thrust _phthol towards zero.
    const int index = static_cast<int>(t);
    if (index < 0) {
        return 0.0f;
    }
    const auto i = static_cast<std::size_t>(index);
    if (i + 1 >= table_.size()) {
        return 0.0f;
    }
    const float frac = static_cast<float>(t - static_cast<double>(index));
    const float a = table_[i];
    const float b = table_[i + 1];
    return static_cast<float>(static_cast<double>(a) +
                              (static_cast<double>(b) - static_cast<double>(a)) *
                                  static_cast<double>(frac));
}

} // namespace poolup::game::physics
