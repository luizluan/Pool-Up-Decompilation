// Ball sprite and orientation tests: FUN_004054a0, FUN_00406280,
// FUN_00401650, FUN_00401a10, FUN_00401160, FUN_00401400 and the visual
// rotation of FUN_0040d6c0, FUN_0040d7c0 and FUN_0040d8a0.
//
// Expected values come from the recovered formulas. When the original MSF
// is present, the tables 3200 to 3260 are also checked against it.

#include <poolup/game/ball_sprite.h>
#include <poolup/game/orientation.h>
#include <poolup/game/physics.h>
#include <poolup/resources/msf_reader.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) {
        ++failures;
    }
}

bool near(double a, double b, double eps) { return std::fabs(a - b) <= eps; }

using namespace poolup::game;

std::filesystem::path msf_path() {
    if (const char* env = std::getenv("POOLUP_MSF")) {
        return env;
    }
    return std::filesystem::path(POOLUP_SOURCE_DIR) / "Pool 'm Up" / "Media" /
           "PoolEmUp.MSF";
}

std::vector<std::byte> bytes_of_ints(const std::vector<std::int32_t>& values) {
    std::vector<std::byte> out(values.size() * 4);
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto v = static_cast<std::uint32_t>(values[i]);
        for (int b = 0; b < 4; ++b) {
            out[i * 4 + static_cast<std::size_t>(b)] =
                static_cast<std::byte>((v >> (8 * b)) & 0xffu);
        }
    }
    return out;
}

} // namespace

