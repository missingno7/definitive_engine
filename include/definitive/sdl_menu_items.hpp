#pragma once
#include "setting_fields.hpp"
#include "touch_placement.hpp"
#include "scaler.hpp"

namespace def::sdl {
enum class Standard {
    fullscreen, filter, scale, pixel_shape, vsync, frame_cap, interpolation, pack_artwork, widescreen,
    volume, music, effects, mute, directional_sound, pack_sounds, touch_controls, touch_layout, custom, hidden
};
inline constexpr const char* picture_scales[]{"fit", "integer", "stretch"};
inline constexpr const char* pixel_shapes[]{"original", "square"};
inline constexpr int frame_caps[]{0, 30, 60, 120, 144, 240};
enum class SettingsPage { picture, sound, game, keys, gamepad, touch };
struct StandardRow { SettingsPage page; const char* id; const char* label; const char* help; SettingNumber number{SettingNumber::toggle}; };
inline constexpr StandardRow standard_rows[]{
    {SettingsPage::picture, "fullscreen", "Fullscreen", "Fill the screen"},
    {SettingsPage::picture, "filter", "Image filter", "How pixels are enlarged", SettingNumber::choices_of(filter_keys)},
    {SettingsPage::picture, "scale", "Scaling", "Fit or stretch the picture", SettingNumber::choices_of(picture_scales)},
    {SettingsPage::picture, "pixel_shape", "Pixel shape", "Original display proportions or square pixels", SettingNumber::choices_of(pixel_shapes)},
    {SettingsPage::picture, "vsync", "VSync", "Synchronize with the display"},
    {SettingsPage::picture, "frame_cap", "Frame cap", "0 follows the host default", {SettingNumber::integer, 0, 240, 1, {}, frame_caps}},
    {SettingsPage::picture, "interpolation", "Interpolation", "Smooth motion between game updates"},
    {SettingsPage::picture, "pack_artwork", "Pack artwork", "Use replacement artwork"},
    {SettingsPage::picture, "widescreen", "Widescreen", "Show the wide view"},
    {SettingsPage::sound, "volume", "Volume", "Overall listening level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "music", "Music", "Music level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "effects", "Effects", "Sound effects level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "mute", "Mute", "Silence audio"},
    {SettingsPage::sound, "directional_sound", "Directional sound", "Place sounds around the listener"},
    {SettingsPage::sound, "pack_sounds", "Pack sounds", "Use replacement audio"},
    {SettingsPage::touch, "touch_controls", "Touch controls", "Show controls over the game"},
    {SettingsPage::touch, "touch_layout", "Touch layout", "Move or resize controls", {}},
};
template<class Values> struct MenuField {
    Standard standard;
    SettingField<Values> field;
};
template<Standard Feature, auto Member, class Values>
constexpr MenuField<Values> standard_field() {
    const auto& row = standard_rows[static_cast<unsigned>(Feature)];
    return {Feature, SettingField<Values>::template member<Member>(
        row.id, row.label, row.number, row.help)};
}

struct PauseItem { std::string_view id, label; };
struct TouchControl {
    std::string_view id, label;
    bool stick = false;
    float diameter = .15f;
    TouchShape shape = TouchShape::round;
    bool left = false;
    std::optional<TouchLayout::Anchor> stock{};
};
inline std::string display_value(std::string value) {
    if (!value.empty() && value.front() >= 'a' && value.front() <= 'z') value.front() -= 'a' - 'A';
    return value;
}

inline constexpr std::string_view menu_control = "menu";
inline TouchLayout touch_layout(Box safe, Box picture, std::span<const TouchControl> controls, int opacity = 70) {
    if (safe.w < 1 || safe.h < 1) safe = picture = {0, 0, 1, 1};
    const auto menu = std::ranges::find(controls, menu_control, &TouchControl::id);
    const auto menu_at = std::size_t(menu - controls.begin());
    const auto unit = std::min(safe.w, safe.h);
    const int size = std::max(1, unit / 8);
    std::vector<Box> boxes(controls.size() + (menu == controls.end()));
    boxes[menu_at] = {safe.x + safe.w - size, safe.y, size, size};
    for (bool left : {false, true}) {
        std::vector<float> diameters;
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < controls.size(); ++i)
            if (i != menu_at && controls[i].left == left && !controls[i].stock) {
                diameters.push_back(controls[i].diameter);
                indices.push_back(i);
            }
        const auto placed = touch::thumb_controls(safe, picture, diameters, left);
        for (std::size_t i = 0; i < placed.size(); ++i) boxes[indices[i]] = placed[i];
    }
    const TouchLayout::Projection area{float(safe.w), float(safe.h), false};
    std::vector<TouchLayout::Anchor> anchors;
    std::vector<float> radii;
    std::vector<TouchShape> shapes;
    const TouchControl fallback{menu_control, "Menu", false, .125f};
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const auto& c = i < controls.size() ? controls[i] : fallback;
        const auto b = boxes[i];
        const float radius = std::clamp(c.diameter * .5f, .01f, .25f);
        const auto point = touch::circle_in(b);
        auto anchor = TouchLayout::anchor_at({}, point.x - safe.x, point.y - safe.y, area);
        anchor.size = std::uint8_t(std::clamp(std::lround(100.f * point.radius / (unit * radius)),
            long(TouchLayout::Anchor::kMinSize), long(TouchLayout::Anchor::kMaxSize)));
        anchors.push_back(c.stock.value_or(anchor));
        radii.push_back(radius);
        shapes.push_back(c.shape);
    }
    TouchLayout result(anchors, radii, opacity, {}, false, shapes);
    result.keep(menu_at);
    result.use_automatic_placement();
    return result;
}

} // namespace def::sdl
