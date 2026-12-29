#pragma once
#include <definitive/bytes.hpp>
#include <definitive/media.hpp>

namespace vlak {
enum class Kind { tile, title };
def::Image decode(def::ByteView bytes, Kind kind);
} // namespace vlak
