#include <cstdio>
#include <definitive/sdl_bitmap.hpp>
#include <definitive/sdl_paths.hpp>

int main() {
    using namespace def::sdl;
    for (const char* file : {"sheet-test.bmp", "sheet-test.png", "sheet-test.idx.bmp", "strip-test.bmp",
                             "strip-test.png", "strip-test.idx.bmp"})
        std::remove(file);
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

    const char* strip_indexed = "strip-test.idx.bmp";
    SurfacePtr strip(SDL_CreateSurface(4, 2, SDL_PIXELFORMAT_INDEX8), SDL_DestroySurface);
    if (!strip)
        return 11;
    auto* strip_palette = SDL_CreateSurfacePalette(strip.get());
    if (!strip_palette || !SDL_SetPaletteColors(strip_palette, palette, 0, 2))
        return 12;
    auto* strip_pixels = static_cast<std::uint8_t*>(strip->pixels);
    for (int y = 0; y < 2; ++y) {
        auto* strip_row = strip_pixels + y * strip->pitch;
        strip_row[0] = 0;
        strip_row[1] = 1;
        strip_row[2] = 1;
        strip_row[3] = 0;
    }
    if (!SDL_SaveBMP(strip.get(), strip_indexed))
        return 13;
    auto frames = sprite_strip("strip-test", 1, 1, custom, 0, {56, 23, 45});
    // An out-of-range index in the final frame must reject the entire strip.
    strip_pixels[3] = 2;
    if (!SDL_SaveBMP(strip.get(), strip_indexed) ||
        !sprite_strip("strip-test", 1, 1, custom, 0, {56, 23, 45}).empty())
        return 24;
    std::remove(strip_indexed);
    if (frames.size() != 2 || frames[0]->width() != 2 || frames[0]->height() != 2 ||
        frames[0]->pixel(0, 0).a != 0 || frames[0]->pixel(1, 0) != custom[1] ||
        frames[1]->pixel(0, 1) != custom[1])
        return 14;

    const char* invalid_strip = "strip-test.idx.bmp";
    SurfacePtr malformed(SDL_CreateSurface(3, 2, SDL_PIXELFORMAT_INDEX8), SDL_DestroySurface);
    if (!malformed || !SDL_CreateSurfacePalette(malformed.get()) || !SDL_SaveBMP(malformed.get(), invalid_strip))
        return 15;
    SurfacePtr rgb_strip(SDL_CreateSurface(4, 2, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!rgb_strip)
        return 16;
    auto* rgb_pixels = static_cast<std::uint8_t*>(rgb_strip->pixels);
    for (int y = 0; y < 2; ++y) {
        auto* rgb_row = rgb_pixels + y * rgb_strip->pitch;
        for (int x = 0; x < 4; ++x) {
            const auto color = x < 2 ? SDL_Color{56, 23, 45, 255} : SDL_Color{3, 5, 7, 255};
            std::ranges::copy(std::array{color.r, color.g, color.b, color.a}, rgb_row + 4 * x);
        }
    }
    if (!SDL_SaveBMP(rgb_strip.get(), "strip-test.bmp"))
        return 17;
    auto rgb_frames = sprite_strip("strip-test", 1, 1, std::span(custom).first(1), 1, {56, 23, 45});
    std::remove(invalid_strip);
    std::remove("strip-test.bmp");
    if (rgb_frames.size() != 2 || rgb_frames[0]->width() != 2 || rgb_frames[0]->pixel(0, 0).a != 0 ||
        rgb_frames[1]->pixel(0, 0) != def::Color{3, 5, 7})
        return 18;

    SurfacePtr one_x(SDL_CreateSurface(2, 1, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!one_x)
        return 19;
    auto* one_x_pixels = static_cast<std::uint8_t*>(one_x->pixels);
    std::fill_n(one_x_pixels, 8, 255);
    if (!SDL_SaveBMP(one_x.get(), "strip-test.bmp"))
        return 20;
    auto one_x_frames = sprite_strip("strip-test", 1, 1, custom, {}, {});
    std::remove("strip-test.bmp");
    if (one_x_frames.size() != 2 || one_x_frames[0]->width() != 1 || one_x_frames[1]->width() != 1)
        return 21;

#if SDL_VERSION_ATLEAST(3, 4, 0)
    SurfacePtr png_strip(SDL_CreateSurface(2, 1, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!png_strip)
        return 25;
    auto* png_pixels = static_cast<std::uint8_t*>(png_strip->pixels);
    const std::array<std::uint8_t, 8> png_bytes{10, 20, 30, 0, 40, 50, 60, 128};
    std::ranges::copy(png_bytes, png_pixels);
    if (!SDL_SavePNG(png_strip.get(), "strip-test.png"))
        return 26;
    auto png_frames = sprite_strip("strip-test", 1, 1, custom, {}, {10, 20, 30});
    std::remove("strip-test.png");
    if (png_frames.size() != 2 || png_frames[0]->pixel(0, 0) != def::Color{10, 20, 30, 0} ||
        png_frames[1]->pixel(0, 0) != def::Color{40, 50, 60, 128})
        return 27;

    SurfacePtr png_sprite(SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!png_sprite)
        return 30;
    for (int y = 0; y < 2; ++y)
        std::ranges::copy(png_bytes, static_cast<std::uint8_t*>(png_sprite->pixels) + y * png_sprite->pitch);
    if (!SDL_SavePNG(png_sprite.get(), "sheet-test.png") || !SDL_SaveBMP(rgb_strip.get(), "sheet-test.bmp"))
        return 28;
    auto png_preferred = sprite_replacement("sheet-test", base, custom, 0, {56, 23, 45});
    std::remove("sheet-test.png");
    std::remove("sheet-test.bmp");
    if (!png_preferred || png_preferred->width() != 2 || png_preferred->pixel(0, 0).a != 0 ||
        png_preferred->pixel(1, 0) != def::Color{40, 50, 60, 128})
        return 29;
#endif

    if (!SDL_SaveBMP(malformed.get(), "strip-test.idx.bmp"))
        return 22;
    const auto rejected = sprite_strip("strip-test", 1, 1, custom, {}, {});
    std::remove("strip-test.idx.bmp");
    if (!rejected.empty())
        return 23;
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
