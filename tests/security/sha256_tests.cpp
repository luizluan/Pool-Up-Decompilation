// SHA-256 regression tests (FIPS 180-4 / official vectors).
//
// History: the `sha256_k` table was implemented by repeating the first 8
// constants instead of the 64 real constants, which went unnoticed until
// that package validation would fail. These vectors take this error.

#include "normalizer.h"

#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using poolup::import::internal::sha256_hex;

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) ++failures;
}

std::string hash_of(std::string_view input) {
    std::vector<std::byte> v(input.size());
    std::memcpy(v.data(), input.data(), input.size());
    return sha256_hex(v);
}

} // namespace

int main() {
    // Official vectors of FIPS 180-4 / RFC 6234.
    check(hash_of("") ==
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          " Empty string SHA-256");

    check(hash_of("abc") ==
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256 de \"abc\" (48 bits)");

    check(hash_of(
              "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "448-bit SHA-256 (2 blocks)");

    // 1,000,000 'a': 64+ block padding exercise and bit count.
    {
        std::string million(1'000'000, 'a');
        check(hash_of(million) ==
                  "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
              "SHA-256 of 1,000,000 'a' (8 blocks+)");
    }

    // Size exactly at the padding border (55/56/64 bytes).
    check(hash_of(std::string(55, 'a')) ==
              "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318",
          "SHA-256 of 55 bytes (last without extra block)");
    check(hash_of(std::string(56, 'a')) ==
              "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a",
          "SHA-256 of 56 bytes (first with extra padding block)");
    check(hash_of(std::string(64, 'a')) ==
              "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb",
          "64-byte SHA-256 (exact multiple block)");

    // The MSF of the game: hash registered in spec needs to be played.
    // (Read from file not to depend on versioned assets.)
    {
        std::ifstream f("Pool 'm Up/Media/PoolEmUp.MSF", std::ios::binary);
        if (f) {
            std::string raw{std::istreambuf_iterator<char>(f), {}};
            std::vector<std::byte> v(raw.size());
            std::memcpy(v.data(), raw.data(), raw.size());
            check(sha256_hex(v) ==
                      "33441825bb32b3aa86b0a373fa70d8b5222c9c20b4ed27cc18200b644452ef5d",
                  "SHA-256 do PoolEmUp.MSF == hash do spec");
        } else {
            std::cout << " SKIP: Missing PoolEmUp.MSF (expected in IC without assets)\n";
        }
    }

    if (failures == 0) {
        std::cout << "\nAll tests passed.\n";
        return 0;
    }
    std::cout << "\n" << failures << " test(s) failed.\n";
    return 1;
}
