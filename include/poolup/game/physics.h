#ifndef POOLUP_GAME_PHYSICS_H
#define POOLUP_GAME_PHYSICS_H

// ============================================================================
// Simulation Physics — FUN_0040d930 / FUN_0040db10 / FUN_0040df90 / port
// FUN_0040e160 / FUN_0040e4a0 / FUN_0040e740 / FUN_0040ea40 / FUN_004157a0 /
// FUN_00415a90 / FUN_00415710 / FUN_00415750.
//
// Simulation object offset map (FUN_0040d930, thiscall):
//
//  +0x10 mode — 0/1 = full rack (16 balls), 2 = 10 rack
//  +0x14 balls[16] — pointers for balls
//  +0x54 ball_count — number of active balls
//  +0x58 config — configuration object (FUN_00415 30)
//  +0x60  previous_time (double) — previous tick time (< 0 while asleep)
//  +0x64 (float) — 0xbff00000 (-1.0) in the manufacturer
//  +0x68 curve — strength table (FUN_004157a0)
//  +0x6c contacts[16][16] — byte de "ja pouched" per pair of balls
//  +0x16c cushion_contact[16] — byte of "have touched the table" per ball
//
// Mapa de offsets da bola (FUN_0040d4b0 + base FUN_004155e0):
//
//  +0x0c  mass        — 1.0 at rack setup
//  +0x10  inverse_mass
//  +0x14  position.x  +0x18 position.y
//  +0x1c  previous.x  +0x20 previous.y
//  +0x24  velocity.x  +0x28 velocity.y
//  +0x2c  force.x     +0x30 force.y
//  +0x34  number      +0x38 group
//  +0x3c  state       +0x40 pocket
//  +0xa8 visual rotation flag (set on current Windows — see Ball)
//
// Processor class gate (FUN_00425730 @0x425730): GetSystemInfo
// dwProcessorType 386 → 0x40000, 486 → 0x80000, 586 → 0x100000, other → 0.
// Current Windows reports 586 to a 32-bit process, so every
// `>= 0x100000` test in the simulator takes its second branch:
// 0x40da2d (substep 0.0005 s), 0x40e2ec (impulse ×2000), 0x40e91b and
// 0x40f225 (magnetic factor ×8) and 0x40d60c (ball+0xa8 = 1).
// The port implements only that branch.
//
// Identifiers in English, comments in Portuguese.
// ============================================================================

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include <poolup/game/orientation.h>
#include <poolup/game/vec2.h>

