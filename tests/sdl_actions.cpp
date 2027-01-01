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

void test_triggers() {
    using namespace def::sdl;
    Controls actions(defaults());
    require(actions.bind(std::size_t(Action::fire), 1, left_trigger_button) &&
            actions.bind(std::size_t(Action::upgrade), 1, right_trigger_button),
            "triggers bind in the same slots as buttons");
    require(actions.lookup(left_trigger_button) == Action::fire && actions.lookup(right_trigger_button) == Action::upgrade,
            "trigger buttons use the same lookup");
    def::PadControl physical{};
    require(pad_button(left_trigger_button, physical) && physical == def::PadControl::left_trigger,
            "platforms with digital pad input recognize trigger bindings");
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 15000), 0);
    require(!actions.held(Action::fire), "below threshold does not press");
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 20000), 0);
    require(actions.held(Action::fire) && actions.pressed(Action::fire), "trigger presses");
    actions.consume();
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 14000), 0);
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 21000), 0);
    require(actions.held(Action::fire) && !actions.pressed(Action::fire), "hysteresis prevents repeat presses");
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 21000), 1);
    actions.event(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 22000), 0);
    actions.event(removed(), 0);
    require(actions.held(Action::fire) && !actions.held(Action::upgrade), "unplug releases only that controller");
    actions.event(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 10999), 1);
    require(!actions.held(Action::fire) && actions.released(Action::fire), "below the release threshold ends the last hold");
    actions.event(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 22000), 1);
    SDL_Event focus{};
    focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    actions.event(focus);
    require(!actions.held(Action::upgrade) && actions.released(Action::upgrade), "focus loss releases held triggers");
    actions.event(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 22000), 1);
    require(actions.held(Action::upgrade), "focus loss resets the threshold latch");
    actions.clear();
    require(!actions.held(Action::upgrade) && !actions.pressed(Action::upgrade), "clear drops held and latched triggers");
    require(actions.lookup(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 24000), 1) == Action::upgrade &&
            !actions.lookup(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 19000), 1) &&
            actions.lookup(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 24000), 0) == Action::upgrade,
            "ordered input sees one press edge per controller");
    actions.lookup(removed(), 1);
    require(actions.lookup(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 24000), 1) == Action::upgrade,
            "ordered input resets the disconnected controller");
    require(actions.bind(std::size_t(Action::fire), 1, right_trigger_button) &&
            actions.lookup(right_trigger_button) == Action::fire && actions.lookup(left_trigger_button) == Action::upgrade,
            "rebind swaps the existing trigger instead of sharing it");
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
    std::array<def::sdl::ActionBinding, action_count> saved;
    for (std::size_t i = 0; i < saved.size(); ++i) saved[i] = actions.binding(i);
    Controls restored(defaults());
    require(restored.load_bindings(saved), "id-based rows restore");
    saved[1].key = saved[0].key;
    require(!restored.load_bindings(saved) && restored.binding(4).key == SDL_SCANCODE_A,
            "a rejected set leaves all bindings unchanged");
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
    constexpr std::array anchors{def::TouchLayout::Anchor{true, true, 225, 225},
                                 def::TouchLayout::Anchor{true, false, 250, 250}};
    constexpr std::array radii{.175f, .20f};
    def::TouchLayout layout(anchors, radii, 70);
    layout.project({0, 0, 100, 100});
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
    constexpr std::array anchors{def::TouchLayout::Anchor{false, false, 200, 200},
                                 def::TouchLayout::Anchor{true, true, 200, 200}};
    constexpr std::array radii{.20f, .20f};
    def::TouchLayout layout(anchors, radii, 70);
    layout.project({0, 0, 100, 100});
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
    layout.project({0, 0, 200, 200});
    actions.cancel_pointers();
    require(!actions.held(Action::right) && actions.held(Action::fire), "resize cancels only pointers");
}
} // namespace

int main() {
    test_triggers();
    test_sources_and_edges();
    test_bindings_round_trip();
    test_pointer_controls();
    test_floating_stick();
}
