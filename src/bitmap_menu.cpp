#include "definitive/bitmap_menu.hpp"
#include "definitive/binding_editor.hpp"

namespace def {
using namespace dialog_colour;

namespace {
constexpr int primary = 15 * 8, secondary = 29 * 8;
}

void binding_columns(Canvas8& c, Box row) {
    const int y = row.y + (row.h - 8) / 2;
    c.text(row.x + 4 + primary, y, "Primary", kMuted, 1, UiDraw::Align::left);
    c.text(row.x + 4 + secondary, y, "Secondary", kMuted, 1, UiDraw::Align::left);
}

int binding_row(Canvas8& c, Box row, std::string_view label, std::span<const std::string> values,
                int selected_slot, bool waiting) {
    if (values.size() == 1) {
        return c.setting_row(row, {std::string(label), values.front()}, kText, waiting ? kTitle : kValue,
                             UiDraw::Align::center, UiDraw::Align::center);
    }
    const int y = row.y + (row.h - 8) / 2;
    c.text(row.x + 4, y, label, kText, 1, UiDraw::Align::left);
    for (int i = 0; i < 2; ++i) {
        const auto& value = values[static_cast<std::size_t>(i)];
        const int at = row.x + 4 + (i == 0 ? primary : secondary);
        const Box cell{at - 4, row.y + 1, std::min(secondary - primary - 6, row.x + row.w - at), row.h - 2};
        if (i == selected_slot) c.fill(cell, kTabOn);
        c.frame(cell, i == selected_slot ? kTitle : 0xFF465270);
        c.text(at, y, fit_menu_text(value, (cell.w - 6) / 8), value == "-" ? kMuted : kValue);
    }
    return row.x + secondary;
}

Box binding_prompt(Canvas8& c, std::string_view action, BindingDevice device, std::size_t slot,
                   std::int64_t remaining) {
    const bool key = device == BindingDevice::keyboard;
    const auto seconds = std::to_string((remaining + 999'999'999) / 1'000'000'000);
    const std::string lines[]{std::string(action) + (slot ? ", secondary" : ", primary"),
                              key ? "Press the new key" : "Press the new gamepad button",
                              (key ? "Esc or " : "Wait ") + seconds + " s: leave it as it is"};
    const int w = std::min(c.width() - 4, 8 * 34), h = 86;
    const Box box{(c.width() - w) / 2, (c.height() - h) / 2, w, h};
    c.fill(box, kPanel | 0xFF000000u);
    c.frame(box, kTitle);
    const std::uint32_t ink[]{kTitle, kText, kMuted};
    for (int i = 0; i < 3; ++i)
        c.text(box.x + (w - Canvas8::text_width(lines[i])) / 2, box.y + 10 + 16 * i, lines[i], ink[i]);
    const Box clear{box.x + w / 2 - 36, box.y + h - 26, 72, 20};
    c.frame(clear, kBorder);
    c.text(clear.x + (clear.w - Canvas8::text_width("Clear")) / 2, clear.y + 6, "Clear", kText);
    return clear;
}

void BitmapSettingsPanel::draw(Canvas8& c, std::span<const char* const> names, int selected, int most,
                               int height, int max_width, int footer_rows, UiDraw::Align align) {
    row_height = height;
    text_y = (height - 8) / 2;
    const int header = 2 * height + 6;
    const int footer_height = footer_rows * height + 4;
    const int w = std::min(c.width() - 4, max_width);
    const int h = std::min(c.height() - 4, header + most * height + footer_height);
    const int x = (c.width() - w) / 2, y = (c.height() - h) / 2;
    bounds = {x, y, w, h};
    close = {x + w - 8 * 7 - 6, y + 2, 8 * 7, height};
    top = y + header;
    footer = y + h - footer_height + 2;
    visible = std::max(1, (h - header - footer_height) / height);
    chars = (w - 16) / 8;
    c.fill(bounds, kPanel);
    c.frame(bounds, kBorder);
    c.text(x + 8, y + text_y + 2, "SETTINGS", kTitle, 1, align);
    c.frame(close, kBorder);
    c.text(close.x + 4, close.y + text_y, "Close", kText);
    tabs.resize(names.size());
    const int width = (w - 8) / int(names.size());
    for (int i = 0; i < int(names.size()); ++i) {
        const auto tab = tabs[i] = {x + 4 + i * width, y + height + 4, width - 2, height};
        const bool current = i == selected;
        if (current) c.fill(tab, kTabOn);
        c.frame(tab, kBorder);
        const auto name = fit_menu_text(names[i], (width - 4) / 8);
        c.text(tab.x + (tab.w - Canvas8::text_width(name)) / 2, tab.y + text_y, name, current ? kTitle : kText);
    }
}

void BitmapSettingsPanel::scroll_indicators(Canvas8& c, int first, int count) const {
    const int x = bounds.x + bounds.w - 14;
    if (first > 0) c.text(x, top - 9, "\x1E", kMuted);
    if (first + visible < count) c.text(x, top + visible * row_height, "\x1F", kMuted);
}

std::optional<int> BitmapPauseMenu::tap(int x, int y) {
    if (!is_open()) return {};
    if (auto hit = first_hit(items_.size(), x, y, [&](auto i) { return items_[i]; })) {
        cursor_.select(int(*hit), int(items_.size()));
        return cursor_.row;
    }
    return {};
}

void BitmapPauseMenu::draw(Canvas8& c, std::span<const std::string_view> names, bool touch) {
    c.fill({0, 0, c.width(), c.height()}, kDim);
    if (!is_open()) return;
    const int height = touch ? 26 : 16, gap = touch ? 8 : 4;
    int width = 8 * 12;
    for (const auto name : names) width = std::max(width, Canvas8::text_width(name) + 16);
    const int h = 26 + int(names.size()) * (height + gap), w = width + 32;
    const Box panel{(c.width() - w) / 2, (c.height() - h) / 2, w, h};
    c.fill(panel, kPanel);
    c.frame(panel, kBorder);
    c.text(panel.x + (w - Canvas8::text_width("PAUSED")) / 2, panel.y + 6, "PAUSED", kTitle);
    items_.resize(names.size());
    for (int i = 0; i < int(names.size()); ++i) {
        const auto box = items_[i] = {panel.x + 16, panel.y + 20 + i * (height + gap), width, height};
        if (i == item()) c.fill(box, kSelected);
        c.frame(box, kBorder);
        c.text(box.x + (width - Canvas8::text_width(names[i])) / 2, box.y + (height - 8) / 2, names[i], kText);
    }
}
} // namespace def
