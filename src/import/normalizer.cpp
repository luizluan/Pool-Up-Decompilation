#include <poolup/import/normalizer.h>
#include <poolup/import/zip_reader.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace poolup::import {
namespace {

// ============================================================================
// SHA-256 pure implementation (without external dependencies)
// ============================================================================

// SHA-256 Constants K (FIPS 180-4, fractions of 64 cubic roots
// first cousins) are NOT periodic: reapplying the first 8 values (such as
// the code did before) breaks all reference vectors, including the void.
constexpr std::array<uint32_t, 64> sha256_k = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

[[nodiscard]] uint32_t rotr(uint32_t x, uint32_t n) noexcept {
    return (x >> n) | (x << (32 - n));
}

std::string sha256_hex_impl(std::span<const std::byte> data) {
    uint32_t h0 = 0x6a09e667, h1 = 0xbb67ae85, h2 = 0x3c6ef372, h3 = 0xa54ff53a,
             h4 = 0x510e527f, h5 = 0x9b05688c, h6 = 0x1f83d9ab, h7 = 0x5be0cd19;

    const size_t original_bits = data.size() * 8;

    // Fill: 0x80, then zeros, then bit length (big-endian).
    std::vector<std::byte> msg(data.begin(), data.end());
    msg.push_back(std::byte{0x80});
    while ((msg.size() % 64) != 56) {
        msg.push_back(std::byte{0});
    }
    for (int i = 7; i >= 0; --i) {
        msg.push_back(std::byte{static_cast<unsigned char>(
            (original_bits >> (i * 8)) & 0xFF)});
    }

    for (size_t i = 0; i < msg.size(); i += 64) {
        std::array<uint32_t, 64> w{};
        for (int j = 0; j < 16; ++j) {
            w[j] = (static_cast<uint32_t>(msg[i + j * 4]) << 24) |
                   (static_cast<uint32_t>(msg[i + j * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(msg[i + j * 4 + 2]) << 8) |
                   static_cast<uint32_t>(msg[i + j * 4 + 3]);
        }
        for (int j = 16; j < 64; ++j) {
            uint32_t s0 = rotr(w[j - 15], 7) ^ rotr(w[j - 15], 18) ^ (w[j - 15] >> 3);
            uint32_t s1 = rotr(w[j - 2], 17) ^ rotr(w[j - 2], 19) ^ (w[j - 2] >> 10);
            w[j] = w[j - 16] + s0 + w[j - 7] + s1;
        }

        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4, f = h5, g = h6, h = h7;
        for (int j = 0; j < 64; ++j) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ (~e & g);
            uint32_t temp1 = h + S1 + ch + sha256_k[j] + w[j];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = S0 + maj;

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }
        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
        h5 += f;
        h6 += g;
        h7 += h;
    }

    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (uint32_t v : {h0, h1, h2, h3, h4, h5, h6, h7}) {
        for (int i = 24; i >= 0; i -= 8) {
            oss << std::setw(2) << static_cast<unsigned>((v >> i) & 0xFF);
        }
    }
    return oss.str();
}

} // namespace

namespace internal {

std::string sha256_hex(std::span<const std::byte> data) {
    return sha256_hex_impl(data);
}

std::optional<size_t> find_path_string(
    std::span<const std::byte> data,
    std::string_view path) {
    // Search for the exact string in the bytes (ignore for Windows paths).
    std::string haystack(reinterpret_cast<const char*>(data.data()), data.size());
    std::string needle(path);

    auto pos = haystack.find(needle);
    if (pos != std::string::npos) return pos;

    // Tenta case-insensitive.
    std::string hay_lower = haystack;
    std::string needle_lower = needle;
    std::transform(hay_lower.begin(), hay_lower.end(), hay_lower.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    std::transform(needle_lower.begin(), needle_lower.end(), needle_lower.begin(),
                   [](unsigned char c) { return std::tolower(c); });

    pos = hay_lower.find(needle_lower);
    if (pos != std::string::npos) return pos;

    return std::nullopt;
}

} // namespace internal

RuntimeMsf load_runtime_msf(std::vector<std::byte> input) {
    if (input.size() < 2) {
        return {{}, "The selected file is empty or incomplete."};
    }
    if (input[0] == std::byte{'M'} && input[1] == std::byte{'Z'}) {
        return {{}, "Select a preinstalled ZIP or PoolEmUp.MSF instead of an installer."};
    }
    if (!(input[0] == std::byte{'P'} && input[1] == std::byte{'K'})) {
        if (internal::sha256_hex(input) == KnownHashes::msf_sha256) {
            return {std::move(input), {}};
        }
        return {{}, "The selected file is not the supported PoolEmUp.MSF."};
    }

    const auto inspection = inspect_zip(input);
    if (inspection.error != ZipError::ok) {
        return {{}, "The selected ZIP could not be opened. " + inspection.error_message};
    }
    std::optional<std::size_t> msf_index;
    for (std::size_t i = 0; i < inspection.entries.size(); ++i) {
        const auto& entry = inspection.entries[i];
        if (entry.is_directory) {
            continue;
        }
        std::string path = entry.path;
        std::ranges::transform(path, path.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (path != "poolemup.msf" && !path.ends_with("/poolemup.msf")) {
            continue;
        }
        if (msf_index) {
            return {{}, "The ZIP contains more than one PoolEmUp.MSF."};
        }
        msf_index = i;
    }
    if (!msf_index) {
        return {{}, "PoolEmUp.MSF was not found in the ZIP."};
    }
    auto [error, data] = extract_entry(input, inspection, *msf_index);
    if (error != ZipError::ok) {
        return {{}, "PoolEmUp.MSF could not be read from the ZIP."};
    }
    if (internal::sha256_hex(data) != KnownHashes::msf_sha256) {
        return {{}, "The ZIP does not contain the supported PoolEmUp.MSF."};
    }
    RuntimeMsf result{std::move(data), {}, {}};

    // Optional: the executable next to Media/ (cursor resources).
    std::optional<std::size_t> exe_index;
    bool exe_duplicate = false;
    for (std::size_t i = 0; i < inspection.entries.size(); ++i) {
        const auto& entry = inspection.entries[i];
        if (entry.is_directory) {
            continue;
        }
        std::string path = entry.path;
        std::ranges::transform(path, path.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (path != "pool 'm up.exe" && !path.ends_with("/pool 'm up.exe")) {
            continue;
        }
        if (exe_index) {
            exe_duplicate = true;
        }
        exe_index = i;
    }
    if (exe_index && !exe_duplicate) {
        auto [exe_error, exe] = extract_entry(input, inspection, *exe_index);
        if (exe_error == ZipError::ok &&
            internal::sha256_hex(exe) == KnownHashes::exe_sha256) {
            result.executable = std::move(exe);
        }
    }
    return result;
}

RuntimeMsf load_runtime_executable(std::vector<std::byte> input) {
    if (internal::sha256_hex(input) != KnownHashes::exe_sha256) {
        return {{}, "The executable is not the supported Pool 'm Up.exe.", {}};
    }
    return {std::move(input), {}, {}};
}

NormalizedPackage normalize_package(
    std::span<const std::byte> package_data,
    const std::string& source_file,
    const std::string& source_format) {
    NormalizedPackage result;
    result.success = false;

    result.manifest.source_file = source_file;
    result.manifest.source_format = source_format;
    result.manifest.source_size = package_data.size();
    result.manifest.source_sha256 = internal::sha256_hex(package_data);

    // Expected paths within the package.
    const std::vector<std::string> exe_paths = {
        "Pool 'm Up.exe",
        "PoolEmUp.exe",
        "poolmup.exe",
        "pool.exe",
        "Media/Pool 'm Up.exe",
        "Pool 'm Up/Pool 'm Up.exe",
    };
    const std::vector<std::string> msf_paths = {
        "Media/PoolEmUp.MSF",
        "PoolEmUp.MSF",
        "media/poolemup.msf",
        "Pool 'm Up/Media/PoolEmUp.MSF",
    };

    // For a pre-installed ZIP, the files are directly in the package.
    // For an extracted setup, the files may be in subdirectories.
    // We looked for the file names in the raw data.

    std::optional<size_t> exe_offset;
    std::optional<size_t> msf_offset;
    std::string found_exe_path;
    std::string found_msf_path;

    // First attempt: direct search for the path names.
    for (const auto& p : exe_paths) {
        auto found = internal::find_path_string(package_data, p);
        if (found) {
            exe_offset = found;
            found_exe_path = p;
            break;
        }
    }
    for (const auto& p : msf_paths) {
        auto found = internal::find_path_string(package_data, p);
        if (found) {
            msf_offset = found;
            found_msf_path = p;
            break;
        }
    }

    // If you couldn't find it by direct route, we'd just look for the file name.
    if (!exe_offset) {
        for (const auto& name : {
                 "Pool 'm Up.exe",
                 "PoolEmUp.exe",
                 "poolmup.exe",
             }) {
            auto found = internal::find_path_string(package_data, name);
            if (found) {
                exe_offset = found;
                found_exe_path = name;
                break;
            }
        }
    }
    if (!msf_offset) {
        auto found = internal::find_path_string(package_data, "PoolEmUp.MSF");
        if (found) {
            msf_offset = found;
            found_msf_path = "PoolEmUp.MSF";
        }
    }

    // Note: Search for string in raw data finds the File Name,
    // not necessarily the beginning of the file data. To extract correctly,
    // We would need to parse the structure of the ZIP/setup.
    // In this implementation, we mark as a complete extraction pending via ZIP reader.
    // exe_data and msf_data will be empty until ZIP reader supports deflate
    // and we can locate the actual offsets of the data.

    result.manifest.exe_path_inside = found_exe_path;
    result.manifest.msf_path_inside = found_msf_path;

    if (!exe_offset) {
        result.error_message = " Pool 'm Up.exe not found in package";
        return result;
    }
    if (!msf_offset) {
        result.error_message = "Media/PoolEmUp.MSF not found in package";
        return result;
    }

    // We mark as partial success: the files were located by name,
    // but data extraction requires complete reading of the ZIP structure.
    result.success = true;
    result.manifest.hash_match_known = false; // It will be updated after data extraction

    return result;
}

} // namespace poolup::import