namespace poolup::game::physics {

// --- Read constants of the original torque --------------------------------
//
// The values below come from global initialized at runtime by
// original game (DAT_0046a968..DAT_0046a99c) and embedded constants:
//
//  _DAT_0046a96c = 56.25f (squared radius)
// DAT_0046a990 = 83.0f (left rail)
// DAT_0046a994 = 54.0f (upper rail)
// DAT_0046a998 = 561.0f (right track)
// DAT_0046a99c = 287.0f (lower rail)
//  _DAT_0046a970 = 170.5f (vertical mirror = (54+287)/2)
//  _DAT_0046a974 = 322.0f (horizontal mirror = (83+561)/2)
inline constexpr float kBallRadius = 7.5f;
inline constexpr float kBallRadiusSq = 56.25f;
inline constexpr float kRailLeft = 83.0f;
inline constexpr float kRailTop = 54.0f;
inline constexpr float kRailRight = 561.0f;
inline constexpr float kRailBottom = 287.0f;
inline constexpr float kMirrorX = 322.0f;
inline constexpr float kMirrorY = 170.5f;

inline constexpr int kMaxBalls = 16;
inline constexpr int kForceCurveSamples = 20000;

// --- States of the ball (ball+0x3c) ------------------------------------------
//
// The last three are assigned by FUN_0040f2f0 ("apply special ball",
// Type 0/1/2 on ball number 1..15:
//
//  0 = stop (FUN_0040df90 normalizes to 0 at sleep)
//  1 = Fitted (FUN_0040ea40; slips to the center of the pocket)
//  2 = rolling (normal state; assigned to the constructor 0x40d4b0)
//  3 = Special ball A (FUN_0040e740: when touching the cue ball is
//                          fitted with response — FUN_0040f150(this,n,1)
//  4 = magnetic ball (FUN_0040e740: attracts neighboring ball, 0x49 event)
//  5 = impulse ball (FUN_0040e160: when touching the white gets impulse
//                         perpendicular random, 0x47 event)
enum class BallState : int {
    Stopped = 0,
    Pocketed = 1,
    Rolling = 2,
    SpecialPot = 3,
    Magnetic = 4,
    Impulse = 5,
};

// --- Events triggered by the simulator (vtable+0xc of the original) --------
//
// 0x35 = ball collision, 0x36 = touch table, 0x37 = ball fitted,
// 0x47 = random impulse, 0x48 = encaixe/respawn, 0x49 = magnetic force.
enum class EventType : int {
    BallCollision = 0x35,
    CushionHit = 0x36,
    Pocket = 0x37,
    RandomImpulse = 0x47,
    PocketResolved = 0x48,
    Magnetic = 0x49,
};

using EventHandler = std::function<void(EventType type, int argument)>;

// --- Configuration (FUN_00415530) -----------------------------------------
//
// The original stores these values in this+0x04..this+0x20; tick only uses
// +0x14 (fixed integration step).
struct PhysicsConfig {
    float unknown_04 = 0.0f;      // this+0x04 (DAT_0046aa20)
    float gravity = -9.8f;        // this+0x08
    float unknown_0c = 10.0f;     // this+0x0c
    float unknown_10 = 80000.0f;  // this+0x10
    // this+0x14, fixed substep: 0x3a03126f at 0x40da2d. The 0.001 s value
    // at 0x40da21 applies only below the 0x100000 processor class.
    float timestep = 0.0005f;
    float friction = 0.3f;        // this+0x18
    float restitution = 0.9f;     // this+0x1c
    float unknown_20 = 1.0f;      // this+0x20
};

// -- Random generator ----------------------------------------------------
//
// The original uses Microsoft CRT _rand(). The algorithm below is the same
// (state = state*214013 + 2531011; return = (state>>16)&0x7fff), so that
// the Rack's TREPIS sequence can be reproduced here.
class Random {
public:
    explicit Random(std::uint32_t seed = 1) noexcept : state_(seed) {}

    void seed(std::uint32_t value) noexcept { state_ = value; }

    int next() noexcept {
        state_ = state_ * 214013u + 2531011u;
        return static_cast<int>((state_ >> 16) & 0x7fffu);
    }

private:
    std::uint32_t state_;
};

// --- Bola -----------------------------------------------------------------
//
// Field +0x04 (config pointer) is not ported. +0x44..+0xa4 hold the visual
// rotation used only by the ball renderer: the orientation matrix (+0x44),
// the pending axis and angle (+0x90..+0x9c) and the position where the
// rotation was last applied (+0xa0/+0xa4). The constructor FUN_0040d4b0
// fills them with five _rand() values, which also keeps the rack sequence
// of FUN_0040db10.
struct Ball {
    Vec2 position{};    // +0x14
    Vec2 previous{};    // +0x1c
    Vec2 velocity{};    // +0x24
    Vec2 force{};       // +0x2c
    int number = 0;     // +0x34
    int group = 0;      // +0x38
    int state = static_cast<int>(BallState::Rolling);  // +0x3c
    int pocket = 0;     // +0x40
    // Not an original field: when FUN_0040f150(number, respot=false) stops a
    // ball without respotting it (the solo-mode opposite-group removal, or a
    // joker ball that does not return), the game screen hides its widget,
    // its shadow and its highlight (FUN_004100a0, called with param_2 == 0).
    // The renderer honours this the same way it honours `pocket > 0`.
    bool exploded = false;
    float mass = 1.0f;  // +0x0c
    float inverse_mass = 1.0f;  // +0x10

