#ifndef POOLUP_IMPORT_NORMALIZER_H
#define POOLUP_IMPORT_NORMALIZER_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace poolup::import {

// Display of origin of the standardised package.
struct PackageManifest {
    std::string source_file;            //  User-provided file path
    std::string source_format;          // "zip-preinstalled", "zip-setup", "exe-setup"
    uint64_t source_size = 0;
    std::string source_sha256;          //  Hash of the provided file
    std::string exe_sha256;             // Hash do Pool 'm Up.exe
    std::string msf_sha256;             // Hash do Media/PoolEmUp.MSF
    std::string exe_path_inside;        //  Relative EXE path in the package
    std::string msf_path_inside;        //  Relative MSF path in the package
    bool hash_match_known = false;      // Checks with known version
    std::string notes;
};

// Result of standardisation of a package.
struct NormalizedPackage {
    bool success = false;
    std::string error_message;
    PackageManifest manifest;
    std::vector<std::byte> exe_data;    //  Pool 'm Up.exe Data
    std::vector<std::byte> msf_data;    // Data from Media/PoolEmUp.MSF
};

// Known Hashes of the first supported version.
struct KnownHashes {
    static inline const char* exe_sha256 =
        "efc7b17fcc565e9929986f5d12167f494a04bd74304b8dee83843b5bd16b5ce8";
    static inline const char* msf_sha256 =
        "33441825bb32b3aa86b0a373fa70d8b5222c9c20b4ed27cc18200b644452ef5d";
};

// Runtime input from an MSF file or a preinstalled ZIP.
struct RuntimeMsf {
    std::vector<std::byte> data;
    std::string error_message;
    // The FR-005 executable when a preinstalled ZIP holds exactly one
    // valid copy. The runtime reads only its resources (cursors).
    std::vector<std::byte> executable;
};

// Load the known MSF into memory. Installer packages are handled separately.
[[nodiscard]] RuntimeMsf load_runtime_msf(std::vector<std::byte> input);

// Accept `input` as the runtime executable only if its SHA-256 matches
// FR-005. On mismatch `data` is empty and `error_message` says why.
[[nodiscard]] RuntimeMsf load_runtime_executable(std::vector<std::byte> input);

// Standardize a package (pre-installed ZIP or extracted setup) by locating
// Pool 'm Up.exe and Media/PoolEmUp.MSF, validating hashes and generating manifesto.
// Do not run setup or modify the system.
[[nodiscard]] NormalizedPackage normalize_package(
    std::span<const std::byte> package_data,
    const std::string& source_file,
    const std::string& source_format);

} // namespace poolup::import

#endif // POOLUP_IMPORT_NORMALIZER_H
