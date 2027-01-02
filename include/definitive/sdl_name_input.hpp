#pragma once

#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include <jni.h>
#endif

#include <cmath>
#include <deque>
#include <string>

#include <definitive/name_letters.hpp>
#include <definitive/sdl_pointer.hpp>
#include <definitive/virtual_keys.hpp>

namespace def::sdl {

struct NamePolicy {
    std::size_t limit;
    std::string_view allowed;
    bool capitals{};
    bool leading_space{true};
    bool cancel_button{};
    bool report_overflow{};
};

struct NameEdit {
    enum Kind { insert, erase, accept, cancel, overflow } kind;
    char value{};
};

inline std::string ascii_range(char first, char last) {
    std::string result;
    for (int c = first; c <= last; ++c) result += static_cast<char>(c);
    return result;
}

namespace detail {
inline Box above_keyboard(Box safe, int output_height, int covered_bottom) {
    safe.h = std::clamp(output_height - covered_bottom - safe.y, 1, std::max(1, safe.h));
    return safe;
}

} // namespace detail

// The client owns the name and decides what accepting or cancelling means.
// Keep actions until the original polling code consumes them.
class NameInput {
public:
    ~NameInput() { close(); }
    NameInput() = default;
    NameInput(const NameInput&) = delete;
    NameInput& operator=(const NameInput&) = delete;

    void open(SDL_Window* window, NamePolicy policy, std::string_view starting = {}, bool touch = false) {
        std::string allowed(policy.allowed);
        close();
        if (!window) return;
        window_ = window;
        policy_ = policy;
        allowed_ = std::move(allowed);
        policy_.allowed = allowed_;
        count_ = std::min(starting.size(), policy.limit);
        system_ = SDL_HasScreenKeyboardSupport();
        fallback_ = touch && !system_;
        keys_.clear();
        for (const char c : std::string_view("ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890-"))
            if (permitted(c) || permitted(lower(c))) keys_ += c;
        grid_.emplace(int(keys_.size()) + commands(), 10);
        if (!system_ || touch) start();
    }

    bool active() const { return window_ != nullptr; }
    bool visible() const { return active() && !paused_ && fallback_; }
    const NameEdit* next() const { return pending_.empty() ? nullptr : &pending_.front(); }
    void consume() { if (next()) pending_.pop_front(); }
    void discard_pending(std::size_t committed_length) {
        pending_.clear();
        count_ = std::min(committed_length, policy_.limit);
    }

    void close() {
        if (window_) stop();
        window_ = nullptr;
        pending_.clear();
        paused_ = lowercase_ = fallback_ = system_ = restart_text_ = false;
        axis_x_ = axis_y_ = 0;
        field_ = {};
        box_ = grid_safe_ = {};
        grid_pitch_ = 0;
    }

    void suspend(bool paused) {
        if (!active() || paused_ == paused) return;
        paused_ = paused;
        if (paused) {
            restart_text_ = text_started_;
            axis_x_ = axis_y_ = 0;
            stop();
        } else if (restart_text_) {
            start();
        }
    }

    Box layout(Box safe, int output_height, double pixels_per_mm, int covered_bottom = -1) {
        if (!active() || paused_) return safe;
        if (covered_bottom < 0) covered_bottom = keyboard_overlap(output_height);
        safe = detail::above_keyboard(safe, output_height, covered_bottom);
        const int pitch = int(std::ceil(9 * (pixels_per_mm > 0 ? pixels_per_mm : 96.0 / 25.4)));
        if (grid_safe_ != safe || grid_pitch_ != pitch) {
            grid_safe_ = safe;
            grid_pitch_ = pitch;
            const int columns = std::clamp(safe.w / pitch, 1, 10);
            if (grid_->columns() != columns) grid_.emplace(grid_->count(), columns, grid_->selected());
            const int height = std::min(std::max(1, safe.h - 1), std::max(pitch * grid_->rows(), safe.h / 3));
            const int width = std::min(safe.w, std::max(pitch * columns, height * 3));
            box_ = {safe.x + (safe.w - width) / 2, safe.y + safe.h - height, width, height};
        }
        if (visible()) safe.h = std::max(1, safe.h - box_.h);
        return safe;
    }