    // Visual rotation (FUN_0040d4b0 initial values).
    Orientation orientation{};   // +0x44, type 0 (FUN_00405490)
    float visual_axis_x = 1.0f;  // +0x90 = (r5 % 100) + 1.0
    float visual_axis_y = 0.0f;  // +0x94 = r4 % 100
    float visual_axis_z = 0.0f;  // +0x98 = r3 % 100
    float visual_angle = 0.0f;   // +0x9c
    Vec2 visual_anchor{};        // +0xa0 = r2 % 1000 - 500, +0xa4 = r1 % 1000 - 500

    // +0xa8: 0x40d60c stores FUN_00425730() >= 0x100000, which is true on
    // current Windows. It enables the visual rotation branch of 0x40d6c0
    // (orientation at +0x44, 0x4054a0 and 0x406840). That orientation feeds
    // only the ball renderer.
    bool visual_rotation = true;

    // FUN_00415710 @0x415710 — speed integration.
    void integrate_velocity(float dt) noexcept;

    // FUN_0040d6c0 @0x40d6c0 (vtable+8) — visual rotation, when +0xa8 is
    // set and the force is not zero, then FUN_00415710.
    void advance_velocity(float dt) noexcept;

    // FUN_0040d8a0 @0x40d8a0 — orientation including the rotation pending
    // since the last update, as read by the renderer.
    [[nodiscard]] Orientation current_orientation() const noexcept;

    // FUN_00415750 @0x415750 — position integration (zero force).
    void integrate_position(float dt) noexcept;

    // FUN_0040d7c0 @0x40d7c0 — teleports the ball (prev = pos;
    // pos = destination) and resets the visual rotation state.
    void teleport(const Vec2& destination) noexcept;
};

// --- Strength table (FUN_004157a0 + FUN_00415a90) ------------------------
//
// The table is precalculated in the builder with 20,000 samples and evaluated by
// linear interpolation. The x axis of the table is the square of the distance of
// contact: (distance/2)^2 for balls and (penetration)^2 for table.
//
// Original curve (reconstructed from FUN_004157a0):
//
// ratio = 7.5 / pow(2, 1/6)                       (FUN_0040d930)
// r_i = sqrt(i * 56.25 / 20000) (sample i)
//   if r_i >= 7.5 -> input = 0
//   if -> u = ratio / r_i
//                             p = pow(u, 6)
//                              entry = ((p*12 - 6) * 1000000 * p) / r_i / r_i
//
// The entry is 0 exactly in contact (r_i = 7.5) and grows very fast
// with interpenetration — it is an asymmetric penalty spring.
class ForceCurve {
public:
    ForceCurve();

    // FUN_00415a90 @0x415a90 — linear interpolation evaluation.
    [[nodiscard]] float evaluate(float x) const noexcept;

    // Table scale factor (this+0xc): samples / radius2.
    [[nodiscard]] float scale() const noexcept { return scale_; }

    // Upper domain limit (this+0x18): radius2.
    [[nodiscard]] float maximum() const noexcept { return maximum_; }

    [[nodiscard]] const std::vector<float>& table() const noexcept {
        return table_;
    }

private:
    std::vector<float> table_;
    float scale_ = 0.0f;
    float maximum_ = 0.0f;
};

// --- Simulador ------------------------------------------------------------
class Simulator {
public:
    // mode: 0 or 1 = full rack (16 balls); 2 = reduced rack (10 balls).
    explicit Simulator(int mode = 0);

    // FUN_0040df90 @ 0x40df90 — advances the simulation to the moment `time`.
    // Returns true if any ball has moved.
    [[nodiscard]] bool step(double time);

    // FUN_0040e160 @0x40e160 — an integration substep.
    [[nodiscard]] bool substep(double dt);

