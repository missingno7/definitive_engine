#include <definitive/sdl_bitmap_overlay.hpp>
#include <array>
#include <cstdlib>

int main() {
    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    using Renderer = std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)>;
    Surface target(SDL_CreateSurface(4, 2, SDL_PIXELFORMAT_ARGB8888), SDL_DestroySurface);
    Renderer renderer(SDL_CreateSoftwareRenderer(target.get()), SDL_DestroyRenderer);
    if (!renderer) return 1;
    def::sdl::BitmapOverlay overlay;
    constexpr std::uint32_t red = 0xffff0000, green = 0xff00ff00, blue = 0xff0000ff;
    std::array<std::uint32_t, 2> pixels{red, 0};
    auto check = [&](int width, std::uint64_t version, std::uint32_t left, std::uint32_t right) {
        if (!SDL_SetRenderDrawColor(renderer.get(), 0, 0, 255, 255) || !SDL_RenderClear(renderer.get()) ||
            !overlay.draw(renderer.get(), 4, 2, {width, 1, pixels, version}) ||
            !SDL_FlushRenderer(renderer.get())) return false;
        for (int y = 0; y < 2; ++y) {
            const auto* row = reinterpret_cast<const Uint32*>(
                static_cast<const Uint8*>(target->pixels) + y * target->pitch);
            for (int x = 0; x < 4; ++x)
                if (row[x] != (x < 2 ? left : right)) return false;
        }
        return true;
    };
    if (!check(2, 0, red, blue)) return 2;
    pixels[0] = green;
    if (!check(2, 0, red, blue) || !check(2, 1, green, blue)) return 3;
    if (!check(1, 1, green, green)) return 4;
    pixels[0] = red;
    overlay.invalidate();
    if (!check(1, 1, red, red)) return 5;
    if (overlay.draw(renderer.get(), 4, 2, {2, 2, pixels, 2})) return 6;
    return 0;
}
