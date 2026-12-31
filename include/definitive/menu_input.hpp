#pragma once
#include "pad.hpp"
#include <optional>

namespace def {
enum class MenuCommand { Up, Down, Left, Right, Activate, Clear, NextTab, PrevTab, Close };

inline std::optional<MenuCommand> menu_key(int usage, bool repeat, bool shift,
                                           bool repeat_confirm = false, bool clear = false) {
    using enum MenuCommand;
    switch (usage) {
    case 82: return Up;
    case 81: return Down;
    case 80: return Left;
    case 79: return Right;
    case 43: return shift ? PrevTab : NextTab;
    case 75: return PrevTab;
    case 78: return NextTab;
    case 40: case 44: case 88: if (!repeat || repeat_confirm) return Activate; break;
    case 41: if (!repeat) return Close; break;
    case 42: case 76: if (clear && !repeat) return Clear; break;
    }
    return {};
}

inline std::optional<MenuCommand> menu_pad(PadControl control, bool swapped, bool back, bool clear) {
    using enum MenuCommand;
    switch (control) {
    case PadControl::dpad_up: case PadControl::stick_up: return Up;
    case PadControl::dpad_down: case PadControl::stick_down: return Down;
    case PadControl::dpad_left: case PadControl::stick_left: return Left;
    case PadControl::dpad_right: case PadControl::stick_right: return Right;
    case PadControl::south: return swapped ? Close : Activate;
    case PadControl::east: return swapped ? Activate : Close;
    case PadControl::guide: case PadControl::start: return Close;
    case PadControl::left_shoulder: return PrevTab;
    case PadControl::right_shoulder: return NextTab;
    case PadControl::back: if (back) return Close; break;
    case PadControl::west: if (clear) return Clear; break;
    default: break;
    }
    return {};
}
} // namespace def
