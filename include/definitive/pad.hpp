#pragma once
#include <cstdint>

namespace def {
// Physical controls, independent of SDL, controller labels and game actions.
enum class PadControl : std::uint8_t {
    dpad_up, dpad_down, dpad_left, dpad_right,
    stick_up, stick_down, stick_left, stick_right,
    south, east, west, north, back, guide, start,
    left_stick, right_stick, left_shoulder, right_shoulder, left_trigger, right_trigger,
    count
};

// Stable identifiers used by settings documents. Controller-specific glyphs
// and labels can change without changing the saved binding.
inline const char* pad_control_name(PadControl control) {
    constexpr const char* names[] = {
        "dpad_up", "dpad_down", "dpad_left", "dpad_right",
        "stick_up", "stick_down", "stick_left", "stick_right",
        "south", "east", "west", "north", "back", "guide", "start",
        "left_stick", "right_stick", "left_shoulder", "right_shoulder", "left_trigger", "right_trigger",
    };
    static_assert(sizeof(names) / sizeof(*names) == static_cast<unsigned>(PadControl::count));
    return control < PadControl::count ? names[static_cast<unsigned>(control)] : "";
}
} // namespace def
