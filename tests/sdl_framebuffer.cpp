#include <definitive/sdl_pointer.hpp> // also declares a Phase: the headers must work together
#include <definitive/sdl_framebuffer.hpp>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>

namespace {

using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

bool same_pixels(SDL_Renderer* a, SDL_Renderer* b) {
    auto read = [](SDL_Renderer* renderer) {
        Surface pixels(SDL_RenderReadPixels(renderer, nullptr), SDL_DestroySurface);
        return Surface(pixels ? SDL_ConvertSurface(pixels.get(), SDL_PIXELFORMAT_RGBA32) : nullptr,
                       SDL_DestroySurface);
    };
    const auto left = read(a);
    const auto right = read(b);
    if (!left || !right || left->w != right->w || left->h != right->h)
        return false;
    for (int y = 0; y < left->h; ++y) {
        const auto* lhs = static_cast<const char*>(left->pixels) + left->pitch * y;
        const auto* rhs = static_cast<const char*>(right->pixels) + right->pitch * y;
        if (std::memcmp(lhs, rhs, std::size_t(left->w) * 4) != 0)
            return false;
    }
    return true;
}

bool check_resized_readbacks() {
    using namespace def;
    using Window = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
    using Renderer = std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)>;
    if (!SDL_Init(SDL_INIT_VIDEO)) return false;
    struct Quit { ~Quit() { SDL_QuitSubSystem(SDL_INIT_VIDEO); } } quit;
    Window old_window(SDL_CreateWindow("reference", 320, 240, SDL_WINDOW_HIDDEN), SDL_DestroyWindow);
    Window new_window(SDL_CreateWindow("presenter", 320, 240, SDL_WINDOW_HIDDEN), SDL_DestroyWindow);
    if (!old_window || !new_window) return false;
    Renderer before(SDL_CreateRenderer(old_window.get(), "software"), SDL_DestroyRenderer);
    Renderer after(SDL_CreateRenderer(new_window.get(), "software"), SDL_DestroyRenderer);
    if (!before || !after) return false;

    std::vector<std::uint32_t> pixels(320 * 240);
    for (std::size_t i = 0; i < pixels.size(); ++i)
        pixels[i] = std::uint32_t(i * 7919) & 0x00ffffff;
    const XrgbFrame frame{320, 240, pixels, 1, 1, 1};
    const std::array<std::uint32_t, 4> overlay_pixels{0x80ff0000, 0, 0, 0x800000ff};
    sdl::Picture picture(before.get());
    sdl::BitmapOverlay overlay;
    auto alignment = FrameAlignment::pixel;
    sdl::FramePresenter pixel(after.get(), FrameAlignment::pixel);
    sdl::FramePresenter fractional(after.get(), FrameAlignment::fractional);
    auto draw_reference = [&](int w, int h, Box safe, FrameScale mode, const UiLayer& layer) {
        const auto r = project_frame(safe, frame.width, frame.height,
                                     frame.pixel_aspect, mode, alignment);
        const SDL_FRect dst{r.x, r.y, r.w, r.h};
        picture.upload_xrgb(frame.width, frame.height, pixels, Filter::Linear, false, frame.serial);
        return SDL_SetRenderDrawColor(before.get(), 0, 0, 0, 255) && SDL_RenderClear(before.get()) &&
               SDL_RenderTexture(before.get(), picture.get(), nullptr, &dst) &&
               overlay.draw(before.get(), w, h, layer);
    };

    for (auto* presenter : {&pixel, &fractional}) {
        alignment = presenter == &pixel ? FrameAlignment::pixel : FrameAlignment::fractional;
        for (const auto size : {SDL_Point{640, 480}, SDL_Point{1280, 720}, SDL_Point{641, 481},
                                SDL_Point{481, 641}, SDL_Point{640, 480}}) {
            if (!SDL_SetWindowSize(old_window.get(), size.x, size.y) ||
                !SDL_SetWindowSize(new_window.get(), size.x, size.y) ||
                !SDL_SyncWindow(old_window.get()) || !SDL_SyncWindow(new_window.get()))
                return false;
            int w{}, h{};
            if (!SDL_GetCurrentRenderOutputSize(after.get(), &w, &h) || w != size.x || h != size.y)
                return false;
            int serial = 0;
            for (auto mode : {FrameScale::fit, FrameScale::integer, FrameScale::stretch}) {
                const Box notch = w > h ? Box{37, 0, w - 45, h - 9} : Box{0, 37, w, h - 50};
                for (Box safe : {Box{0, 0, w, h}, notch}) {
                    std::array<std::uint32_t, 4> moved{};
                    const int offset = safe == notch;
                    for (std::size_t i = 0; i < moved.size(); ++i)
                        moved[i] = overlay_pixels[(i + offset) % moved.size()];
                    const UiLayer layer{2, 2, moved, std::uint64_t(++serial)};
                    if (!SDL_SetRenderDrawColor(after.get(), 255, 0, 255, 255) || !SDL_RenderClear(after.get()) ||
                        !SDL_SetRenderDrawBlendMode(after.get(), SDL_BLENDMODE_BLEND) ||
                        !draw_reference(w, h, safe, mode, layer) ||
                        !presenter->draw(frame, Filter::Linear, mode, safe) ||
                        !presenter->bitmap(&layer) || !same_pixels(before.get(), after.get())) {
                        std::cerr << "Readback differs at " << w << "x" << h << " mode " << int(mode) << '\n';
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

} // namespace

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
    constexpr std::uint32_t red = 0xff0000, green = 0x00ff00, blue = 0x0000ff;
    std::array<std::uint32_t, 17> pixels{};
    pixels.fill(red);
    const XrgbFrame frame{4, 4, pixels, 1., 2, 1};
    const auto projection = screen.layout(2, 2, frame.pixel_aspect, FrameScale::fit);
    if (!projection) return 7;
    const auto center = projection->point(float(projection->output_w) / 2, float(projection->output_h) / 2);
    const auto margin = projection->point(0, 0);
    if (!center || center->x != 1 || center->y != 1 || !margin || margin->x != -1) return 9;
    auto pixel = [&](int x) {
        SDL_FlushRenderer(renderer.get());
        return static_cast<const Uint32*>(target->pixels)[x] & 0xffffffu;
    };
    if (!screen.draw(frame, Filter::Nearest, *projection) || pixel(1) || pixel(2) != red ||
        pixel(5) != red || pixel(6)) return 8;
    const SDL_Rect clipped{2, 0, 4, 4};
    if (!SDL_SetRenderDrawColor(renderer.get(), 0, 0, 255, 255) || !SDL_RenderClear(renderer.get()) ||
        !SDL_SetRenderViewport(renderer.get(), &clipped) ||
        !screen.draw(frame, Filter::Nearest, *projection) || pixel(0) ||
        !SDL_SetRenderViewport(renderer.get(), nullptr) ||
        !screen.draw(frame, Filter::Nearest, *projection)) return 20;
    std::array<std::uint32_t, 2> ui{0xff000000u | blue, 0};
    UiLayer layer{2, 1, ui, 7};
    if (!screen.bitmap(&layer) || pixel(0) != blue || pixel(4) != red) return 10;
    pixels.fill(green);
    if (!screen.draw(frame, Filter::Nearest, FrameScale::stretch) || pixel(7) != red) return 11;
    screen.invalidate();
    ui[0] = 0xff000000u | red;
    if (!projection->point(0, 0) || !screen.draw(frame, Filter::Nearest, FrameScale::stretch) ||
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
    if (!check_resized_readbacks()) {
        std::cerr << SDL_GetError() << '\n';
        return 19;
    }
    return 0;
}
