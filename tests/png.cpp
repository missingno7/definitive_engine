#include "definitive/png.hpp"
#include <algorithm>
#include <fstream>
#include <iterator>

// The expected bytes were built with Python's zlib module (CRC-32, Adler-32, inflate), not with this encoder.
int main() {
    const std::vector<std::uint8_t> expected{
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
        0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x02, 0x08, 0x02, 0x00, 0x00, 0x00, 0x12, 0x16, 0xf1,
        0x4d, 0x00, 0x00, 0x00, 0x1f, 0x49, 0x44, 0x41, 0x54, 0x78, 0x01, 0x01, 0x14, 0x00, 0xeb, 0xff,
        0x00, 0x10, 0x20, 0x30, 0x20, 0x40, 0x60, 0x30, 0x60, 0x90, 0x00, 0x40, 0x80, 0xc0, 0x50, 0xa0,
        0xf0, 0x60, 0xc1, 0x20, 0x35, 0xd6, 0x06, 0xe2, 0x94, 0xf7, 0x1d, 0x42, 0x00, 0x00, 0x00, 0x00,
        0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
    std::vector<std::uint32_t> pixels;
    for (std::uint32_t i = 1; i <= 6; ++i)
        pixels.push_back(0xAB000000u | ((0x102030u * i) & 0xffffffu)); // the top byte is not part of the picture
    if (def::encode_png(3, 2, pixels) != expected)
        return 1;
    // 5,042 rows of 13 bytes are 65,546: just over one stored block.
    pixels.resize(4 * 5042);
    for (std::uint32_t i = 0; i < pixels.size(); ++i)
        pixels[i] = i * 2654435761u;
    const auto large = def::encode_png(4, 5042, pixels);
    std::uint32_t crc = ~0u;
    for (const auto byte : large) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    if (large.size() != 65619 || ~crc != 0x24da8ce5u)
        return 2;
    if (!def::encode_png(0, 2, pixels).empty() || !def::encode_png(3, -1, pixels).empty() ||
        !def::encode_png(4, 5043, pixels).empty() || !def::encode_png(2'000'000'000, 2'000'000'000, pixels).empty())
        return 3;
    const auto path = std::filesystem::temp_directory_path() / "def-png-test.png";
    if (!def::write_png(path, 4, 5042, pixels))
        return 4;
    std::ifstream in(path, std::ios::binary);
    const std::vector<char> file{std::istreambuf_iterator<char>(in), {}};
    in.close();
    std::filesystem::remove(path);
    if (!std::ranges::equal(file, large, {}, [](char c) { return static_cast<std::uint8_t>(c); }))
        return 5;
    if (def::write_png(path / "missing" / "x.png", 4, 5042, pixels) || def::write_png(path, 4, 6000, pixels))
        return 6;
    return 0;
}
