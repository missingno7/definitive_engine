#pragma once
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace def {
// Captures for tests and bug reports: opaque RGB from packed XRGB rows, stored without compression, so no codec
// is needed and equal pictures give equal files. The top byte of a pixel is ignored.
// Empty for invalid dimensions or too few pixels.
std::vector<std::uint8_t> encode_png(int width, int height, std::span<const std::uint32_t> xrgb);
// False when the picture is invalid or the file cannot be written.
bool write_png(const std::filesystem::path& path, int width, int height, std::span<const std::uint32_t> xrgb);
} // namespace def
