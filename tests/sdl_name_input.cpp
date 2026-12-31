#include <definitive/sdl_name_input.hpp>

#include <iostream>

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
}

int main() try {
    using namespace def::sdl;
    check(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    auto* window = SDL_CreateWindow("Name input", 960, 600, SDL_WINDOW_HIDDEN);
    check(window, SDL_GetError());
    NameInput name;
    name.open(window, {4, "ABCDEF0123 ", true, true, true}, "AB");
    const auto expect = [&](NameEdit::Kind kind, char value = {}) {
        const auto* edit = name.next();
        check(edit && edit->kind == kind && edit->value == value, "Unexpected name edit");
        name.consume();
    };
    SDL_Event event{};
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.text = "c\xcc\xa7\xe6\x97\xa5\xc3\xa9" "3";
    check(name.event(event), "Committed input was not handled");
    expect(NameEdit::insert, 'C');
    expect(NameEdit::insert, 'E');
    check(!name.next(), "Unsupported glyph or overflow was delivered");
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = SDL_SCANCODE_BACKSPACE;
    event.key.repeat = true;
    name.event(event);
    name.suspend(true);
    check(!name.event(event), "Suspended input accepted a key");
    name.suspend(false);
    name.event(event);
    expect(NameEdit::erase);
    expect(NameEdit::erase);

    for (const auto output : {def::Box{0, 0, 1920, 1200}, def::Box{0, 0, 2400, 1080}}) {
        check(name.layout(output, output.h, 10, 420).h == output.h - 420,
              "Picture extended below the simulated keyboard edge");
    }

    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTX;
    event.gaxis.value = 24000;
    name.event(event);
    name.event(event);
    event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    event.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    name.event(event);
    expect(NameEdit::insert, 'B');
    const auto view = name.layout({0, 0, 1920, 1200}, 1200, 10, 0);
    def::Box space{};
    name.draw([&](auto box, auto label, bool) {
        check(box.w >= 90 && box.h >= 90 && box.y >= view.h, "Grid key is too small or overlaps the field");
        if (label == "Space") space = box;
    });
    name.event(event, Pointer{Phase::down, 1, space.x + 2, space.y + 2, true});
    expect(NameEdit::insert, ' ');
    event.gbutton.button = SDL_GAMEPAD_BUTTON_START;
    name.event(event);
    expect(NameEdit::accept);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = SDL_SCANCODE_AC_BACK;
    event.key.repeat = false;
    name.event(event);
    expect(NameEdit::cancel);
    name.close();
    check(!SDL_TextInputActive(window), "Closing the field left SDL text input active");
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
