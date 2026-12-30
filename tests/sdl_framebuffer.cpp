#include <definitive/sdl_pointer.hpp> // also declares a Phase: the headers must work together
#include <definitive/sdl_framebuffer.hpp>
#include <array>
#include <cmath>
#include <memory>

int main() {
    using namespace def;
    constexpr Box odd{0, 0, 641, 481};
    const auto aligned = project_frame(odd, 320, 224, 1, FrameScale::integer, FrameAlignment::pixel);
    const auto centered = project_frame(odd, 320, 224, 1, FrameScale::integer, FrameAlignment::fractional);
    if (aligned.x != 0 || aligned.y != 16 || centered.x != 0.5f || centered.y != 16.5f ||
        centered.w != 640 || centered.h != 448) return 1;
    const auto small = project_frame({0, 0, 201, 140}, 320, 224, 1, FrameScale::integer,
                                     FrameAlignment::fractional);
    if (small.x != .5f || small.w != 200 || small.h != 140) return 2;
    const auto wide = project_frame({0, 0, 1920, 1080}, 320, 200, 5. / 6, FrameScale::fit,
                                    FrameAlignment::pixel);
    if (wide.x != 240 || wide.w != 1440 || wide.h != 1080) return 3;
    const auto fit = project_frame(odd, 320, 224, 1, FrameScale::fit, FrameAlignment::fractional);
    if (fit.w != 641 || fit.h != 448.7f || fit.y != (481.f - fit.h) / 2) return 4;

    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> target(
        SDL_CreateSurface(8, 4, SDL_PIXELFORMAT_ARGB8888), SDL_DestroySurface);
    if (!target) return 5;
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(target.get()), SDL_DestroyRenderer);
    if (!renderer) return 6;
    sdl::FramePresenter screen(renderer.get(), FrameAlignment::pixel);
    if (screen.window_to_frame(0, 0)) return 7;
    constexpr std::uint32_t red = 0xff0000, green = 0x00ff00, blue = 0x0000ff;
    std::array<std::uint32_t, 17> pixels{};
    pixels.fill(red);
    const XrgbFrame frame{4, 4, pixels, 1., 2, 1};
    auto pixel = [&](int x) {
        SDL_FlushRenderer(renderer.get());
        return static_cast<const Uint32*>(target->pixels)[x] & 0xffffffu;
    };
    if (!screen.draw(frame, Filter::Nearest, FrameScale::fit) || pixel(1) || pixel(2) != red ||
        pixel(5) != red || pixel(6)) return 8;
    const auto center = screen.window_to_frame(.5f, .5f);
    const auto margin = screen.window_to_frame(0, 0);
    if (!center || center->x != 1 || center->y != 1 || !margin || margin->x != -1) return 9;
    std::array<std::uint32_t, 2> ui{0xff000000u | blue, 0};
    UiLayer layer{2, 1, ui, 7};
    if (!screen.bitmap(&layer) || pixel(0) != blue || pixel(4) != red) return 10;
    pixels.fill(green);
    if (!screen.draw(frame, Filter::Nearest, FrameScale::stretch) || pixel(7) != red) return 11;
    screen.invalidate();
    ui[0] = 0xff000000u | red;
    if (screen.window_to_frame(0, 0) || !screen.draw(frame, Filter::Nearest, FrameScale::stretch) ||
        !screen.bitmap(&layer) || pixel(0) != red || pixel(7) != green) return 12;
    if (screen.draw({5, 5, pixels}, Filter::Nearest, FrameScale::fit)) return 13;
    std::array<std::uint32_t, 1> dot{0xff000000u | blue};
    UiStamp stamp{{0, 0, 1, 1}, dot, 0};
    layer.stamps = {&stamp, 1};
    if (!screen.bitmap(&layer) || pixel(0) != blue || pixel(4) != green) return 14;
    stamp.bounds.x = 1;
    dot[0] = 0xff000000u | red; // no version bump, still cached
    if (!screen.bitmap(&layer) || pixel(0) != red || pixel(7) != blue) return 15;
    screen.invalidate();
    if (!screen.draw(frame, Filter::Nearest, FrameScale::stretch) ||
        !screen.bitmap(&layer) || pixel(7) != red) return 16;
    stamp.bounds.w = 2;
    if (screen.bitmap(&layer)) return 17;

    Diagnostics stats;
    stats.enabled = true;
    sdl::FramePresenter measured(renderer.get(), FrameAlignment::pixel, &stats);
    layer.stamps = {};
    if (!measured.draw(frame, Filter::Nearest, FrameScale::fit) || !measured.bitmap(&layer) ||
        !measured.bitmap(nullptr) || stats[def::Phase::upload].samples != 1 || stats[def::Phase::ui].samples != 1) return 18;
    return 0;
}
