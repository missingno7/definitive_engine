#pragma once

#include <definitive/pack.hpp>
#include <fstream>
#include <utility>

namespace def::catalog_detail {
namespace fs = std::filesystem;
using Messages = std::map<std::string, std::string>;
inline constexpr unsigned report_version = 3;
inline constexpr std::string_view kinds[]{"image", "animation", "tile", "layer", "glyph", "sound", "music"};

inline std::string quote(std::string_view text) {
    std::string out = "\"";
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (c < 32) {
            out += "\\u00";
            out += hex[c / 16];
            out += hex[c % 16];
        } else out += static_cast<char>(c);
    }
    return out + '"';
}

template<class Range, class Write>
void array(std::ostream& out, const Range& range, Write write) {
    out << '[';
    bool first = true;
    for (const auto& value : range) {
        if (!std::exchange(first, false)) out << ',';
        write(value);
    }
    out << ']';
}

inline auto file(const fs::path& path) {
    std::ofstream out(path, std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    return out;
}

template<class Range, class Write>
void fields(std::ostream& out, const Range& range, Write write) {
    out << '{';
    bool first = true;
    for (const auto& value : range) {
        if (!std::exchange(first, false)) out << ',';
        write(value);
    }
    out << '}';
}

template<class Map, class Key>
const typename Map::mapped_type& get(const Map& map, const Key& key) {
    static const typename Map::mapped_type empty{};
    const auto entry = map.find(key);
    return entry == map.end() ? empty : entry->second;
}

Messages references(const PackCatalog&);
std::map<std::uint64_t, std::set<std::string>> item_references(const PackCatalog&);
}
