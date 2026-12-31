#include <definitive/sdl_bitmap.hpp>
#include <definitive/sdl_paths.hpp>

int main() {
    using namespace def::sdl;
    if (directory("folder/test/") != std::filesystem::path("folder/test") || !directory(nullptr).empty())
        return 1;

    SurfacePtr image(SDL_CreateSurface(4, 3, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!image) return 2;
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(image.get()), SDL_DestroyRenderer);
    if (!renderer || !SDL_SetRenderDrawColor(renderer.get(), 40, 50, 60, 255) ||
        !SDL_RenderClear(renderer.get())) return 3;

    const SDL_Rect region{1, 0, 2, 1};
    const auto read = read_pixels(renderer.get(), &region, SDL_PIXELFORMAT_XRGB8888);
    if (!read || read->w != 2 || read->h != 1 || read->format != SDL_PIXELFORMAT_XRGB8888) return 4;
    Uint8 r{}, g{}, b{}, a{};
    if (!SDL_ReadSurfacePixel(read.get(), 0, 0, &r, &g, &b, &a) || r != 40 || g != 50 || b != 60)
        return 5;
}