int main() {
    // --- FUN_004054a0: rotation from axis and angle ------------------------
    {
        const Orientation zero_angle = rotation_from_axis_angle(1, 2, 3, 0.0f);
        check(zero_angle.identity(), "angle 0 gives the identity (0x4055df)");
        const Orientation zero_axis = rotation_from_axis_angle(0, 0, 0, 1.0f);
        check(zero_axis.identity(), "axis (0,0,0) gives the identity");

        // 90° around z: R = [[0,-1,0],[1,0,0],[0,0,1]] (Rodrigues).
        const float quarter = static_cast<float>(3.14159265 / 2.0);
        const Orientation rz = rotation_from_axis_angle(0, 0, 5, quarter);
        check(rz.type == 2, "a rotation has type 2");
        check(near(rz.m[0], 0, 1e-6) && near(rz.m[1], -1, 1e-6) &&
                  near(rz.m[4], 1, 1e-6) && near(rz.m[5], 0, 1e-6) &&
                  near(rz.m[10], 1, 1e-6),
              "90° around z: m01 = txy - s·z, m10 = txy + s·z");
        // The axis is normalized first.
        const Orientation rx = rotation_from_axis_angle(3, 0, 0, quarter);
        check(near(rx.m[5], 0, 1e-6) && near(rx.m[6], -1, 1e-6) &&
                  near(rx.m[9], 1, 1e-6) && near(rx.m[0], 1, 1e-6),
              "90° around x: m12 = tyz - s·x, m21 = tyz + s·x");
    }

    // --- FUN_00406280: product order ----------------------------------------
    {
        const float quarter = static_cast<float>(3.14159265 / 2.0);
        const Orientation rz = rotation_from_axis_angle(0, 0, 1, quarter);
        const Orientation rx = rotation_from_axis_angle(1, 0, 0, quarter);
        const Orientation zx = compose(rz, rx);
        // Rz·Rx row 0 = (0, 0, 1); Rx·Rz row 0 = (0, -1, 0).
        check(near(zx.m[0], 0, 1e-6) && near(zx.m[1], 0, 1e-6) &&
                  near(zx.m[2], 1, 1e-6),
              "compose(a, b) = a · b (row 0 of Rz·Rx is (0, 0, 1))");
        check(compose(Orientation{}, rx).m == rx.m,
              "identity · b copies b (0x405780 type 0)");
        check(compose(rz, Orientation{}).m == rz.m,
              "a · identity keeps a (0x406840 returns early)");
    }

    // --- FUN_00401650: texture offsets --------------------------------------
    {
        check(texture_offsets(Orientation{}) == TextureOffsets{0, 0, 0},
              "identity orientation gives offsets (0, 0, 0)");
        // Exact 90° around z: m00 = 0, m01 = -1, m11 = 0.
        // a = π/2 → 64; b = asin(1) = π/2 → 64; c = π/2 (m11 == 0) → 64.
        Orientation rz;
        rz.type = 2;
        rz.m = {0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0};
        const TextureOffsets z = texture_offsets(rz);
        check(z.first == 64 && z.second == 64 && z.column == 64,
              "90° around z gives (64, 64, 64), got (" +
                  std::to_string(z.column) + ", " + std::to_string(z.first) +
                  ", " + std::to_string(z.second) + ")");
        // m00 < 0 and m01 < 0: b = π - asin(-m01).
        Orientation half;
        half.type = 2;
        half.m = {-1, -0.5f, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        const TextureOffsets h = texture_offsets(half);
        // a = atan(0 / -1) = -0 → 0; b = π - asin(0.5) = 5π/6 → 106.
        check(h.first == 0 && h.second == 106,
              "m00 < 0, m01 < 0: b = π - asin(-m01) → 106");
        // Exact -90° around x: m00 = 1, m01 = 0, m11 = 0 → c = π/2 → 64;
        // a = atan(0) = 0; b = asin(-0) = 0.
        Orientation rx;
        rx.type = 2;
        rx.m = {1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0};
        const TextureOffsets x = texture_offsets(rx);
        check(x.column == 64 && x.first == 0 && x.second == 0,
              "-90° around x gives column 64, first 0, second 0");
        // Small rotation around y: a = atan(m02/m00) ≈ angle;
        // m02 = s·y > 0 for a positive angle → a ≈ 0.1 rad → 4 steps.
        const TextureOffsets y =
            texture_offsets(rotation_from_axis_angle(0, 1, 0, 0.1f));
        check(y.first == 4, "0.1 rad around y gives first = ftol(0.1·256/2π) = 4");
        // Negative angle wraps by 2π: -0.1 rad → 256 - 4.07 → 251.
        const TextureOffsets yn =
            texture_offsets(rotation_from_axis_angle(0, 1, 0, -0.1f));
        check(yn.first == 251, "-0.1 rad around y wraps to 251");
    }

    // --- FUN_00401160 / FUN_00401a10 ----------------------------------------
    {
        check(ball_sprite_group(0, -1) == 1 && ball_sprite_group(3, -1) == 2 &&
                  ball_sprite_group(8, -1) == 4 &&
                  ball_sprite_group(12, -1) == 3 &&
                  ball_sprite_group(12, 5) == 5,
              "negative group is derived from the number (0x401160)");
        check(ball_texture_id(0, 1) == 3000 && ball_texture_id(15, 3) == 3150 &&
                  ball_texture_id(9, 5) == 3160,
              "texture IDs: 0x45157c table, group 5 → 3160");
        const SpritePosition p = ball_sprite_position(445.0f, 170.9f);
        check(p.x == 438 && p.y == 163, "sprite corner is ftol(x - 7), ftol(y - 7)");
        // Bottom-up sprite bitmap (0x41e4c0 via 0x41d230): screen row 0 shows
        // memory row 14, which 0x401400 wrote last.
        check(ball_sprite_memory_row(0) == 14 && ball_sprite_memory_row(14) == 0 &&
                  ball_sprite_memory_row(7) == 7,
              "screen row v shows memory row 14 - v");
    }

    // --- Table parsing and FUN_00401400 sampling ---------------------------
    {
        // Synthetic tables: T[i] = i % 256 (row 0 of the texture);
        // P[i] = i; every row spans columns 2..12.
        std::vector<std::int32_t> t(0x8100);
        for (std::size_t i = 0; i < t.size(); ++i) {
            t[i] = static_cast<std::int32_t>(i % 256);
        }
        std::vector<std::int32_t> p(225);
        for (std::size_t i = 0; i < p.size(); ++i) {
            p[i] = static_cast<std::int32_t>(i);
        }
        const std::vector<std::int32_t> begin(15, 2), end(15, 13);
        std::vector<std::byte> mask(225, std::byte{0x3f});
        const auto tb = bytes_of_ints(t);
        const auto pb = bytes_of_ints(p);
        const auto bb = bytes_of_ints(begin);
        const auto eb = bytes_of_ints(end);

        BallSpriteTables tables;
        check(parse_ball_sprite_tables(tb, pb, bb, eb, bb, eb, mask, tables) ==
                  BallSpriteError::ok,
              "synthetic tables parse");
        check(parse_ball_sprite_tables(std::span(tb).first(16), pb, bb, eb, bb,
                                       eb, mask, tables) ==
                  BallSpriteError::bad_size,
              "a short transform table is rejected");
        auto bad_t = t;
        bad_t[7] = 0x8100;
        check(parse_ball_sprite_tables(bytes_of_ints(bad_t), pb, bb, eb, bb, eb,
                                       mask, tables) ==
                  BallSpriteError::out_of_range,
              "a transform value outside the texture is rejected");
        const std::vector<std::int32_t> wide(15, 16);
        check(parse_ball_sprite_tables(tb, pb, bb, bytes_of_ints(wide), bb, eb,
                                       mask, tables) ==
                  BallSpriteError::out_of_range,
              "a row end past column 15 is rejected");
        (void)parse_ball_sprite_tables(tb, pb, bb, eb, bb, eb, mask, tables);

        std::vector<std::uint8_t> texture(kBallTextureBytes);
        for (std::size_t i = 0; i < texture.size(); ++i) {
            texture[i] = static_cast<std::uint8_t>(i * 7 + 3);
        }
        std::array<std::uint8_t, kBallSpritePixels> pixels{};
        pixels.fill(0xee);
        const TextureOffsets offsets{5, 1, 2};
        sample_ball_sprite(tables, texture, offsets, pixels);
        // i = 1·15 + 4 = 19: T[19 + 1] = 20; T[20 + 2] = 22; 22 + 5 = 27.
        check(pixels[19] == static_cast<std::uint8_t>(27 * 7 + 3),
              "texel = texture[T[T[P[i] + o8c] + o90] + o88]");
        check(pixels[15] == 0xee && pixels[15 + 13] == 0xee,
              "pixels outside the row bounds are left unchanged");
    }

    // --- Draw mode 8 alpha blend (FUN_0041f350) ----------------------------
    {
        // weights[a][c] = a * c (fits in 16 bits); inverse[v] = v % 251.
        std::vector<std::uint8_t> weights(0x8000);
        for (unsigned a = 0; a < 64; ++a) {
            for (unsigned c = 0; c < 256; ++c) {
                const unsigned v = a * c;
                weights[(a * 256 + c) * 2] = static_cast<std::uint8_t>(v & 0xff);
                weights[(a * 256 + c) * 2 + 1] = static_cast<std::uint8_t>(v >> 8);
            }
        }
        std::vector<std::uint8_t> inverse(0x10000);
        for (std::size_t v = 0; v < inverse.size(); ++v) {
            inverse[v] = static_cast<std::uint8_t>(v % 251);
        }
        check(blend_alpha_index(inverse, weights, 10, 20, 0) == 20,
              "alpha 0 keeps the destination");
        check(blend_alpha_index(inverse, weights, 10, 20, 0x3f) == 10,
              "alpha 0x3f copies the source");
        // 0x0f·10 + (0x3f - 0x0f)·20 = 150 + 960 = 1110 → 1110 % 251 = 106.
        check(blend_alpha_index(inverse, weights, 10, 20, 0x0f) == 106,
              "partial alpha: inverse[W[a][src] + W[0x3f - a][dst]]");
        check(blend_alpha_index({}, weights, 10, 20, 0x0f) == 20,
              "missing inverse table keeps the destination");
    }

    // --- Visual rotation in the simulator ----------------------------------
    {
        physics::Simulator sim(0);
        physics::Ball* ball = sim.ball_by_number(1);
        check(ball->orientation.identity(), "a new ball starts with type 0");
        check(ball->visual_axis_x >= 1.0f && ball->visual_axis_x <= 100.0f,
              "+0x90 = r % 100 + 1");

        // Force zero: only the speed integration runs.
        physics::Ball still = *ball;
        still.force = {};
        still.advance_velocity(0.0005f);
        check(still.orientation.identity() &&
                  still.visual_anchor.x == ball->visual_anchor.x,
              "no rotation while the force is (0, 0)");

        // Nonzero force: +0x44 *= R(axis, |pos - anchor| / 7.5).
        physics::Ball rolling = *ball;
        rolling.force = {10.0f, 0.0f};
        const double dx = rolling.position.x - rolling.visual_anchor.x;
        const double dy = rolling.position.y - rolling.visual_anchor.y;
        const float angle = static_cast<float>(std::sqrt(dx * dx + dy * dy) *
                                               rolling_scale());
        const Orientation expected = rotation_from_axis_angle(
            rolling.visual_axis_x, rolling.visual_axis_y,
            rolling.visual_axis_z, angle);
        rolling.advance_velocity(0.0005f);
        check(rolling.orientation.m == expected.m,
              "first rotation uses the constructor axis and anchor");
        check(rolling.visual_axis_x == rolling.velocity.y &&
                  rolling.visual_axis_y == -rolling.velocity.x &&
                  rolling.visual_axis_z == 0.0f &&
                  rolling.visual_anchor.x == rolling.position.x,
              "next axis is (vy, -vx, 0) and the anchor is the position");
        check(rolling.current_orientation().m == rolling.orientation.m,
              "no pending rotation while position == anchor (0x40d8a0)");

        // Teleport leaves +0x44 unchanged and moves the anchor.
        physics::Ball moved = rolling;
        moved.teleport({0.0f, 0.0f});
        check(moved.orientation.m == rolling.orientation.m &&
                  moved.visual_angle == 0.0f && moved.visual_anchor.x == 0.0f,
              "teleport keeps +0x44 (angle 0) and moves the anchor (0x40d7c0)");
    }

    // --- Tables from the original MSF --------------------------------------
    {
        const auto path = msf_path();
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            std::cout << " SKIP: Original MSF not found in " << path << ".\n";
        } else {
            std::vector<char> raw((std::istreambuf_iterator<char>(in)),
                                  std::istreambuf_iterator<char>());
            const std::span<const std::byte> msf(
                reinterpret_cast<const std::byte*>(raw.data()), raw.size());
            namespace m = poolup::resources::msf;
            m::MsfsArchive archive;
            check(m::inspect_msf(msf, archive) == m::MsfsError::ok,
                  "original MSF reads");
            const auto block = [&](std::uint16_t id) {
                std::vector<std::byte> data;
                const auto index = m::find_entry_by_id(archive, id);
                if (index) {
                    (void)m::extract_entry(msf, archive, *index, data);
                }
                return data;
            };
            BallSpriteTables tables;
            const auto result = parse_ball_sprite_tables(
                block(3200), block(3210), block(3220), block(3230), block(3240),
                block(3250), block(3260), tables);
            check(result == BallSpriteError::ok,
                  "original tables 3200..3260 parse and stay in range");
            check(tables.alpha_row_begin[0] == 4 && tables.alpha_row_end[0] == 15 &&
                      tables.index_row_begin[0] == 5 &&
                      tables.index_row_end[0] == 10,
                  "row bounds: 3220[0] = 4, 3230[0] = 15, 3240[0] = 5, 3250[0] = 10");
            check(tables.alpha[7 * 15 + 7] == kAlphaOpaque &&
                      tables.alpha[0] == 0 && tables.alpha[4] == 0x0f,
                  "mask 3260: centre 0x3f, corner 0, rim 0x0f");
            check(block(3000).size() == kBallTextureBytes &&
                      block(3160).size() == kBallTextureBytes,
                  "ball textures are 0x8100 bytes");

            // RCX 100 "poolemup": 0x18302 bytes = count, 256 colours,
            // inverse table (0x10000), weights (0x8000), as FUN_0041be40.
            const auto rcx = block(100);
            check(rcx.size() == 0x18302, "RCX 100 holds both blend tables");
            if (rcx.size() == 0x18302) {
                const auto* base = reinterpret_cast<const std::uint8_t*>(rcx.data());
                const std::span<const std::uint8_t> inverse(base + 770, 0x10000);
                const std::span<const std::uint8_t> weights(base + 770 + 0x10000,
                                                            0x8000);
                const auto w = [&](unsigned a, unsigned c) {
                    return static_cast<unsigned>(weights[(a * 256 + c) * 2]) |
                           (static_cast<unsigned>(weights[(a * 256 + c) * 2 + 1])
                            << 8);
                };
                check(w(0, 0) == 0 && w(63, 0) == 0xffdf,
                      "weights: alpha 0 is 0, white at alpha 63 is RGB565 0xffdf");
                check(inverse[w(63, 17)] == 17,
                      "inverse table maps colour 17 back to index 17");
            }
        }
    }

    if (failures == 0) {
        std::cout << "\nAll ball sprite tests passed.\n";
        return 0;
    }
    std::cout << "\n" << failures << " ball sprite test(s) failed.\n";
    return 1;
}
