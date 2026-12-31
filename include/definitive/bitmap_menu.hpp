#pragma once
#include "menu.hpp"
#include "ui_canvas.hpp"

namespace def {
namespace dialog_colour {
inline constexpr std::uint32_t kDim = 0x96000000;
inline constexpr std::uint32_t kPanel = 0xF01C2230;
inline constexpr std::uint32_t kBorder = 0xFF8090B0;
inline constexpr std::uint32_t kTitle = 0xFFFFE080;
inline constexpr std::uint32_t kText = 0xFFE8E8E8;
inline constexpr std::uint32_t kMuted = 0xFF8890A0;
inline constexpr std::uint32_t kValue = 0xFF90D0FF;
inline constexpr std::uint32_t kSelected = 0xFF3A4A70;
inline constexpr std::uint32_t kTabOn = 0xFF4A5A88;
inline constexpr std::uint32_t kWarn = 0xFFFF9070;
}

inline std::string fit_menu_text(std::string_view text, int limit) {
    if (limit <= 0) return {};
    return std::string(text.substr(0, static_cast<std::size_t>(limit)));
}

// Geometry and common drawing for settings embedded in an 8x8 canvas.
// The client draws its rows and supplies the same values to hit testing.
struct BitmapSettingsPanel {
    Box bounds, close;
    std::vector<Box> tabs;
    int row_height = 12, text_y{}, top{}, footer{}, visible{}, chars{};

    void draw(Canvas8& canvas, std::span<const char* const> names, int selected, int most,
              int height, int max_width, int footer_rows, UiDraw::Align align = UiDraw::Align::center);
    Box row(int offset) const { return {bounds.x + 4, top + offset * row_height, bounds.w - 8, row_height}; }
    std::optional<int> tab_at(int x, int y, int count) const {
        const auto limit = std::min(tabs.size(), static_cast<std::size_t>(std::max(0, count)));
        const auto hit = first_hit(limit, x, y, [&](auto i) { return tabs[i]; });
        return hit ? std::optional(int(*hit)) : std::nullopt;
    }
    void scroll_indicators(Canvas8& canvas, int first, int count) const;
};

class BitmapPauseMenu {
    MenuCursor cursor_;
    std::vector<Box> items_;
    bool open_ = false;

public:
    void open() { open_ = true; cursor_ = {}; items_.clear(); }
    void close() { open_ = false; }
    bool is_open() const { return open_; }
    int item() const { return cursor_.row; }
    void step(int count, int direction) { cursor_.step(count, direction); }
    std::optional<int> tap(int x, int y);
    void draw(Canvas8& canvas, std::span<const std::string_view> names, bool touch = false);
};
} // namespace def
