#pragma once
#include <definitive/overlay.hpp>
#include <definitive/settings_rows.hpp>

namespace def {
// Fixed 8x8 cell layout with one output per instance. A bitmap font must
// outlive the canvas. With no font, record commands for a scalable backend.
class Canvas8 {
public:
    using Font = std::uint8_t[128][8];
    explicit Canvas8(const Font* font = nullptr) : font_(font) {}
    bool commands() const { return !font_; }
    // Publish once after drawing. Reuse layer() while controls are unchanged.
    UiLayer publish();
    UiLayer layer() const { return {width_, height_, published_, version_, drawing_}; }
    void resize(int width, int height);
    int width() const { return width_; }
    int height() const { return height_; }
    const std::vector<std::uint32_t>& pixels() const { return pixels_; }
    std::uint32_t at(int x, int y) const { return pixels_.at(static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)); }

    std::span<const def::UiDraw> drawing() const { return drawing_; }
    void paint(std::span<const UiDraw> items);
    void clear();                                   // fully transparent
    void fill(Box r, std::uint32_t color);                   // blended over what is there
    void frame(Box r, std::uint32_t color, int thickness = 1);
    void disc(double centre_x, double centre_y, double radius, std::uint32_t color);   // filled circle
    void ring(double centre_x, double centre_y, double radius, double thickness, std::uint32_t color);
    // Text in the 8x8 font scaled by `scale`; characters outside 0x20..0x7E draw as '?' except
    // the code page 437 symbols below 0x20 (arrows). Returns the advance width.
    int text(int x, int y, std::string_view s, std::uint32_t color, int scale = 1,
             def::UiDraw::Align align = def::UiDraw::Align::center);
    // Draw with four-pixel horizontal padding and return the value's midpoint for hit testing.
    int setting_row(Box row, const SettingRow& item, std::uint32_t label_ink, std::uint32_t value_ink,
                    UiDraw::Align label_align = UiDraw::Align::left,
                    UiDraw::Align value_align = UiDraw::Align::right);
    static int text_width(std::string_view s, int scale = 1) { return static_cast<int>(s.size()) * 8 * scale; }

private:
    void blend(int x, int y, std::uint32_t c);

    int width_ = 0, height_ = 0;
    std::vector<std::uint32_t> pixels_;
    std::vector<def::UiDraw> drawing_;
    const Font* font_;
    std::vector<std::uint32_t> published_;
    std::uint64_t version_{};
    bool resized_{};
};

// Public domain 8x8 glyphs 0 to 127 in code page 437 order, for a canvas without a font of its own.
extern const Canvas8::Font font8;

}  // namespace def
