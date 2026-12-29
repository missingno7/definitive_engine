#include <cstdio>
#include <definitive/sdl_bitmap.hpp>
#include <definitive/sdl_paths.hpp>

int main() {
    using namespace def::sdl;
    if (directory("folder/test/") != std::filesystem::path("folder/test") || !directory(nullptr).empty())
        return 1;
    // Two pixels per row exercise SDL pitch padding for 8-bit BMPs.
    SurfacePtr src(SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_INDEX8), SDL_DestroySurface);
    if (!src)
        return 2;
    SDL_Color palette[]{{56, 23, 45, 255}, {3, 5, 7, 255}};
    auto* colors = SDL_CreateSurfacePalette(src.get());
    if (!colors || !SDL_SetPaletteColors(colors, palette, 0, 2))
        return 3;
    auto* row = static_cast<std::uint8_t*>(src->pixels);
    row[0] = row[src->pitch + 1] = 0;
    row[1] = row[src->pitch] = 1;
    const char* path = "sheet-test.bmp";
    if (!SDL_SaveBMP(src.get(), path))
        return 4;
    auto indexed = indexed_sheet(path, {1, 1, 1}, 2);
    auto rgba = opaque_sheet(path, {1, 1, 1}, 2);
    auto wrong = indexed_sheet(path, {1, 2, 1}, 2);
    auto cutout = cutout_bitmap(path, 1, 1, {56, 23, 45});
    auto invalid = cutout_bitmap(path, 2, 1, {});
    std::array<def::Color, 2> custom{{{255, 0, 0}, {0, 255, 255}}};
    auto sprite = indexed_cutout_bitmap(path, 1, 1, custom, 0);
    auto too_short = indexed_cutout_bitmap(path, 1, 1, std::span(custom).first(1));
    auto invalid_key = indexed_cutout_bitmap(path, 1, 1, custom, 2);
    const def::Sprite base{cutout, 1, 1, 0, 0};
    const char* linked = "sheet-test.idx.bmp";
    if (!SDL_SaveBMP(src.get(), linked))
        return 9;
    auto preferred = sprite_replacement("sheet-test", base, custom, 0, {56, 23, 45});
    auto fallback = sprite_replacement("sheet-test", base, std::span(custom).first(1), 0, {56, 23, 45});
    std::remove(linked);
    std::remove(path);
    if (!preferred || !fallback || preferred->pixel(0, 1) != custom[1] ||
        fallback->pixel(0, 1) != def::Color{3, 5, 7} ||
        sprite_replacement("sheet-test", base, custom, 0, {}))
        return 10;
    if (indexed.pixels != std::vector<std::uint8_t>{0, 1, 1, 0} || !wrong.pixels.empty())
        return 5;
    const def::Color a{56, 23, 45}, b{3, 5, 7};
    if (rgba.pixels != std::vector<def::Color>{a, b, b, a})
        return 6;
    if (invalid || !cutout || cutout->pixel(0, 0).a != 0 || cutout->pixel(0, 1) != b)
        return 7;
    if (!sprite || too_short || invalid_key || sprite->indices().size() != 4 ||
        sprite->pixel(0, 0).a || sprite->pixel(0, 1) != custom[1])
        return 8;
}
