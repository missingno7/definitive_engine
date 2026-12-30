#include <definitive/sdl_host.hpp>
#include <definitive/sdl_transition.hpp>

using namespace def::sdl;

int main() {
    auto closed = centered_squeeze_rows(8, 0);
    auto open = centered_squeeze_rows(8, 8);
    auto half = centered_squeeze_rows(8, 4);
    if (std::any_of(closed.begin(), closed.end(), [](int row) { return row != -1; }) ||
        open != VerticalRowMap{0, 1, 2, 3, 4, 5, 6, 7} || half != VerticalRowMap{-1, -1, 0, 2, 4, 6, -1, -1})
        return 1;

    if (!SDL_Init(SDL_INIT_VIDEO))
        return 2;
    {
        Display display("transition", 80, 40, 20, 10, false, SDL_WINDOW_HIDDEN);
        FrozenScene frozen(display.renderer(), 20, 10);
        SDL_Rect outer{3, 2, 70, 32}, restored{};
        if (!SDL_SetRenderClipRect(display.renderer(), &outer) ||
            !SDL_SetRenderScale(display.renderer(), 1, 1))
            return 3;
        frozen.capture([&] {
            SDL_SetRenderDrawColor(display.renderer(), 255, 0, 0, 255);
            SDL_RenderClear(display.renderer());
            SDL_FRect bottom{0, 5, 20, 5};
            SDL_SetRenderDrawColor(display.renderer(), 0, 255, 0, 255);
            SDL_RenderFillRect(display.renderer(), &bottom);
        });
        if (SDL_GetRenderTarget(display.renderer()) ||
            !SDL_GetRenderClipRect(display.renderer(), &restored) || !SDL_RectsEqual(&outer, &restored))
            return 4;
        SDL_SetRenderClipRect(display.renderer(), nullptr);
        SDL_SetRenderScale(display.renderer(), 1, 1);
        SDL_SetRenderDrawColor(display.renderer(), 0, 0, 0, 255);
        SDL_RenderClear(display.renderer());
        auto rows = centered_squeeze_rows(10, 4);
        frozen.draw(display.renderer(), {0, 0, 80, 40}, rows);
        auto* pixels = SDL_RenderReadPixels(display.renderer(), nullptr);
        if (!pixels)
            return 5;
        auto color_at = [&](int x, int y, Uint8 r, Uint8 g) {
            Uint8 actual_r{}, actual_g{}, b{}, a{};
            return SDL_ReadSurfacePixel(pixels, x, y, &actual_r, &actual_g, &b, &a) && actual_r == r &&
                   actual_g == g;
        };
        // The entire high-resolution frozen frame is mapped in one pass. Black
        // bands come from the destination clear, with the original colors intact.
        bool ok = color_at(40, 8, 0, 0) && color_at(40, 14, 255, 0) && color_at(40, 22, 0, 255) &&
                  color_at(40, 28, 0, 0);
        SDL_DestroySurface(pixels);
        if (!ok)
            return 6;
        SDL_SetRenderDrawColor(display.renderer(), 0, 0, 0, 255);
        SDL_RenderClear(display.renderer());
        frozen.squeeze(display.renderer(), {0, 0, 80, 40}, 0.5);
        auto* smooth = SDL_RenderReadPixels(display.renderer(), nullptr);
        if (!smooth)
            return 7;
        Uint8 r{}, g{}, b{}, a{};
        const bool resized = SDL_ReadSurfacePixel(smooth, 40, 2, &r, &g, &b, &a) && r == 0 && g == 0 &&
                             SDL_ReadSurfacePixel(smooth, 40, 25, &r, &g, &b, &a) && r == 0 && g == 255 &&
                             SDL_ReadSurfacePixel(smooth, 40, 38, &r, &g, &b, &a) && r == 0 && g == 0;
        SDL_DestroySurface(smooth);
        if (!resized)
            return 8;
        SDL_SetRenderTarget(display.renderer(), nullptr);
    }
    SDL_Quit();
}
