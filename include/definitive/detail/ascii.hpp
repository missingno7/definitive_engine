#pragma once

#include <algorithm>
#include <string_view>

namespace def::detail {
constexpr char ascii_lower(char value) {
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value + ('a' - 'A')) : value;
}

constexpr bool ascii_equal(std::string_view lhs, std::string_view rhs) {
    return std::ranges::equal(lhs, rhs, {}, ascii_lower, ascii_lower);
}
}
