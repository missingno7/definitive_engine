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
             {"Upgrade", SDL_SCANCODE_TAB, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_EAST,
              SDL_GAMEPAD_BUTTON_NORTH},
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
    const auto tap = actions.poll();
    const auto fire = std::size_t(Action::fire);
    require(!tap.held[fire] && tap.pressed[fire] && !actions.released(Action::fire) &&
            actions.poll().pressed.none(), "a tap between reads is delivered once");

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

    actions.consume();
    actions.event(button(SDL_EVENT_GAMEPAD_BUTTON_DOWN, SDL_GAMEPAD_BUTTON_EAST), 0);
    actions.event(button(SDL_EVENT_GAMEPAD_BUTTON_DOWN, SDL_GAMEPAD_BUTTON_NORTH), 0);
    require(actions.held(Action::upgrade) && actions.pressed(Action::upgrade),
            "two buttons on one pad map to one action");
    actions.consume();
    actions.event(button(SDL_EVENT_GAMEPAD_BUTTON_UP, SDL_GAMEPAD_BUTTON_EAST), 0);
    require(actions.held(Action::upgrade) && !actions.released(Action::upgrade),
            "one bound button can release without dropping the other");
    actions.event(button(SDL_EVENT_GAMEPAD_BUTTON_UP, SDL_GAMEPAD_BUTTON_NORTH), 0);
    require(!actions.held(Action::upgrade) && actions.released(Action::upgrade),
            "last bound button release ends the action");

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
    require(actions.bind(5, 0, SDL_GAMEPAD_BUTTON_WEST), "gamepad rebind succeeds");
    require(actions.bind(5, 1, SDL_GAMEPAD_BUTTON_NORTH), "secondary gamepad rebind succeeds");
    const auto saved = actions.save();
    require(saved.starts_with("bindings-v2"), "secondary pad bindings use version two");

    Controls restored(defaults());
    auto allow = [](auto) { return true; };
    require(restored.restore(saved, allow), "saved bindings restore");
    require(restored.save() == saved && restored.binding(4).key == SDL_SCANCODE_A &&
                restored.binding(5).button == SDL_GAMEPAD_BUTTON_WEST &&
                restored.binding(5).alternate_button == SDL_GAMEPAD_BUTTON_NORTH,
            "restored mappings round trip");

    std::ostringstream legacy;
    legacy << "bindings-v1";
    for (std::size_t i = 0; i < action_count; ++i) {
        const auto b = actions.binding(i);
        legacy << ' ' << int(b.key) << ' ' << int(b.alternate) << ' ' << int(b.button);
    }
    Controls old(defaults());
    require(old.restore(legacy.str(), allow) && old.binding(5).button == SDL_GAMEPAD_BUTTON_WEST &&
                old.binding(5).alternate_button == SDL_GAMEPAD_BUTTON_INVALID,
            "version one binding preferences are supported");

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
    require(restored.unbind_button(5, 1) &&
                restored.binding(5).alternate_button == SDL_GAMEPAD_BUTTON_INVALID,
            "secondary gamepad binding can be cleared");
    require(restored.unbind_key(5, 1) && restored.binding(5).alternate == SDL_SCANCODE_UNKNOWN,
            "alternate key binding can be cleared");
    restored.reset_buttons();
    require(restored.binding(5).button == SDL_GAMEPAD_BUTTON_EAST &&
                restored.binding(5).alternate_button == SDL_GAMEPAD_BUTTON_NORTH,
            "controller defaults reset independently");
}

void test_floating_stick() {
    using namespace def::sdl;
    def::TouchLayout layout({0, 0, 100, 100}, {{60, 60, 35, 35}, {55, 5, 40, 40}});
    std::array<Controls::Control, 2> controls{
        Directions<Action>{Action::left, Action::right, Action::up, Action::down}, Action::fire};
    Controls actions(defaults());
    const StickArea stick{0, {0, 0, 75, 100}, 40};
    actions.pointer({Phase::down, 5, 90, 90, true}, layout, controls, stick);
    require(!actions.held(Action::right) && !actions.held(Action::down),
            "old pad outside activation area stays inactive");
    actions.pointer({Phase::down, 1, 20, 50, true}, layout, controls, stick);
    auto state = actions.stick_view();
    require(state.active && state.x == 20 && state.y == 50 && state.knob_x == 20 && state.knob_y == 50,
            "first contact plants a hidden joystick at the thumb");
    actions.pointer({Phase::move, 1, 30, 50, true}, layout, controls, stick);
    require(!actions.held(Action::right), "floating joystick respects its dead zone");
    actions.pointer({Phase::move, 1, 35, 50, true}, layout, controls, stick);
    require(actions.held(Action::right) && actions.pressed(Action::right),
            "floating joystick crosses the per-axis threshold");
    actions.pointer({Phase::move, 1, 100, 50, true}, layout, controls, stick);
    state = actions.stick_view();
    require(state.knob_x == state.x + state.radius, "floating knob stops at its circular edge");
    actions.pointer({Phase::down, 2, 70, 20, true}, layout, controls, stick);
    require(actions.held(Action::fire), "button inside the activation region keeps priority over the stick");
    actions.pointer({Phase::up, 1, 100, 50, true}, layout, controls, stick);
    require(!actions.stick_view().active && actions.held(Action::fire) && actions.released(Action::right),
            "releasing one finger drops only its joystick");
    actions.pointer({Phase::cancel, 2, 70, 20, true}, layout, controls, stick);
    require(actions.released(Action::fire), "cancel releases the second contact");
    actions.pointer({Phase::down, 3, 20, 50, false}, layout, controls, stick);
    require(actions.stick_view().active, "mouse and finger share floating-stick handling");
    actions.cancel_pointers();
    require(actions.stick_view().show_home, "a tap without movement does not dismiss the home hint");
    for (Uint64 id : {5u, 6u}) {
        actions.pointer({Phase::down, id, 20, 50, true}, layout, controls, stick);
        actions.pointer({Phase::move, id, 45, 50, true}, layout, controls, stick);
        actions.pointer({Phase::up, id, 45, 50, true}, layout, controls, stick);
    }
    require(!actions.stick_view().show_home, "three movement gestures dismiss the home hint");
    layout.begin();
    layout.toggle(0);
    layout.finish(true);
    actions.pointer({Phase::down, 4, 20, 50, true}, layout, controls, stick);
    require(!actions.stick_view().active, "hiding the pad disables the floating stick");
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
    test_floating_stick();
}
