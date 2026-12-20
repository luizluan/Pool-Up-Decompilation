// Physical port tests (FUN_0040d930/0x40db10/0x40df90/0x40e160/
// 0x40e4a0/0x40e740/0x40ea40/0x40f150/0x4157a0/0x415a90). Validam as
// observable properties of the original torque: force table shape,
// deterministic rack, contact spring symmetry, rest and sleep,
// Trails, spares and special balls.
//
// Loyalty note: the contact spring of the original is a very fine
// steep (increases with penetration up to the order of 1e6+), then scenarios
// test uses small overlaps — that's what happens in a real game with
// the 0.0005 s substep.

#include <poolup/game/physics.h>

#include <algorithm>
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

using poolup::game::Vec2;
using poolup::game::physics::Ball;
using poolup::game::physics::BallState;
using poolup::game::physics::EventType;
using poolup::game::physics::ForceCurve;
using poolup::game::physics::Simulator;

// Park the 16 balls on the central table line, 25 apart from each other
// (no contacts, no rails, no spares) and at rest.
void park_on_centerline(Simulator& sim) {
    for (int n = 0; n < 16; ++n) {
        Ball* ball = sim.ball_by_number(n);
        ball->position = Vec2{150.0f + 25.0f * static_cast<float>(n), 170.5f};
        ball->previous = ball->position;
        ball->velocity = Vec2{};
        ball->force = Vec2{};
    }
}

// Parks all but balls 1 and 2 in a column to the right of the table,
// away from the area where the contact tests take place (x ~ 205).
void park_far_right(Simulator& sim) {
    Ball* cue = sim.ball_by_number(0);
    cue->position = Vec2{480.0f, 75.0f};
    cue->previous = cue->position;
    cue->velocity = Vec2{};
    cue->force = Vec2{};
    for (int n = 3; n < 16; ++n) {
        Ball* ball = sim.ball_by_number(n);
        ball->position =
            Vec2{480.0f, 95.0f + 12.0f * static_cast<float>(n - 3)};
        ball->previous = ball->position;
        ball->velocity = Vec2{};
        ball->force = Vec2{};
    }
}

// Advance simulation in steps of 16 ms until stopping (or exhausting the limit).
bool run_until_rest(Simulator& sim, double& time, int max_ticks = 4000) {
    for (int i = 0; i < max_ticks; ++i) {
        time += 0.016;
        if (!sim.step(time)) {
            return true;
        }
    }
    return false;
}

} // namespace

