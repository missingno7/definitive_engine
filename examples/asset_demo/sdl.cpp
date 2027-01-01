#include <definitive/touch_layout.hpp>
#include "scenario.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <definitive/overlay.hpp>
#include <definitive/sdl_audio_output.hpp>
#include <definitive/sdl_overlay.hpp>
#include <definitive/sdl_picture.hpp>
#include <definitive/sdl_pointer.hpp>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
using namespace demo;
using def::Box;
using def::Color;

void check(bool ok) {
    if (!ok)
        throw std::runtime_error(SDL_GetError());
}
template <auto destroy, class T> auto own(T* handle) {
    check(handle != nullptr);
    return std::unique_ptr<T, decltype(destroy)>(handle, destroy);
}

void upload(def::sdl::Picture& texture, const def::Image& image, const def::Scaler& scaler, bool hd) {
    std::vector<Color> pixels;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            pixels.push_back(image.pixel(x, y));
    texture.upload(image.width(), image.height(), pixels, scaler, hd);
    check(SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_BLEND));
}

constexpr Color aqua{99, 240, 217}, ink{9, 16, 30}, muted{142, 164, 203}, panel{35, 51, 80},
    gold{255, 188, 48};
constexpr int ox = 48, oy = 44;

struct Controls {
    std::size_t filter = 0;
    Box edit{}, done{}, cancel{}, reset{}, safe{};
    double size = 1;
    int px(int n) const { return int(std::round(n * size)); }
    void resize(def::sdl::Overlay& canvas) {
        canvas.update();
        safe = canvas.safe();
        size = std::min(safe.w / 480., safe.h / 270.);
        auto action = [&](int w, int offset) {
            return Box{safe.x + safe.w - px(offset + w), safe.y + px(6), px(w), px(28)};
        };
        edit = action(104, 10);
        done = action(76, 10);
        cancel = action(80, 94);
        reset = action(80, 182);
        layout.project(
            {safe.x + px(8), safe.y + px(40), std::max(1, safe.w - px(16)), std::max(1, safe.h - px(46))});
    }
    Profile profile;
    static constexpr std::array anchors{def::TouchLayout::Anchor{false, true, 450, 120},
                                        def::TouchLayout::Anchor{true, true, 450, 120}};
    static constexpr std::array radii{.11f, .11f};
    static constexpr std::array shapes{def::TouchShape::box, def::TouchShape::box};
    def::TouchLayout layout{anchors, radii, 70, {}, false, shapes};
    bool quit = false;
    bool focused = true;
    bool paused() const { return layout.editing() || !focused; }

    void down(Uint64 id, int x, int y) {
        if (layout.editing()) {
            if (done.contains(x, y))
                layout.finish(true);
            else if (cancel.contains(x, y))
                layout.finish(false);
            else if (reset.contains(x, y))
                layout.reset();
            else
                layout.screen_grab(id, x, y);
        } else if (edit.contains(x, y))
            layout.begin();
        else if (auto index = layout.screen_hit(x, y)) {
            if (*index == 0)
                profile.art = !profile.art;
            else
                profile.sound = !profile.sound;
        }
    }

    void key(SDL_Keycode k) {
        if (layout.editing()) {
            if (k == SDLK_ESCAPE)
                layout.finish(false);
            if (k == SDLK_RETURN)
                layout.finish(true);
            if (k == SDLK_R)
                layout.reset();
        } else {
            if (k == SDLK_A)
                profile.art = !profile.art;
            if (k == SDLK_F9)
                filter = (filter + 1) % def::scalers().size();
            if (k == SDLK_S)
                profile.sound = !profile.sound;
            if (k == SDLK_E)
                layout.begin();
            if (k == SDLK_ESCAPE)
                quit = true;
        }
    }

    void event(SDL_Renderer* renderer, SDL_Event e) {
        // Ignore synthetic mouse/touch mirrors of the same physical contact.
        switch (e.type) {
        case SDL_EVENT_QUIT:
            quit = true;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            focused = false;
            layout.lost();
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            focused = true;
            break;
        case SDL_EVENT_KEY_DOWN:
            if (!e.key.repeat && focused)
                key(e.key.key);
            break;
        default:
            if (auto p = def::sdl::pointer(renderer, e)) {
                if (p->phase == def::sdl::Phase::down && focused)
                    down(p->id, p->x, p->y);
                else if (p->phase == def::sdl::Phase::move)
                    layout.screen_move(p->id, p->x, p->y);
                else
                    layout.release(p->id);
            }
        }
    }
};

