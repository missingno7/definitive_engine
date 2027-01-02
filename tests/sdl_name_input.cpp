#include <definitive/sdl_name_input.hpp>

#include <iostream>

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void independent_name(SDL_Window* window, int cadence) {
    using namespace def::sdl;
    NameInput name;
    name.open(window, {4, "ABCDEF ", true}, "A");
    const def::Box safe{0, 0, 300, 240};
    int step = 0;
    const auto send = [&](const SDL_Event& e, std::optional<Pointer> p = {}) {
        const bool handled = name.event(e, p);
        const int draws = cadence < 0 ? (++step * 3) % 5 : cadence;
        for (int i = 0; i < draws; ++i) name.draw([](auto, auto, bool) {});
        return handled;
    };
    const auto expect = [&](NameEdit::Kind kind, char value = {}) {
        const auto* edit = name.next();
        check(edit && edit->kind == kind && edit->value == value, "Name changed with drawing cadence");
        name.consume();
    };
    name.layout(safe, safe.h, 10, 0); // Three columns, even before the fallback is shown.
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    e.gbutton.button = SDL_GAMEPAD_BUTTON_DPAD_DOWN;
    send(e);
    e.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    send(e);
    expect(NameEdit::insert, 'D');
    check(send({}, Pointer{Phase::down, 1, 150, 25, true}), "Virtual key missed before any drawing");
    expect(NameEdit::insert, 'B');
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_BACKSPACE;
    send(e);
    expect(NameEdit::erase);
    e.key.scancode = SDL_SCANCODE_RETURN;
    send(e);
    expect(NameEdit::accept);
    check(!name.next(), "Extra name input");
}
}

int main() try {
    using namespace def::sdl;
    check(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    auto* window = SDL_CreateWindow("Name input", 960, 600, SDL_WINDOW_HIDDEN);
    check(window, SDL_GetError());
    for (int cadence : {0, 1, 3, -1}) independent_name(window, cadence);
    NameInput name;
    std::string alphabet = "A";
    name.open(window, {4, alphabet});
    alphabet[0] = 'B';
    name.character('A');
    check(name.next() && name.next()->value == 'A', "Name policy borrowed the caller's alphabet");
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
    check(!name.event(event) && !SDL_TextInputActive(window), "Suspended input stayed active");
    name.suspend(false);
    check(SDL_TextInputActive(window), "Active text input did not restart");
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
    name.open(window, {2, "AB", true, true, true, true}, "A");
    name.character('B');
    name.character('B');
    name.discard_pending(1);
    check(!name.next(), "Discard left edits queued");
    name.character('B');
    expect(NameEdit::insert, 'B');
    name.character('B');
    expect(NameEdit::overflow, 'B');
    check(SDL_StopTextInput(window), "Could not dismiss the text input session");
    name.suspend(true);
    name.suspend(false);
    check(!SDL_TextInputActive(window), "Resuming reopened a dismissed input session");
    name.close();
    check(!SDL_TextInputActive(window), "Closing the field left SDL text input active");
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
