#include "definitive/png.hpp"
#include <algorithm>
#include <fstream>
#include <limits>

namespace def {
namespace {
using Bytes = std::vector<std::uint8_t>;

void word(Bytes& out, std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8)
        out.push_back(static_cast<std::uint8_t>(value >> shift));
}

void chunk(Bytes& out, const char* type, std::span<const std::uint8_t> data) {
    word(out, static_cast<std::uint32_t>(data.size()));
    const auto start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    std::uint32_t crc = ~0u;
    for (auto i = start; i < out.size(); ++i) {
        crc ^= out[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    word(out, ~crc);
}
template<class Pixel, class Write>
Bytes png_pixels(int width, int height, std::span<const Pixel> pixels, int channels, Write write) {
    if (width <= 0 || height <= 0)
        return {};
    const auto w = static_cast<std::uint64_t>(width), h = static_cast<std::uint64_t>(height);
    // A chunk length has 31 bits. This leaves room for the block headers.
    if (h * (channels * w + 1) > std::numeric_limits<std::int32_t>::max() / 2 || pixels.size() / w < h)
        return {};
    Bytes rows;
    rows.reserve(static_cast<std::size_t>(h * (channels * w + 1)));
    for (std::size_t at = 0; at < w * h; ++at) {
        if (at % w == 0)
            rows.push_back(0); // no filter
        write(rows, pixels[at]);
    }
    constexpr std::size_t block = 65535;
    Bytes zlib{0x78, 0x01};
    zlib.reserve(rows.size() + 5 * (rows.size() / block + 1) + 6);
    for (std::size_t at = 0; at < rows.size(); at += block) {
        const auto count = std::min(block, rows.size() - at);
        zlib.push_back(at + count == rows.size());
        for (const auto value : {count, ~count}) {
            zlib.push_back(static_cast<std::uint8_t>(value));
            zlib.push_back(static_cast<std::uint8_t>(value >> 8));
        }
        const auto first = rows.begin() + static_cast<std::ptrdiff_t>(at);
        zlib.insert(zlib.end(), first, first + static_cast<std::ptrdiff_t>(count));
    }
    std::uint32_t a = 1, b = 0;
    for (const auto byte : rows) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    word(zlib, (b << 16) | a);

    Bytes png{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'}, header;
    word(header, static_cast<std::uint32_t>(width));
    word(header, static_cast<std::uint32_t>(height));
    header.insert(header.end(), {8, std::uint8_t(channels == 4 ? 6 : 2), 0, 0, 0});
    chunk(png, "IHDR", header);
    chunk(png, "IDAT", zlib);
    chunk(png, "IEND", {});
    return png;
}
} // namespace

Bytes encode_png(int width, int height, std::span<const std::uint32_t> xrgb) {
    return png_pixels(width, height, xrgb, 3, [](auto& row, auto pixel) {
        const auto color = detail::unpack_rgb(pixel);
        row.insert(row.end(), {color.r, color.g, color.b});
    });
}

Bytes encode_png(int width, int height, std::span<const Color> rgba) {
    return png_pixels(width, height, rgba, 4, [](auto& row, Color pixel) {
        row.insert(row.end(), {pixel.r, pixel.g, pixel.b, pixel.a});
    });
}

bool write_png(const std::filesystem::path& path, int width, int height, std::span<const std::uint32_t> xrgb) {
    const auto png = encode_png(width, height, xrgb);
    if (png.empty())
        return false;
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    out.close();
    return bool(out);
}
} // namespace def
