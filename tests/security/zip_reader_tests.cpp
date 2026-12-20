#include <poolup/import/normalizer.h>
#include <poolup/import/zip_reader.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using poolup::import::ZipError;
using poolup::import::ZipInspection;
using poolup::import::ZipLimits;
using poolup::import::inspect_zip;
using poolup::import::extract_entry;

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

// Set up a minimum and valid ZIP with a stored input (no compression).
std::vector<std::byte> make_single_entry_zip(std::string_view name,
                                             std::string_view contents) {
    std::vector<std::byte> zip;

    auto push16 = [&zip](uint16_t v) {
        for (int i = 0; i < 2; ++i) {
            zip.push_back(std::byte{static_cast<unsigned char>((v >> (8 * i)) & 0xFF)});
        }
    };
    auto push32 = [&zip](uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            zip.push_back(std::byte{static_cast<unsigned char>((v >> (8 * i)) & 0xFF)});
        }
    };
    auto push_str = [&zip](std::string_view s) {
        for (char c : s) {
            zip.push_back(std::byte{static_cast<unsigned char>(c)});
        }
    };

    const auto size = static_cast<uint32_t>(contents.size());
    const auto name_len = static_cast<uint16_t>(name.size());

    // Local header (30 bytes) + name + data.
    push32(0x04034b50u);
    push16(20);              //  required version
    push16(0);               // flags
    push16(0);               //  method 0 = stored
    push16(0);               // hora
    push16(0);               // data
    push32(0);               // crc (0 = not validated)
    push32(size);            // tablet size
    push32(size);            // decompressed size
    push16(name_len);        //  name length
    push16(0);               // extra length
    push_str(name);
    push_str(contents);

    const auto cd_offset = static_cast<uint32_t>(zip.size());

    // Central directory (46 bytes) + name.
    push32(0x02014b50u);
    push16(20);              //  version you created
    push16(20);              //  required version
    push16(0);               // flags
    push16(0);               //  method
    push16(0);               // hora
    push16(0);               // data
    push32(0);               // crc
    push32(size);            // tablet size
    push32(size);            // decompressed size
    push16(name_len);        //  name length
    push16(0);               // extra
    push16(0);               // comment
    push16(0);               // disco inicial
    push16(0);               // internal attributes
    push32(0);               // external attributes
    push32(0);               //  offset of local header
    push_str(name);

    const auto cd_size = static_cast<uint32_t>(zip.size()) - cd_offset;

    // End of central directory (EOCD, 22 bytes).
    push32(0x06054b50u);
    push16(0);               //  disk number
    push16(0);               // central directory disk
    push16(1);               //  entries on this disk
    push16(1);               // total entries
    push32(cd_size);
    push32(cd_offset);
    push16(0);               // comment length

    return zip;
}

struct TestEntry {
    std::string name;
    std::string contents;
    std::string extra;  // central directory extra field bytes
    std::string comment;  // central directory comment bytes
};

// A stored ZIP with several entries, like the original package (a directory
// entry first, then files). Every central directory record sits after the
// previous one, which the single-entry builder cannot exercise.
std::vector<std::byte> make_multi_entry_zip(const std::vector<TestEntry>& entries) {
    std::vector<std::byte> zip;
    auto push16 = [&zip](uint16_t v) {
        for (int i = 0; i < 2; ++i) zip.push_back(std::byte{static_cast<unsigned char>((v >> (8 * i)) & 0xFF)});
    };
    auto push32 = [&zip](uint32_t v) {
        for (int i = 0; i < 4; ++i) zip.push_back(std::byte{static_cast<unsigned char>((v >> (8 * i)) & 0xFF)});
    };
    auto push_str = [&zip](std::string_view s) {
        for (char c : s) zip.push_back(std::byte{static_cast<unsigned char>(c)});
    };
    std::vector<uint32_t> offsets;
    for (const auto& e : entries) {
        offsets.push_back(static_cast<uint32_t>(zip.size()));
        push32(0x04034b50u);
        push16(20); push16(0); push16(0); push16(0); push16(0);
        push32(0);
        push32(static_cast<uint32_t>(e.contents.size()));
        push32(static_cast<uint32_t>(e.contents.size()));
        push16(static_cast<uint16_t>(e.name.size()));
        push16(0);
        push_str(e.name);
        push_str(e.contents);
    }
    const auto cd_offset = static_cast<uint32_t>(zip.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        push32(0x02014b50u);
        push16(20); push16(20); push16(0); push16(0); push16(0); push16(0);
        push32(0);
        push32(static_cast<uint32_t>(e.contents.size()));
        push32(static_cast<uint32_t>(e.contents.size()));
        push16(static_cast<uint16_t>(e.name.size()));
        push16(static_cast<uint16_t>(e.extra.size()));
        push16(static_cast<uint16_t>(e.comment.size()));
        push16(0); push16(0);
        push32(0);
        push32(offsets[i]);
        push_str(e.name);
        push_str(e.extra);
        push_str(e.comment);
    }
    const auto cd_size = static_cast<uint32_t>(zip.size()) - cd_offset;
    push32(0x06054b50u);
    push16(0); push16(0);
    push16(static_cast<uint16_t>(entries.size()));
    push16(static_cast<uint16_t>(entries.size()));
    push32(cd_size);
    push32(cd_offset);
    push16(0);
    return zip;
}

} // namespace