int main() {
    // --- Strength table: dimensions and borders (FUN_004157a0) ----------
    {
        const ForceCurve curve;
        const auto& table = curve.table();
        check(table.size() == 20002,
              " table has N+2 = 20002 entries (0..N+1)");
        check(table[0] == table[1], " table[0] = table[1] (copy of end)");
        check(table.back() == 0.0f, "tabela[N+1] = 0");
        check(table[20000] == 0.0f,
              " table[N] = 0 (r = 7.50000003 >= rounding radius)");
        bool positivas = true;
        bool zero_fora = true;
        for (int i = 1; i <= 20000; ++i) {
            const float r = std::sqrt(static_cast<float>(i) *
                                      (56.25f / 20000.0f));
            if (r < 7.5f && !(table[static_cast<std::size_t>(i)] > 0.0f)) {
                positivas = false;
            }
            if (r >= 7.5f && table[static_cast<std::size_t>(i)] != 0.0f) {
                zero_fora = false;
            }
        }
        check(positivas, " all samples with r < 7.5 are positive");
        check(zero_fora, " all sample with r >= 7.5 is zero");
        check(near(curve.scale(), 20000.0f / 56.25f, 1e-3f),
              " scale = N / R2 = 355.5556");
        check(curve.maximum() == 56.25f, " domain = R2 = 56.25");
    }

    // --- Rating: ~zero in contact, grows with penetration ----------
    {
        const ForceCurve curve;
        // At the exact limit x = R2 the original float scale produces
        // t = 19999.9999 -> interpolates with the neighbourhood: value ~0, not 0
        // exact (even binary behavior; callers only evaluate
        // with x strictly within the domain).
        check(curve.evaluate(56.25f) < 0.01f,
              " contact curve (dist2 = R2) is ~zero");
        check(curve.evaluate(56.26f) == 0.0f,
              " curve above domain is zero");
        check(curve.evaluate(0.0f) == curve.table()[1],
              " curve 0 returns table[0] (i = 0, fraction 0)");
        // Ball-ball uses (dist/2)2: in contact dist = 2R -> x = R2 -> ~0.
        const float contato = (2.0f * 7.5f) * (2.0f * 7.5f) * 0.25f;
        check(curve.evaluate(contato) < 0.01f,
              " spring ball is ~zero with 2R distance");
        // The greater the penetration (x smaller), the greater the force.
        bool crescente = true;
        float anterior = curve.evaluate(0.0f);
        for (float x = 0.5f; x <= 56.0f; x += 0.5f) {
            const float atual = curve.evaluate(x);
            if (atual > anterior) {
                crescente = false;
            }
            anterior = atual;
        }
        check(crescente, " curve is monotonically decreasing in x");
        // Linear interpolation: the value between two samples is in the range
        // Closed between them.
        const auto& t = curve.table();
        bool interpolado = true;
        for (int i = 100; i < 19900; i += 997) {
            const float x =
                (static_cast<float>(i) + 0.5f) * (56.25f / 20000.0f);
            const float v = curve.evaluate(x);
            const float lo = std::min(t[static_cast<std::size_t>(i)],
                                      t[static_cast<std::size_t>(i) + 1]);
            const float hi = std::max(t[static_cast<std::size_t>(i)],
                                      t[static_cast<std::size_t>(i) + 1]);
            if (v < lo || v > hi) {
                interpolado = false;
            }
        }
        check(interpolado,
              "linear interpolation is between the neighboring samples");
    }

    // --- Full Rack: positions, groups and determinism (FUN_0040db10) ----
    {
        Simulator sim(0);
        sim.set_random_seed(1);
        Simulator rebuilt(0);
        rebuilt.set_random_seed(1);
        check(sim.ball_count() == 16, "Full rack has 16 balls");
        bool numeros_ok = true;
        for (int n = 0; n < 16; ++n) {
            const Ball* ball = sim.ball_by_number(n);
            if (ball == nullptr || ball->number != n) {
                numeros_ok = false;
            }
        }
        check(numeros_ok, " balls 0 through 15 present, one per number");
        const Ball* cue = sim.ball_by_number(0);
        check(near(cue->position.x, 445.0f, 0.051f) &&
                  near(cue->position.y, 170.0f, 0.051f),
              " cue ball in (445, 170) with jitter ±0.05");
        check(cue->group == 1, "Cue ball has group 1");
        // Triangle Apex: table's first ball (number 7).
        const Ball* apex = sim.ball_by_number(7);
        check(near(apex->position.x, 171.0f, 0.051f) &&
                  near(apex->position.y, 139.5f, 0.051f),
              "apex of triangle (ball 7) in (171, 139.5)");
        // Last triangle ball (number 1): row 4, column 0.
        const Ball* last = sim.ball_by_number(1);
        const float step = 14.167306f;
        check(near(last->position.x, 4.0f * step + 171.0f, 0.051f) &&
                  near(last->position.y, 4.0f * 7.625f + 139.5f, 0.051f),
              " ball 1 at the bottom of the triangle (line 4, column 0)");
        bool grupos_ok = true;
        for (int n = 1; n <= 7; ++n) {
            if (sim.ball_by_number(n)->group != 2) grupos_ok = false;
        }
        if (sim.ball_by_number(8)->group != 4) grupos_ok = false;
        for (int n = 9; n <= 15; ++n) {
            if (sim.ball_by_number(n)->group != 3) grupos_ok = false;
        }
        check(grupos_ok, "grupos: 1-7 => 2, 8 => 4, 9-15 => 3");
        bool prev_ok = true;
        for (int n = 0; n < 16; ++n) {
            const Ball* b = sim.ball_by_number(n);
            if (b->previous.x != b->position.x ||
                b->previous.y != b->position.y) {
                prev_ok = false;
            }
            if (b->state != static_cast<int>(BallState::Rolling)) {
                prev_ok = false;
            }
        }
        check(prev_ok, " previous = position and status 2 on rack");
        // Determinism: same seed -> same positions.
        bool identico = true;
        for (int n = 0; n < 16; ++n) {
            const Ball* a = sim.ball_by_number(n);
            const Ball* b = rebuilt.ball_by_number(n);
            if (a->position.x != b->position.x ||
                a->position.y != b->position.y) {
                identico = false;
            }
        }
        check(identico, " same seed reproduces the rack exactly");
        // The initial seed (without set_random_seed) is also deterministic.
        Simulator a(0);
        Simulator b(0);
        check(a.ball_by_number(7)->position.x ==
                  b.ball_by_number(7)->position.x,
              "standard seed is fixed (rack reproducible)");
    }

    // --- Reduced Rack (mode 2) --------------------------------------------
    {
        Simulator sim(2);
        check(sim.ball_count() == 10, "10 ball rack in mode 2");
        check(sim.ball_by_number(0)->group == 1, " cue ball with group 1");
        // y = row*15.25 + 154.75 + |column - 2| * 7.625; linha 0, coluna 0.
        const Ball* first = sim.ball_by_number(1);
        check(near(first->position.x, 171.0f, 0.051f) &&
                  near(first->position.y, 154.75f + 2.0f * 7.625f, 0.051f),
              " diamond's first ball in (171, 170)");
        bool grupos_ok = true;
        for (int n = 1; n < 10; ++n) {
            if (sim.ball_by_number(n)->group != 5) grupos_ok = false;
        }
        check(grupos_ok, "Mode 2 balls use group 5");
    }

    // --- Exact integration (FUN_00415710 / FUN_00415750) ---------------------
    {
        Ball ball;
        ball.velocity = Vec2{10.0f, -4.0f};
        ball.force = Vec2{100.0f, 200.0f};
        ball.position = Vec2{300.0f, 150.0f};
        ball.integrate_position(0.5f);
        check(near(ball.position.x, 305.0f, 1e-5f) &&
                  near(ball.position.y, 148.0f, 1e-5f),
              " position += speed *dt");
        check(ball.previous.x == 300.0f && ball.previous.y == 150.0f,
              " anticipated holds the previous position");
        check(ball.force.x == 0.0f && ball.force.y == 0.0f,
              " integration of position zeros force");
        ball.force = Vec2{8.0f, -8.0f};
        ball.integrate_velocity(0.5f);
        check(near(ball.velocity.x, 14.0f, 1e-5f) &&
                  near(ball.velocity.y, -8.0f, 1e-5f),
              " speed += force *dt * (1/mass)");
    }

    // --- Sleep and re-arm of tick (FUN_0040df90) ------------------------
    {
        Simulator sim(0);
        double time = 100.0;
        check(sim.step(time), " first tick only sets the clock (return true)");
        check(sim.previous_time() == 100.0, "setting the clock records previous_time = t");
        check(!sim.step(time + 0.016),
              " Everything at rest: tick does not move anything");
        check(sim.previous_time() < 0.0,
              " without movement the simulator sleeps (previous_time = -1)");
        check(sim.step(time + 0.032),
              " tick after sleep re-arm the clock (return true)");
        check(sim.previous_time() == time + 0.032,
              "previous_time = t no re-arme");
        // Normalization of states when sleeping: potted ball turns to stop.
        Simulator sim2(0);
        Ball* eight = sim2.ball_by_number(8);
        eight->state = static_cast<int>(BallState::Pocketed);
        double t2 = 0.0;
        (void)sim2.step(t2);
        (void)sim2.step(t2 + 0.016);
        check(eight->state == static_cast<int>(BallState::Stopped),
              " when sleeping, status 1 is normalized to 0");
    }

    // --- Contact spring: symmetry and separation (FUN_0040e740) -------
    {
        Simulator sim(0);
        sim.set_random_seed(7);
        park_far_right(sim);
        // Two balls with small overlap (dist 14.9 < 15) in the center.
        Ball* a = sim.ball_by_number(1);
        Ball* b = sim.ball_by_number(2);
        a->position = Vec2{205.0f, 170.5f};
        b->position = Vec2{190.1f, 170.5f};
        a->previous = a->position;
        b->previous = b->position;

        // Event 0x35 of the pair (1,2): argument = number*0x100 + number.
        int pair_events = 0;
        sim.set_event_handler([&](EventType type, int argument) {
            if (type == EventType::BallCollision && argument == 0x102) {
                ++pair_events;
            }
        });
        double time = 0.0;
        check(run_until_rest(sim, time), "superimposed pair goes into rest");
        check(pair_events == 1,
              "0x35 event fires once per contact (latch)");
        check(a->position.x > 205.0f && b->position.x < 190.1f,
              " balls pushed to opposite sides");
        check(a->position.x - b->position.x >= 15.0f,
              "Balls separate beyond 2R");
        check(a->velocity.x == 0.0f && b->velocity.x == 0.0f,
              "final rest: zeroed speeds");

        // Symmetry of the moment: equal opposite speeds during shock.
        Simulator sim2(0);
        sim2.set_random_seed(7);
        park_far_right(sim2);
        Ball* a2 = sim2.ball_by_number(1);
        Ball* b2 = sim2.ball_by_number(2);
        a2->position = Vec2{205.0f, 170.5f};
        b2->position = Vec2{190.1f, 170.5f};
        a2->previous = a2->position;
        b2->previous = b2->position;
        bool simetrico = true;
        for (int i = 0; i < 60; ++i) {
            (void)sim2.substep(0.001);
            const float soma = a2->velocity.x + b2->velocity.x;
            const float total =
                std::fabs(a2->velocity.x) + std::fabs(b2->velocity.x);
            if (std::fabs(soma) > 1e-3f * (total + 1e-6f)) {
                simetrico = false;
            }
        }
        check(simetrico, " spring preserves center of mass (sum ~ 0)");
    }

    // --- Track: bat ball (FUN_0040ea40 + FUN_0040e4a0) -----------------
    {
        Simulator sim(0);
        sim.set_random_seed(3);
        park_on_centerline(sim);
        Ball* ball = sim.ball_by_number(5);
        ball->position = Vec2{95.0f, 170.5f};
        ball->previous = ball->position;
        ball->velocity = Vec2{-100.0f, 0.0f};
        int cushions = 0;
        sim.set_event_handler([&](EventType type, int) {
            if (type == EventType::CushionHit) {
                ++cushions;
            }
        });
        double time = 0.0;
        check(run_until_rest(sim, time), " ball against the track for");
        check(cushions == 1, "0x36 event shoots once at the touch of the track");
        check(ball->position.x > 92.0f,
              " ball hit into the table (x > 92)");
        check(ball->position.x >= 83.0f, " ball is not beyond the track (83)");
        check(ball->velocity.x == 0.0f, "Final rest on the track");
    }

    // --- Game: trigger, 0x37 event and final status (FUN_0040ea40) --------
    {
        Simulator sim(0);
        sim.set_random_seed(11);
        park_on_centerline(sim);
        Ball* ball = sim.ball_by_number(9);
        // Inside the trigger of the upper left corner (x < 74, y+x < 152),
        // far from the center of the pocket (71, 42): is standing where it is.
        ball->position = Vec2{70.0f, 41.0f};
        ball->previous = ball->position;
        int pockets = 0;
        int pocket_arg = -1;
        sim.set_event_handler([&](EventType type, int argument) {
            if (type == EventType::Pocket) {
                ++pockets;
                pocket_arg = argument;
            }
        });
        (void)sim.substep(0.001);
        check(ball->state == static_cast<int>(BallState::Pocketed),
              "Ball on the trigger of the pocket enters state 1");
        check(ball->pocket == 1, " pocket identified as 1 (no mirror)");
        check(pockets == 1 && pocket_arg == 9,
              "0x37 event fires once with the ball number");
        double time = 1.0;
        check(run_until_rest(sim, time), " potted ball sits");
        check(ball->state == static_cast<int>(BallState::Stopped),
              "Potted ball ends in state 0");
        check(near(ball->position.x, 70.0f, 0.01f) &&
                  near(ball->position.y, 41.0f, 0.01f),
              " ball away from the center of the pocket is where it stopped");

        // Trigger ball (dist >= 18 from the center): goes to (0,0).
        Simulator sim2(0);
        sim2.set_random_seed(11);
        park_on_centerline(sim2);
        Ball* shallow = sim2.ball_by_number(12);
        shallow->position = Vec2{73.5f, 60.0f};  // x < 74, dist a (71.42) ~ 18.2
        shallow->previous = shallow->position;
        (void)sim2.substep(0.001);
        (void)sim2.substep(0.001);
        check(shallow->state == static_cast<int>(BallState::Stopped) &&
                  shallow->position.x == 0.0f && shallow->position.y == 0.0f,
              " shallow entry into the pocket teleports the ball to (0,0)");
    }

    // --- Processor class gate (0x425730) -------------------------------
    // GetSystemInfo reports dwProcessorType 586 to a 32-bit process on
    // current Windows, so 0x425730 returns 0x100000 and every
    // `>= 0x100000` test takes its second branch.
    {
        Simulator sim(0);
        // 0x40da2d: config+0x14 = 0x3a03126f.
        check(sim.config().timestep == 0.0005f,
              " fixed substep is 0.0005 s (0x40da2d)");
        park_on_centerline(sim);
        sim.ball_by_number(0)->velocity = Vec2{50.0f, 0.0f};
        double time = 0.0;
        (void)sim.step(time);
        time += 0.016;
        (void)sim.step(time);
        const int before = sim.last_substep_count();
        time += 0.016;
        (void)sim.step(time);
        const int ran = sim.last_substep_count() - before;
        // 0.016 / 0.0005 = 32 substeps, counting a final remainder substep
        // when double rounding leaves one.
        check(ran == 32 || ran == 33,
              " a 16 ms tick runs 32 substeps of 0.0005 s (ran " +
                  std::to_string(ran) + ")");
        check(sim.ball_by_number(0)->visual_rotation,
              " ball+0xa8 is set: 0x40d5f5 tests 0x425730 >= 0x100000");
    }

    // --- pot_ball attraction (0x40f225) ---------------------------------
    {
        Simulator sim(0);
        park_on_centerline(sim);
        Ball* target = sim.ball_by_number(4);
        Ball* other = sim.ball_by_number(6);
        target->position = Vec2{300.0f, 170.5f};
        other->position = Vec2{308.0f, 170.5f};
        sim.pot_ball(4, true);
        const float d = 8.0f;
        const float factor =
            56.25f * 660000.0f * 8.0f / (std::sqrt(d * d) * (d * d));
        check(near(other->force.x, factor * d, 1.0f),
              " pot_ball pull = R² * 660000 * 8 / (|d| * d²) * d (0x40f225)");
    }

    // --- pot_ball without respot hides the ball (FUN_004100a0) -----------
    {
        Simulator sim(0);
        park_on_centerline(sim);
        Ball* target = sim.ball_by_number(4);
        target->position = Vec2{300.0f, 170.5f};
        int resolved_argument = 0;
        sim.set_event_handler([&](EventType type, int argument) {
            if (type == EventType::PocketResolved) resolved_argument = argument;
        });
        sim.pot_ball(4, false);
        check(target->state == static_cast<int>(BallState::Stopped),
              " respot = false stops the ball in place (0x40f150)");
        check(target->exploded,
              " respot = false marks the ball exploded so the renderer hides"
              " its widget, shadow and highlight (FUN_004100a0, param_2 == 0)");
        check(resolved_argument == -4,
              " PocketResolved carries -number when the ball is not respotted");

        Ball* respotted = sim.ball_by_number(6);
        respotted->position = Vec2{300.0f, 170.5f};
        sim.pot_ball(6, true);
        check(!respotted->exploded,
              " respot = true keeps the ball visible (no explode flag)");
    }

    // --- Random impulse ball (state 5, FUN_0040e160) ----------------
    {
        Simulator sim(0);
        sim.set_random_seed(42);
        park_on_centerline(sim);
        Ball* cue = sim.ball_by_number(0);
        Ball* special = sim.ball_by_number(5);
        cue->position = Vec2{300.0f, 170.5f};
        cue->previous = cue->position;
        cue->velocity = Vec2{100.0f, 0.0f};
        special->position = Vec2{314.5f, 170.5f};
        special->previous = special->position;
        special->state = static_cast<int>(BallState::Impulse);
        int impulses = 0;
        sim.set_event_handler([&](EventType type, int) {
            if (type == EventType::RandomImpulse) {
                ++impulses;
            }
        });
        (void)sim.substep(0.001);
        check(special->state == static_cast<int>(BallState::Rolling),
              " impulse ball back to state 2");
        // Perpendicular thrust 0x40e2ec: force = (±vy, ∓vx) * (1000 + 1000).
        // The doubled scale is the branch taken when 0x425730 returns
        // 0x100000, which a 32-bit process receives on current Windows.
        // With |v| = 100 and dt = 0.001 the y speed is 100 * 2000 * 0.001.
        check(near(std::fabs(special->velocity.y), 200.0f, 0.01f),
              " impulse perpendicular to cue-ball velocity (|v| * 2000 * dt)");
        check(special->velocity.x < 20.0f,
              "x component only receives contact spring (weak)");
        check(impulses == 1, "0x47 event fires once");
    }

    // --- Magnetic ball (state 4, FUN_0040e740) --------------------------
    {
        Simulator sim(0);
        sim.set_random_seed(5);
        park_on_centerline(sim);
        Ball* magnet = sim.ball_by_number(3);
        Ball* other = sim.ball_by_number(6);
        magnet->position = Vec2{300.0f, 170.5f};
        magnet->previous = magnet->position;
        magnet->state = static_cast<int>(BallState::Magnetic);
        other->position = Vec2{308.0f, 170.5f};
        other->previous = other->position;
        int magnetic = 0;
        sim.set_event_handler([&](EventType type, int argument) {
            if (type == EventType::Magnetic && argument == 6) {
                ++magnetic;
            }
        });
        (void)sim.substep(0.001);
        // 0x40e91b: factor = R² * 660000 * 8 / (|d| * d²), the branch taken
        // when 0x425730 returns 0x100000. Velocity = factor * d * dt.
        const float d = 8.0f;
        const float factor =
            56.25f * 660000.0f * 8.0f / (std::sqrt(d * d) * (d * d));
        check(near(other->velocity.x, factor * d * 0.001f, 0.5f),
              " magnetic attraction = R² * 660000 * 8 / (|d| * d²) * direction * dt");
        check(other->velocity.y == 0.0f, " magnetic force along the line");
        check(magnet->velocity.x == 0.0f && magnet->velocity.y == 0.0f,
              "the magnetic ball does not move (excluded from integration)");
        check(magnetic == 1,
              "0x49 event shoots with the number of the ball attracted");
    }

    // --- Special ball A (state 3): Fit with response (FUN_0040e740) ---
    {
        Simulator sim(0);
        sim.set_random_seed(9);
        park_on_centerline(sim);
        Ball* cue = sim.ball_by_number(0);
        Ball* special = sim.ball_by_number(4);
        cue->position = Vec2{300.0f, 170.5f};
        cue->previous = cue->position;
        special->position = Vec2{314.5f, 170.5f};
        special->previous = special->position;
        special->state = static_cast<int>(BallState::SpecialPot);
        int resolved = 0;
        sim.set_event_handler([&](EventType type, int argument) {
            if (type == EventType::PocketResolved && argument == 4) {
                ++resolved;
            }
        });
        (void)sim.substep(0.001);
        check(special->state == static_cast<int>(BallState::Rolling),
              "Special ball A is fitted with response (state 2)");
        check(resolved == 1, "0x48 event shoots with +number in respot");
    }

    // --- Ball in hand placement (FUN_0040f030) ------------------------
    {
        Simulator sim(0);
        park_far_right(sim);
        Ball* cue = sim.ball_at(0);
        Ball* other = sim.ball_by_number(1);
        cue->position = Vec2{300.0f, 150.0f};
        other->position = Vec2{315.0f, 150.0f};
        check(!sim.can_place(0), "distance 15 (squared 225) is refused");
        other->position = Vec2{315.01f, 150.0f};
        check(sim.can_place(0), "distance just above 15 is accepted");
        other->position = Vec2{310.0f, 150.0f};
        other->state = static_cast<int>(BallState::Pocketed);
        check(sim.can_place(0), "a pocketed ball (state 1) is ignored");
        other->state = static_cast<int>(BallState::Stopped);
        check(sim.can_place(0), "a ball in state 0 is ignored");
        other->state = static_cast<int>(BallState::Rolling);
        cue->state = static_cast<int>(BallState::Pocketed);
        check(sim.can_place(0), "an inactive cue ball passes");
    }

    if (failures == 0) {
        std::cout << "\nAll physics tests passed.\n";
        return 0;
    }
    std::cout << "\n" << failures << "  physics test(s) failed.\n";
    return 1;
}
