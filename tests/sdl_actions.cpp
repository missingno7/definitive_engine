#include <definitive/sdl_actions.hpp>

#include <array>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

namespace {
enum class Action : std::size_t { left, right, up, down, fire, upgrade, pause, count };
constexpr std::size_t action_count = static_cast<std::size_t>(Action::count);
using Controls = def::sdl::Actions<Action, action_count>;

void require(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

std::array<def::sdl::ActionBinding, action_count> defaults() {
    using namespace def::sdl;
    return {{{"Move left", SDL_SCANCODE_A, SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
             {"Move right", SDL_SCANCODE_D, SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
             {"Move up", SDL_SCANCODE_W, SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP},
             {"Move down", SDL_SCANCODE_S, SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
             {"Fire", SDL_SCANCODE_SPACE, SDL_SCANCODE_LCTRL, SDL_GAMEPAD_BUTTON_SOUTH},
             {"Upgrade", SDL_SCANCODE_TAB, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_EAST},
             {"Pause", SDL_SCANCODE_P, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_START}}};
}

SDL_Event key(SDL_EventType type, SDL_Scancode code, bool repeat = false) {
    SDL_Event e{};
    e.type = type;
    e.key.type = type;
    e.key.scancode = code;
    e.key.repeat = repeat;
    return e;
}

SDL_Event button(SDL_EventType type, SDL_GamepadButton code) {
    SDL_Event e{};
    e.type = type;
    e.gbutton.type = type;
    e.gbutton.button = code;
    return e;
}

SDL_Event axis(SDL_GamepadAxis code, Sint16 value) {
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    e.gaxis.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    e.gaxis.axis = code;
    e.gaxis.value = value;
    return e;
}

SDL_Event removed() {
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_REMOVED;
    e.gdevice.type = SDL_EVENT_GAMEPAD_REMOVED;
    return e;
}

std::string duplicate_key_mapping(const Controls& actions) {
    std::ostringstream out;
    out << "bindings-v1";
    for (std::size_t i = 0; i < action_count; ++i) {
        const auto b = actions.binding(i);
        out << ' ' << (i == 0 ? int(SDL_SCANCODE_A) : int(b.key)) << ' ' << int(b.alternate) << ' '
            << int(b.button);
    }
    return out.str();
}

void test_sources_and_edges() {
    using namespace def::sdl;
    Controls actions(defaults(), Directions<Action>{Action::left, Action::right, Action::up, Action::down});

    actions.event(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_SPACE));
    require(actions.held(Action::fire) && actions.pressed(Action::fire), "keyboard creates held and pressed");
    actions.consume();
    actions.event(button(SDL_EVENT_GAMEPAD_BUTTON_DOWN, SDL_GAMEPAD_BUTTON_SOUTH), 0);
    require(actions.held(Action::fire) && !actions.pressed(Action::fire), "second source does not retrigger");
    actions.event(key(SDL_EVENT_KEY_UP, SDL_SCANCODE_SPACE));
    require(actions.held(Action::fire) && !actions.released(Action::fire),
            "first release preserves other source");
    actions.event(button(SDL_EVENT_GAMEPAD_BUTTON_UP, SDL_GAMEPAD_BUTTON_SOUTH), 0);
    require(!actions.held(Action::fire) && actions.released(Action::fire), "last release emits release edge");

    actions.consume();
    actions.event(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_LCTRL));
    require(actions.held(Action::fire) && actions.pressed(Action::fire), "alternate key binding works");
    actions.event(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_LCTRL, true));
    require(actions.pressed(Action::fire), "key repeat does not alter edge state");
    actions.event(key(SDL_EVENT_KEY_UP, SDL_SCANCODE_LCTRL, true));
    require(actions.held(Action::fire), "repeated key-up is ignored");
    actions.event(key(SDL_EVENT_KEY_UP, SDL_SCANCODE_LCTRL));
    require(actions.released(Action::fire), "alternate key releases its action");

    actions.consume();
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFTX, 12000), 0);
    require(!actions.held(Action::right), "axis threshold is strict");
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFTX, 12001), 0);
    require(actions.held(Action::right) && actions.pressed(Action::right), "axis engages above threshold");
    actions.consume();
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFTX, -20000), 0);
    require(actions.held(Action::left) && actions.released(Action::right) && actions.pressed(Action::left),
            "axis direction change releases old action and presses new one");
    actions.event(button(SDL_EVENT_GAMEPAD_BUTTON_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT), 1);
    actions.event(removed(), 0);
    require(actions.held(Action::left), "disconnecting one pad preserves another pad source");
    actions.event(button(SDL_EVENT_GAMEPAD_BUTTON_UP, SDL_GAMEPAD_BUTTON_DPAD_LEFT), 1);
    require(actions.released(Action::left), "remaining pad release clears the action");

    actions.event(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_P));
    actions.clear();
    require(!actions.held(Action::pause) && !actions.pressed(Action::pause) &&
                !actions.released(Action::pause),
            "focus clear resets held state and pending edges");
    actions.event(key(SDL_EVENT_KEY_UP, SDL_SCANCODE_P));
    require(!actions.held(Action::pause), "key-up after focus clear cannot create stale state");
}

