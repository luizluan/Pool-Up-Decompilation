// Hall of Fame table tests: FUN_00411940, FUN_00412270 and the code chain
// FUN_004154d0 -> FUN_004160c0 / FUN_004160f0 / FUN_004161b0 / FUN_00416270.

#include <poolup/game/high_score.h>

#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) {
        ++failures;
    }
}

std::string hex(const std::array<std::uint8_t, 16>& digest) {
    static const char* digits = "0123456789abcdef";
    std::string text;
    for (const std::uint8_t byte : digest) {
        text += digits[byte >> 4];
        text += digits[byte & 0xf];
    }
    return text;
}

std::vector<std::uint8_t> bytes(std::string_view text) {
    return std::vector<std::uint8_t>(text.begin(), text.end());
}

using poolup::game::highscore::Entry;
using poolup::game::highscore::Table;

// The transform of 0x416270 is plain MD5; only the initial state of
// 0x4160c0 differs. Standard vectors therefore validate it when the standard
// state is supplied.
void md5_tests() {
    namespace hs = poolup::game::highscore;
    check(hex(hs::md5_digest({}, hs::kMd5State)) ==
              "d41d8cd98f00b204e9800998ecf8427e",
          "MD5 of the empty message");
    check(hex(hs::md5_digest(bytes("abc"), hs::kMd5State)) ==
              "900150983cd24fb0d6963f7d28e17f72",
          "MD5 of \"abc\"");
    check(hex(hs::md5_digest(bytes("message digest"), hs::kMd5State)) ==
              "f96b697d7cb7938d525a2f31aaf161d0",
          "MD5 of \"message digest\"");
    std::string digits;
    for (int i = 0; i < 8; ++i) digits += "1234567890";
    check(hex(hs::md5_digest(bytes(digits), hs::kMd5State)) ==
              "57edf4a22be3c955ac49da2e2107b67a",
          "MD5 of the 80-digit vector");

    // Padding boundaries: 55/56 bytes switch to a second block, 63/64/65 cross
    // it. The pattern is byte i = (7i + 3) & 0xff.
    struct Boundary {
        int length;
        const char* digest;
    };
    const Boundary boundaries[] = {
        {55, "52c0e574e1198de5fe3f8f11440dcb1b"},
        {56, "46c9907fc908ee68b1e7b8e71286a518"},
        {63, "a62f6d59e837867693f042f5b8f5a236"},
        {64, "7160b8fb5e9e4023d549c3971fbaeead"},
        {65, "70bd662e7aefbda85a0f7244167b7897"},
        {80, "f5b2e38db29de5b31a296c40c74ec344"},
    };
    for (const auto& boundary : boundaries) {
        std::vector<std::uint8_t> data;
        for (int i = 0; i < boundary.length; ++i) {
            data.push_back(static_cast<std::uint8_t>((i * 7 + 3) & 0xff));
        }
        check(hex(hs::md5_digest(data, hs::kMd5State)) == boundary.digest,
              "MD5 padding boundary at " + std::to_string(boundary.length) +
                  " bytes");
    }

    // 0x4160c0 initial A = 0x76452301 and D = 0x10325467.
    check(hs::kPoolUpMd5State[0] == 0x76452301u &&
              hs::kPoolUpMd5State[1] == 0xefcdab89u &&
              hs::kPoolUpMd5State[2] == 0x98badcfeu &&
              hs::kPoolUpMd5State[3] == 0x10325467u,
          "the game's MD5 state differs from MD5 in A and D (0x4160c0)");
    check(hex(hs::md5_digest({})) == "22db77809887fb8942f8f8c853d3197a",
          "MD5 of the empty message with the game's state");
}

void code_tests() {
    namespace hs = poolup::game::highscore;
    check(hs::kCodeLength == 16, "the code is 16 characters (0x4126a1)");
    // The text is name + decimal(score) + decimal(games), XOR 0x51, MD5 with
    // the game's state, then digest % 26 + 'A' (0x412660..0x4126c2).
    check(hs::make_code("Lost Boys", 0, 0) == "MRKJXYBQMLLFLZXM",
          "default entry code (0x411940, \"Lost Boys\" 0 0)");
    check(hs::make_code("Player", 1000, 1) == "BZERXFPGVPPRKTYL",
          "code of Player 1000 1");
    check(hs::make_code("Player", 12345, 1) == "FFWINDBCJYNVZANR",
          "code of Player 12345 1");
    check(hs::make_code("A", 100, 1) == "SFJSUXVUWNJAANLZ",
          "code of A 100 1");
    check(hs::make_code("Player", -5, 2) == "SXBRDOYVSLFBUQPE",
          "negative score is written with a minus sign (0x42cb40)");
    check(hs::make_code("Player", 1000, 1) != hs::make_code("Player", 1000, 2),
          "the games counter is part of the code");
    check(hs::make_code("Player", 1000, 1) != hs::make_code("Player", 1001, 1),
          "the score is part of the code");
    check(hs::make_code("Player", 1000, 1) != hs::make_code("player", 1000, 1),
          "the name is part of the code, case-sensitive");
    for (const char c : hs::make_code("Player", 1000, 1)) {
        check(c >= 'A' && c <= 'Z', std::string("code letter in A-Z: ") + c);
    }
}