    void field(SDL_Renderer* renderer, Box field) {
        if (field == field_) return;
        field_ = field;
        if (!active()) return;
#ifdef __ANDROID__
        // The layout already keeps the field above the keyboard. Telling Android
        // where it is would make the system push the whole picture up again.
        (void)renderer;
#else
        float x = float(field.x), y = float(field.y);
        float right = float(field.x + field.w), bottom = float(field.y + field.h);
        SDL_RenderCoordinatesToWindow(renderer, x, y, &x, &y);
        SDL_RenderCoordinatesToWindow(renderer, right, bottom, &right, &bottom);
        const SDL_Rect area{int(x), int(y), std::max(1, int(right - x)), std::max(1, int(bottom - y))};
        SDL_SetTextInputArea(window_, &area, 0);
#endif
    }

    template<class Draw>
    void draw(Draw draw_key) const {
        if (!visible()) return;
        for (int i = 0; i < grid_->count(); ++i)
            draw_key(grid_->cell(box_, i), label(i), i == grid_->selected());
    }

    void action(NameEdit::Kind kind) {
        if (!active() || paused_ || pending_.size() >= 64 || kind == NameEdit::insert || kind == NameEdit::overflow)
            return;
        if (kind == NameEdit::erase && count_) --count_;
        pending_.push_back({kind});
    }

    void character(char32_t value) {
        if (active() && !paused_) insert(name_letter(value));
    }

