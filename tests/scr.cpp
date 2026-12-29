#include "scr.hpp"
#include <array>

int main() {
    using vlak::Kind;
    std::array<std::uint8_t, 128> tile{};
    tile[0] = 0x80;
    tile[32] = 0x40;
    tile[65] = 0x01;
    tile[96] = 0x80;
    tile.back() = 0x01;
    auto image = vlak::decode(tile, Kind::tile);
    auto pixels = image.indices();
    if (pixels[0] != 9 || pixels[1] != 2 || pixels[15] != 4 || pixels[255] != 8 || pixels[16] != 0)
        return 1;
    std::array<std::uint8_t, 2048> title{};
    title[32] = 0x80;
    title[512 + 31] = 1;
    title.back() = 1;
    auto strip = vlak::decode(title, Kind::title);
    if (strip.indices()[256] != 1 || strip.indices()[255] != 2 || strip.indices()[4095] != 8)
        return 1;
    for (auto n : {0, 127, 129, 2048}) {
        try {
            vlak::decode(def::ByteView(title).first(n), Kind::tile);
            return 1;
        } catch (const std::invalid_argument&) {
        }
    }
    try {
        vlak::decode(tile, Kind::title);
    } catch (const std::invalid_argument&) {
        return 0;
    }
    return 1;
}