void table_tests() {
    namespace hs = poolup::game::highscore;
    {
        Table table;
        bool all_default = true;
        for (const Entry& entry : table.entries()) {
            all_default = all_default &&
                           entry.name == "Lost Boys" && entry.score == 0 &&
                           entry.games == 0 &&
                           entry.code == hs::make_code("Lost Boys", 0, 0);
        }
        check(all_default, "the constructor fills 8 default entries (0x411940)");
    }
    {
        Table table;
        check(table.insert("A", 100, 1) == 0,
              "a positive entry goes to the top");
        check(table.entry(0).name == "A" && table.entry(0).score == 100 &&
                  table.entry(0).games == 1 &&
                  table.entry(0).code == hs::make_code("A", 100, 1),
              "the inserted entry keeps name, score, games and code");
        check(table.insert("B", 200, 1) == 0,
              "a higher score at equal games goes first (0x4122bc)");
        check(table.insert("C", 50, 1) == 2,
              "a lower score at equal games goes after (0x4122ae)");
        check(table.entry(0).name == "B" && table.entry(1).name == "A" &&
                  table.entry(2).name == "C",
              "the table stays sorted by score");
        check(table.insert("D", 500, 2) == 0, "more games beat more score");
        check(table.insert("E", 500, 2) == 1,
              "an equal score and games goes after the existing entry");
    }
    {
        Table table;
        for (int i = 0; i < 8; ++i) {
            check(table.insert("P" + std::to_string(i), i + 1, 1) == 0,
                  "filling slot " + std::to_string(i));
        }
        check(table.insert("Low", 0, 1) == -1,
              "a full table rejects a lower entry (0x4122c9)");
        check(table.insert("High", 100, 1) == 0,
              "a full table still accepts a better entry");
        check(table.entry(hs::kSlots - 1).name == "P1",
              "the last entry (P0) is dropped by the shift");
    }
    {
        Table table;
        check(table.insert("Zero", 0, 0) == -1,
              "score 0 and games 0 are not better than the default entries");
        check(table.insert("OneGame", 0, 1) == 0,
              "one game is better than zero games even with score 0");
    }
    {
        Table table;
        check(table.insert_verified("A", 100, 1, hs::make_code("A", 100, 1)) ==
                  0,
              "a matching code is inserted (0x411b50)");
        check(table.insert_verified("B", 200, 1, "AAAAAAAAAAAAAAAA") == -1,
              "a wrong code is rejected");
        check(table.entry(0).name == "A", "the rejected entry changed nothing");
        check(table.insert_verified("B", 200, 1, hs::make_code("B", 200, 2)) ==
                  -1,
              "a code for other values is rejected");
    }
}

// poolemup.ini [HighScores]: FUN_00411b50 (load) and FUN_00411fc0 (save).
void ini_tests() {
    namespace hs = poolup::game::highscore;
    {
        Table table;
        const auto values = table.save_ini();
        check(values.size() == 1 && values.at("Count") == "0",
              "the default table writes only Count 0 (0x411fc0)");
    }
    Table table;
    (void)table.insert("A", 100, 1);
    (void)table.insert("B", 200, 2);
    const auto values = table.save_ini();
    check(values.at("Count") == "2", "Count is the number of played entries");
    check(values.at("Name0") == "B" && values.at("Score0") == "200" &&
              values.at("Dommelsch0") == "2" &&
              values.at("Code0") == hs::make_code("B", 200, 2),
          "rank 0 writes Name/Score/Dommelsch/Code");
    check(values.at("Name1") == "A" && values.at("Score1") == "100" &&
              values.at("Dommelsch1") == "1" &&
              values.at("Code1") == hs::make_code("A", 100, 1),
          "rank 1 writes its own keys");
    {
        Table loaded;
        check(loaded.load_ini(values) == 2, "load returns Count (0x411b50)");
        check(loaded.entries() == table.entries(),
              "save then load reproduces the table");
    }
    {
        auto tampered = values;
        tampered["Score0"] = "999";
        Table loaded;
        loaded.load_ini(tampered);
        check(loaded.entry(0).name == "A",
              "an entry with a wrong code is dropped, the next one still loads");
        check(loaded.entry(1).name == "Lost Boys",
              "only the verified entry was inserted");
    }
    {
        hs::IniSection empty;
        Table loaded;
        check(loaded.load_ini(empty) == 0 && loaded.entry(0).score == 0,
              "a missing Count reads 0 and changes nothing");
    }
    {
        // GetPrivateProfileStringA is limited to the 0x80 buffer: a longer
        // name is truncated before the code is computed.
        const std::string long_name(200, 'X');
        const std::string truncated = long_name.substr(0, hs::kIniStringLimit);
        hs::IniSection section;
        section["Count"] = "1";
        section["Name0"] = long_name;
        section["Score0"] = "5";
        section["Dommelsch0"] = "1";
        section["Code0"] = hs::make_code(truncated, 5, 1);
        Table loaded;
        loaded.load_ini(section);
        check(loaded.entry(0).name == truncated && loaded.entry(0).score == 5,
              "a name longer than 0x7f is truncated on load (0x42dd20)");
        section["Code0"] = hs::make_code(long_name, 5, 1);
        Table other;
        other.load_ini(section);
        check(other.entry(0).name == "Lost Boys",
              "the untruncated name's code does not match");
    }
    {
        // Integer keys are parsed like atoi (0x42ddb0).
        hs::IniSection section;
        section["Count"] = "1";
        section["Name0"] = "P";
        section["Score0"] = "-7";
        section["Dommelsch0"] = " 3xyz";
        section["Code0"] = hs::make_code("P", -7, 3);
        Table loaded;
        loaded.load_ini(section);
        check(loaded.entry(0).score == -7 && loaded.entry(0).games == 3,
              "Score/Dommelsch use atoi semantics");
    }
}