    bool event(const SDL_Event& e, std::optional<Pointer> pointer = {}) {
        if (!active() || paused_) return false;
        if (pointer) {
            if (pointer->phase != Phase::down) return false;
            if (system_ && field_.contains(pointer->x, pointer->y)) {
                if (!SDL_ScreenKeyboardShown(window_)) { stop(); start(); }
                return true;
            }
            if (visible()) {
                if (auto key = grid_->hit(box_, pointer->x, pointer->y)) {
                    select(*key);
                    return true;
                }
            } else if (pointer->finger && !system_) {
                fallback_ = true;
                return true;
            }
            return false;
        }
        if (e.type == SDL_EVENT_TEXT_INPUT && e.text.text) {
            const char* text = e.text.text;
            while (*text) character(SDL_StepUTF8(&text, nullptr));
            return true;
        }
        if (e.type == SDL_EVENT_KEY_DOWN) {
            switch (e.key.scancode) {
            case SDL_SCANCODE_BACKSPACE: action(NameEdit::erase); break;
            case SDL_SCANCODE_RETURN:
            case SDL_SCANCODE_KP_ENTER: if (!e.key.repeat) action(NameEdit::accept); break;
            case SDL_SCANCODE_AC_BACK:
                if (!e.key.repeat && system_ && SDL_ScreenKeyboardShown(window_)) { stop(); break; }
                [[fallthrough]];
            case SDL_SCANCODE_ESCAPE: if (!e.key.repeat) action(NameEdit::cancel); break;
            default: break;
            }
            return true;
        }
        if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.axis <= SDL_GAMEPAD_AXIS_LEFTY) {
            auto& previous = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX ? axis_x_ : axis_y_;
            const int direction = e.gaxis.value < -16000 ? -1 : e.gaxis.value > 16000 ? 1 : 0;
            if (direction && direction != previous) {
                use_grid();
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) grid_->move(direction, 0);
                else grid_->move(0, direction);
            }
            previous = direction;
            return true;
        }
        if (e.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN) return false;
        use_grid();
        switch (e.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: grid_->move(-1, 0); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: grid_->move(1, 0); break;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: grid_->move(0, -1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: grid_->move(0, 1); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: select(grid_->selected()); break;
        case SDL_GAMEPAD_BUTTON_EAST: action(NameEdit::erase); break;
        case SDL_GAMEPAD_BUTTON_START: action(NameEdit::accept); break;
        case SDL_GAMEPAD_BUTTON_BACK: action(NameEdit::cancel); break;
        default: break;
        }
        return true;
    }

private:
    static char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; }
    static char upper(char c) { return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c; }
    bool permitted(char c) const { return c && policy_.allowed.find(c) != std::string_view::npos; }
    bool shift() const { return !policy_.capitals && permitted('a') && permitted('A'); }
    int commands() const { return 2 + int(permitted(' ')) + int(shift()) + int(policy_.cancel_button); }
    char letter(int key) const {
        const auto c = keys_[key];
        return (lowercase_ || !permitted(c)) ? lower(c) : c;
    }
    std::string label(int key) const {
        const int count = int(keys_.size());
        if (key < count) return std::string(1, letter(key));
        key -= count;
        if (shift() && key-- == 0) return lowercase_ ? "ABC" : "abc";
        if (permitted(' ') && key-- == 0) return "Space";
        return key == 0 ? "Del" : key == 1 ? "OK" : "Cancel";
    }
    void insert(char value) {
        if (policy_.capitals) value = upper(value);
        if (!permitted(value) && permitted(lower(value))) value = lower(value);
        if (!permitted(value) || pending_.size() >= 64 ||
            (count_ == 0 && value == ' ' && !policy_.leading_space)) return;
        if (count_ >= policy_.limit) {
            if (policy_.report_overflow) pending_.push_back({NameEdit::overflow, value});
            return;
        }
        ++count_;
        pending_.push_back({NameEdit::insert, value});
    }
    void select(int key) {
        grid_->select(key);
        const auto label_text = label(key);
        if (key < int(keys_.size())) insert(letter(key));
        else if (label_text == "ABC" || label_text == "abc") lowercase_ = !lowercase_;
        else if (label_text == "Space") insert(' ');
        else action(label_text == "Del" ? NameEdit::erase : label_text == "OK" ? NameEdit::accept : NameEdit::cancel);
    }
    void start() {
        fallback_ = fallback_ && !system_;
        SDL_SetHint("DEF_NAME_INPUT", "1");
        const auto properties = SDL_CreateProperties();
        SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
        SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
        SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER,
                              policy_.capitals ? SDL_CAPITALIZE_LETTERS : SDL_CAPITALIZE_NONE);
        text_started_ = SDL_StartTextInputWithProperties(window_, properties);
        SDL_DestroyProperties(properties);
    }
    void stop() {
        SDL_StopTextInput(window_);
        text_started_ = false;
        SDL_ResetHint("DEF_NAME_INPUT");
    }
    void use_grid() {
        if (system_ && SDL_ScreenKeyboardShown(window_)) stop();
        fallback_ = true;
    }
    int keyboard_overlap(int output_height) const {
#ifdef __ANDROID__
        if (!system_) return 0;
        auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
        auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
        if (!env || !activity) return 0;
        const jclass type = env->GetObjectClass(activity);
        const jmethodID getter = env->GetMethodID(type, "nameKeyboardOverlap", "()I");
        int overlap = 0;
        if (getter) overlap = env->CallIntMethod(activity, getter);
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->DeleteLocalRef(type);
        env->DeleteLocalRef(activity);
        int height = 0;
        SDL_GetWindowSize(window_, nullptr, &height);
        return height > 0 ? int(double(overlap) * output_height / height) : 0;
#else
        (void)output_height;
        return 0;
#endif
    }

    SDL_Window* window_{};
    NamePolicy policy_{};
    Box box_{}, field_{}, grid_safe_{};
    int grid_pitch_{};
    std::string allowed_, keys_;
    std::optional<VirtualKeyGrid> grid_;
    std::deque<NameEdit> pending_;
    std::size_t count_{};
    int axis_x_{}, axis_y_{};
    bool paused_{}, lowercase_{}, fallback_{}, system_{}, text_started_{}, restart_text_{};
};

} // namespace def::sdl
