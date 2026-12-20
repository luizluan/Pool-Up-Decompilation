#include <poolup/resources/audio_decoder.h>
#include <poolup/resources/image_decoder.h>
#include <poolup/resources/msf_reader.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <vector>

using namespace poolup::resources;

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

// 32-bit FNV-1a, used to compare large buffers without depending on
// an external hash library.
uint32_t fnv1a(std::span<const std::uint8_t> bytes) {
    uint32_t h = 0x811c9dc5u;
    for (std::uint8_t b : bytes) {
        h ^= b;
        h *= 0x01000193u;
    }
    return h;
}

std::vector<std::byte> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    in.seekg(0, std::ios::end);
    const auto size = static_cast<std::streamsize>(in.tellg());
    in.seekg(0, std::ios::beg);
    std::vector<std::byte> data(static_cast<size_t>(size));
    if (size > 0) {
        in.read(reinterpret_cast<char*>(data.data()), size);
    }
    return data;
}

std::filesystem::path find_msf() {
    if (const char* env = std::getenv("POOLUP_MSF")) {
        std::filesystem::path p(env);
        if (std::filesystem::exists(p)) return p;
    }
    return std::filesystem::path(POOLUP_SOURCE_DIR) / "Pool 'm Up" / "Media" /
           "PoolEmUp.MSF";
}

// Extracts the block from an entry and returns a span to the data.
std::vector<std::byte> extract(std::span<const std::byte> msf,
                               const msf::MsfsArchive& archive,
                               size_t index) {
    std::vector<std::byte> out;
    if (msf::extract_entry(msf, archive, index, out) != msf::MsfsError::ok) {
        return {};
    }
    return out;
}

} // namespace