    // FUN_0040db10 @0x40db10 — unmounts and goes back to the rack (called by
    // "new game" rule, FUN_00404950).
    void rebuild_rack();

    [[nodiscard]] int ball_count() const noexcept { return ball_count_; }
    [[nodiscard]] int mode() const noexcept { return mode_; }

    // Change rack mode (0/1 = 16 balls, 2 = 10 balls). Do not rebuild
    // alone: the caller must use rebuild_rack() or Match::new_rack(),
    // as in the original, where the mode comes from the FUN_0040d930 builder.
    void set_mode(int mode) noexcept { mode_ = mode; }

    // Position access in the 16 slot array (equivalent to yes+0x14+i).
    [[nodiscard]] Ball* ball_at(int slot) noexcept;
    [[nodiscard]] const Ball* ball_at(int slot) const noexcept;

    // Access by ball number (ball+0x34).
    [[nodiscard]] Ball* ball_by_number(int number) noexcept;

    // FUN_0040f150 @ 0x40f150 — "pot_ball": attracts moving balls toward the
    // selected ball, then pockets it (state 0, event 0x48 with -number)
    // or respots it (state 2, event 0x48 with +number).
    // Single-player mode passes respot=false to remove the first rolling ball
    // in the opposite group (0x404ac0).
    void pot_ball(int number, bool respot);

    // FUN_0040f030 @0x40f030 — true when ball `slot` (states 0 and 1 are
    // ignored) does not overlap another active ball: every distance squared
    // must exceed 4 · 56.25 (0x46a96c × 0x452780). Used by the ball in hand
    // release (0x40bb66).
    [[nodiscard]] bool can_place(int slot) const noexcept;

    // FUN_0040f0c0 @0x40f0c0 — finds the ball under `point` (states 0 and 1
    // are ignored, same filter as can_place). The original keeps iterating
    // and overwrites its result on every match instead of stopping at the
    // first hit, so with overlapping balls the LAST one in slot order wins,
    // not the closest. Used by the bonus-ball picker (0x40c1d0); see
    // docs/reverse-engineering/0x40c038-joker-ball-pick.md.
    [[nodiscard]] const Ball* find_ball_near(Vec2 point) const noexcept;

    void set_event_handler(EventHandler handler) { events_ = std::move(handler); }
    void set_random_seed(std::uint32_t seed) noexcept { random_.seed(seed); }

    [[nodiscard]] const ForceCurve& curve() const noexcept { return curve_; }
    [[nodiscard]] const PhysicsConfig& config() const noexcept { return config_; }
    [[nodiscard]] double previous_time() const noexcept { return previous_time_; }
    [[nodiscard]] int last_substep_count() const noexcept { return substeps_; }

private:
    // FUN_0040db10 @ 0x40db10 — monta o rack.
    void build_rack();

    // FUN_0040e4a0 @0x40e4a0 — friction + table response.
    void apply_friction(Ball& ball);

    // FUN_0040e740 @ 0x40e740 — collision between two balls.
    void resolve_ball_ball(Ball& first, Ball& second, float distance_sq,
                           const Vec2& delta);

    // FUN_0040ea40 @0x40ea40 — rails and pocket.
    int resolve_cushions(Ball& ball, Vec2& reference);

    void emit(EventType type, int argument);

    std::array<std::optional<Ball>, kMaxBalls> slots_{};
    int ball_count_ = 0;
    int mode_ = 0;
    double previous_time_ = 0.0;
    PhysicsConfig config_{};
    ForceCurve curve_{};
    std::array<std::array<bool, kMaxBalls>, kMaxBalls> contacts_{};
    std::array<bool, kMaxBalls> cushion_contact_{};
    EventHandler events_{};
    Random random_{1};
    int substeps_ = 0;
};

} // namespace poolup::game::physics

#endif // POOLUP_GAME_PHYSICS_H
