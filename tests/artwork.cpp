#include <definitive/catalog.hpp>
#include <definitive/tiles.hpp>

using namespace def;

int main() {
    // Both rows have storage padding outside the logical bounds.
    IndexedBitmap pixels{3, 2, {0, 1, 99, 1, 2, 99}};
    IndexedBitmap stencil{4, 2, {0, 1, 0, 0, 0, 0, 0, 0}};
    std::array<Color, 3> original{{{255, 0, 0, 0}, {0, 255, 0}, {0, 0, 255}}};
    auto sprite = indexed_sprite(pixels, 2, 2, original, &stencil);
    auto indices = sprite.image->indices();
    if (indices.size() != 4 || indices[0] || indices[1] != 1 || indices[2] != 1 || indices[3] != 2)
        return 1;
    std::array<Color, 3> live{{{90, 90, 90}, {10, 20, 30}, {30, 20, 10}}};
    std::array<Draw, 1> items{{{sprite, 0, 0}}};
    std::array<Color, 4> canvas{};
    draw(canvas, 2, 2, 1, items, live);
    if (canvas != std::array<Color, 4>{{{}, {}, live[1], live[2]}})
        return 2;
    cycle_colors(std::span(live).subspan(1), 1);
    draw(canvas, 2, 2, 1, items, live);
    if (canvas[2] != live[1] || canvas[3] != live[2] || sprite.image->pixel(0, 1) != original[1])
        return 3;
    for (auto effect : {SpriteEffect::Flash, SpriteEffect::Black}) {
        canvas.fill(live[0]);
        items[0].effect = effect;
        draw(canvas, 2, 2, 1, items, live, {live[1], live[2]});
        const auto ink = effect == SpriteEffect::Flash ? live[1] : live[2];
        if (canvas != std::array<Color, 4>{live[0], live[0], ink, ink})
            return 12;
    }
    try {
        Image(2, 1, {0, 0}, {Color{}}, {1});
        return 4;
    } catch (const std::invalid_argument&) {
    }

    TileArt art;
    TileGrid grid{1, 1, 1};
    if (!art.load_indexed(grid, 4, 2, 2, {1, 2, 1, 2}, 3) ||
        art.load_indexed(grid, 4, 2, 2, {1, 3, 1, 2}, 3) || art.load(grid, 4, 2, 4, std::vector<Color>(8)) ||
        art.scale() != 2)
        return 5;
    auto owners = [](int x, int) { return x ? -1 : 0; };
    std::vector<Color> base{{}, {3, 4, 5}}, enlarged;
    art.render<Color>(2, 1, base, owners, live, enlarged);
    if (enlarged != std::vector<Color>{live[1], live[2], base[1], base[1], live[1], live[2], base[1], base[1]})
        return 6;
    try {
        art.render<Color>(2, 1, base, owners, std::span(live).first(2), enlarged);
        return 7;
    } catch (const std::invalid_argument&) {
    }
    std::vector<std::uint32_t> xrgb_base{0, 1}, xrgb_out;
    std::array<std::uint32_t, 3> ramp{0, 0x112233, 0x445566};
    art.render<std::uint32_t>(2, 1, xrgb_base, owners, ramp, xrgb_out);
    if (xrgb_out[0] != ramp[1] || xrgb_out[1] != ramp[2] || xrgb_out[2] != 1)
        return 8;
    if (!art.load(grid, 4, 2, 2, std::vector<Color>(4, original[1])))
        return 9;
    art.render<std::uint32_t>(2, 1, xrgb_base, owners, {}, xrgb_out);
    if (xrgb_out[1] != xrgb(original[1]) || xrgb_out[3] != 1)
        return 10;
    if (replacement_scale(16, 8, 64, 32) != 4 || replacement_scale(16, 8, 64, 33) ||
        replacement_scale(16, 8, 64, 32, 3) || replacement_scale(16, 8, 16, 8))
        return 11;
}
