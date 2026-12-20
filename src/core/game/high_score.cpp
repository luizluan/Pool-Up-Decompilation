// Hall of Fame table: FUN_00411940, FUN_00411b50, FUN_00412270, the code
// chain FUN_004154d0 -> FUN_004160c0 / FUN_004160f0 / FUN_004161b0 /
// FUN_00416270.

#include <poolup/game/high_score.h>

#include <array>
#include <cstddef>
#include <vector>

namespace poolup::game::highscore {
namespace {

// T[i] = floor(2^32 * abs(sin(i + 1))), the constants of 0x416270.
constexpr std::array<std::uint32_t, 64> kRoundConstant{
    0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu, 0xf57c0fafu,
    0x4787c62au, 0xa8304613u, 0xfd469501u, 0x698098d8u, 0x8b44f7afu,
    0xffff5bb1u, 0x895cd7beu, 0x6b901122u, 0xfd987193u, 0xa679438eu,
    0x49b40821u, 0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
    0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u, 0x21e1cde6u,
    0xc33707d6u, 0xf4d50d87u, 0x455a14edu, 0xa9e3e905u, 0xfcefa3f8u,
    0x676f02d9u, 0x8d2a4c8au, 0xfffa3942u, 0x8771f681u, 0x6d9d6122u,
    0xfde5380cu, 0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
    0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u, 0xd9d4d039u,
    0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u, 0xf4292244u, 0x432aff97u,
    0xab9423a7u, 0xfc93a039u, 0x655b59c3u, 0x8f0ccc92u, 0xffeff47du,
    0x85845dd1u, 0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
    0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u};

constexpr std::array<int, 64> kRotation{
    7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
    5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
    4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
    6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};

constexpr std::uint32_t rotate_left(std::uint32_t value, int bits) noexcept {
    return (value << bits) | (value >> (32 - bits));
}

std::string profile_string(const IniSection& values, const std::string& key) {
    const auto it = values.find(key);
    if (it == values.end()) {
        return {};
    }
    // GetPrivateProfileStringA with a 0x80 buffer.
    return it->second.substr(0, kIniStringLimit);
}

void transform(std::array<std::uint32_t, 4>& state,
               const std::uint8_t* block) noexcept {
    std::array<std::uint32_t, 16> message{};
    for (std::size_t i = 0; i < message.size(); ++i) {
        message[i] = static_cast<std::uint32_t>(block[i * 4]) |
                     (static_cast<std::uint32_t>(block[i * 4 + 1]) << 8) |
                     (static_cast<std::uint32_t>(block[i * 4 + 2]) << 16) |
                     (static_cast<std::uint32_t>(block[i * 4 + 3]) << 24);
    }
    std::uint32_t a = state[0];
    std::uint32_t b = state[1];
    std::uint32_t c = state[2];
    std::uint32_t d = state[3];
    for (int i = 0; i < 64; ++i) {
        std::uint32_t f = 0;
        int g = 0;
        if (i < 16) {
            f = (b & c) | (~b & d);
            g = i;
        } else if (i < 32) {
            f = (d & b) | (~d & c);
            g = (5 * i + 1) % 16;
        } else if (i < 48) {
            f = b ^ c ^ d;
            g = (3 * i + 5) % 16;
        } else {
            f = c ^ (b | ~d);
            g = (7 * i) % 16;
        }
        f += a + kRoundConstant[static_cast<std::size_t>(i)] +
             message[static_cast<std::size_t>(g)];
        a = d;
        d = c;
        c = b;
        b += rotate_left(f, kRotation[static_cast<std::size_t>(i)]);
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}

} // namespace

std::array<std::uint8_t, 16> md5_digest(
    std::span<const std::uint8_t> data,
    std::array<std::uint32_t, 4> state) {
    // 0x4161b0: pad with 0x80 and zeroes up to 56 mod 64 (DAT_0045f4b4),
    // then the 64-bit bit length little-endian.
    std::vector<std::uint8_t> message(data.begin(), data.end());
    message.push_back(0x80);
    while (message.size() % 64 != 56) {
        message.push_back(0);
    }
    const auto bits = static_cast<std::uint64_t>(data.size()) * 8;
    for (int i = 0; i < 8; ++i) {
        message.push_back(static_cast<std::uint8_t>(bits >> (8 * i)));
    }
    for (std::size_t offset = 0; offset < message.size(); offset += 64) {
        transform(state, message.data() + offset);
    }
    std::array<std::uint8_t, 16> digest{};
    for (std::size_t word = 0; word < state.size(); ++word) {
        for (int byte = 0; byte < 4; ++byte) {
            digest[word * 4 + static_cast<std::size_t>(byte)] =
                static_cast<std::uint8_t>(state[word] >> (8 * byte));
        }
    }
    return digest;
}

std::string make_code(std::string_view name, int score, int games) {
    // 0x412270 / 0x411940: copy the name into a string, then append the
    // numbers in decimal (0x42cb40, no separators).
    std::string text(name);
    text += std::to_string(score);
    text += std::to_string(games);
    // XOR every byte with 0x51 before hashing.
    std::vector<std::uint8_t> bytes(text.begin(), text.end());
    for (auto& byte : bytes) {
        byte ^= 0x51;
    }
    const auto digest = md5_digest(bytes);
    // 0x4126b2: digest[i] % 0x1a + 'A' for 16 characters.
    std::string code(static_cast<std::size_t>(kCodeLength), 'A');
    for (int i = 0; i < kCodeLength; ++i) {
        code[static_cast<std::size_t>(i)] = static_cast<char>(
            digest[static_cast<std::size_t>(i)] % 0x1a + 0x41);
    }
    return code;
}

std::string replay_file_name(int number, std::string_view prefix) {
    // 0x412270: prefix + "High" + two digits + ".game" (the digits are
    // (number / 10) % 10 and number % 10).
    std::string name(prefix);
    name += "High";
    name += static_cast<char>('0' + (number / 10) % 10);
    name += static_cast<char>('0' + number % 10);
    name += ".game";
    return name;
}

std::vector<ReplayFileOp> replay_insert_ops(int rank, std::string_view new_file,
                                            std::string_view prefix) {
    std::vector<ReplayFileOp> ops;
    // 0x412316: i from 7 down to rank + 1.
    for (int i = kSlots - 1; i > rank; --i) {
        ops.push_back({ReplayFileOp::Kind::Remove, replay_file_name(i + 1, prefix),
                       {}});
        ops.push_back({ReplayFileOp::Kind::Rename, replay_file_name(i, prefix),
                       replay_file_name(i + 1, prefix)});
    }
    // 0x41270b: after the ini save.
    ops.push_back({ReplayFileOp::Kind::Remove, replay_file_name(rank + 1, prefix),
                   {}});
    ops.push_back({ReplayFileOp::Kind::Rename, std::string(new_file),
                   replay_file_name(rank + 1, prefix)});
    return ops;
}

Table::Table() {
    // 0x411940: FUN_00436b41(+0x00, 0x14, 8) and (+0xe0, 0x14, 8), then each
    // slot gets "Lost Boys", 0, 0 and its code.
    const std::string code = make_code(kDefaultName, 0, 0);
    for (auto& entry : entries_) {
        entry.name = std::string(kDefaultName);
        entry.score = 0;
        entry.games = 0;
        entry.code = code;
    }
}

// 0x412850: for a rank below 8, assigns the name and recomputes the entry
// code with 0x413350 from the name, the score (+0xa0) and the games (+0xc0).
void Table::rename(int rank, std::string_view name) {
    if (rank < 0 || rank >= kSlots) return;
    Entry& entry = entries_[static_cast<std::size_t>(rank)];
    entry.name = std::string(name);
    entry.code = make_code(entry.name, entry.score, entry.games);
}

int Table::insert(std::string_view name, int score, int games) {
    // 0x4122a3: skip while games >= entry.games, or games equal and
    // score >= entry.score (signed jg/jne).
    int rank = 0;
    while (rank < kSlots) {
        const Entry& entry = entries_[static_cast<std::size_t>(rank)];
        if (games > entry.games) break;
        if (games == entry.games && score > entry.score) break;
        ++rank;
    }
    if (rank >= kSlots) {
        return -1;  // 0x4122c9
    }
    // 0x412316: shift entry i-1 into i from the last slot down to the rank.
    for (int i = kSlots - 1; i > rank; --i) {
        entries_[static_cast<std::size_t>(i)] =
            entries_[static_cast<std::size_t>(i - 1)];
    }
    Entry& entry = entries_[static_cast<std::size_t>(rank)];
    entry.name = std::string(name);
    entry.score = score;
    entry.games = games;
    entry.code = make_code(entry.name, score, games);
    return rank;
}

int Table::insert_verified(std::string_view name, int score, int games,
                           std::string_view code) {
    // 0x411b50: FUN_0042c940(stored, computed) must be true.
    if (code != make_code(name, score, games)) {
        return -1;
    }
    return insert(name, score, games);
}

int Table::load_ini(const IniSection& values) {
    // 0x411b50: Count first, then each index in order. The original loops
    // Count times without capping it at 8; insert rejects the rest.
    const int count = ini::value(values, kIniCount);
    for (int i = 0; i < count; ++i) {
        const std::string suffix = std::to_string(i);
        const std::string name = profile_string(values, "Name" + suffix);
        const int score = ini::value(values, "Score" + suffix);
        const int games = ini::value(values, "Dommelsch" + suffix);
        const std::string code = profile_string(values, "Code" + suffix);
        (void)insert_verified(name, score, games, code);
    }
    return count;
}

IniSection Table::save_ini() const {
    // 0x411fc0: entries while games > 0 and index < 8, then Count.
    IniSection values;
    int i = 0;
    while (i < kSlots && entries_[static_cast<std::size_t>(i)].games > 0) {
        const Entry& entry = entries_[static_cast<std::size_t>(i)];
        const std::string suffix = std::to_string(i);
        values["Name" + suffix] = entry.name;
        values["Score" + suffix] = std::to_string(entry.score);
        values["Dommelsch" + suffix] = std::to_string(entry.games);
        values["Code" + suffix] = entry.code;
        ++i;
    }
    values[std::string(kIniCount)] = std::to_string(i);
    return values;
}

} // namespace poolup::game::highscore
