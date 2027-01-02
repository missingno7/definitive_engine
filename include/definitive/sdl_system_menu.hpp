#pragma once
#include "sdl_overlay.hpp"
#include "sdl_picture.hpp"
#include "sdl_configuration.hpp"
#include "settings_menu.hpp"
#include "touch_editor.hpp"
#include "touch_stick_draw.hpp"
#include <map>
#include <set>

namespace def::sdl {
// The host supplies availability and applies the effects of changed settings.
// All references and declaration strings live for the lifetime of the menu.
template<class Host, class Values, class Bindings> class SystemMenu {
public:
    enum class Sheet { closed, pause, settings, touch };
    using Tool = def::TouchEditor::Action;
    SystemMenu(Host& host, Configuration<Values, Bindings>& config, std::span<const PauseItem> pause = {})
        : host_(host), config_(config), values_(config.active()), fields_(config.items()), bindings_(config.bindings()),
          pause_(pause), touch_(config.layout()), controls_(config.controls()) { config_.validate_pause(pause); }
    Sheet sheet() const { return sheet_; }
    bool paused() const { return sheet() != Sheet::closed; }
    bool capturing() const { return menu_.capture.waiting(); }
    void cancel_capture() { menu_.capture.cancel(); capture_pad_.reset(); }
    void tick_capture(std::int64_t elapsed_ns) { menu_.capture.tick(elapsed_ns); }
    std::string_view selected() const { return menu_.row_id(); }
    std::string_view page() const { return menu_.page_id(); }
    Box bounds(std::string_view id) const { return menu_.row_bounds(id); }
    Box tool_bounds(Tool tool) const { return editor_.tool_bounds(tool); }
    bool controls_shown() const {
        const auto mode = config_.touch_controls();
        return touch_ && (mode == TouchControls::on || (mode == TouchControls::automatic && input_ == Input::finger));
    }
    bool menu_control_visible() const {
        return valid() && !paused() && input_ == Input::finger;
    }
    Box control_bounds(std::string_view id) const {
        if (valid() && !touch_ && id == menu_control) {
            const int size = std::max(1, std::min(safe_.w, safe_.h) / 8);
            return {safe_.x + safe_.w - size, safe_.y, size, size};
        }
        const auto i = control(id);
        return valid() && touch_ && i && *i < touch_->size() ? touch_->screen(*i) : Box{};
    }
    void layout(Box output, Box safe, double pixels_per_mm = 0,
                std::optional<Box> picture = {}, UiFont type = {}, bool fixed = fixed_display()) {
        const auto view = picture.value_or(output);
        const bool resized = output != output_ || safe != safe_ || view != picture_;
        if (resized) lost();
        output_ = output;
        safe_ = safe;
        picture_ = view;
        fixed_display_ = fixed;
        density_ = pixels_per_mm;
        type_ = type;
        project_touch(resized);
        if (resized) release_controls();
        refresh();
    }
    void open(Sheet sheet = Sheet::pause, std::string_view page = {}) {
        const bool was_paused = paused();
        if (sheet == Sheet::settings && sheet_ != Sheet::touch && sheet_ != Sheet::settings)
            settings_return_ = sheet_;
        if (sheet == Sheet::touch) {
            if (!touch_ || sheet_ == Sheet::touch) return;
            touch_return_ = sheet_;
            touch_page_ = this->page();
            touch_row_ = selected();
            touch_->begin();
            editor_.clear_focus();
        } else if (sheet_ == Sheet::touch && touch_->editing()) {
            touch_->finish(false);
        }
        lost();
        sheet_ = sheet;
        touch_sizing_ = controls_shown() || input_ == Input::finger;
        menu_.close();
        refresh();
        menu_.open(0);
        requested_page_ = page;
        focus_requested_page();
        if (paused() != was_paused) {
            if (paused()) release_controls();
            else config_.save_pending();
            if constexpr (requires { host_.paused(paused()); }) host_.paused(paused());
        }
    }
    void lost() {
        pointer_.cancel();
        cancel_capture();
        repeat_direction_.reset();
        axes_ = {};
        axis_device_.reset();
        repeat_button_ = SDL_GAMEPAD_BUTTON_INVALID;
        if (touch_) editor_.lost(*touch_);
    }
    void pad_style(bool swapped) { swapped_ = swapped; }
    void pad_style(SDL_GamepadType style) {
        swapped_ = style == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO || style == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR;
        if (pad_type_ != style) {
            pad_type_ = style;
            refresh();
        }
    }
    std::vector<Box> targets() const {
        if (sheet_ != Sheet::touch) return paused() ? menu_.targets() : std::vector<Box>{};
        std::vector<Box> result;
        for (int i = int(Tool::smaller); i <= int(Tool::reset_all); ++i) result.push_back(tool_bounds(Tool(i)));
        return result;
    }
    void edit(Tool tool) {
        if (sheet_ != Sheet::touch) return;
        const bool kept = editor_.activate(*touch_, tool);
        if (!touch_->editing()) finish(kept);
    }
    void repeat(Uint64 now) {
        repeat_now_ = now;
        if (valid() && repeat_direction_ && now >= repeat_at_) {
            command(*repeat_direction_, axis_device_.value_or(repeat_device_));
            repeat_at_ = now + 90'000'000;
        }
    }

    bool event(const SDL_Event& e, std::optional<Pointer> p = {}) {
        const bool showed = !paused() && controls_shown();
        track_input(e);
        if (p) note_pointer(p->phase, p->finger);
        else if (const auto sample = pointer_sample(e)) {
            note_pointer(sample->phase, sample->finger);
            if (valid()) p = read_pointer(*sample);
        }
        const bool used = dispatch(e, p);
        if (showed && !paused() && !controls_shown()) release_controls();
        return used;
    }
private:
    void release_controls() {
        if constexpr (requires { bindings_.cancel_pointers(); }) bindings_.cancel_pointers();
        if constexpr (requires { host_.release_controls(); }) host_.release_controls();
    }
    bool dispatch(const SDL_Event& e, std::optional<Pointer> p) {
        switch (e.type) {
        case SDL_EVENT_WINDOW_FOCUS_LOST: case SDL_EVENT_WILL_ENTER_BACKGROUND:
        case SDL_EVENT_RENDER_DEVICE_RESET:
            clear_input();
            release_controls();
            return false;
        case SDL_EVENT_GAMEPAD_ADDED:
            pads_.insert(e.gdevice.which);
            return false;
        case SDL_EVENT_GAMEPAD_REMOVED:
            remove_pad(e.gdevice.which);
            return false;
        case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
            return keyboard(e.key);
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP:
            pads_.insert(e.gbutton.which);
            if (e.gbutton.button >= SDL_GAMEPAD_BUTTON_COUNT) return false;
            return button(SDL_GamepadButton(e.gbutton.button), e.gbutton.which, e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN, e.gbutton.timestamp);
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            pads_.insert(e.gaxis.which);
            return axis(e.gaxis);
        case SDL_EVENT_MOUSE_WHEEL:
            if (!valid() || capturing() || e.wheel.which == SDL_TOUCH_MOUSEID || !paused() || sheet_ == Sheet::touch) return false;
            menu_.scroll(e.wheel.integer_y);
            return true;
        default:
            return p && pointer(*p);
        }
    }
public:
    std::vector<UiDraw> draw() const {
        if (!valid()) return {};
        if (sheet_ == Sheet::pause || sheet_ == Sheet::settings)
            return menu_.draw(sheet_ == Sheet::pause ? "Paused" : "Settings", hints(config_.save_problem()));
        std::vector<UiDraw> out;
        if (sheet_ == Sheet::touch) {
            out.push_back({UiDraw::Kind::fill, output_, dialog_colour::kDim});
            for (std::size_t i = 0; i < touch_->size(); ++i) {
                if (touch_->kept(i)) continue;
                const auto first = out.size();
                if constexpr (requires { host_.paint_control(out, i, *touch_); })
                    host_.paint_control(out, i, *touch_);
                else paint_control(out, i);
                if (touch_->hidden(i)) mark_hidden(out, i, first);
                decorate_control(out, i);
            }
            const auto corner = *control(menu_control);
            draw_menu_control(out, touch_->screen(corner));
            decorate_control(out, corner);
            auto tools = editor_.tools();
            out.insert(out.end(), std::make_move_iterator(tools.begin()), std::make_move_iterator(tools.end()));
        } else if (menu_control_visible()) {
            draw_menu_control(out, control_bounds(menu_control));
        }
        return out;
    }

    void paint_control(std::vector<UiDraw>& out, std::size_t i, bool held = false,
                       std::optional<touch::StickView> stick = {}) const {
        const auto b = touch_->screen(i);
        const auto alpha = [this](unsigned ink) { return (ink * unsigned(touch_->opacity()) / 100) << 24; };
        if (controls_[i].stick) {
            const touch::StickView home{false, b.x + b.w * .5f, b.y + b.h * .5f,
                b.x + b.w * .5f, b.y + b.h * .5f, std::min(b.w, b.h) * .5f, true};
            const auto draw_stick = [&](touch::StickView view) {
                auto art = touch::stick_drawing(view, 1, touch_->opacity());
                out.insert(out.end(), art.begin(), art.end());
            };
            const bool active = stick && stick->active;
            if (!active || (!touch_->fixed_stick() && (std::abs(stick->x - home.x) > 1 || std::abs(stick->y - home.y) > 1)))
                draw_stick(home);
            if (active) draw_stick(*stick);
        } else {
            const auto round = touch_->shape(i) == TouchShape::round;
            out.push_back({round ? UiDraw::Kind::ring : UiDraw::Kind::fill, b,
                           alpha(235) | (held ? 0x536d97u : 0x243650u),
                           {}, float(std::min(b.w, b.h))});
            const auto label = controls_[i].label;
            const Box text{b.x + 1, b.y, b.w - 2, b.h};
            const auto fits = [&](int pixels) {
                const auto extent = type_.extent(label, pixels);
                return extent.w <= text.w && extent.h <= text.h;
            };
            const int pixels = fits(control_font_) ? control_font_ : type_.largest(control_font_, fits);
            if (!label.empty() && fits(pixels))
                out.push_back({UiDraw::Kind::text, text, alpha(255) | 0xf0f6ffu, std::string(label), 0,
                               UiDraw::Align::center, pixels, UiDraw::Surface::button, 0, UiDraw::TextRole::control});
        }
    }

private:
    bool valid() const { return output_.w > 0 && output_.h > 0 && safe_.w > 0 && safe_.h > 0; }

    void note_pointer(Phase phase, bool finger) {
        if (phase == Phase::down || phase == Phase::move)
            input_ = finger ? Input::finger : Input::mouse;
    }

    void track_input(const SDL_Event& e) {
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode != SDL_SCANCODE_AC_BACK)
            input_ = Input::keyboard;
        else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                 (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && std::abs(e.gaxis.value) > 16000)) {
            input_ = Input::pad;
            const auto device = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? e.gbutton.which : e.gaxis.which;
            if (SDL_WasInit(SDL_INIT_GAMEPAD))
                if (auto* pad = SDL_GetGamepadFromID(device)) pad_style(SDL_GetGamepadType(pad));
        }
        else if (e.type == SDL_EVENT_MOUSE_WHEEL && e.wheel.which != SDL_TOUCH_MOUSEID) input_ = Input::mouse;
    }

    void clear_input() {
        lost();
        opening_pointer_.cancel();
        keys_.reset();
        captured_keys_.reset();
        buttons_.clear();
        triggers_.clear();
        game_axes_.clear();
    }

    void remove_pad(SDL_JoystickID device) {
        std::erase_if(buttons_, [device](const auto& source) { return source.first == device; });
        triggers_.erase(device);
        std::erase_if(game_axes_, [device](const auto& source) { return source.first == device; });
        if (axis_device_ == device) {
            axes_ = {};
            axis_device_.reset();
            if (repeat_button_ == SDL_GAMEPAD_BUTTON_INVALID) repeat_direction_.reset();
        }
        if (repeat_button_ != SDL_GAMEPAD_BUTTON_INVALID && repeat_device_ == device) {
            repeat_button_ = SDL_GAMEPAD_BUTTON_INVALID;
            repeat_direction_.reset();
        }
        const bool only_pad = pads_.empty() || (pads_.size() == 1 && pads_.contains(device));
        if (capturing() && menu_.capture.device() == BindingDevice::gamepad &&
            (capture_pad_ ? capture_pad_ == device : only_pad)) cancel_capture();
        pads_.erase(device);
    }

    void project_touch(bool resized) {
        if (!valid() || !touch_) return;
        if (resized) {
            const auto stock = touch_layout(safe_, picture_, controls_, config_.default_opacity());
            touch_->update_stock(stock.anchors());
        }
        touch_->project(safe_);
        const int physical = density_ > 0 ? int(std::ceil(2 * density_ / type_.step())) * type_.step() : 0;
        control_font_ = std::max(type_.round(std::min(safe_.w, safe_.h) / 32), physical);
    }

    std::optional<Pointer> read_pointer(const PointerSample& p) const {
        if (!p.finger && p.phase != Phase::move && p.id != SDL_BUTTON_LEFT) return {};
        const auto x = p.finger ? output_.x + p.x * output_.w : p.x;
        const auto y = p.finger ? output_.y + p.y * output_.h : p.y;
        if (!detail::pixel_coordinate(x) || !detail::pixel_coordinate(y)) return {};
        return Pointer{p.phase, p.finger ? p.id : 0, int(x), int(y), p.finger};
    }

    void toggle() {
        if (sheet_ == Sheet::touch) finish(true);
        else open(paused() ? Sheet::closed : Sheet::pause);
    }

    bool keyboard(const SDL_KeyboardEvent& e) {
        const auto key = e.scancode;
        if (key <= SDL_SCANCODE_UNKNOWN || key >= SDL_SCANCODE_COUNT) return false;
        if (e.type == SDL_EVENT_KEY_UP) {
            const bool owned = keys_.test(key);
            keys_.reset(key);
            captured_keys_.reset(key);
            return owned;
        }
        if (!valid()) return false;
        const bool back = key == SDL_SCANCODE_AC_BACK;
        const bool fullscreen_key = key == SDL_SCANCODE_F11 ||
            ((key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER) && (e.mod & SDL_KMOD_ALT));
        const auto i = binding(menu_control);
        const bool alias = i != Bindings::count &&
            (bindings_.binding(i).key == key || bindings_.binding(i).alternate == key);
        if (fullscreen_key && fullscreen() && !capturing()) {
            if (e.repeat) return keys_.test(key);
            keys_.set(key);
            adjust("fullscreen", 1);
            return true;
        }
        if (!paused() && key != SDL_SCANCODE_F10 && !back && !alias) return false;
        if (e.repeat && !keys_.test(key)) return false;
        keys_.set(key);
        if (e.repeat && captured_keys_.test(key)) return true;
        refresh();
        if (capturing()) {
            if (!e.repeat) {
                captured_keys_.set(key);
                if (!fullscreen_key) capture(key, SDL_GAMEPAD_BUTTON_INVALID);
            }
        } else if (key == SDL_SCANCODE_F10 && !e.repeat) toggle();
        else if (back && !e.repeat) {
            if (paused()) command(MenuCommand::Close);
            else open();
        }
        else if (const auto c = menu_key(key, false, e.mod & SDL_KMOD_SHIFT, false, true); paused() && c) {
            if (!e.repeat || menu_key(key, true, false, false, true)) command(*c);
        } else if (alias && !e.repeat) toggle();
        return true;
    }

    bool button(SDL_GamepadButton button, SDL_JoystickID device, bool down, Uint64 timestamp) {
        const auto source = std::pair{device, button};
        if (!down) {
            if (repeat_button_ == button && repeat_device_ == device) {
                repeat_button_ = SDL_GAMEPAD_BUTTON_INVALID;
                repeat_direction_.reset();
            }
            return buttons_.erase(source) != 0;
        }
        if (!valid() || (!paused() && !menu_button(button))) return false;
        buttons_.insert(source);
        refresh();
        if (capturing()) capture(SDL_SCANCODE_UNKNOWN, button);
        else if (!paused()) open();
        else {
            PadControl control{};
            if (button == SDL_GAMEPAD_BUTTON_START) toggle();
            else if (const auto c = pad_button(button, control) ? menu_pad(control, swapped_, true, true) : std::nullopt) {
                if (button >= SDL_GAMEPAD_BUTTON_DPAD_UP && button <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
                    axes_ = {};
                    axis_device_.reset();
                    repeat_button_ = button;
                    repeat_device_ = device;
                    repeat_direction_ = c;
                    repeat_at_ = (timestamp ? timestamp : repeat_now_) + 300'000'000;
                }
                command(*c, device);
            } else if (menu_button(button)) toggle();
        }
        return true;
    }

    bool axis(const SDL_GamepadAxisEvent& e) {
        const auto trigger = detail::trigger_button(e.axis);
        if (trigger != SDL_GAMEPAD_BUTTON_INVALID) {
            if (const auto edge = triggers_[e.which].edge(trigger, e.value))
                return button(trigger, e.which, *edge, e.timestamp);
            return buttons_.contains({e.which, trigger});
        }
        if (!valid()) return false;
        if (e.axis > SDL_GAMEPAD_AXIS_LEFTY) return false;
        const auto source = std::pair{e.which, e.axis};
        if (!paused() || game_axes_.contains(source)) {
            if (std::abs(e.value) >= 10000) game_axes_.insert(source);
            else game_axes_.erase(source);
            return false;
        }
        if (repeat_button_ != SDL_GAMEPAD_BUTTON_INVALID || capturing()) return true;
        if (axis_device_ && axis_device_ != e.which) return false;
        if (!axis_device_) {
            if (std::abs(e.value) <= 16000) return false;
            axis_device_ = e.which;
        }
        // The game can receive neutral events for axes it already held.
        if (e.value > -10000 && e.value < 10000 && !repeat_direction_ && axes_[e.axis] == 0) return false;
        axes_[e.axis] = e.value;
        auto next = repeat_direction_;
        const bool held = next && (next == MenuCommand::Left ? axes_[0] < -10000 :
            next == MenuCommand::Right ? axes_[0] > 10000 :
            next == MenuCommand::Up ? axes_[1] < -10000 : axes_[1] > 10000);
        if (!held) {
            next.reset();
            const auto [x, y] = axes_;
            if (std::max(std::abs(x), std::abs(y)) > 16000) {
                next = std::abs(x) > std::abs(y) ? (x < 0 ? MenuCommand::Left : MenuCommand::Right)
                                                 : (y < 0 ? MenuCommand::Up : MenuCommand::Down);
            }
        }
        if (next != repeat_direction_) {
            repeat_direction_ = next;
            if (next) command(*next, e.which);
            repeat_at_ = (e.timestamp ? e.timestamp : repeat_now_) + 300'000'000;
        }
        if (!next && std::abs(axes_[0]) < 10000 && std::abs(axes_[1]) < 10000) axis_device_.reset();
        return true;
    }

    bool pointer(Pointer p) {
        const bool end = p.phase == Phase::up || p.phase == Phase::cancel;
        if (opening_pointer_.owns(p.id, p.finger)) {
            if (end) opening_pointer_.cancel();
            return true;
        }
        if (!paused()) {
            if (!menu_control_visible() || p.phase != Phase::down || !control_bounds(menu_control).contains(p.x, p.y)) return false;
            opening_pointer_.acquire(p.id, p.finger);
            open();
            return true;
        }
        if (!valid()) return false;
        refresh();
        if (sheet_ == Sheet::touch) {
            if (p.phase != Phase::down && !editor_.owns(p.id, p.finger)) return false;
            const bool keep = editor_.pointer(*touch_, {p.phase, p.id, float(p.x), float(p.y), p.finger});
            if (!touch_->editing()) finish(keep);
            return true;
        }
        if (p.phase == Phase::down) {
            if (pointer_.acquire(p.id, p.finger)) { down_ = p; dragged_ = false; }
            return true;
        }
        if (!pointer_.owns(p.id, p.finger)) return false;
        if (p.phase == Phase::move && !capturing()) {
            if (const int rows = (p.y - down_.y) / menu_.row_stride()) {
                menu_.scroll(rows);
                down_.y += rows * menu_.row_stride();
                dragged_ = true;
            }
        } else if (end) {
            pointer_.cancel();
            const int slop = std::max(4, menu_.row_height() / 3);
            if (!dragged_ && p.phase == Phase::up && std::abs(p.x - down_.x) <= slop &&
                std::abs(p.y - down_.y) <= slop) {
                if (!capturing()) capture_pad_.reset();
                apply(menu_.tap(down_.x, down_.y));
            }
        }
        return true;
    }

    std::optional<std::size_t> control(std::string_view id) const {
        const auto i = std::ranges::find(controls_, id, &TouchControl::id);
        if (i == controls_.end() && id != menu_control) return {};
        return std::size_t(i - controls_.begin());
    }
    void draw_menu_control(std::vector<UiDraw>& out, Box b) const {
        const auto ink = [&](std::uint32_t argb) {
            const auto percent = unsigned(std::max(40, touch_ ? touch_->opacity() : config_.default_opacity()));
            return (argb & 0xFFFFFFu) | ((argb >> 24) * percent / 100u << 24);
        };
        out.push_back(UiDraw::card(b, ink(dialog_colour::kPanel | 0xFF000000u), UiDraw::Surface::button,
                                  ink(dialog_colour::kBorder)));
        const int center = b.y + b.h / 2, gap = std::max(1, b.h / 7);
        for (int bar : {-1, 0, 1})
            out.push_back({UiDraw::Kind::fill, {b.x + b.w / 4, center + bar * gap, b.w / 2, std::max(1, gap / 3)},
                           ink(dialog_colour::kText)});
    }

    void decorate_control(std::vector<UiDraw>& out, std::size_t i) const {
        const auto b = touch_->screen(i);
        if (editor_.selected() == i)
            out.push_back({UiDraw::Kind::ring, b, dialog_colour::kTitle, {}, float(std::max(2, b.h / 20))});
    }

    void mark_hidden(std::vector<UiDraw>& out, std::size_t i, std::size_t first) const {
        const auto start = out.begin() + static_cast<std::ptrdiff_t>(first);
        out.erase(std::remove_if(start, out.end(), [](const auto& command) {
            return command.kind == UiDraw::Kind::text;
        }), out.end());
        for (auto command = out.begin() + static_cast<std::ptrdiff_t>(first); command != out.end(); ++command)
            command->argb = (command->argb & 0xFFFFFFu) | ((command->argb >> 24) / 3 << 24);
        const auto b = touch_->screen(i);
        const int pixels = type_.round(std::max(8, b.h / 6));
        const auto size = type_.extent("Hidden", pixels);
        if (size.w > safe_.w || size.h > safe_.h) return;
        const int x = std::clamp(b.x + (b.w - size.w) / 2, safe_.x, safe_.x + safe_.w - size.w);
        const int y = std::min(b.y + b.h + 2, safe_.y + safe_.h - size.h);
        out.push_back({UiDraw::Kind::text, {x, y, size.w, size.h}, dialog_colour::kMuted,
                       "Hidden", 0, UiDraw::Align::center, pixels});
    }

    MenuHints hints(std::string_view warning) const {
        MenuHints result;
        result.save_problem = warning;
        result.help = menu_.reason();
        if (result.help.empty())
            for (const auto& row : fields_)
                if (row.field.key == selected()) { result.help = row.field.help; break; }
        if (sheet_ == Sheet::settings && (input_ == Input::keyboard || input_ == Input::pad))
            result.pages = input_ == Input::pad ? "Shoulder buttons: change page" : "Tab: change page";
        return result;
    }

    void refresh() {
        if (!valid() || !paused()) return;
        if (sheet_ == Sheet::touch) { editor_.layout(safe_, *touch_, density_, type_); return; }
        std::vector<MenuPage> pages;
        const auto append = [&](MenuPage& page, MenuRow row) {
            if (auto offer = host_.available(row.id)) {
                row.reason = *offer;
                page.rows.push_back(std::move(row));
            }
        };
        const auto action = [&](MenuPage& page, std::string_view id, std::string_view label, bool required = false) {
            MenuRow row{.label = std::string(label), .id = id};
            if (required) page.rows.push_back(std::move(row));
            else append(page, std::move(row));
        };
        const auto touch_action = [&](MenuPage& page) { action(page, "touch_layout", "Touch layout"); };
        if (sheet_ == Sheet::pause) {
            MenuPage p{"", {}, false, "pause"};
            action(p, "resume", "Resume", true); action(p, "settings", "Settings", true);
            if (touch_)
                touch_action(p);
            for (const auto& row : pause_) action(p, row.id, row.label);
            action(p, "quit", "Quit");
            pages.push_back(std::move(p));
        } else {
            std::array<MenuPage, 6> tabs{{{"Picture", {}, false, "picture"}, {"Sound", {}, false, "sound"},
                {"Game", {}, false, "game"}, {"Keys", {}, true, "keys"},
                {"Gamepad", {}, true, "gamepad"}, {"Touch", {}, false, "touch"}}};
            std::array<bool, 6> declared{};
            const auto add_field = [&](const auto& row) {
                const auto& f = row.field;
                const auto feature = row.standard;
                if (feature == Standard::fullscreen && fixed_display_) return;
                const auto section = feature == Standard::custom ? row.page : standard_rows[unsigned(feature)].page;
                auto& page = tabs[unsigned(section)];
                declared[unsigned(section)] = true;
                auto value = f.number.kind == SettingNumber::toggle ? (f.get(values_) ? "On" : "Off") : display_value(f.text(values_));
                append(page, {MenuRowKind::value, f.label, std::move(value), {}, {}, 1, {}, 0, f.key});
            };
            for (unsigned feature = 0; feature <= static_cast<unsigned>(Standard::custom); ++feature)
                for (const auto& row : fields_)
                    if (static_cast<unsigned>(row.standard) == feature) {
                        add_field(row);
                    }
            for (bool pad : {false, true}) {
                auto& page = tabs[pad ? 4 : 3];
                for (std::size_t i = 0; i < Bindings::count; ++i) {
                    const auto a = bindings_.binding(i);
                    if (a.id.empty() || (pad ? !a.bind_pad : !a.bind_keys)) continue;
                    declared[pad ? 4 : 3] = true;
                    const auto name = [&](unsigned slot) {
                        if constexpr (requires { bindings_.label(i, pad, slot); }) return bindings_.label(i, pad, slot);
                        else return binding_label(a, pad, slot, pad_type_);
                    };
                    std::int64_t timeout = 0;
                    if constexpr (requires { Bindings::capture_ns; }) timeout = Bindings::capture_ns;
                    const int slots = int(binding_slots<Bindings>(pad));
                    append(page, {MenuRowKind::binding, std::string(a.label), name(0), {}, slots == 2 ? name(1) : "", slots,
                        pad ? BindingDevice::gamepad : BindingDevice::keyboard, timeout, a.id});
                }
                if (!page.rows.empty()) action(page, pad ? "reset_gamepad" : "reset_keys", "Reset bindings");
            }
            if (touch_) {
                declared[5] = true;
                touch_action(tabs[5]);
            }
            // Reserve the positions of declared tabs even when availability hides every row.
            for (std::size_t i = 0; i < tabs.size(); ++i)
                if (declared[i]) pages.push_back(std::move(tabs[i]));
        }
        menu_.pages(std::move(pages));
        const bool pause = sheet_ == Sheet::pause;
        const int short_side = std::min(safe_.w, safe_.h);
        const int width = pause ? std::max(320, short_side * 2 / 3) : std::max(480, short_side * 5 / 4);
        menu_.layout(safe_, {.max_width = width, .footer_rows = pause && config_.save_problem().empty() ? 0 : 1,
                     .max_rows = 9, .list = pause,
                     .pixels_per_mm = density_, .touch = touch_sizing_, .type = type_}, output_);
        focus_requested_page();
    }
    void focus_requested_page() {
        if (valid() && sheet_ == Sheet::settings && !requested_page_.empty()) {
            menu_.focus(requested_page_, {});
            requested_page_.clear();
        }
    }
    bool fullscreen() const {
        if (fixed_display_ || std::ranges::find(fields_, Standard::fullscreen, &MenuField<Values>::standard) == fields_.end())
            return false;
        const auto allow = host_.available("fullscreen");
        return allow && allow->empty();
    }
    void adjust(std::string_view id, int direction) {
        if (const auto* field = config_.item(fields_, id)) {
            const auto prior = field->get(values_);
            field->adjust(values_, direction);
            host_.changed(id);
            if (field->get(values_) != prior) config_.commit(id);
            else config_.save_pending();
            refresh();
        }
    }
    std::size_t binding(std::string_view id) const {
        for (std::size_t i = 0; i < Bindings::count; ++i)
            if (bindings_.binding(i).id == id) return i;
        return Bindings::count;
    }
    bool menu_button(SDL_GamepadButton button) const {
        if (button == SDL_GAMEPAD_BUTTON_INVALID) return false;
        const auto i = binding(menu_control);
        if (i == Bindings::count) return button == SDL_GAMEPAD_BUTTON_START;
        const auto a = bindings_.binding(i);
        return button == a.button || button == a.alternate_button;
    }
    void changed(std::string_view id) {
        host_.changed(id);
        config_.commit(binding(id) != Bindings::count || id == "reset_keys" || id == "reset_gamepad" ? "bindings" : id);
        refresh();
    }
    void capture(SDL_Scancode key, SDL_GamepadButton pad) {
        const auto id = menu_.capture_id();
        const auto i = binding(id);
        if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK || key == SDL_SCANCODE_F10 ||
            pad == (swapped_ ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST) ||
            (binding(menu_control) == Bindings::count && pad == SDL_GAMEPAD_BUTTON_START) || i == Bindings::count) {
            menu_.capture.cancel();
            return;
        }
        if (key == SDL_SCANCODE_UNKNOWN && pad == SDL_GAMEPAD_BUTTON_INVALID) return;
        if (menu_.capture.input(key != SDL_SCANCODE_UNKNOWN ? BindingDevice::keyboard : BindingDevice::gamepad,
                [&](auto, std::size_t slot) {
                    if (key != SDL_SCANCODE_UNKNOWN ? reserved_input(host_, key) : reserved_input(host_, pad))
                        return "Reserved input";
                    return (key != SDL_SCANCODE_UNKNOWN ? bindings_.bind(i, slot, key) : bindings_.bind(i, slot, pad))
                        ? "" : "Reserved input";
                })) changed(id);
    }
    void command(MenuCommand c, std::optional<SDL_JoystickID> device = {}) {
        if (sheet_ != Sheet::touch) {
            const bool waiting = capturing();
            apply(menu_.command(c));
            if (!waiting && capturing()) capture_pad_ = device;
            return;
        }
        if (c == MenuCommand::Close) finish(true);
        else if (c == MenuCommand::Activate) edit(editor_.focused().value_or(Tool::apply));
        else if (c == MenuCommand::Up || c == MenuCommand::Down) editor_.focus_tool(c == MenuCommand::Down ? 1 : -1);
        else if (editor_.focused() && (c == MenuCommand::Left || c == MenuCommand::Right))
            editor_.focus_tool(c == MenuCommand::Right ? 1 : -1);
        else if (c == MenuCommand::Left || c == MenuCommand::Right)
            edit(c == MenuCommand::Left ? Tool::smaller : Tool::larger);
        else if (c == MenuCommand::NextTab || c == MenuCommand::PrevTab) editor_.select_next(*touch_, c == MenuCommand::NextTab ? 1 : -1);
    }
    void finish(bool keep) {
        if (touch_->editing()) touch_->finish(keep);
        if (keep && touch_->edit_changed()) changed("touch_layout");
        open(touch_return_);
        if (paused()) menu_.focus(touch_page_, touch_row_);
    }
    void apply(Menu::Result result) {
        const auto id = selected();
        if (result.kind == Menu::Kind::close) {
            const bool settings = sheet_ == Sheet::settings;
            open(settings ? settings_return_ : Sheet::closed);
            if (settings && sheet_ == Sheet::pause) menu_.focus("pause", "settings");
        }
        if (result.kind == Menu::Kind::adjust) {
            adjust(id, result.direction);
        } else if (result.kind == Menu::Kind::clear) {
            if (const auto i = binding(id); i != Bindings::count) {
                if (page() == "gamepad") {
                    const auto a = bindings_.binding(i);
                    if (id == menu_control &&
                        (menu_.capture.slot ? a.button : a.alternate_button) == SDL_GAMEPAD_BUTTON_INVALID) return;
                    bindings_.unbind_button(i, menu_.capture.slot);
                }
                else bindings_.unbind_key(i, menu_.capture.slot);
                changed(id);
            }
        } else if (result.kind == Menu::Kind::activate) {
            if (id == "resume") open(Sheet::closed);
            else if (id == "settings") open(Sheet::settings);
            else if (id == "touch_layout" && touch_) open(Sheet::touch);
            else if (id == "reset_keys") { bindings_.reset_keys(); changed(id); }
            else if (id == "reset_gamepad") { bindings_.reset_buttons(); changed(id); }
            else { open(Sheet::closed); host_.changed(id); }
        }
    }
    Host& host_;
    Configuration<Values, Bindings>& config_;
    Values& values_;
    std::span<const MenuField<Values>> fields_;
    Bindings& bindings_;
    std::span<const PauseItem> pause_;
    TouchLayout* touch_;
    std::span<const TouchControl> controls_;
    def::TouchEditor editor_;
    Menu menu_;
    Sheet sheet_{}, settings_return_{}, touch_return_{};
    Box output_{}, safe_{}, picture_{};
    std::string_view touch_page_, touch_row_;
    std::string requested_page_;
    enum class Input { keyboard, pad, mouse, finger };
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
    Input input_ = Input::finger;
