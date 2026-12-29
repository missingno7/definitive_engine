#pragma once
#include <definitive/bytes.hpp>
#include <definitive/media.hpp>
#include <string>

namespace demo {
using Bytes = std::vector<std::uint8_t>;
struct Pack {
    Bytes rotor, click;
};
struct Profile {
    bool art = false, sound = false;
    bool operator==(const Profile&) const = default;
};
struct Media {
    def::Sprite rotor;
    def::Sample click;
    Profile selected;
    std::vector<std::string> diagnostics;
};
Pack generate(bool replacement);
def::Image decode_image(def::ByteView bytes, bool replacement);
def::Sample decode_sample(def::ByteView bytes, bool replacement);
Media import_base(const Pack& base);
Media resolve(const Media& base, const Pack& pack, Profile requested);
} // namespace demo
