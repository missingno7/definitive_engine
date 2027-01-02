#pragma once
#include "sdl_actions.hpp"
#include "sdl_picture.hpp"
#include "touch_layout.hpp"
#include "setting_fields.hpp"
#include "scaler.hpp"
#include <map>
#include <set>
#include <utility>

namespace def::sdl {
enum class Standard {
    fullscreen, filter, scale, pixel_shape, vsync, frame_cap, interpolation, smooth_effects, pack_artwork, lighting, widescreen,
    volume, music, effects, mute, directional_sound, pack_sounds, touch_controls, custom, hidden
};
inline constexpr const char* picture_scales[]{"fit", "integer", "stretch"};
inline constexpr const char* pixel_shapes[]{"original", "square"};
inline constexpr int frame_caps[]{0, 30, 60, 120, 144, 240};
enum class SettingsPage { picture, sound, game, keys, gamepad, touch };
inline constexpr const char* touch_modes[]{"auto", "on", "off"};
struct StandardRow { SettingsPage page; const char* id; const char* label; const char* help; SettingNumber number{SettingNumber::toggle}; };
inline constexpr StandardRow standard_rows[]{
    {SettingsPage::picture, "fullscreen", "Fullscreen", "Fill the screen"},
    {SettingsPage::picture, "filter", "Image filter", "How pixels are enlarged", SettingNumber::choices_of(filter_keys)},
    {SettingsPage::picture, "scale", "Scaling", "Fit or stretch the picture", SettingNumber::choices_of(picture_scales)},
    {SettingsPage::picture, "pixel_shape", "Pixel shape", "Original display proportions or square pixels", SettingNumber::choices_of(pixel_shapes)},
    {SettingsPage::picture, "vsync", "VSync", "Synchronize with the display"},
    {SettingsPage::picture, "frame_cap", "Frame cap", "0 follows the host default", {SettingNumber::integer, 0, 240, 1, {}, frame_caps}},
    {SettingsPage::picture, "interpolation", "Interpolation", "Smooth motion between game updates"},
    {SettingsPage::picture, "smooth_effects", "Smooth effects", "Fades and transitions in full colour and detail"},
    {SettingsPage::picture, "pack_artwork", "Pack artwork", "Use replacement artwork"},
    {SettingsPage::picture, "lighting", "Lighting", "Lamps, fire and shadows"},
    {SettingsPage::picture, "widescreen", "Widescreen", "Show the wide view"},
    {SettingsPage::sound, "volume", "Volume", "Overall listening level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "music", "Music", "Music level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "effects", "Effects", "Sound effects level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "mute", "Mute", "Silence audio"},
    {SettingsPage::sound, "directional_sound", "Directional sound", "Place sounds around the listener"},
    {SettingsPage::sound, "pack_sounds", "Pack sounds", "Use replacement audio"},
    {SettingsPage::touch, "touch_controls", "Touch controls", "Auto follows touch", SettingNumber::choices_of(touch_modes)},
};
template<class Values> struct MenuField {
    Standard standard;
    SettingField<Values> field;
    SettingsPage page = SettingsPage::game;
};
template<Standard Feature, auto Member, class Values>
constexpr MenuField<Values> standard_field() {
    const auto& row = standard_rows[static_cast<unsigned>(Feature)];
    if constexpr (Feature == Standard::touch_controls)
        static_assert(std::is_same_v<std::remove_cvref_t<decltype(std::declval<Values>().*Member)>, TouchControls>);
    return {Feature, SettingField<Values>::template member<Member>(
        row.id, row.label, row.number, row.help), row.page};
}

struct PauseItem { std::string_view id, label; };
inline std::string display_value(std::string value) {
    if (!value.empty() && value.front() >= 'a' && value.front() <= 'z') value.front() -= 'a' - 'A';
    return value;
}


struct NoReservedInput {
    bool operator()(auto) const { return false; }
};

namespace detail {
inline bool pause_shortcut(SDL_Scancode key) {
    return key == SDL_SCANCODE_F10 || key == SDL_SCANCODE_AC_BACK;
}

inline bool fullscreen_shortcut(SDL_Scancode key, bool alt = false) {
    return key == SDL_SCANCODE_F11 ||
           (alt && (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER));
}

inline bool default_menu_button(SDL_GamepadButton button, bool has_menu_action) {
    return button == SDL_GAMEPAD_BUTTON_START && !has_menu_action;
}
} // namespace detail

// The game reads live values. Persisted choices are recorded only on edits,
// so a later save of another item cannot write a command-line override.
template<class Values, class Bindings> class Configuration {
public:
    using Field = SettingField<Values>;
    Configuration(std::filesystem::path file, Values defaults, std::span<const MenuField<Values>> items,
                  Bindings bindings, std::span<const TouchControl> controls = {}, int opacity = 70)
        : file_(std::move(file)),
          defaults_(std::move(defaults)), active_(defaults_), items_(items), bindings_(std::move(bindings)),
          controls_(controls), opacity_(opacity) {
        if constexpr (requires { bindings_.use_values(active_); }) bindings_.use_values(active_);
        for (std::size_t i = 0; i < Bindings::count; ++i) default_bindings_[i] = bindings_.binding(i);
        validate();
        if (!controls.empty()) touch_ = touch_layout({0, 0, 800, 600}, {0, 0, 800, 600}, controls, opacity);
    }
    Configuration(const Configuration&) = delete;
    Configuration& operator=(const Configuration&) = delete;
    ~Configuration() {
        try { save_pending(); } catch (...) {} // An exit retry cannot report through the closed menu.
    }

    void validate_pause(std::span<const PauseItem> rows) const {
        std::set<std::string_view> ids;
        for (const auto& field : items_) ids.insert(field.field.key);
        for (const auto& binding : default_bindings_) ids.insert(binding.id);
        for (const auto& row : rows) require_id(ids, row.id);
    }

    Values& active() { return active_; }
    const Values& active() const { return active_; }
    Bindings& bindings() { return bindings_; }
    TouchLayout* layout() { return touch_ ? &*touch_ : nullptr; }
    const TouchLayout* layout() const { return touch_ ? &*touch_ : nullptr; }
    std::span<const TouchControl> controls() const { return controls_; }
    std::span<const MenuField<Values>> items() const { return items_; }
    int default_opacity() const { return opacity_; }
    TouchControls touch_controls() const {
        if (const auto* field = item(items_, "touch_controls")) return static_cast<TouchControls>(field->get(active_));
        return TouchControls::automatic;
    }
    const std::string& save_problem() const { return problem_; }
    const std::vector<std::string>& warnings() const { return warnings_; }
    const std::filesystem::path& path() const { return file_; }

    static const Field* item(std::span<const MenuField<Values>> items, std::string_view id) {
        for (const auto& entry : items)
            if (std::ranges::equal(std::string_view(entry.field.key), id, [](char key, char input) {
                return key == input || (key == '_' && input == '-');
            })) return &entry.field;
        return nullptr;
    }
    bool override_setting(std::string_view id, std::string_view text, std::string& error) {
        if (const auto* field = item(items_, id); field && field->set(active_, text)) return true;
        error = "Unknown setting or invalid value: " + std::string(id);
        return false;
    }
    template<class Reserved = NoReservedInput> void load(Reserved reserved = {}) {
        if (file_.empty()) return;
        const auto read = SettingsFile(file_, kSettingsMaxBytes).read(warnings_);
        if (read.status == TextReadStatus::Missing) return;
        const auto json = parse_settings_json(read.text);
        if (read.status != TextReadStatus::Loaded || !json.warning.empty()) {
            unreadable_ = true;
            problem_ = "Settings unreadable. The next save will keep a backup.";
            warnings_.push_back(problem_);
            return;
        }
        for (const auto& entry : json.members) {
            if (entry.key == "bindings") {
                if (read_bindings(entry, reserved)) remember_bindings();
                else invalid(entry.key);
            } else if (entry.key == "touch_layout" && touch_) {
                if (read_layout(entry)) saved_[entry.key] = {encode_layout(), false};
                else invalid(entry.key);
            } else if (const auto* field = item(items_, entry.key); field && entry.key == field->key) {
                if (field->number.json_kind() == entry.kind && field->set(active_, entry.scalar())) remember(*field);
                else {
                    field->copy(active_, defaults_);
                    saved_.erase(entry.key);
                    invalid(entry.key);
                }
            }
        }
    }
    bool commit(std::string_view id) {
        if (id == "bindings") remember_bindings();
        else if (id == "touch_layout" && touch_) {
            if (touch_->automatic()) saved_.erase("touch_layout");
            else saved_["touch_layout"] = {encode_layout(), false};
        }
        else if (const auto* field = item(items_, id)) remember(*field);
        else return false;
        if (file_.empty()) return false;
        pending_ = true;
        return save_pending();
    }
    bool save_pending() {
        if (!pending_) return true;
        if (unreadable_) {
            if (!backup_unreadable()) return false;
            unreadable_ = false;
        }
        SettingsJsonWriter writer;
        for (const auto& [key, output] : saved_) writer.add(key, output.text, output.quoted);
        if (!write_settings_text(file_, std::move(writer).finish(), problem_)) return false;
        pending_ = false;
        problem_ = std::exchange(backup_notice_, {});
        return true;
    }

private:
    static void require_id(std::set<std::string_view>& ids, std::string_view id, bool allow_menu = false) {
        constexpr std::string_view reserved[]{"resume", "settings", "close", "quit", "touch_layout", "bindings", "reset_keys", "reset_gamepad"};
        if (id.empty() || (id == menu_control && !allow_menu) || std::ranges::find(reserved, id) != std::end(reserved) ||
            !ids.insert(id).second) throw std::invalid_argument("Invalid or duplicate menu id: " + std::string(id));
    }
    void validate() const {
        std::set<std::string_view> ids;
        for (const auto& item : items_) {
            const auto& field = item.field;
            const std::string_view id = field.key ? field.key : "";
            require_id(ids, id);
            const bool numeric = field.get && field.put;
            const bool hidden_text = item.standard == Standard::hidden && field.encode && field.decode &&
                field.copy_text && field.same_text;
            if ((!numeric && !hidden_text) || (item.standard != Standard::hidden && !field.label) ||
                (item.standard < Standard::custom && id != standard_rows[unsigned(item.standard)].id))
                throw std::invalid_argument("Invalid setting declaration: " + std::string(id));
        }
        for (const auto& row : default_bindings_) {
            require_id(ids, row.id, true);
            if (row.id == menu_control && row.button == SDL_GAMEPAD_BUTTON_INVALID &&
                row.alternate_button == SDL_GAMEPAD_BUTTON_INVALID)
                throw std::invalid_argument("Menu action needs a gamepad binding: " + std::string(row.id));
        }
        ids.clear(); // A control may share its game's action ID.
        for (const auto& control : controls_) {
            require_id(ids, control.id, true);
            if (ids.size() + !ids.contains(menu_control) > 16 || !std::isfinite(control.diameter) ||
                control.diameter < .02f || control.diameter > .5f)
                throw std::invalid_argument("Touch control does not fit: " + std::string(control.id));
        }
    }
    struct Encoded { std::string text; bool quoted{}; };
    static const JsonMember* member(const SettingsJson& json, std::string_view key) {
        const auto match = std::find_if(json.members.rbegin(), json.members.rend(),
            [key](const auto& entry) { return entry.key == key; });
        return match == json.members.rend() ? nullptr : &*match;
    }
    static bool number(const SettingsJson& json, const char* key, int& number, int min, int max) {
        const auto* item = member(json, key);
        if (!item) return true;
        if (item->kind != JsonKind::number) return false;
        const auto value = SettingNumber{SettingNumber::integer, min, max}.parse(item->scalar());
        if (!value) return false;
        number = *value;
        return true;
    }
    static void put(SettingsJsonWriter& out, std::string_view key, int n) { out.add(key, std::to_string(n), false); }
    static void put_flag(SettingsJsonWriter& out, std::string_view key, bool value) {
        out.add(key, value ? "true" : "false", false);
    }
    static bool flag(const SettingsJson& json, const char* key, bool& value) {
        const auto* item = member(json, key);
        if (!item) return true;
        if (item->kind != JsonKind::boolean) return false;
        value = item->scalar() == "true";
        return true;
    }
    void invalid(std::string_view id) { warnings_.push_back("Invalid value for " + std::string(id) + "; using the default"); }
    void remember(const Field& field) { saved_[field.key] = {field.text(active_), field.number.quoted()}; }
    bool backup_unreadable() {
        std::error_code error;
        // Keep the original in place until the new settings are ready to replace it.
        for (unsigned suffix = 0;; ++suffix) {
            auto backup = file_;
            backup += ".unreadable";
            if (suffix) {
                backup += ".";
                backup += std::to_string(suffix);
            }
            if (std::filesystem::exists(std::filesystem::symlink_status(backup, error)))
                continue;
            if (error && error != std::errc::no_such_file_or_directory)
                break;
            if (std::filesystem::copy_file(file_, backup, error)) {
                backup_notice_ = "Unreadable settings backed up as " + backup.filename().string();
                warnings_.push_back(backup_notice_);
                return true;
            }
            if (error != std::errc::file_exists)
                break;
        }
        problem_ = "Could not back up unreadable settings: " + error.message();
        return false;
    }
    void remember_bindings() {
        auto out = SettingsJsonWriter::nested(1);
        bool has_edits = false;
        for (std::size_t i = 0; i < Bindings::count; ++i) {
            const auto a = bindings_.binding(i);
            const auto d = default_bindings_[i];
            auto row = SettingsJsonWriter::nested(2);
            bool edited = false;
            const auto store = [&](const char* name, int current, int baseline) {
                if (current != baseline) { put(row, name, current); edited = true; }
            };
            store("key", a.key, d.key); store("key2", a.alternate, d.alternate);
            store("pad", a.button, d.button); store("pad2", a.alternate_button, d.alternate_button);
            if (edited && !a.id.empty()) { out.add(a.id, std::move(row).finish(), false); has_edits = true; }
        }
        if (has_edits) saved_["bindings"] = {std::move(out).finish(), false};
        else saved_.erase("bindings");
    }
    bool read_bindings(const JsonMember& entry, const auto& reserved) {
        const auto json = parse_settings_json(entry.raw_value);
        if (!json.warning.empty()) return false;
        const bool has_menu_action = std::ranges::find(default_bindings_, menu_control, &ActionBinding::id)
            != default_bindings_.end();
        const bool has_fullscreen = !fixed_display() &&
            std::ranges::find(items_, Standard::fullscreen, &MenuField<Values>::standard) != items_.end();
        const auto reserved_key = [&](int key, SDL_Scancode baseline) {
            if (key == baseline || key == SDL_SCANCODE_UNKNOWN) return false;
            const auto code = SDL_Scancode(key);
            return detail::pause_shortcut(code) || (has_fullscreen && detail::fullscreen_shortcut(code)) ||
                   reserved(code);
        };
        const auto reserved_button = [&](int pad, SDL_GamepadButton baseline) {
            if (pad == baseline || pad == SDL_GAMEPAD_BUTTON_INVALID) return false;
            const auto button = SDL_GamepadButton(pad);
            return detail::default_menu_button(button, has_menu_action) || reserved(button);
        };
        auto rows = default_bindings_;
        for (auto& a : rows) {
            const auto* item = member(json, a.id);
            if (!item) continue;
            const auto child = parse_settings_json(item->raw_value);
            int key = a.key, key2 = a.alternate, pad = a.button, pad2 = a.alternate_button;
            if (!child.warning.empty() || !number(child, "key", key, 0, SDL_SCANCODE_COUNT - 1) ||
                (binding_slots<Bindings>(false) == 2 && !number(child, "key2", key2, 0, SDL_SCANCODE_COUNT - 1)) ||
                !number(child, "pad", pad, -1, pad_button_count - 1) ||
                (binding_slots<Bindings>(true) == 2 && !number(child, "pad2", pad2, -1, pad_button_count - 1))) {
                invalid(a.id);
                continue;
            }
            if (reserved_key(key, a.key) || reserved_key(key2, a.alternate) ||
                reserved_button(pad, a.button) || reserved_button(pad2, a.alternate_button)) {
                invalid(a.id);
                continue;
            }
            a.key = SDL_Scancode(key); a.alternate = SDL_Scancode(key2);
            a.button = SDL_GamepadButton(pad); a.alternate_button = SDL_GamepadButton(pad2);
        }
        return bindings_.load_bindings(rows);
    }
    std::string_view control_id(std::size_t i) const { return i < controls_.size() ? controls_[i].id : menu_control; }
    std::string encode_layout() const {
        auto out = SettingsJsonWriter::nested(1);
        auto controls = SettingsJsonWriter::nested(2);
        put(out, "opacity", touch_->opacity());
        put_flag(out, "fixed", touch_->fixed_stick());
        put_flag(out, "mirrored", touch_->mirrored());
        for (std::size_t i = 0; i < touch_->size(); ++i) {
            const auto a = touch_->anchors()[i];
            auto row = SettingsJsonWriter::nested(3);
            put(row, "x", a.x); put(row, "y", a.y);
            put_flag(row, "right", a.right); put_flag(row, "bottom", a.bottom);
            put(row, "size", a.size); put_flag(row, "hidden", touch_->hidden(i));
            controls.add(control_id(i), std::move(row).finish(), false);
        }
        out.add("controls", std::move(controls).finish(), false);
        return std::move(out).finish();
    }
    bool read_layout(const JsonMember& entry) {
        const auto json = parse_settings_json(entry.raw_value);
        if (!json.warning.empty()) return false;
        int opacity = opacity_;
        bool fixed = false, mirrored = false;
        if (!number(json, "opacity", opacity, 20, 100)) { invalid("opacity"); opacity = opacity_; }
        if (!flag(json, "fixed", fixed)) invalid("fixed");
        if (!flag(json, "mirrored", mirrored)) invalid("mirrored");
        const auto* group = member(json, "controls");
        if (!group && !member(json, "opacity") && !member(json, "fixed") && !member(json, "mirrored")) return false;
        const auto entries = group ? parse_settings_json(group->raw_value) : SettingsJson{};
        if (!entries.warning.empty()) return false;
        std::vector<TouchLayout::Anchor> anchors(touch_->anchors().begin(), touch_->anchors().end());
        for (std::size_t i = 0; i < anchors.size(); ++i) {
            const auto* item = member(entries, control_id(i));
            if (!item) continue;
            const auto row = parse_settings_json(item->raw_value);
            auto& a = anchors[i];
            int x = a.x, y = a.y, size = a.size;
            bool right = a.right, bottom = a.bottom, hidden = a.hidden;
            using A = TouchLayout::Anchor;
            if (!row.warning.empty() || !number(row, "x", x, 0, A::kMost) || !number(row, "y", y, 0, A::kMost) ||
                !number(row, "size", size, A::kMinSize, A::kMaxSize) || !flag(row, "right", right) ||
                !flag(row, "bottom", bottom) || !flag(row, "hidden", hidden)) {
                invalid(control_id(i));
                continue;
            }
            a = {right, bottom, std::uint16_t(x), std::uint16_t(y), std::uint8_t(size), hidden && !touch_->kept(i)};
        }
        return touch_->restore_anchors(anchors, opacity, fixed, mirrored);
    }

    std::filesystem::path file_;
    Values defaults_, active_;
    std::span<const MenuField<Values>> items_;
    Bindings bindings_;
    std::span<const TouchControl> controls_;
    int opacity_;
    std::optional<TouchLayout> touch_;
    std::array<ActionBinding, Bindings::count> default_bindings_;
    std::map<std::string, Encoded> saved_;
    std::vector<std::string> warnings_;
    std::string problem_, backup_notice_;
    bool unreadable_{}, pending_{};
};
} // namespace def::sdl

