#pragma once
#include "pad.hpp"
#include <optional>

namespace def {
enum class MenuCommand { Up, Down, Left, Right, Activate, Clear, NextTab, PrevTab, Close };

inline std::optional<MenuCommand> menu_key(int usage, bool repeat, bool shift) {
    switch (usage) {
    case 82: return MenuCommand::Up;
    case 81: return MenuCommand::Down;
    case 80: return MenuCommand::Left;
    case 79: return MenuCommand::Right;
    case 43: return shift ? MenuCommand::PrevTab : MenuCommand::NextTab;
    case 75: return MenuCommand::PrevTab;
    case 78: return MenuCommand::NextTab;
    case 40: case 44: case 88: if (!repeat) return MenuCommand::Activate; break;
    case 41: if (!repeat) return MenuCommand::Close; break;
    case 42: case 76: if (!repeat) return MenuCommand::Clear; break;
    }
    return {};
}

inline std::optional<MenuCommand> menu_pad(PadControl control, bool swapped, bool back) {
    switch (control) {
    case PadControl::dpad_up: case PadControl::stick_up: return MenuCommand::Up;
    case PadControl::dpad_down: case PadControl::stick_down: return MenuCommand::Down;
    case PadControl::dpad_left: case PadControl::stick_left: return MenuCommand::Left;
    case PadControl::dpad_right: case PadControl::stick_right: return MenuCommand::Right;
    case PadControl::south: return swapped ? MenuCommand::Close : MenuCommand::Activate;
    case PadControl::east: return swapped ? MenuCommand::Activate : MenuCommand::Close;
    case PadControl::guide: case PadControl::start: return MenuCommand::Close;
    case PadControl::left_shoulder: return MenuCommand::PrevTab;
    case PadControl::right_shoulder: return MenuCommand::NextTab;
    case PadControl::back: if (back) return MenuCommand::Close; break;
    case PadControl::west: return MenuCommand::Clear;
    default: break;
    }
    return {};
}
} // namespace def
