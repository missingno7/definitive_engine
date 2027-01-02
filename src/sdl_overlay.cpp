#include <SDL3_ttf/SDL_ttf.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <definitive/sdl_overlay.hpp>
#include <definitive/sdl_touch_metrics.hpp>
#include <map>
#include <stdexcept>
#ifdef DEF_PLAYER_EMBED_FONT
#include <definitive/windows_resource.hpp>
#endif

namespace def::sdl {
void Overlay::debug(const Diagnostics& stats) const {
    if (!stats.overlay)
        return;
    const int px = std::clamp(safe_.w / 55, 14, 26);
    auto ms = [&](Phase phase) { return static_cast<double>(stats[phase].last_ns) / 1e6; };
    char line[192];
    std::snprintf(line, sizeof line, "Frame %.1f   Sim %.1f   Render %.1f   Audio %.1f   Queue %.1f ms",
                  ms(Phase::frame), ms(Phase::simulation), ms(Phase::render), ms(Phase::audio),
                  ms(Phase::queue));
    Box bar{safe_.x, safe_.y, safe_.w, px * 2};
    fill(bar, {12, 16, 24, 220});
    text(bar, line, px, {235, 245, 255, 255});
}
namespace {
void require(bool ok) {
    if (!ok)
        throw std::runtime_error(SDL_GetError());
}
template <auto destroy, class T> auto own(T* handle) {
    require(handle != nullptr);
    return std::unique_ptr<T, decltype(destroy)>(handle, destroy);
}
struct Library {
    Library() { require(TTF_Init()); }
    ~Library() { TTF_Quit(); }
};
} // namespace
struct Overlay::Cache {
    Library library;
    std::string path;
    std::map<int, std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)>> fonts;
    std::map<std::pair<int, std::string>, std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>> labels;

    TTF_Font* open_font(int size) const {
#ifdef DEF_PLAYER_EMBED_FONT
        if (path.empty()) {
            const auto font = windows::resource(109);
            require(!font.empty());
            return TTF_OpenFontIO(SDL_IOFromConstMem(font.data(), font.size()), true, float(size));
        }
#endif
        return TTF_OpenFont(path.c_str(), float(size));
    }

    TTF_Font* font(int size) {
        if (!fonts.contains(size)) {
            if (fonts.size() >= 12)
                fonts.clear();
            fonts.emplace(size, own<TTF_CloseFont>(open_font(size)));
        }
        return fonts.at(size).get();
    }