struct Canvas {
    SDL_Renderer* r;
    def::sdl::Overlay ui;
    void color(Color c) { check(SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a)); }
    void fill(Box b, Color c) {
        color(c);
        SDL_FRect rect{float(b.x), float(b.y), float(b.w), float(b.h)};
        check(SDL_RenderFillRect(r, &rect));
    }
    void label(int x, int y, const std::string& text, Color c) {
        color(c);
        check(SDL_RenderDebugText(r, float(x), float(y), text.c_str()));
    }
    void render(const Controls& controls, State state, const Media& media, SDL_Texture* texture) {
        check(SDL_SetRenderLogicalPresentation(r, 480, 270, SDL_LOGICAL_PRESENTATION_LETTERBOX));
        color(ink);
        check(SDL_RenderClear(r));
        fill({ox, oy, width * scale, height * scale}, background);
        for (int x = 0; x < 24; ++x)
            for (int y = 0; y < 10; ++y)
                fill({ox + 8 + x * 16, oy + 8 + y * 16, 1, 1}, panel);
        label(60, 56, "ROTOR  /  01", muted);
        label(356, 56, state.active() ? "ACTIVE" : "READY", state.active() ? gold : aqua);
        for (int i = 1; i <= 12; ++i)
            fill({ox + 12 + (i - 1) * 30, 188, 26, 4}, i == int(state.tick) ? aqua
                                                       : i == 2 || i == 7   ? gold
                                                                            : panel);
        auto draw = extract(state, media);
        auto& s = draw.sprite;
        SDL_FRect dest{float(ox + (draw.x - s.pivot_x) * scale), float(oy + (draw.y - s.pivot_y) * scale),
                       float(s.width * scale), float(s.height * scale)};
        check(SDL_RenderTexture(r, texture, nullptr, &dest));
        check(SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED));
        auto px = [&](int n) { return controls.px(n); };
        auto button = [&](Box b, const std::string& text, bool on = false) {
            ui.fill(b, on ? aqua : panel, px(5));
            ui.text(b, text, px(13), on ? ink : Color{226, 238, 255});
        };
        Box line{controls.safe.x + px(12), controls.safe.y, controls.safe.w - px(284), px(40)};
        if (controls.layout.editing()) {
            ui.fill(ui.output(), {9, 16, 30, 190});
            ui.text(line, "DRAG CONTROLS  /  PAUSED", px(12), gold, def::sdl::Align::left);
            button(controls.done, "APPLY", true);
            button(controls.cancel, "CANCEL");
            button(controls.reset, "RESET");
        } else {
            ui.text(line, "DEFINITIVE", px(14), aqua, def::sdl::Align::left);
            line.x += px(90);
            ui.text(line,
                    "STEP " + std::to_string(state.tick) + " OF 12    /    F9   " +
                        std::string(def::scalers()[controls.filter].name),
                    px(12), muted, def::sdl::Align::left);
            button(controls.edit, "[E] LAYOUT");
        }
        button(controls.layout.screen(0), controls.profile.art ? "[A] ART   HD" : "[A] ART   BASE",
               controls.profile.art);
        button(controls.layout.screen(1), controls.profile.sound ? "[S] SOUND   PCM16" : "[S] SOUND   U8",
               controls.profile.sound);
    }

    void verify_hub(State s, const Media& m) {
        auto image = own<SDL_DestroySurface>(SDL_RenderReadPixels(r, nullptr));
        auto d = extract(s, m);
        int x = (ox + d.x * scale) * image->w / 480, y = (oy + d.y * scale) * image->h / 270;
        Color actual{};
        check(SDL_ReadSurfacePixel(image.get(), x, y, &actual.r, &actual.g, &actual.b, &actual.a));
        require(actual == (m.selected.art ? Color{56, 223, 248} : gold), "renderer readback mismatch");
    }
};

