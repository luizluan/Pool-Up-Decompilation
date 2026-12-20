// ============================================================================
// Simulation physics — port of the original binary routines.
//
// FUN_0040d930 @0x40d930 — simulator builder
// FUN_0040db10 @0x40db10 — rack mount
// FUN_0040df90 @ 0x40df90 — tick (FUN_0040e160 in substeps)
// FUN_0040e160 @0x40e160 — subpass (pairs + integration)
// FUN_0040e4a0 @0x40e4a0 — friction + rail response
// FUN_0040e740 @0x40e740 — ball collision
// FUN_0040ea40 @0x40ea40 — rails and fliers
// FUN_0040f150 @0x40f150 — ball pocketing response
// FUN_00415710 @0x415710 — speed integration
// FUN_00415750 @0x415750 — position integration
//
// Functions of the ball object NOT entering the port:
//
// FUN_00415650 @0x415650 (vtable+4) — applies gravity (config+4/config+8
//    × mass) and drag proportional to speed via pow (FUN_00436830).
//    No direct or indirect call in binary — code
//     dead from the original engine. Config+4 = 0 (DAT_0046aa20, init in 0x415510)
//    and config+8 = -9.8 (DAT_0046aa24, initialized at 0x41551a).
//
// FUN_0040d6c0 (vtable+8) — visual rotation (0x4054a0/0x406840) gated by
//    ball+0xa8, which is set on current Windows (see physics.h), followed
//    by FUN_00415710 (speed integration): Ball::advance_velocity.
//
// FUN_0040d7c0 (vtable+0x10) — teleports the ball (prev = pos; pos = arg)
//    and resets the visual rotation state: Ball::teleport.
//
// Every FUN_00425730 test here takes the `>= 0x100000` branch, as on
// current Windows. See the processor class note in physics.h.
//
// The force table (FUN_004157a0 / FUN_00415a90) is in
// src/core/game/physics/force_curve.cpp.
//
// Identifiers in English, comments in Portuguese.
// ============================================================================

#include <poolup/game/physics.h>

#include <cmath>