    SDL_Texture* label(SDL_Renderer* renderer, int size, std::string_view str) {
        auto key = std::pair{size, std::string(str)};
        if (auto it = labels.find(key); it != labels.end())
            return it->second.get();
        if (labels.size() >= 192)
            labels.clear();
        auto surface = own<SDL_DestroySurface>(
            TTF_RenderText_Blended(font(size), str.data(), str.size(), {255, 255, 255, 255}));
        auto texture = own<SDL_DestroyTexture>(SDL_CreateTextureFromSurface(renderer, surface.get()));
        return labels.emplace(std::move(key), std::move(texture)).first->second.get();
    }
};
Overlay::Overlay(SDL_Renderer* renderer, std::string path)
    : renderer_(renderer), cache_(std::make_unique<Cache>()) {
#ifndef DEF_PLAYER_EMBED_FONT
    if (path.empty()) {
#ifdef SDL_PLATFORM_ANDROID
        path = "BarlowCondensed-SemiBold.ttf"; // SDL reads packaged assets by relative path.
#else
        auto base = SDL_GetBasePath();
        require(base != nullptr);
        path = std::string(base) + "BarlowCondensed-SemiBold.ttf";
#endif
    }
#endif
    cache_->path = std::move(path);
    update();
}
Overlay::~Overlay() = default;
UiFont Overlay::font_metrics() const {
    return {cache_.get(), [](const void* face, std::string_view label, int pixels) {
        if (label.empty()) return Box{};
        auto* font = static_cast<Cache*>(const_cast<void*>(face))->font(pixels);
        Box measured;
        require(TTF_GetStringSize(font, label.data(), label.size(), &measured.w, &measured.h));
        return measured;
    }};
}
double Overlay::pixels_per_mm() const { return touch_pixels_per_mm(SDL_GetRenderWindow(renderer_)); }
void Overlay::invalidate() { cache_->labels.clear(); }
void Overlay::update() {
    int w, h;
    require(SDL_GetRenderOutputSize(renderer_, &w, &h));
    SDL_Rect rect;
    require(SDL_GetRenderSafeArea(renderer_, &rect));
    output_ = {0, 0, std::max(1, w), std::max(1, h)};
    const SDL_Rect full{0, 0, output_.w, output_.h};
    SDL_Rect bounded{};
    safe_ = SDL_GetRectIntersection(&rect, &full, &bounded) ?
        Box{bounded.x, bounded.y, bounded.w, bounded.h} : output_;
    auto window = SDL_GetRenderWindow(renderer_);
    density_ = window ? SDL_GetWindowDisplayScale(window) : 1.f;
    if (!(density_ > 0))
        density_ = 1;
}
void Overlay::fill(Box b, Color c, int radius) const {
    if (b.w < 1 || b.h < 1)
        return;
    radius = std::clamp(radius, 0, std::min(b.w, b.h) / 2);
    auto draw = [&](int x, int y, int w, int h, Uint8 alpha) {
        if (w <= 0 || h <= 0 || !alpha)
            return;
        require(SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, alpha));
        SDL_FRect rect{float(x), float(y), float(w), float(h)};
        require(SDL_RenderFillRect(renderer_, &rect));
    };
    draw(b.x, b.y + radius, b.w, b.h - 2 * radius, c.a);
    for (int row = 0; row < radius; ++row) {
        double y = radius - row - 0.5;
        double inset = radius - std::sqrt(double(radius) * radius - y * y);
        int edge = int(inset);
        auto alpha = Uint8(std::round(c.a * (1 - (inset - edge))));
        for (int top : {b.y + row, b.y + b.h - 1 - row}) {
            draw(b.x + edge + 1, top, b.w - 2 * edge - 2, 1, c.a);
            draw(b.x + edge, top, 1, 1, alpha);
            draw(b.x + b.w - edge - 1, top, 1, 1, alpha);
        }
    }
}
void Overlay::paint(int w, int h, std::span<const UiDraw> items) const {
    if (w <= 0 || h <= 0)
        throw std::invalid_argument("invalid overlay size");
    struct Blend {
        SDL_Renderer* renderer;
        SDL_BlendMode previous{};
        explicit Blend(SDL_Renderer* r) : renderer(r) { require(SDL_GetRenderDrawBlendMode(r, &previous)); }
        ~Blend() { SDL_SetRenderDrawBlendMode(renderer, previous); }
    } blend(renderer_);
    require(SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND));
    const double sx = double(output_.w) / w, sy = double(output_.h) / h;
    for (const auto& item : items) {
        auto b = item.bounds;
        int x = int(std::lround(b.x * sx)), y = int(std::lround(b.y * sy));
        Box dst{x, y, int(std::lround((double(b.x) + b.w) * sx)) - x,
                int(std::lround((double(b.y) + b.h) * sy)) - y};
        const auto c = def::detail::unpack_rgb(item.argb, std::uint8_t(item.argb >> 24));
        switch (item.kind) {
        case UiDraw::Kind::fill:
            fill(dst, c);
            break;
        case UiDraw::Kind::surface: {
            const int short_side = std::min(dst.w, dst.h);
            const int radius = item.surface == UiDraw::Surface::panel ? std::min(24, short_side / 12)
                : std::clamp(short_side / 5, 2, 12);
            if (const auto edge = item.outline) {
                fill(dst, def::detail::unpack_rgb(edge, 90), radius);
                fill({dst.x + 1, dst.y + 1, dst.w - 2, dst.h - 2}, c, std::max(0, radius - 1));
            } else {
                fill(dst, c, radius);
            }
            break;
        }
        case UiDraw::Kind::text:
            text(dst, item.label, item.text_pixels ? int(std::lround(item.text_pixels * sy)) : dst.h,
                 c, item.align, item.text_role == UiDraw::TextRole::ordinary);
            break;
        case UiDraw::Kind::ring: {
            double outer = std::min(dst.w, dst.h) / 2.0;
            double inner = std::max(0.0, outer - item.thickness * std::min(sx, sy));
            int cx = x + dst.w / 2, cy = y + dst.h / 2;
            for (int j = -int(outer); j < int(outer); ++j) {
                double d = (j + 0.5) * (j + 0.5);
                auto extent = [d](double r) { return int(std::sqrt(std::max(0.0, r * r - d)) + 0.5); };
                int a = extent(outer), z = extent(inner);
                fill({cx - a, cy + j, a - z, 1}, c);
                fill({cx + z, cy + j, a - z, 1}, c);
            }
            break;
        }
        }
    }
}
Box Overlay::text(Box b, std::string_view label, int size, Color c, Align align, bool shrink) const {
    if (label.empty() || b.w < 1 || b.h < 1)
        return {};
    int pixels = std::clamp(size, 1, 1024);
    auto image = cache_->label(renderer_, pixels, label);
    // Re-rasterize at the final size instead of stretching a low-res texture.
    while (shrink && (image->w > b.w || image->h > b.h) && pixels > 1) {
        pixels = std::max(1, int(pixels * std::min(double(b.w) / image->w, double(b.h) / image->h)));
        image = cache_->label(renderer_, pixels, label);
    }
    if (image->w > b.w || image->h > b.h)
        return {};
    int extra = b.w - image->w;
    int x = b.x + (align == Align::left ? 0 : align == Align::center ? extra / 2 : extra);
    int y = b.y + (b.h - image->h) / 2;
    SDL_FRect dest{float(x), float(y), float(image->w), float(image->h)};
    require(SDL_SetTextureColorMod(image, c.r, c.g, c.b));
    require(SDL_SetTextureAlphaMod(image, c.a));
    require(SDL_RenderTexture(renderer_, image, nullptr, &dest));
    return {x, y, image->w, image->h};
}
} // namespace def::sdl
