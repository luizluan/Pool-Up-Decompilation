#ifndef POOLUP_GAME_HIGH_SCORE_H
#define POOLUP_GAME_HIGH_SCORE_H

// ============================================================================
// Hall of Fame table — port of the hi-score object and its sorted insert.
//
// FUN_00411940 @0x411940 — constructor: eight std::string names at +0x00,
//                          eight scores at +0xa0, eight "Dommelsch" counters
//                          at +0xc0 and eight std::string codes at +0xe0
//                          (all 0x14-byte MSVC6 strings), then 0x411b50.
// FUN_00411b50 @0x411b50 — loads poolemup.ini [HighScores] Name/Score/
//                          Dommelsch/Code/Count and keeps an entry only when
//                          its stored code matches the computed one.
// FUN_00411fc0 @0x411fc0 — writes the same keys back.
// FUN_00412270 @0x412270 — sorted insert; returns the rank (0-based) or -1
//                          when the table is full. The param_4 branch (the
//                          "Games\HighNN.game" files) is not ported.
// FUN_00409c90 @0x409c90 — at game over: insert("Player", points, 1) when
//                          points > 0, then post events 0x63 and, when the
//                          rank is valid, 0x62.
//
// The code is an anti-tamper checksum: the text name + decimal(score) +
// decimal(games) is XORed with 0x51 and hashed with the game's MD5 variant
// (FUN_004160c0 init, FUN_004160f0 update, FUN_004161b0 final, FUN_00416270
// transform); each of the 16 digest bytes becomes digest % 26 + 'A'.
// The only deviation from MD5 is the initial state: A = 0x76452301 and
// D = 0x10325467 instead of 0x67452301 and 0x10325476.
// ============================================================================

#include <poolup/ini.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace poolup::game::highscore {

// 0x411940: eight slots (0x14-byte strings, 8 x 4 score bytes, 8 x 4
// counter bytes, 8 x 0x14 code bytes).
inline constexpr int kSlots = 8;
// 0x411940: every empty slot starts as this name with score and games 0.
inline constexpr std::string_view kDefaultName = "Lost Boys";
// Digest length of the code (0x4126a1: resize(0x10)).
inline constexpr int kCodeLength = 16;

// poolemup.ini [HighScores]: the keys of 0x411b50 (read) and 0x411fc0
// (write). Per index: Name<i>, Score<i>, Dommelsch<i>, Code<i>; plus Count.
inline constexpr std::string_view kIniSection = "HighScores";
inline constexpr std::string_view kIniCount = "Count";
// GetPrivateProfileStringA is called with a 0x80 buffer (0x42dd20), so a
// loaded string is at most 0x7f characters; the integer keys go through a
// 0x20 buffer and atoi (0x42ddb0).
inline constexpr std::size_t kIniStringLimit = 0x7f;
// Key/value contents of the section, as a profile API returns them.
using IniSection = ini::Section;
// Storage key of the section text in the port. The original keeps the
// section in poolemup.ini, which the key mirrors.
inline constexpr std::string_view kIniStorageKey = "poolemup.ini/HighScores";

struct Entry {
    std::string name;   // +0x00
    int score = 0;      // +0xa0
    int games = 0;      // +0xc0, "Dommelsch" in poolemup.ini
    std::string code;   // +0xe0

    bool operator==(const Entry&) const = default;
};

// The initial MD5 state of 0x4160c0 (A and D differ from MD5).
inline constexpr std::array<std::uint32_t, 4> kPoolUpMd5State{
    0x76452301u, 0xefcdab89u, 0x98badcfeu, 0x10325467u};
// Standard MD5 state, for the reference vectors that validate the transform.
inline constexpr std::array<std::uint32_t, 4> kMd5State{
    0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u};

// MD5 (0x4160c0/0x4160f0/0x4161b0/0x416270) with a configurable initial
// state; the digest is 16 bytes in the usual little-endian order.
[[nodiscard]] std::array<std::uint8_t, 16> md5_digest(
    std::span<const std::uint8_t> data,
    std::array<std::uint32_t, 4> state = kPoolUpMd5State);

// FUN_004154d0: code of an entry (see the header comment).
[[nodiscard]] std::string make_code(std::string_view name, int score,
                                    int games);

// 0x412270 with param_4 != 0: per-rank replay files "Games\HighNN.game",
// NN the rank in two digits (0-based rank r uses r + 1). `prefix` replaces
// "Games\" when the caller passes one (param_5).
inline constexpr std::string_view kReplayPrefix = "Games\\";
[[nodiscard]] std::string replay_file_name(
    int number, std::string_view prefix = kReplayPrefix);

// A file operation of the insert branch: delete `from` (Remove) or rename
// `from` to `to` (Rename), in the order the original runs them.
struct ReplayFileOp {
    enum class Kind { Remove, Rename };
    Kind kind = Kind::Remove;
    std::string from;
    std::string to;

    bool operator==(const ReplayFileOp&) const = default;
};

// The operations of the insert branch after a successful insert at `rank`:
// for i = 7 down to rank + 1, remove High(i+1) and rename High(i) to
// High(i+1); then remove High(rank+1) and rename `new_file` to it. The
// original saves the ini (0x411fc0) between the two groups.
[[nodiscard]] std::vector<ReplayFileOp> replay_insert_ops(
    int rank, std::string_view new_file,
    std::string_view prefix = kReplayPrefix);

class Table {
public:
    // 0x411940: eight entries named "Lost Boys" with score and games 0 and
    // their codes. Entries loaded from the ini replace them through insert.
    Table();

    // 0x412270 (param_4 == 0): insert sorted by games and then score, both
    // descending; an entry equal in both keys goes after the existing ones.
    // Returns the 0-based rank, or -1 when the table is full.
    int insert(std::string_view name, int score, int games);

    // 0x412850: sets the name of entry `rank` (0..7) and recomputes its code.
    void rename(int rank, std::string_view name);

    // 0x411b50: insert only when `code` equals the code of the entry.
    // Returns the rank, or -1 for a bad code or a full table.
    int insert_verified(std::string_view name, int score, int games,
                        std::string_view code);

    // 0x411b50: reads Count and, for each index, the four keys. Strings are
    // truncated to 0x7f characters and integers parsed like atoi. An entry is
    // inserted only when its code matches. Returns Count (0 when absent).
    int load_ini(const IniSection& values);

    // 0x411fc0: the keys to write. The loop stops at the first entry whose
    // games counter is 0 (the default entries), so Count is the number of
    // leading played entries.
    [[nodiscard]] IniSection save_ini() const;

    [[nodiscard]] const std::array<Entry, kSlots>& entries() const noexcept {
        return entries_;
    }
    [[nodiscard]] const Entry& entry(int rank) const {
        return entries_[static_cast<std::size_t>(rank)];
    }

private:
    std::array<Entry, kSlots> entries_{};
};

} // namespace poolup::game::highscore

#endif // POOLUP_GAME_HIGH_SCORE_H
