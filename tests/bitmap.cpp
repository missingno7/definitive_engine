#include <definitive/planar.hpp>
#include <definitive/tiles.hpp>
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
    copy_indexed(out, 3, 2, -1, -1, src, 3, 2, 4);
    copy_indexed(out, 3, 2, 2, 1, src, 3, 2, 4);
    copy_indexed(out, 3, 2, std::numeric_limits<int>::min(), 0, src, 3, 2, 4);
    if (out != decltype(out){5, 6, 0, 0, 0, 1} ||
        !rejects([&] { copy_indexed(out, 3, 2, 0, 0, out, 3, 2, 3); }))
        return 5;

    std::array<IndexedTile<16>, 6> grid{};
    for (int row = 0; row < 2; ++row)
        for (int column = 0; column < 3; ++column)
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 16; ++x)
                    grid[row * 3 + column].pixels[y * 16 + x] =
                        std::uint8_t(1 + row * 64 + column * 16 + (y + x) % 16);
    unsigned calls = 0;
    auto crop = tile_region<16>(3, 2, -3, 14, 22, 21, [&](int column, int row) {
        ++calls;
        return column == 1 && row == 1 ? nullptr : &grid[row * 3 + column];
    });
    if (calls != 4 || crop.width != 22 || crop.height != 21 || crop.at(0, 0) != 0 ||
        crop.at(3, 0) != grid[0].pixels[14 * 16] || crop.at(19, 0) != grid[1].pixels[14 * 16] ||
        crop.at(0, 2) != 0 || crop.at(3, 2) != grid[3].pixels[0] ||
        crop.at(19, 2) != 0 || crop.at(21, 20) != 0)
        return 6;
    calls = 0;
    auto outside = tile_region<16>(3, 2, std::numeric_limits<int>::max(),
                                   std::numeric_limits<int>::min(), 1, 1, [&](int, int) {
                                       ++calls;
                                       return &grid[0];
                                   });
    if (calls || outside.at(0, 0) ||
        !rejects([&] { tile_region<16>(0, 2, 0, 0, 1, 1, [&](int, int) { return &grid[0]; }); }) ||
        !rejects([&] { tile_region<16>(3, 2, 0, 0, 0, 1, [&](int, int) { return &grid[0]; }); }))
        return 7;

    TileReplacement<std::uint8_t> art;
    if (art.scale() != 1 || !art.load({1, 1, 1}, 2, 2, 2, {1, 2, 3, 4}) ||
        art.load({1, 1, 1}, 2, 2, 2, {1}) || art.scale() != 2)
        return 6;
    std::vector<int> original{8, 9}, enlarged;
    for (int palette : {10, 20}) {
        art.render(
            2, 1, original, [](int x, int) { return -x; }, [palette](auto c) { return palette + c; },
            enlarged);
        if (enlarged != std::vector<int>{palette + 1, palette + 2, 9, 9, palette + 3, palette + 4, 9, 9})
            return 7;
    }
}