namespace poolup::game::physics {
namespace {

// Order to create the balls in the rack (table in 0x45269c).
constexpr int kRackOrder[kMaxBalls] = {7, 15, 4, 12, 14, 11, 10, 2,
                                        6, 3, 8, 13, 9, 5, 1, 0};

// Horizontal displacement of rack lines (FUN_0040db10):
// (float)(sqrt(166.859375) + 0.9999 + 0.25), with the double at 0x452778.
float rack_step_x() {
    static const float value = static_cast<float>(
        std::sqrt(166.859375) + 0.9999 + 0.25);
    return value;
}

// Random impulse scale at 0x40e30a: 0x452690 (1000.0f) doubled with
// `fadd st(0),st`. The undoubled scale at 0x40e2b9 applies only below the
// 0x100000 processor class.
constexpr float kRandomImpulseScale = 1000.0f + 1000.0f;

// Magnetic factor: R² * 660000 (0x452694/0x452698) * 8 (0x452794), at
// 0x40e91b (FUN_0040e740) and 0x40f23e (FUN_0040f150). The ×4 factor
// (0x452780) applies only below the 0x100000 processor class.
constexpr float kMagneticConstant = 660000.0f * 8.0f;

} // namespace

// --- Bola -----------------------------------------------------------------

void Ball::integrate_velocity(float dt) noexcept {
    // FUN_00415710: fVar1 = dt * this+0x10 (1/mass);
    //              vel.x = force.x * fVar1 + vel.x;
    //              vel.y = fVar1 * force.y + vel.y;
    const float factor = dt * inverse_mass;
    velocity.x = static_cast<float>(static_cast<double>(force.x) * factor +
                                    velocity.x);
    velocity.y = static_cast<float>(factor * static_cast<double>(force.y) +
                                    velocity.y);
}

void Ball::advance_velocity(float dt) noexcept {
    // FUN_0040d6c0: the rotation runs when +0xa8 is set and the force is
    // not (0, 0).
    if (!visual_rotation || (force.x == 0.0f && force.y == 0.0f)) {
        integrate_velocity(dt);
        return;
    }
    // Distance rolled since the anchor, times 0x46a968, into +0x9c.
    const double dx = static_cast<double>(position.x) - visual_anchor.x;
    const double dy = static_cast<double>(position.y) - visual_anchor.y;
    visual_angle = static_cast<float>(std::sqrt(dx * dx + dy * dy) *
                                      static_cast<double>(rolling_scale()));
    // 0x40d732: rotation from +0x90..+0x9c; 0x40d73b: +0x44 *= rotation.
    orientation = compose(orientation,
                          rotation_from_axis_angle(visual_axis_x, visual_axis_y,
                                                   visual_axis_z, visual_angle));
    integrate_velocity(dt);
    // 0x40d74c: next axis (vy, -vx, 0), angle 0, anchor = position.
    visual_axis_x = velocity.y;
    visual_axis_y = -velocity.x;
    visual_axis_z = 0.0f;
    visual_angle = 0.0f;
    visual_anchor = position;
}

Orientation Ball::current_orientation() const noexcept {
    // FUN_0040d8a0: same angle as FUN_0040d6c0, on a copy of +0x90..+0x98,
    // composed with +0x44 through FUN_00405780.
    const double dx = static_cast<double>(position.x) - visual_anchor.x;
    const double dy = static_cast<double>(position.y) - visual_anchor.y;
    const float angle = static_cast<float>(
        std::sqrt(dx * dx + dy * dy) * static_cast<double>(rolling_scale()));
    return compose(orientation, rotation_from_axis_angle(
                                    visual_axis_x, visual_axis_y,
                                    visual_axis_z, angle));
}

void Ball::integrate_position(float dt) noexcept {
    // FUN_00415750: previous = position; position += velocity * dt; force = 0.
    previous = position;
    position.x = static_cast<float>(static_cast<double>(velocity.x) * dt +
                                    position.x);
    position.y = static_cast<float>(static_cast<double>(velocity.y) * dt +
                                    position.y);
    force = Vec2{};
}

void Ball::teleport(const Vec2& destination) noexcept {
    // FUN_0040d7c0 (vtable+0x10): prev = pos; pos = destination (0x40d880
    // copies). The visual part is not gated by +0xa8. It writes
    // (dy, -dx, |d| * 0x46a968) into +0x90..+0x98 and 0 into +0x9c, so the
    // rotation it builds from +0x90 has angle 0: FUN_004054a0 returns the
    // identity and +0x44 is unchanged. Then the anchor moves to pos.
    previous = position;
    position = destination;
    const double dx = static_cast<double>(position.x) - visual_anchor.x;
    const double dy = static_cast<double>(position.y) - visual_anchor.y;
    visual_axis_x = static_cast<float>(dy);
    visual_axis_y = static_cast<float>(-dx);
    visual_axis_z = static_cast<float>(std::sqrt(dx * dx + dy * dy) *
                                       static_cast<double>(rolling_scale()));
    visual_angle = 0.0f;
    visual_anchor = position;
}

// --- Simulador -------------------------------------------------------------

Simulator::Simulator(int mode) : mode_(mode) {
    build_rack();
}

void Simulator::rebuild_rack() {
    // Direct FUN_0040db10 (the original calls FUN_00404950, "new rack").
    build_rack();
}

Ball* Simulator::ball_at(int slot) noexcept {
    if (slot < 0 || slot >= kMaxBalls) {
        return nullptr;
    }
    auto& entry = slots_[static_cast<std::size_t>(slot)];
    return entry.has_value() ? &*entry : nullptr;
}

const Ball* Simulator::ball_at(int slot) const noexcept {
    if (slot < 0 || slot >= kMaxBalls) {
        return nullptr;
    }
    const auto& entry = slots_[static_cast<std::size_t>(slot)];
    return entry.has_value() ? &*entry : nullptr;
}

bool Simulator::can_place(int slot) const noexcept {
    const Ball* ball = ball_at(slot);
    const auto inactive = [](const Ball& b) {
        return b.state == static_cast<int>(BallState::Pocketed) ||
               b.state == static_cast<int>(BallState::Stopped);
    };
    // 0x40f03d..0x40f04b: a missing or inactive ball passes.
    if (ball == nullptr || inactive(*ball)) {
        return true;
    }
    // 0x40f088: 0x46a96c (56.25f) × 4.0f (0x452780).
    const double limit = static_cast<double>(kBallRadiusSq) * 4.0;
    bool placeable = true;
    for (int i = 0; i < ball_count_; ++i) {
        if (i == slot) {
            continue;
        }
        const Ball* other = ball_at(i);
        if (other == nullptr || inactive(*other)) {
            continue;
        }
        const double dx = static_cast<double>(ball->position.x) - other->position.x;
        const double dy = static_cast<double>(ball->position.y) - other->position.y;
        // fcompp: the slot is refused unless limit < distance squared.
        if (!(limit < dy * dy + dx * dx)) {
            placeable = false;
        }
    }
    return placeable;
}

const Ball* Simulator::find_ball_near(Vec2 point) const noexcept {
    const auto inactive = [](const Ball& b) {
        return b.state == static_cast<int>(BallState::Pocketed) ||
               b.state == static_cast<int>(BallState::Stopped);
    };
    const Ball* found = nullptr;
    // 0x40f0c0: no early exit on a hit — the last matching slot wins.
    for (int i = 0; i < ball_count_; ++i) {
        const Ball* ball = ball_at(i);
        if (ball == nullptr || inactive(*ball)) {
            continue;
        }
        const double dx = static_cast<double>(point.x) - ball->position.x;
        const double dy = static_cast<double>(point.y) - ball->position.y;
        if (dx * dx + dy * dy <= static_cast<double>(kBallRadiusSq)) {
            found = ball;
        }
    }
    return found;
}

Ball* Simulator::ball_by_number(int number) noexcept {
    for (auto& entry : slots_) {
        if (entry.has_value() && entry->number == number) {
            return &*entry;
        }
    }
    return nullptr;
}

void Simulator::emit(EventType type, int argument) {
    if (events_) {
        events_(type, argument);
    }
}

bool Simulator::step(double time) {
    // FUN_0040df90 — the game sleeps (previous_time < 0) until the first tick.
    if (previous_time_ < 0.0) {
        previous_time_ = time;
        return true;
    }

    const double fixed = config_.timestep > 0.0f
                             ? static_cast<double>(config_.timestep)
                             : 0.0005;
    double elapsed = time - previous_time_;
    if (elapsed > 0.5) {
        elapsed = 0.5;
    }

    int count = static_cast<int>(elapsed / fixed);
    bool moved = false;
    for (int i = 0; i < count; ++i) {
        if (substep(fixed)) {
            moved = true;
        }
    }

    const double remainder = elapsed - static_cast<double>(count) * fixed;
    if (remainder > 0.0) {
        ++count;
        if (substep(remainder)) {
            moved = true;
        }
    }
    substeps_ += count;

    if (moved) {
        previous_time_ = elapsed + previous_time_;
    } else {
        // Nothing moved: the simulator sleeps and the balls are normalized.
        previous_time_ = -1.0;
        for (auto& entry : slots_) {
            if (!entry.has_value()) {
                continue;
            }
            Ball& ball = *entry;
            if (ball.state == static_cast<int>(BallState::Pocketed)) {
                ball.state = static_cast<int>(BallState::Stopped);
            }
            if (ball.state != static_cast<int>(BallState::Stopped)) {
                ball.state = static_cast<int>(BallState::Rolling);
            }
            ball.velocity = Vec2{};
            ball.force = Vec2{};
        }
    }
    return moved;
}

bool Simulator::substep(double dt) {
    const float step = static_cast<float>(dt);
    const int count = ball_count_;
    bool moved = false;

    // Phase 1 — pairs of balls (FUN_0040e160, external/ internal loop).
    for (int i = 0; i + 1 < count; ++i) {
        Ball* first = ball_at(i);
        if (first == nullptr) {
            continue;
        }
        if (first->state == static_cast<int>(BallState::Pocketed) ||
            first->state == static_cast<int>(BallState::Stopped)) {
            continue;
        }
        for (int j = i + 1; j < count; ++j) {
            Ball* second = ball_at(j);
            if (second == nullptr) {
                continue;
            }
            if (second->state == static_cast<int>(BallState::Pocketed) ||
                second->state == static_cast<int>(BallState::Stopped)) {
                continue;
            }
            Vec2 delta{first->position.x - second->position.x,
                       first->position.y - second->position.y};
            const float distance_sq =
                delta.x * delta.x + delta.y * delta.y;

            // Random thrust: ball in state 5 played by the cue ball.
            if (second->state == static_cast<int>(BallState::Impulse) &&
                first->number == 0 && distance_sq < 5000.0f) {
                const int sign = (random_.next() & 1) * 2 - 1;
                const float scale = static_cast<float>(sign);
                second->force.x += scale * first->velocity.y *
                                   kRandomImpulseScale;
                second->force.y += -scale * first->velocity.x *
                                   kRandomImpulseScale;
                second->state = static_cast<int>(BallState::Rolling);
                emit(EventType::RandomImpulse, second->number);
            }

            if (kBallRadiusSq * 4.0f <= distance_sq) {
                const auto a = static_cast<std::size_t>(first->number);
                const auto b = static_cast<std::size_t>(second->number);
                contacts_[a][b] = false;
                contacts_[b][a] = false;
            } else {
                resolve_ball_ball(*first, *second, distance_sq, delta);
            }
        }
    }

    // Phase 2 — integration (FUN_0040e160, second loop).
    for (int i = 0; i < count; ++i) {
        Ball* ball = ball_at(i);
        if (ball == nullptr) {
            continue;
        }
        const int state = ball->state;
        if (state == static_cast<int>(BallState::Stopped) ||
            state == static_cast<int>(BallState::SpecialPot) ||
            state == static_cast<int>(BallState::Magnetic)) {
            continue;
        }
        apply_friction(*ball);
        ball->advance_velocity(step);  // vtable+8 = FUN_0040d6c0
        ball->integrate_position(step);
        if (moved || ball->position.x != ball->previous.x ||
            ball->position.y != ball->previous.y) {
            moved = true;
        }
    }
    return moved;
}

void Simulator::apply_friction(Ball& ball) {
    Vec2 reference{};
    const int contacts = resolve_cushions(ball, reference);
    if (contacts > 0) {
        Vec2 delta{ball.position.x - reference.x,
                   ball.position.y - reference.y};
        const float distance_sq = delta.x * delta.x + delta.y * delta.y;
        if (distance_sq >= kBallRadiusSq) {
            cushion_contact_[static_cast<std::size_t>(ball.number)] = false;
        } else {
            const float factor = curve_.evaluate(distance_sq);
            Vec2 impulse{delta.x * factor, delta.y * factor};
            if (impulse.x * ball.velocity.x + impulse.y * ball.velocity.y >
                0.0f) {
                vec_scale(impulse, 0.3f);
            }
            vec_add(ball.force, impulse);
            auto& flag = cushion_contact_[static_cast<std::size_t>(ball.number)];
            if (!flag) {
                flag = true;
                if (ball.state != static_cast<int>(BallState::Pocketed)) {
                    emit(EventType::CushionHit, 0);
                }
            }
        }
    }

    // Linear attrition + constant friction (FUN_0040e4a0).
    float factor = 0.3f;
    if (ball.state == static_cast<int>(BallState::Pocketed)) {
        factor = 5.0f;
    }
    const float speed_sq =
        ball.velocity.x * ball.velocity.x + ball.velocity.y * ball.velocity.y;
    if (speed_sq < 10000.0f) {
        if (speed_sq >= 1.0f) {
            factor = (100.0f / std::sqrt(speed_sq) + 1.0f) * factor;
        } else {
            factor = 0.0f;
            ball.velocity.x = 0.0f;
            ball.velocity.y = 0.0f;
        }
    }
    Vec2 drag{ball.velocity.x * -factor, ball.velocity.y * -factor};
    vec_add(ball.force, drag);
}

void Simulator::resolve_ball_ball(Ball& first, Ball& second, float distance_sq,
                                  const Vec2& delta) {
    // Contact Spring (FUN_0040e740): the x axis of the curve is (dist/2)2.
    if (first.state != static_cast<int>(BallState::Magnetic)) {
        const float factor = curve_.evaluate(distance_sq * 0.25f);
        Vec2 impulse{delta.x * (factor * 0.5f), delta.y * (factor * 0.5f)};
        vec_add(first.force, impulse);
        second.force.x -= impulse.x;
        second.force.y -= impulse.y;
    }

    const auto a = static_cast<std::size_t>(first.number);
    const auto b = static_cast<std::size_t>(second.number);
    if (contacts_[a][b]) {
        return;
    }
    contacts_[a][b] = true;
    contacts_[b][a] = true;
    emit(EventType::BallCollision, first.number * 0x100 + second.number);

    if (second.state == static_cast<int>(BallState::SpecialPot) &&
        first.number == 0) {
        pot_ball(second.number, true);
        return;
    }

    // Magnetic attraction (magnetic hole, state 4).
    if (first.state == static_cast<int>(BallState::Magnetic)) {
        const float dx = second.position.x - first.position.x;
        const float dy = second.position.y - first.position.y;
        const float d2 = dx * dx + dy * dy;
        const float factor =
            (kBallRadiusSq * kMagneticConstant) / (std::sqrt(d2) * d2);
        Vec2 pull{dx * factor, dy * factor};
        vec_add(second.force, pull);
        emit(EventType::Magnetic, second.number);
        return;
    }
    if (second.state == static_cast<int>(BallState::Magnetic)) {
        const float dx = first.position.x - second.position.x;
        const float dy = first.position.y - second.position.y;
        const float d2 = dx * dx + dy * dy;
        const float factor =
            (kBallRadiusSq * kMagneticConstant) / (std::sqrt(d2) * d2);
        Vec2 pull{dx * factor, dy * factor};
        vec_add(first.force, pull);
        emit(EventType::Magnetic, first.number);
    }
}

int Simulator::resolve_cushions(Ball& ball, Vec2& reference) {
    // FUN_0040ea40 — the position is mirrored to the centre of the table
    // so that there are only two corners to be treated.
    float x = ball.position.x;
    const bool mirror_x = kMirrorX < x;
    if (mirror_x) {
        x = (kMirrorX + kMirrorX) - x;
    }
    float y = ball.position.y;
    const bool mirror_y = kMirrorY < y;
    if (mirror_y) {
        y = (kMirrorY + kMirrorY) - y;
    }

    float force_x = 0.0f;
    float force_y = 0.0f;
    int result = 0;
    bool zero_motion = false;
    bool skip_pocket_push = false;

    if (ball.state != static_cast<int>(BallState::Pocketed)) {
        const float rail_top = kRailTop;    // 54
        const float rail_left = kRailLeft;  // 83
        if (rail_top + 98.0f <= y + x) {
            if (y - rail_top <= x - rail_left) {
                if (y < rail_top + kBallRadius) {
                    if (98.0f <= x) {
                        if (303.0f < x) {
                            if (rail_top - 7.0f <= y) {
                                // Bottom right corner: reset the ball
                                // inside the table.
                                y = (((x - 303.0f) - (y - rail_top)) * 0.5f);
                                if (y < 0.0f) {
                                    y = 0.0f;
                                }
                                if (7.0f < y) {
                                    y = 7.0f;
                                }
                                x = y + 303.0f;
                                result = 1;
                                y = rail_top - y;
                            } else if (y <= (rail_top - 7.0f) - 12.0f) {
                                // Game.
                                ball.state =
                                    static_cast<int>(BallState::Pocketed);
                                ball.pocket = mirror_y ? 5 : 2;
                                emit(EventType::Pocket, ball.number);
                            } else {
                                result = 1;
                                force_x = 0.0f;
                                x = 310.0f;
                                force_y = -100.0f;
                            }
                        } else {
                            result = 1;
                            y = rail_top;
                        }
                    } else {
                        x = 100.0f;
                        result = 1;
                        y = rail_top;
                    }
                }
            } else if (x < rail_left + kBallRadius) {
                // Trilho esquerdo.
                if (y < 70.0f) {
                    y = 70.0f;
                }
                result = 1;
                x = rail_left;
            }
        } else {
            // Top left corner.
            const float corner_x = rail_left - 9.0f;  // 74
            const float corner_y = rail_top - 9.0f;    // 45
            if (x < corner_x || y < corner_y) {
                const int pocket = mirror_y ? (mirror_x ? 4 : 6)
                                            : (mirror_x ? 3 : 1);
                ball.state = static_cast<int>(BallState::Pocketed);
                ball.pocket = pocket;
                emit(EventType::Pocket, ball.number);
            } else {
                force_x = -100.0f;
                force_y = -100.0f;
                if (y - rail_top <= x - rail_left) {
                    float depth = (y - rail_top) + 9.0f + (x - 98.0f) + 9.0f;
                    if (depth < 0.0f) {
                        depth = 0.0f;
                    }
                    if (9.0f < depth) {
                        depth = 9.0f;
                    }
                    result = 1;
                    x = depth + 89.0f;
                    y = corner_y + depth;
                } else {
                    float depth = (x - rail_left) + 9.0f + (y - 70.0f) + 9.0f;
                    if (depth < 0.0f) {
                        depth = 0.0f;
                    }
                    if (9.0f < depth) {
                        depth = 9.0f;
                    }
                    result = 1;
                    x = corner_x + depth;
                    y = depth + 61.0f;
                }
            }
        }
        // If the ball didn't fit in, the exit push of the pocket is ignored.
        skip_pocket_push = ball.state != static_cast<int>(BallState::Pocketed);
    }

    if (!skip_pocket_push) {
        switch (ball.pocket) {
        case 1:
        case 3:
        case 4:
        case 6: {
            // Upper left corner pocket.
            const float cx = (kRailLeft - 9.0f) - 3.0f;  // 71
            const float cy = (kRailTop - 9.0f) - 3.0f;   // 42
            const float dx = x - cx;
            const float dy = y - cy;
            const float k =
                ((98.0f - cx) - 9.0f) / std::sqrt(dx * dx + dy * dy);
            if (k > 1.0f) {
                ++result;
                x = k * dx + cx;
                y = k * dy + cy;
            } else {
                // FUN_0040ea40 (k <= 1): status 0 and teleportation to (0,0)
                // (vtable+0x10 = FUN_0040d7c0); force and speed are
                // Zero after switch.
                ball.state = static_cast<int>(BallState::Stopped);
                ball.teleport(Vec2{});
                zero_motion = true;
            }
            break;
        }
        case 2:
        case 5: {
            // Lower right corner pocket.
            const float cy = (kRailTop - 7.0f) - 12.0f;  // 35
            const float dx = x - kMirrorX;
            const float dy = y - cy;
            const float k =
                ((kMirrorX - 310.0f) + 2.0f) / std::sqrt(dx * dx + dy * dy);
            if (k > 1.0f) {
                ++result;
                x = k * dx + kMirrorX;
                y = k * dy + cy;
            } else {
                // Same stop + teleport to (0,0) case 1/3/4/6.
                ball.state = static_cast<int>(BallState::Stopped);
                ball.teleport(Vec2{});
                zero_motion = true;
            }
            break;
        }
        default:
            break;
        }
    }

    if (zero_motion) {
        ball.force = Vec2{};
        ball.velocity = Vec2{};
    }

    if (mirror_x) {
        x = (kMirrorX + kMirrorX) - x;
        force_x = -force_x;
    }
    if (mirror_y) {
        y = (kMirrorY + kMirrorY) - y;
        force_y = -force_y;
    }
    ball.force.x += force_x;
    ball.force.y += force_y;

    reference.x = x;
    reference.y = y;
    return result;
}

void Simulator::pot_ball(int number, bool respot) {
    Ball* target = ball_by_number(number);
    if (target == nullptr) {
        return;
    }
    // The other balls are drawn to the ball attached.
    for (int i = 0; i < ball_count_; ++i) {
        Ball* other = ball_at(i);
        if (other == nullptr || other->number == number) {
            continue;
        }
        if (other->state != static_cast<int>(BallState::Rolling)) {
            continue;
        }
        const float dx = other->position.x - target->position.x;
        const float dy = other->position.y - target->position.y;
        const float d2 = dx * dx + dy * dy;
        const float factor =
            (kBallRadiusSq * kMagneticConstant) / (std::sqrt(d2) * d2);
        other->force.x += dx * factor;
        other->force.y += dy * factor;
    }
    if (respot) {
        target->state = static_cast<int>(BallState::Rolling);
        emit(EventType::PocketResolved, number);
    } else {
        target->state = static_cast<int>(BallState::Stopped);
        // FUN_004100a0 (param_2 == '\0'): hides the ball, shadow and
        // highlight widgets after the explosion animation plays.
        target->exploded = true;
        emit(EventType::PocketResolved, -number);
    }
}

void Simulator::build_rack() {
    for (auto& entry : slots_) {
        entry.reset();
    }
    ball_count_ = 0;

    // CRT _rand(): ((rand() %1000) *0.001 - 0.5) *0.1.
    const auto jitter = [this]() {
        const int value = random_.next() % 1000;
        return ((static_cast<float>(value) * 0.001f) - 0.5f) * 0.1f;
    };

    // Creates the ball and consumes the same five _rand() values as the
    // FUN_0040d4b0 builder consumes (maintains generator sequence).
    const auto create_ball = [&](int number, int group, float x, float y) {
        Ball ball;
        ball.number = number;
        ball.group = group;
        ball.state = static_cast<int>(BallState::Rolling);
        ball.pocket = 0;
        ball.mass = 1.0f;
        ball.inverse_mass = 1.0f;
        ball.position = Vec2{x, y};
        ball.previous = ball.position;

        const int r1 = random_.next();
        const int r2 = random_.next();
        ball.visual_anchor.x = static_cast<float>(r2 % 1000 - 500);
        ball.visual_anchor.y = static_cast<float>(r1 % 1000 - 500);
        const int r3 = random_.next();
        const int r4 = random_.next();
        const int r5 = random_.next();
        ball.visual_axis_z = static_cast<float>(r3 % 100);
        ball.visual_axis_y = static_cast<float>(r4 % 100);
        ball.visual_axis_x = static_cast<float>(r5 % 100) + 1.0f;
        ball.visual_angle = 0.0f;

        slots_[static_cast<std::size_t>(number)] = ball;
        if (number + 1 > ball_count_) {
            ball_count_ = number + 1;
        }
    };

    if (mode_ == 2) {
        // Reduced Rack of ten balls (FUN_0040db10, iVar6== 2).
        ball_count_ = 10;
        int row_limit = 1;
        float row = 0.0f;
        float column = 0.0f;
        for (int index = 0; index < 10; ++index) {
            const float jitter_x = jitter();
            const float jitter_y = jitter();
            float x = 0.0f;
            float y = 0.0f;
            int group = 5;
            if (index < 1) {
                x = jitter_x + 445.0f;
                y = jitter_y + 170.0f;
                group = 1;
            } else {
                // Float positions (the original uses x87: each operation is
                // made in extended and rounded when recording the float).
                x = column * rack_step_x() + jitter_x + 171.0f;
                y = row * 15.25f + 154.75f +
                    std::fabs(column - 2.0f) * 7.625f + jitter_y;
                row += 1.0f;
                if (static_cast<float>(row_limit) <= row) {
                    column += 1.0f;
                    row = 0.0f;
                    if (row_limit < 3) {
                        row_limit += 1;
                    } else {
                        row_limit -= 1;
                    }
                }
            }
            create_ball(index, group, x, y);
        }
    } else {
        // Full sixteen ball rack (FUN_0040db10, iVar6== 0 or 1).
        ball_count_ = kMaxBalls;
        int row_limit = 5;
        float row = 0.0f;
        float column = 0.0f;
        for (int slot = 0; slot < kMaxBalls; ++slot) {
            const int number = kRackOrder[slot];
            const float jitter_x = jitter();
            const float jitter_y = jitter();
            float x = 0.0f;
            float y = 0.0f;
            int group = 1;
            if (number == 0) {
                x = jitter_x + 445.0f;
                y = jitter_y + 170.0f;
                group = 1;
            } else {
                x = row * rack_step_x() + jitter_x + 171.0f;
                y = row * 7.625f + column * 15.25f + jitter_y + 139.5f;
                column += 1.0f;
                if (static_cast<float>(row_limit) <= column) {
                    row += 1.0f;
                    column = 0.0f;
                    row_limit -= 1;
                }
                if (number < 1 || 7 < number) {
                    if (number == 8) {
                        group = 4;
                    } else if (8 < number && number < 16) {
                        group = 3;
                    }
                } else {
                    group = 2;
                }
            }
            create_ball(number, group, x, y);
        }
    }

    contacts_ = {};
    cushion_contact_ = {};
    // The rack leaves the simulator sleeping (previous_time = -1.0), equal to
    // original (FUN_0040db10 writes 0xbff00000 in this+0x64).
    previous_time_ = -1.0;
}

} // namespace poolup::game::physics