int main() {
    const auto msf_path = find_msf();
    if (!std::filesystem::exists(msf_path)) {
        std::cout << " SKIP: Original MSF not found in " << msf_path
                  << " (unversioned file).\n";
        return 0;
    }

    const auto msf_bytes = read_file(msf_path);
    check(!msf_bytes.empty(), "actual read MSF from disk");

    const std::span<const std::byte> msf_span(msf_bytes.data(),
                                              msf_bytes.size());

    // --- Catalogue --------------------------------------------------------
    msf::MsfsArchive archive;
    const auto err = msf::inspect_msf(msf_span, archive);
    check(err == msf::MsfsError::ok, "inspect_msf retorna ok");
    check(archive.version == 3, "MSF version is 3");
    check(archive.entry_count == 197, "MSF has 197 entries");
    check(archive.entries.size() == 197, "197 entradas carregadas");

    size_t count_riw = 0, count_rax = 0, count_rwav = 0, count_rcx = 0;
    for (const auto& e : archive.entries) {
        switch (e.type) {
            case msf::BlockType::riw: ++count_riw; break;
            case msf::BlockType::rax: ++count_rax; break;
            case msf::BlockType::rwav: ++count_rwav; break;
            case msf::BlockType::rcx: ++count_rcx; break;
            default: break;
        }
    }
    check(count_riw == 127, "127 blocos RIW");
    check(count_rax == 21, "21 blocos RAX");
    check(count_rwav == 20, "20 blocos RWAV");
    check(count_rcx == 1, "1 bloco RCX");

    // --- Paleta RCX -------------------------------------------------------
    decode::RcxPalette palette;
    const auto pal_index = msf::find_entry_by_name(archive, "poolemup");
    check(pal_index.has_value(), " poolemup palette found");
    if (pal_index) {
        auto pal_data = extract(msf_span, archive, *pal_index);
        const auto perr = decode::decode_rcx(pal_data, palette);
        check(perr == decode::ImageError::ok, "decode_rcx ok");
        check(palette.rgb.size() == 256 * 3, "palette has 256 colors");
        check(fnv1a(palette.rgb) == 0xb1106439u, "hash da paleta confere");
        check(palette.table_256x256.size() == 0x10000,
              " auxiliary table 256x256 present");
        check(palette.table_128x256.size() == 0x8000,
              "Auxiliary table 128x256 present");
    }

    // --- Indexed image 640x480 (poolgame) ----------------------------------
    const auto game_index = msf::find_entry_by_name(archive, "poolgame");
    check(game_index.has_value(), " poolgame image found");
    if (game_index) {
        auto riw = extract(msf_span, archive, *game_index);
        decode::DecodedImage image;
        const auto rerr = decode::decode_riw(riw, palette.rgb, image);
        check(rerr == decode::ImageError::ok, "decode_riw poolgame ok");
        check(image.width == 640 && image.height == 480,
              "poolgame is 640x480");
        check(image.bpp == 8, "poolgame is 8 bpp");
        check(image.bottom_up, "poolgame is bottom-up");
        check(image.pixels.size() == 640u * 480u * 4u,
              "poolgame tem 640*480*4 bytes RGBA");
        check(fnv1a(image.pixels) == 0x957a4cfeu,
              "hash dos pixels de poolgame confere");
        check(image.pixels[0] == 33 && image.pixels[1] == 8 &&
                  image.pixels[2] == 0 && image.pixels[3] == 255,
              "pixel (0,0) de poolgame confere");
        const size_t mid = (240u * 640u + 320u) * 4u;
        check(image.pixels[mid] == 198 && image.pixels[mid + 1] == 33 &&
                  image.pixels[mid + 2] == 33 && image.pixels[mid + 3] == 255,
              "pixel (320,240) de poolgame confere");
    }

    // --- Indexed image 640x346 (menu8grn) ----------------------------------
    const auto menu_index = msf::find_entry_by_name(archive, "menu8grn");
    check(menu_index.has_value(), " image 'menu8grn' found");
    if (menu_index) {
        auto riw = extract(msf_span, archive, *menu_index);
        decode::DecodedImage image;
        const auto rerr = decode::decode_riw(riw, palette.rgb, image);
        check(rerr == decode::ImageError::ok, "decode_riw menu8grn ok");
        check(image.width == 640 && image.height == 346,
              "menu8grn is 640x346");
        check(fnv1a(image.pixels) == 0x0386c0dau,
              "hash dos pixels de menu8grn confere");
    }

    // --- 24 bpp -> 8 bpp dithering (0x4230a0, 0x41c450, 0x41c4b0) -------
    {
        // Palette: 0 = black, 1 = white. Table: red >= 0x80 -> 1.
        std::vector<std::uint8_t> pal(256 * 3, 0);
        pal[3] = pal[4] = pal[5] = 255;
        std::vector<std::uint8_t> table(0x10000, 0);
        for (std::size_t i = 0; i < table.size(); ++i) {
            table[i] = (i >> 8) >= 0x80 ? 1 : 0;
        }
        // One row of two grey pixels (B, G, R = 128). Height 1: parity 1,
        // so row B is selected without advancing. Pixel 0 -> white, error
        // -127 · 7 = -889 to pixel 1: 128 + ((-889 + 8) >> 4) = 72 -> black.
        const std::vector<std::uint8_t> grey(6, 128);
        const auto two = decode::dither_bgr24_to_indexed(grey, 2, 1, pal, table);
        check(two.size() == 2 && two[0] == 1 && two[1] == 0,
              "error diffusion carries 7/16 to the next pixel");
        // Byte 2 is red: B = 255, G = 255, R = 0 stays black.
        const std::vector<std::uint8_t> blue{255, 255, 0};
        const auto one = decode::dither_bgr24_to_indexed(blue, 1, 1, pal, table);
        check(one.size() == 1 && one[0] == 0, "byte 2 is the red channel");
    }

    // --- Imagem RGB 24 bpp (whitebal) -------------------------------------
    {
        bool found = false;
        for (size_t i = 0; i < archive.entries.size(); ++i) {
            if (archive.entries[i].type != msf::BlockType::riw) continue;
            auto riw = extract(msf_span, archive, i);
            if (riw.size() < 6) continue;
            uint16_t bpp = 0;
            std::memcpy(&bpp, riw.data() + 4, 2);
            if (bpp != 24) continue;
            decode::DecodedImage image;
            const auto rerr = decode::decode_riw(riw, {}, image);
            check(rerr == decode::ImageError::ok, "decode_riw 24bpp ok");
            check(image.width == 130 && image.height == 72,
                  " first image 24bpp is 130x72");
            check(fnv1a(image.pixels) == 0xb4011e67u,
                  "hash dos pixels 24bpp confere");
            found = true;
            break;
        }
        check(found, " at least one RIW 24 bpp image found");
    }

    // --- RAX mask ------------------------------------------------------
    {
        bool found = false;
        for (size_t i = 0; i < archive.entries.size(); ++i) {
            if (archive.entries[i].type != msf::BlockType::rax) continue;
            auto rax = extract(msf_span, archive, i);
            decode::DecodedImage mask;
            const auto rerr = decode::decode_rax(rax, mask);
            check(rerr == decode::ImageError::ok, "decode_rax ok");
            check(mask.width == 544 && mask.height == 34,
                  "First mask is 544x34");
            // 0x41d000 keeps RAX rows in file order, read top-down.
            check(!mask.bottom_up, "First mask is top-down (0x41d000)");
            check(fnv1a(mask.alpha) == 0xf3a75572u,
                  "hash do alpha confere");
            found = true;
            break;
        }
        check(found, " at least one RAX mask found");
    }

    // --- Audio RWAV ------------------------------------------------------
    const auto audio_index = msf::find_entry_by_name(archive, "mainloop");
    check(audio_index.has_value(), "Mainloop audio found");
    if (audio_index) {
        auto rwav = extract(msf_span, archive, *audio_index);
        audio::DecodedAudio decoded;
        const auto aerr = audio::decode_rwav(rwav, 22050, decoded);
        check(aerr == audio::AudioError::ok, "decode_rwav ok");
        check(decoded.sample_rate == 22050, " sampling rate 22050 Hz");
        check(decoded.channels == 1 && decoded.bits_per_sample == 8,
              "audio mono 8-bit");
        check(decoded.pcm.size() == 1221475u,
              "tamanho do PCM de mainloop confere");
        check(fnv1a(decoded.pcm) == 0x08e8e0f4u,
              "hash do PCM de mainloop confere");
    }

    if (failures == 0) {
        std::cout << "\nAll resource tests passed.\n";
        return 0;
    }
    std::cout << "\n" << failures << " test(s) failed.\n";
    return 1;
}
