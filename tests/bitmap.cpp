#include <definitive/planar.hpp>
#include <limits>

using namespace def;

template <class F> bool rejects(F f) {
    try {
        f();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

int main() {
    // Independent files and nonzero row padding, like the split intro and odd-width sprites.
    std::array<std::uint8_t, 4> low{0x80, 0xff, 0x40, 0x55}, high{0x40, 0x80, 0x80, 0xaa};
    const ByteView split[]{low, high};
    auto picture = planar_bitmap(split, 9, 2, 2);
    const std::array<std::uint8_t, 12> rows{0x80, 0xff, 9, 0x40, 0x80, 7,
                                            0x40, 0x55, 6, 0x80, 0xaa, 8};
    if (row_planar_bitmap(rows, 9, 2, 2, 3).pixels != picture.pixels ||
        !rejects([&] { row_planar_bitmap(ByteView(rows).first(11), 9, 2, 2, 3); }) ||
        !rejects([&] { row_planar_bitmap(rows, 9, 2, 2, 1); }) ||
        !rejects([&] { row_planar_bitmap(rows, 9, 2, 9, 3); }))
        return 10;
    if (picture.width != 9 || picture.height != 2 || picture.at(0, 0) != 1 || picture.at(1, 0) != 2 ||
        picture.at(8, 0) != 3 || picture.at(0, 1) != 2 || picture.at(8, 1) != 2)
        return 1;
    const ByteView short_plane[]{low, ByteView(high).first(3)};
    if (!rejects([&] { planar_bitmap(short_plane, 9, 2, 2); }) ||
        !rejects([&] { unpack_planes_into(low, 8, 2, 2, 1, high); }))
        return 2;

    std::array<std::uint8_t, 256> data{};
    data[0] = 128;
    data[32] = 128;
    data[127] = 1;
    data[128 + 64] = 64;
    auto tiles = planar_tiles<16>(data, 4);
    if (tiles.tiles.size() != 2 || tiles.tiles[0].pixels[0] != 3 || tiles.tiles[0].pixels[255] != 8 ||
        tiles.tiles[1].pixels[1] != 4 || tiles.tiles[1].pixels[0])
        return 3;
    if (!rejects([&] { planar_tiles<16>(ByteView(data).first(255), 4); }) ||
        !rejects([&] { planar_tiles<16>({}, 4); }) ||
        !rejects([&] { unpack_planes_into(ByteView(data).first(128), 16, 16, 4, 2, data); }))
        return 4;

    std::array<std::uint8_t, 6> out{};
    std::array<std::uint8_t, 8> src{1, 2, 3, 0, 4, 5, 6, 0};
    stamp({out, 3, 2}, -1, -1, {src, 3, 2, 4});
    stamp({out, 3, 2}, 2, 1, {src, 3, 2, 4});
    stamp({out, 3, 2}, std::numeric_limits<int>::min(), 0, {src, 3, 2, 4});
    if (out != decltype(out){5, 6, 0, 0, 0, 1} ||
        !rejects([&] { stamp({out, 3, 2}, 0, 0, {out, 3, 2, 3}); }))
        return 5;

    // Every pixel of a place takes the nearest pixel of its image, whatever the two densities are.
    for (const int density : {1, 2, 3, 4, 8})
        for (const int image : {1, 2, 3, 4, 8})
            for (const bool mirror : {false, true}) {
                constexpr int w = 6, h = 5, canvas_side = 7;
                const int side = canvas_side * density;
                // Two parts that meet in the art, over the left edge of the picture.
                std::vector<int> seen(std::size_t(side) * side, -1), expected = seen;
                for (const auto& [from, width] : {std::pair{0, 2}, std::pair{2, 4}})
                    place_art(side, side, {(from - 1) * density, density, width * density, h * density, w * density, h * density,
                                           from * density, 0, mirror}, w * image, h * image,
                              [&](std::size_t at, int column, int row) { seen[at] = row * w * image + column; });
                for (int y = 0; y < h * density; ++y)
                    for (int x = density; x < w * density; ++x) {
                        int column = (2 * x + 1) * image / (2 * density);
                        if (mirror) column = w * image - 1 - column;
                        expected[std::size_t((y + density) * side + x - density)] = (2 * y + 1) * image / (2 * density) * w * image + column;
                    }
                if (seen != expected) return 6;
            }
    int calls = 0;
    const auto count = [&](std::size_t, int, int) { ++calls; };
    place_art(4, 4, {4, 0, 2, 2, 2, 2}, 2, 2, count);
    place_art(4, 4, {0, -2, 2, 2, 2, 2}, 2, 2, count);
    place_art(4, 4, {0, 0, 2, 2, 0, 2}, 2, 2, count);
    if (calls) return 7;
    place_art(4, 4, {0, 0, 3, 3, 2, 2, 1, 1}, 2, 2, count);  // the part is larger than what is left of the art
    if (calls != 1) return 8;
}
