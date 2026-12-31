#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace def {
using ByteView = std::span<const std::uint8_t>;

// Adapted from aladdin_definitive de27dac, src/core/bytes.cpp.
inline ByteView checked_span(ByteView bytes, std::size_t offset, std::size_t size) {
    if (offset > bytes.size() || size > bytes.size() - offset)
        throw std::invalid_argument("truncated resource");
    return bytes.subspan(offset, size);
}

inline std::uint16_t be16(ByteView bytes, std::size_t offset) {
    auto s = checked_span(bytes, offset, 2);
    return std::uint16_t((unsigned(s[0]) << 8) | s[1]);
}

inline std::uint16_t le16(ByteView bytes, std::size_t offset) {
    auto s = checked_span(bytes, offset, 2);
    return std::uint16_t(s[0] | (unsigned(s[1]) << 8));
}
} // namespace def