// The param_4 branch of 0x412270: replay files and their renumbering.
void replay_tests() {
    namespace hs = poolup::game::highscore;
    check(hs::replay_file_name(1) == "Games\\High01.game" &&
              hs::replay_file_name(8) == "Games\\High08.game" &&
              hs::replay_file_name(0) == "Games\\High00.game" &&
              hs::replay_file_name(12) == "Games\\High12.game",
          "replay file names are prefix + High + two digits + .game");
    check(hs::replay_file_name(3, "Replays\\") == "Replays\\High03.game",
          "the caller can replace the Games\\ prefix (param_5)");

    using Kind = hs::ReplayFileOp::Kind;
    {
        const auto ops = hs::replay_insert_ops(7, "new.game");
        check(ops.size() == 2, "rank 7 only replaces the last file");
        check(ops[0] == hs::ReplayFileOp{Kind::Remove, "Games\\High08.game", {}},
              "the old last replay is removed");
        check(ops[1] == hs::ReplayFileOp{Kind::Rename, "new.game",
                                        "Games\\High08.game"},
              "the new replay takes its place");
    }
    {
        const auto ops = hs::replay_insert_ops(0, "new.game");
        check(ops.size() == 2 * 7 + 2, "rank 0 shifts files 1..7 down");
        check(ops[0] == hs::ReplayFileOp{Kind::Remove, "Games\\High08.game", {}} &&
                  ops[1] == hs::ReplayFileOp{Kind::Rename, "Games\\High07.game",
                                            "Games\\High08.game"},
              "the shift starts at the last slot");
        check(ops[ops.size() - 4] ==
                  hs::ReplayFileOp{Kind::Remove, "Games\\High02.game", {}} &&
                  ops[ops.size() - 3] ==
                  hs::ReplayFileOp{Kind::Rename, "Games\\High01.game",
                                   "Games\\High02.game"},
              "the shift ends at slot 1");
        check(ops[ops.size() - 2] ==
                  hs::ReplayFileOp{Kind::Remove, "Games\\High01.game", {}} &&
                  ops.back() == hs::ReplayFileOp{Kind::Rename, "new.game",
                                                "Games\\High01.game"},
              "the new replay is moved to rank 0 after the ini save");
    }
    {
        const auto ops = hs::replay_insert_ops(3, "new.game");
        check(ops[0] == hs::ReplayFileOp{Kind::Remove, "Games\\High08.game", {}} &&
                  ops[6] == hs::ReplayFileOp{Kind::Remove, "Games\\High05.game", {}},
              "only slots above the rank are shifted");
        check(ops[ops.size() - 2] ==
                  hs::ReplayFileOp{Kind::Remove, "Games\\High04.game", {}} &&
                  ops.back() == hs::ReplayFileOp{Kind::Rename, "new.game",
                                                "Games\\High04.game"},
              "the inserted rank uses rank + 1");
    }
}

// Text form of the section kept in a key/value host.
void section_text_tests() {
    namespace hs = poolup::game::highscore;
    const hs::IniSection values{
        {"Count", "2"}, {"Name0", "A=B"}, {"Score0", "10"}};
    const std::string text = poolup::ini::format(values);
    check(text == "Count=2\nName0=A=B\nScore0=10\n",
          "one Key=Value line per entry");
    check(poolup::ini::parse(text) == values,
          "the section text round-trips");
    const auto parsed =
        poolup::ini::parse("A=1\r\n\r\nB=x=y\nnoequals\nC=\n");
    check(parsed.at("A") == "1" && parsed.at("B") == "x=y" && parsed.at("C").empty(),
          "CRLF, empty lines and values with = are handled");
    check(!parsed.contains("noequals"), "a line without = is ignored");
    check(poolup::ini::value(parsed, "A") == 1 &&
              poolup::ini::value(parsed, "missing", 7) == 7 &&
              poolup::ini::value(parsed, "B") == 0,
          "integer values use atoi with a fallback (0x42ddb0)");
}

} // namespace

int main() {
    md5_tests();
    code_tests();
    table_tests();
    ini_tests();
    replay_tests();
    section_text_tests();

    if (failures != 0) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All high score tests passed\n";
    return 0;
}
