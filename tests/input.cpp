#include <definitive/bindings.hpp>
#include <definitive/sdl_gamepads.hpp>
#include <vector>
#include <utility>
#include <definitive/sdl_pointer.hpp>

#include <array>
#include <cstdlib>
#include <iostream>

namespace {
void require(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
} // namespace

int main() {
    def::HeldKeys<int, 3, 5, 2> held;
    int actions = 0;
    auto add = [&](int k) { actions += k; };
    auto remove = [&](int k) { actions -= k; };
    held.press(0, {1, 2}, add);
    held.press(1, {2, 0}, add);
    held.press(0, {3, 4}, add);
    require(actions == 3 && held[0][1] == 2, "repeat preserves the original context");
    held.release(0, remove);
    require(actions == 2, "second source still holds action");
    held.release(1, remove);
    held.release(1, remove);
    require(actions == 0, "last release only");
    using Table = std::array<std::array<int, 2>, 3>;
    constexpr int none = -1;
    Table keys{{{{1, 2}}, {{3, 4}}, {{5, 6}}}};
    require(def::action_for(keys, 4, none) == 1 && !def::action_for(keys, none, none), "action lookup");
    require(def::rebind(keys, 1, 0, 2, none), "existing binding moves to edited slot");
    require((keys == Table{{{{1, 3}}, {{2, 4}}, {{5, 6}}}}), "rebind swaps uniquely");
    require(def::rebind(keys, 1, 1, none, none), "binding can be cleared");
    require(keys[1][1] == none, "clear writes none");
    const Table before = keys;
    require(!def::rebind(keys, 3, 0, 9, none), "bad action rejected");
    require(!def::rebind(keys, 0, 2, 9, none), "bad slot rejected");
    require(keys == before, "invalid edits are transactional");

    Table buttons{{{{10, 13}}, {{11, none}}, {{12, none}}}};
    Table only_one{{{{10, none}}, {{11, none}}, {{12, none}}}};
    require(!def::rebind(only_one, 0, 0, none, none, 0), "required action cannot be emptied");
    require(only_one[0][0] == 10, "rejected clear changes nothing");
    require(def::rebind(buttons, 1, 1, 10, none, 0), "rebind preserves required action");
    require(buttons[0][0] == none && buttons[0][1] == 13 && buttons[1][1] == 10,
            "required action remains populated");

    def::sdl::Gamepads<> pads;
    require(def::sdl::Gamepads<>::capacity() == 4 && pads.slot(123456) == -1,
            "gamepad registry reports capacity and unknown devices");
    require(SDL_Init(SDL_INIT_VIDEO) && def::sdl::init_gamepads(), "SDL input initialization");
    require(!def::sdl::detail::screen_contact(SDL_MOUSE_TOUCHID) && !def::sdl::detail::screen_contact(SDL_PEN_TOUCHID),
            "synthetic contacts cannot activate the touchscreen UI");
    // A real touchscreen may be present even when SDL uses a software renderer.
    (void)def::sdl::has_touchscreen();
    SDL_VirtualJoystickDesc desc{};
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.nbuttons = 1;
    desc.button_mask = 1u << SDL_GAMEPAD_BUTTON_SOUTH;
    desc.name = "Definitive routing test";
    auto attach = [&] {
        const auto id = SDL_AttachVirtualJoystick(&desc);
        require(id != 0, "attach virtual controller");
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_ADDED;
        e.gdevice.which = id;
        const int slot = pads.route(e);
        require(slot >= 0 && pads.route(e) == slot, "duplicate add keeps the same slot");
        return id;
    };
    const auto a = attach(), b = attach();
    unsigned found = 0;
    def::sdl::enumerate_gamepads([&](SDL_JoystickID id) { if (id == a || id == b) ++found; });
    require(found == 2, "enumerate already attached controllers");
    {
        using C = def::PadControl;
        def::sdl::detail::DigitalPad first, second;
        std::vector<std::pair<C, bool>> edges;
        auto emit = [&](C control, bool down) { edges.emplace_back(control, down); };
        first.button(SDL_GAMEPAD_BUTTON_SOUTH, true, emit);
        first.button(SDL_GAMEPAD_BUTTON_SOUTH, true, emit);
        first.button(SDL_GAMEPAD_BUTTON_INVALID, true, emit);
        first.axis(SDL_GAMEPAD_AXIS_LEFTY, -32768, emit);
        first.axis(SDL_GAMEPAD_AXIS_LEFTY, -11469, emit);
        first.axis(SDL_GAMEPAD_AXIS_LEFTY, -11468, emit);
        first.axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 16383, emit);
        first.axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 16384, emit);
        first.axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 11000, emit);
        second.button(SDL_GAMEPAD_BUTTON_SOUTH, true, emit);
        first.release(emit);
        first.release(emit);
        first.button(SDL_GAMEPAD_BUTTON_SOUTH, true, emit);
        second.release(emit);
        require(edges == decltype(edges){{C::south,true},{C::stick_up,true},{C::stick_up,false},
                {C::right_trigger,true},{C::south,true},{C::south,false},{C::right_trigger,false},
                {C::south,true},{C::south,false}}, "independent pad edges and ordered focus recovery");
    }
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    e.gaxis.which = a;
    require(pads.route(e) == 0, "axis on first pad");
    e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    e.gbutton.which = b;
    require(pads.route(e) == 1, "button on second pad");
    e.type = SDL_EVENT_GAMEPAD_REMOVED;
    e.gdevice.which = a;
    require(SDL_DetachVirtualJoystick(a) && pads.route(e) == 0 && pads.route(e) == -1,
            "a removal returns the old slot once");
    const auto c = attach();
    require(pads.slot(c) == 0 && pads.slot(b) == 1, "reconnection keeps surviving slots stable");
    e.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    e.gbutton.which = a;
    require(pads.route(e) == -1, "late release cannot reach a replacement pad");
    e.type = SDL_EVENT_KEY_DOWN;
    require(pads.route(e) == -1, "keyboard event bypasses controller routing");
    constexpr def::sdl::detail::DigitalAxes axes{0,1,2,3,4,5,{16384,11469},{16384,11000}};
    std::array<bool, 6> states{};
    auto emit = [&](int i, bool down) { states[i] = down; };
    axes.apply(SDL_GAMEPAD_AXIS_LEFTX, -32768, emit);
    axes.apply(SDL_GAMEPAD_AXIS_LEFTX, -11469, emit);
    require(states[0], "negative extreme and inclusive hold");
    axes.apply(SDL_GAMEPAD_AXIS_LEFTX, 16384, emit);
    axes.apply(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 16384, emit);
    axes.apply(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 11000, emit);
    require(!states[0] && states[1] && states[5], "reverse and independent trigger");
    axes.apply(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 10999, emit);
    require(!states[5], "trigger release");
    auto* window = SDL_CreateWindow("pointer", 64, 32, SDL_WINDOW_HIDDEN);
    e = {};
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button = SDL_BUTTON_RIGHT;
    e.button.x = -16;
    e.button.y = 24;
    auto point = def::sdl::normalized_pointer(window, e);
    require(point && point->id == SDL_BUTTON_RIGHT && point->x == -.25f && point->y == .75f,
            "window coordinates preserve drags beyond the edge");
    e.button.which = SDL_TOUCH_MOUSEID;
    require(!def::sdl::normalized_pointer(window, e), "synthetic mouse ignored");
    e = {};
    e.type = SDL_EVENT_FINGER_CANCELED;
    e.tfinger.fingerID = 42;
    e.tfinger.x = .25f;
    point = def::sdl::normalized_pointer(window, e);
    require(point && point->id == 42 && point->x == .25f && point->phase == def::sdl::Phase::cancel,
            "finger cancellation retains identity and position");
    SDL_DestroyWindow(window);
    pads.clear();
    require(SDL_DetachVirtualJoystick(b) && SDL_DetachVirtualJoystick(c), "detach remaining controllers");
    SDL_Quit();
}