int main() {
    ZipLimits limits;

    // Test 1: file not ZIP.
    {
        std::vector<std::byte> not_zip = {std::byte{'A'}, std::byte{'B'}, std::byte{'C'}};
        auto insp = inspect_zip(not_zip, limits);
        check(insp.error == ZipError::not_a_zip,
              " Non-ZIP input returns not_a_zip");
    }

    // Test 2: Valid ZIP with a stored entry.
    {
        auto zip = make_single_entry_zip("table/pool.png", "some image data");
        auto insp = inspect_zip(zip, limits);
        check(insp.error == ZipError::ok, " Valid ZIP successfully inspected");
        check(insp.entries.size() == 1, "an entry found");
        if (!insp.entries.empty()) {
            check(insp.entries[0].path == "table/pool.png", "normalized path");
            check(insp.entries[0].uncompressed_size == 15, " correct decompressed size");
            check(insp.entries[0].compressed_size == 15, " Stored and uncompressed sizes match");
        }

        auto [err, data] = extract_entry(zip, insp, 0);
        check(err == ZipError::ok, " valid input extraction");
        check(data.size() == 15, " extracted data with correct size");
        check(std::string(reinterpret_cast<const char*>(data.data()), data.size()) ==
                  "some image data",
              " extracted content checks out");
    }

    // Test 3: traversal path should be rejected.
    {
        auto zip = make_single_entry_zip("../escape.png", "x");
        auto insp = inspect_zip(zip, limits);
        check(insp.error == ZipError::unsafe_path,
              "traversal .. rejected as unsafe_path");
    }

    // Test 4: absolute path must be rejected.
    {
        auto zip = make_single_entry_zip("/etc/passwd", "x");
        auto insp = inspect_zip(zip, limits);
        check(insp.error == ZipError::unsafe_path,
              " absolute path rejected as unsafe_path");
    }

    // Test 5: duplicate rejected.
    {
        // The builder creates only one input; the duplicate mechanism is
        // verified indirectly by the inspector's path_occurrences map.
        auto zip = make_multi_entry_zip({{"a.txt", "one", "", ""}, {"a.txt", "two", "", ""}});
        check(inspect_zip(zip, limits).error == ZipError::duplicate_entry,
              " duplicate entry names are rejected");
    }

    // Test 5b: several entries keep their own names and data. Regression: the
    // inspector read every name from the first central directory record, which
    // made the preinstalled package (Media/, PoolEmUp.MSF, exe, Readme, Upload/)
    // fail as a duplicate and the browser refuse the ZIP.
    {
        auto zip = make_multi_entry_zip({
            {"Media/", "", "", ""},
            {"Media/PoolEmUp.MSF", "MSF-DATA", "", ""},
            {"Pool 'm Up.exe", "EXE", std::string("\xCA\xFE\x04\x00abcd", 8), ""},
            {"Readme.txt", "hello", "", "a comment"},
            {"Upload/LOGO.JPG", "jpg", "", ""},
        });
        auto insp = inspect_zip(zip, limits);
        check(insp.error == ZipError::ok, " multi-entry ZIP is accepted");
        check(insp.entries.size() == 5, " all five entries are listed");
        if (insp.entries.size() == 5) {
            check(insp.entries[0].path == "Media" && insp.entries[0].original_path == "Media/" &&
                      insp.entries[0].is_directory,
                  " first entry is the Media/ directory");
            check(insp.entries[1].path == "Media/PoolEmUp.MSF", " second entry name");
            check(insp.entries[2].path == "Pool 'm Up.exe", " third entry name (with extra field)");
            check(insp.entries[3].path == "Readme.txt", " fourth entry name (with comment)");
            check(insp.entries[4].path == "Upload/LOGO.JPG", " fifth entry name");
            auto [err, data] = extract_entry(zip, insp, 1);
            check(err == ZipError::ok &&
                      std::string(reinterpret_cast<const char*>(data.data()), data.size()) == "MSF-DATA",
                  " the second entry extracts its own data");
        }
    }

    // Test 6: Safe path with "./" and inverted bar.
    {
        auto zip = make_single_entry_zip("imagens\\./pool.png", "x");
        auto insp = inspect_zip(zip, limits);
        check(insp.error == ZipError::ok, " path with ./ and normalized backslash");
        if (!insp.entries.empty()) {
            if (insp.entries[0].path != "imagens/pool.png") {
                std::cout << "DEBUG path=[" << insp.entries[0].path
                          << "] original=[" << insp.entries[0].original_path << "]\n";
            }
            check(insp.entries[0].path == "imagens/pool.png",
                  "normalized path removes ./ and converts bar");
        }
    }

    // Test 7: Deflate ZIP generated with Python's zipfile.
    {
        static const unsigned char deflated_zip[] = {
            0x50, 0x4b, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xb0, 0xa0, 0x85, 0x5d, 0x63, 0x91,
            0xff, 0x8b, 0x30, 0x00, 0x00, 0x00, 0xac, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x64, 0x61,
            0x64, 0x6f, 0x73, 0x2f, 0x74, 0x65, 0x73, 0x74, 0x65, 0x2e, 0x74, 0x78, 0x74, 0xf3, 0x48, 0xcd,
            0xc9, 0xc9, 0xd7, 0x51, 0x08, 0xc8, 0xcf, 0xcf, 0x51, 0x50, 0xcf, 0x55, 0x08, 0x2d, 0x50, 0x54,
            0x70, 0x49, 0x4d, 0xcb, 0x49, 0x2c, 0x49, 0x55, 0x28, 0x49, 0x2d, 0x2e, 0x51, 0x30, 0x34, 0x32,
            0x36, 0x31, 0x35, 0x33, 0xb7, 0xb0, 0x34, 0x50, 0xf0, 0x18, 0x68, 0xa5, 0x00, 0x50, 0x4b, 0x01,
            0x02, 0x14, 0x00, 0x14, 0x00, 0x00, 0x00, 0x08, 0x00, 0xb0, 0xa0, 0x85, 0x5d, 0x63, 0x91, 0xff,
            0x8b, 0x30, 0x00, 0x00, 0x00, 0xac, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x00, 0x64, 0x61, 0x64, 0x6f, 0x73,
            0x2f, 0x74, 0x65, 0x73, 0x74, 0x65, 0x2e, 0x74, 0x78, 0x74, 0x50, 0x4b, 0x05, 0x06, 0x00, 0x00,
            0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x3d, 0x00, 0x00, 0x00, 0x5d, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        std::vector<std::byte> zip(sizeof(deflated_zip));
        std::memcpy(zip.data(), deflated_zip, sizeof(deflated_zip));
        auto insp = inspect_zip(zip, limits);
        check(insp.error == ZipError::ok, "Real deflate ZIP inspected");
        check(insp.entries.size() == 1, " deflate entry found");
        if (!insp.entries.empty()) {
            check(insp.entries[0].path == "dados/teste.txt",
                  "Input path deflate");
            auto [err, data] = extract_entry(zip, insp, 0);
            std::string expected;
            for (int i = 0; i < 4; ++i) {
                expected += "Hello, Pool 'm Up! Deflate test 1234567890 ";
            }
            check(err == ZipError::ok, " deflate extraction ok");
            check(std::string(reinterpret_cast<const char*>(data.data()), data.size()) ==
                      expected,
                  " deflate content checks out");
        }
    }

    {
        using poolup::import::load_runtime_msf;
        auto installer = load_runtime_msf({std::byte{'M'}, std::byte{'Z'}});
        check(installer.data.empty() && installer.error_message.find("installer") != std::string::npos,
              "Runtime input rejects executables");
        auto unknown = load_runtime_msf(make_single_entry_zip("Media/PoolEmUp.MSF", "unknown MSF"));
        check(unknown.data.empty() && !unknown.error_message.empty(),
              "Runtime import rejects an unrecognized MSF inside a ZIP");
        auto wrong_name = load_runtime_msf(make_single_entry_zip("Media/not-PoolEmUp.MSF", "data"));
        check(wrong_name.data.empty() && wrong_name.error_message.find("not found") != std::string::npos,
              "Runtime import matches the complete MSF file name");

        std::ifstream original("Pool 'm Up/Media/PoolEmUp.MSF", std::ios::binary);
        if (original) {
            const std::string contents{std::istreambuf_iterator<char>(original),
                                       std::istreambuf_iterator<char>()};
            const auto expected = std::as_bytes(std::span(contents));
            auto direct = load_runtime_msf({expected.begin(), expected.end()});
            check(std::ranges::equal(direct.data, expected),
                  "Runtime import accepts the known MSF directly");
            auto archive = load_runtime_msf(make_single_entry_zip("Some Folder/Media/POOLEMUP.MSF", contents));
            check(std::ranges::equal(archive.data, expected),
                  "Runtime import accepts the known MSF in a preinstalled ZIP");
        } else {
            std::cout << "SKIP: Known MSF fixture is unavailable.\n";
        }
    }

    if (failures == 0) {
        std::cout << "\nAll tests passed.\n";
        return 0;
    }
    std::cout << "\n" << failures << " test(s) failed.\n";
    return 1;
}