void test_bindings_round_trip() {
    using namespace def::sdl;
    Controls actions(defaults());
    require(actions.binding(4).label == "Fire", "binding exposes game-owned label");
    require(actions.bind(4, 0, SDL_SCANCODE_A), "key rebind succeeds");
    require(actions.binding(4).key == SDL_SCANCODE_A && actions.binding(0).key == SDL_SCANCODE_SPACE,
            "rebind moves duplicate assignment transactionally");
    require(actions.bind(5, SDL_GAMEPAD_BUTTON_WEST), "gamepad rebind succeeds");
    const auto saved = actions.save();

    Controls restored(defaults());
    auto allow = [](auto) { return true; };
    require(restored.restore(saved, allow), "saved bindings restore");
    require(restored.save() == saved && restored.binding(4).key == SDL_SCANCODE_A &&
                restored.binding(5).button == SDL_GAMEPAD_BUTTON_WEST,
            "restored mappings round trip");

    const auto before = restored.save();
    require(!restored.restore("bindings-v2", allow), "unknown binding version rejected");
    require(!restored.restore("bindings-v1 4 0 0", allow), "truncated mapping rejected");
    require(!restored.restore(saved + " trailing", allow), "trailing mapping data rejected");
    require(!restored.restore(duplicate_key_mapping(restored), allow), "duplicate key rejected");
    require(!restored.restore(saved, [](auto code) { return int(code) != int(SDL_SCANCODE_A); }),
            "game-reserved key rejected");
    require(!restored.restore(saved, [](auto) { return false; }), "allow callback is enforced");
    require(restored.save() == before, "failed restore leaves every binding unchanged");
    require(!restored.bind(action_count, 0, SDL_SCANCODE_Q), "out-of-range key action rejected");
    require(!restored.bind(0, 2, SDL_SCANCODE_Q), "out-of-range key slot rejected");
    require(!restored.bind(0, 0, SDL_SCANCODE_UNKNOWN), "unknown key rejected");
    require(!restored.bind(0, SDL_GAMEPAD_BUTTON_INVALID), "invalid gamepad button rejected");
}

void test_pointer_controls() {
    using namespace def::sdl;
    def::TouchLayout layout({0, 0, 100, 100}, {{0, 0, 40, 40}, {60, 60, 40, 40}});
    std::array<Controls::Control, 2> controls{
        Action::fire, Directions<Action>{Action::left, Action::right, Action::up, Action::down}};
    Controls actions(defaults());
    const def::Box fire = layout.screen(0);
    actions.pointer({Phase::down, 7, fire.x + fire.w / 2, fire.y + fire.h / 2, true}, layout, controls);
    require(actions.held(Action::fire) && actions.pressed(Action::fire),
            "finger captures and presses button");
    actions.pointer({Phase::move, 8, fire.x + fire.w / 2, fire.y + fire.h / 2, true}, layout, controls);
    require(actions.held(Action::fire), "unowned finger cannot move captured control");
    actions.pointer({Phase::down, 7, fire.x + fire.w / 2, fire.y + fire.h / 2, false}, layout, controls);
    actions.pointer({Phase::cancel, 7, 0, 0, true}, layout, controls);
    require(actions.held(Action::fire) && !actions.released(Action::fire),
            "separate pointer sources keep a shared action held");
    actions.pointer({Phase::cancel, 7, 0, 0, true}, layout, controls);
    require(actions.held(Action::fire), "cancel identifies mouse and finger separately");
    actions.pointer({Phase::up, 7, 0, 0, false}, layout, controls);
    require(!actions.held(Action::fire) && actions.released(Action::fire),
            "last pointer release clears button");

    actions.consume();
    const def::Box pad = layout.screen(1);
    actions.pointer({Phase::down, 9, pad.x + pad.w / 2, pad.y + pad.h / 2, false}, layout, controls);
    actions.pointer({Phase::move, 9, pad.x + pad.w, pad.y + pad.h / 2, false}, layout, controls);
    require(actions.held(Action::right) && actions.pressed(Action::right),
            "drag pad maps direction beyond center");
    // The host clears action contacts when changing the projected layout or entering its editor.
    actions.event(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_SPACE));
    layout.project({0, 0, 200, 200}, 2.0);
    actions.cancel_pointers();
    require(!actions.held(Action::right) && actions.held(Action::fire), "resize cancels only pointers");
}
} // namespace

int main() {
    test_sources_and_edges();
    test_bindings_round_trip();
    test_pointer_controls();
}
