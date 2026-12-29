#pragma once
#include "bytes.hpp"
#include <vector>

namespace def {
// Plane 0 is the least significant bit. Each row is MSB first, with optional
// padding at the right. All rows of a plane precede the next plane.
std::vector<std::uint8_t> unpack_planes(ByteView data, int width, int height, int planes, int stride);
} // namespace def