int start(bool smoke) {
    auto window = own<SDL_DestroyWindow>(SDL_CreateWindow(
        "Definitive Engine | Asset demo", 960, 540,
        SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE | (smoke ? SDL_WINDOW_HIDDEN : 0)));
    auto renderer = own<SDL_DestroyRenderer>(SDL_CreateRenderer(window.get(), nullptr));
    auto r = renderer.get();
    check(SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND));
    def::sdl::AudioOutput stream({def::sample_rate, 2, true});
    check(stream.available());
    std::cout << "video=" << SDL_GetCurrentVideoDriver() << " renderer=" << SDL_GetRendererName(r)
              << " audio=" << SDL_GetCurrentAudioDriver() << '\n';
    auto base = import_base(generate(false));
    auto hd = resolve(base, generate(true), both);
    def::sdl::Picture classic(r), custom(r);
    std::size_t uploaded = def::scalers().size();
    auto reference = run(single);
    Output expected;
    if (smoke)
        expected = present(reference, base, &hd);
    Controls controls;
    Canvas canvas{r, def::sdl::Overlay(r)};
    controls.resize(canvas.ui);
    if (smoke) {
        controls.key(SDLK_E);
        auto b = controls.layout.screen(0);
        controls.down(1, b.x + 4, b.y + 4);
        controls.layout.screen_move(1, 20, 110);
        require(controls.layout.screen(0) != b, "drag did not move");
        controls.key(SDLK_A);
        require(controls.paused() && !controls.profile.art, "overlay leaked a shortcut");
        controls.key(SDLK_ESCAPE);
        require(!controls.paused() && controls.layout.screen(0) == b, "cancel failed");
    }
    def::Mixer mixer;
    std::vector<def::Stereo> audio(frames_per_tick);
    static_assert(sizeof(def::Stereo) == sizeof(float) * 2);
    Game game(schedule());
    Trace observed;
    constexpr Uint64 period = 1000000000 / hz;
    static_assert(1000000000 % hz == 0);
    auto previous = SDL_GetTicksNS();
    Uint64 debt = period;
    bool running = false;
    bool checked_base = false, checked_hd = false;
    while (!controls.quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || e.type == SDL_EVENT_WINDOW_SAFE_AREA_CHANGED)
                controls.resize(canvas.ui);
            controls.event(r, e);
        }
        auto now = SDL_GetTicksNS();
        if (running && !controls.paused())
            debt += now - previous;
        previous = now;
        if (running && controls.paused()) {
            stream.pause(true);
            running = false;
        }
        while (!controls.paused() && debt >= period) {
            debt -= period;
            if (game.observe().tick == end_tick) {
                game = Game(schedule());
                observed.clear();
            }
            auto tick = game.observe().tick + 1;
            if (smoke && tick == 3) {
                controls.key(SDLK_A);
                controls.key(SDLK_S);
            }
            if (smoke && tick >= 4 && tick <= 7)
                controls.key(SDLK_F9);
            auto step = game.advance_to(tick);
            observed.push_back(std::move(step.front()));
            submit(observed.back().events, controls.profile.sound ? hd : base, mixer);
            mixer.mix(audio);
            if (smoke)
                require(std::equal(audio.begin(), audio.end(),
                                   expected.pcm.begin() + (tick - 1) * frames_per_tick),
                        "stereo output mismatch");
            check(stream.queue(audio));
            if (tick == end_tick) {
                auto result = compare(reference, observed);
                require(result.verdict == Verdict::pass, result.detail);
                std::cout << result.detail << '\n';
                if (smoke)
                    controls.quit = true;
            }
            if (smoke)
                break;
        }
        if (!running && !controls.paused()) {
            stream.pause(false);
            running = true;
        }
        const bool art = controls.profile.art;
        if (controls.filter != uploaded) {
            auto mode = def::scalers()[controls.filter];
            upload(classic, *base.rotor.image, mode, false);
            upload(custom, *hd.rotor.image, mode, true);
            require(custom.get()->w == hd.rotor.image->width() &&
                        classic.get()->w == base.rotor.image->width() * mode.factor,
                    "asset resolution mismatch");
            uploaded = controls.filter;
        }
        canvas.render(controls, game.observe(), art ? hd : base, art ? custom.get() : classic.get());
        if (smoke &&
            ((game.observe().tick == 2 && !checked_base) || (game.observe().tick == 3 && !checked_hd))) {
            canvas.verify_hub(game.observe(), art ? hd : base);
            if (art)
                checked_hd = true;
            else
                checked_base = true;
        }
        check(SDL_RenderPresent(r));
        SDL_Delay(8);
    }
    if (smoke)
        require(observed.size() == end_tick && checked_base && checked_hd, "smoke run interrupted");
    return 0;
}
} // namespace

int main(int argc, char** argv) try {
    bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke";
    require(argc == 1 || smoke, "usage: asset_sdl [--smoke]");
    check(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO));
    auto result = start(smoke);
    SDL_Quit();
    return result;
} catch (const std::exception& e) {
    std::cerr << "SDL demo failed: " << e.what() << '\n';
    SDL_Quit();
    return 1;
}
