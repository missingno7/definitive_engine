#pragma once
#include <definitive/png.hpp>
#include <definitive/sdl_system_menu.hpp>
#include <cstring>

namespace menu_shots {
constexpr struct Screen {
    def::Box output, safe;
    double density;
} screens[]{
    {{0, 0, 2400, 1080}, {110, 0, 2180, 1080}, 16},
    {{0, 0, 1920, 1200}, {0, 0, 1920, 1200}, 8.8},
    {{0, 0, 1280, 720}, {0, 0, 1280, 720}, 0},
    {{0, 0, 1080, 2400}, {0, 110, 1080, 2180}, 16},
    {{0, 0, 640, 360}, {0, 0, 640, 360}, 0},
};

inline bool intersects(def::Box a, def::Box b) {
    return a.w > 0 && a.h > 0 && b.w > 0 && b.h > 0 &&
           a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

inline void geometry(std::span<const def::Box> targets, std::span<const def::UiDraw> commands, std::string_view sheet,
                     def::UiFont type) {
    for (std::size_t i = 0; i < targets.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (intersects(targets[i], targets[j])) throw std::runtime_error(std::string(sheet) + ": intersecting targets");
    using Role = def::UiDraw::TextRole;
    std::array<int, 7> sizes{};
    for (const auto& text : commands) {
        if (text.kind != def::UiDraw::Kind::text || text.label.empty() || text.text_role == Role::ordinary) continue;
        const int px = text.text_pixels;
        const auto size = type.extent(text.label, px);
        if (px < type.minimum() || px % type.step() || size.w > text.bounds.w || size.h > text.bounds.h)
            throw std::runtime_error(std::string(sheet) + ": text has no room: " + text.label + " (" +
                                     std::to_string(size.w) + " in " + std::to_string(text.bounds.w) + ")");
        if (text.text_role == Role::control) continue;
        auto& current = sizes[unsigned(text.text_role)];
        if (current && current != px) throw std::runtime_error(std::string(sheet) + ": mixed text sizes");
        current = px;
    }
    const int title = sizes[unsigned(Role::title)];
    if (title && (sizes[unsigned(Role::row)] > title || sizes[unsigned(Role::tab)] > title))
        throw std::runtime_error(std::string(sheet) + ": text is larger than its title");
}

inline void bitmap(const std::filesystem::path& path, def::Box output, std::span<const def::UiDraw> commands) {
    def::Canvas8 canvas(&def::font8);
    canvas.resize(output.w, output.h);
    canvas.fill(output, 0xff526c82);
    canvas.paint(commands);
    if (!def::write_png(path, output.w, output.h, canvas.pixels())) throw std::runtime_error("PNG write failed");
}

#ifdef DEF_TTF_SHOTS
inline void ttf(const std::filesystem::path& path, def::Box output, def::Box design, std::span<const def::UiDraw> commands) {
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
        SDL_CreateSurface(output.w, output.h, SDL_PIXELFORMAT_ARGB8888), SDL_DestroySurface);
    if (!surface) throw std::runtime_error(SDL_GetError());
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer);
    if (!renderer) throw std::runtime_error(SDL_GetError());
    SDL_SetRenderDrawColor(renderer.get(), 82, 108, 130, 255);
    SDL_RenderClear(renderer.get());
    def::sdl::Overlay painter(renderer.get());
    painter.paint(design.w, design.h, commands);
    SDL_FlushRenderer(renderer.get());
    std::vector<std::uint32_t> pixels(std::size_t(output.w) * output.h);
    for (int y = 0; y < output.h; ++y)
        std::memcpy(pixels.data() + std::size_t(y) * output.w, static_cast<const char*>(surface->pixels) + y * surface->pitch,
                    std::size_t(output.w) * sizeof(std::uint32_t));
    if (!def::write_png(path, output.w, output.h, pixels)) throw std::runtime_error("PNG write failed");
}
#endif

template<class Menu, class Paint>
void sheets(Menu& menu, std::string_view first_control, bool touch, def::UiFont type, Paint paint) {
    using Sheet = typename Menu::Sheet;
    const auto record = [&](std::string_view label) {
        if (touch && menu.sheet() != Sheet::touch) {
            menu.event({}, def::sdl::Pointer{def::sdl::Phase::down, 20, -1, -1, true});
            menu.event({}, def::sdl::Pointer{def::sdl::Phase::cancel, 20, -1, -1, true});
        }
        const auto drawing = menu.draw();
        geometry(menu.targets(), drawing, label, type);
        paint(label, drawing);
    };
    SDL_Event e{};
    if (touch) menu.event({}, def::sdl::Pointer{def::sdl::Phase::move, 20, -1, -1, true});
    menu.open();
    record("pause");
    menu.open(Sheet::settings);
    std::vector<def::Box> settings_header;
    const auto first_page = menu.page();
    do {
        record(menu.page());
        std::vector<def::Box> header;
        for (const auto& command : menu.draw()) {
            if (command.surface == def::UiDraw::Surface::panel || command.text_role == def::UiDraw::TextRole::tab)
                header.push_back(command.bounds);
        }
        if (settings_header.empty()) settings_header = header;
        if (header != settings_header) throw std::runtime_error("Settings frame moved on " + std::string(menu.page()));
        const auto first_row = menu.selected();
        for (int i = 0; i < 128; ++i) {
            e.type = SDL_EVENT_KEY_DOWN;
            e.key.scancode = SDL_SCANCODE_DOWN;
            menu.event(e);
            geometry(menu.targets(), menu.draw(), menu.page(), type);
            if (menu.selected() == first_row) break;
        }
        if (menu.page() == "keys") {
            e.type = SDL_EVENT_KEY_DOWN;
            e.key.scancode = SDL_SCANCODE_RETURN;
            menu.event(e);
            if (!menu.capturing()) throw std::runtime_error("binding capture missing");
            record("capture");
            menu.cancel_capture();
        }
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = SDL_SCANCODE_TAB;
        menu.event(e);
    } while (menu.page() != first_page);
    menu.open(Sheet::touch);
    const auto b = menu.control_bounds(first_control);
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::down, 42, b.x + b.w / 2, b.y + b.h / 2, true});
    menu.event({}, def::sdl::Pointer{def::sdl::Phase::up, 42, b.x + b.w / 2, b.y + b.h / 2, true});
    record("editor");
    menu.open(Sheet::closed);
}
} // namespace menu_shots