#else
    Input input_ = Input::keyboard;
#endif
    double density_{};
    UiFont type_{};
    int control_font_ = 8;
    bool fixed_display_{}, touch_sizing_{}, dragged_{}, swapped_{};
    PointerCapture pointer_, opening_pointer_;
    std::bitset<SDL_SCANCODE_COUNT> keys_;
    std::bitset<SDL_SCANCODE_COUNT> captured_keys_;
    std::set<std::pair<SDL_JoystickID, SDL_GamepadButton>> buttons_;
    std::set<std::pair<SDL_JoystickID, Uint8>> game_axes_;
    std::set<SDL_JoystickID> pads_;
    std::map<SDL_JoystickID, detail::TriggerButtons> triggers_;
    SDL_GamepadType pad_type_ = SDL_GAMEPAD_TYPE_UNKNOWN;
    std::optional<SDL_JoystickID> capture_pad_;
    Pointer down_{};
    std::optional<MenuCommand> repeat_direction_;
    std::array<int, 2> axes_{};
    std::optional<SDL_JoystickID> axis_device_;
    SDL_JoystickID repeat_device_{};
    SDL_GamepadButton repeat_button_ = SDL_GAMEPAD_BUTTON_INVALID;
    Uint64 repeat_at_{};
    Uint64 repeat_now_{};
};
} // namespace def::sdl
