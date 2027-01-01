#pragma once
#include "media.hpp"
#include "diagnostics.hpp"
#include "overlay.hpp"
#include <SDL3/SDL.h>
#include <string>
#include <string_view>

namespace def::sdl {
enum class Align { left, center, right };
// Use the default renderer scale and viewport. All coordinates and font
// sizes are physical output pixels, including on high-density displays.
class Overlay {
public:
    explicit Overlay(SDL_Renderer* renderer, std::string font_path = {});
    ~Overlay();
    void update();
    void invalidate();
    void debug(const Diagnostics& stats) const;
    Box output() const { return output_; }
    Box safe() const { return safe_; }
    float density() const { return density_; }
    double pixels_per_mm() const;
    UiFont font_metrics() const;
    void fill(Box box, Color color, int radius = 0) const;
    void paint(int design_width, int design_height, std::span<const UiDraw> items) const;
    Box text(Box box, std::string_view label, int px, Color color, Align align = Align::center, bool shrink = true) const;

private:
    struct Cache;
    SDL_Renderer* renderer_;
    std::unique_ptr<Cache> cache_;
    Box output_{}, safe_{};
    float density_ = 1;
};
} // namespace def::sdl
