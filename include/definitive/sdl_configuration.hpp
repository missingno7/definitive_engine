#pragma once
#include "sdl_actions.hpp"
#include "touch_layout.hpp"
#include "setting_fields.hpp"
#include "scaler.hpp"
#include <map>

namespace def::sdl {
enum class Standard {
    fullscreen, filter, scale, pixel_shape, vsync, frame_cap, interpolation, pack_artwork, widescreen,
    volume, music, effects, mute, directional_sound, pack_sounds, touch_controls, touch_layout, custom, hidden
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
    {SettingsPage::picture, "pack_artwork", "Pack artwork", "Use replacement artwork"},
    {SettingsPage::picture, "widescreen", "Widescreen", "Show the wide view"},
    {SettingsPage::sound, "volume", "Volume", "Overall listening level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "music", "Music", "Music level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "effects", "Effects", "Sound effects level", {SettingNumber::integer, 0, 100, 10}},
    {SettingsPage::sound, "mute", "Mute", "Silence audio"},
    {SettingsPage::sound, "directional_sound", "Directional sound", "Place sounds around the listener"},
    {SettingsPage::sound, "pack_sounds", "Pack sounds", "Use replacement audio"},
    {SettingsPage::touch, "touch_controls", "Touch controls", "Auto shows controls after finger input", SettingNumber::choices_of(touch_modes)},
    {SettingsPage::touch, "touch_layout", "Touch layout", "Move or resize controls", {}},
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
        if (!controls.empty()) touch_ = touch_layout({0, 0, 800, 600}, {0, 0, 800, 600}, controls, opacity);
    }
    Configuration(const Configuration&) = delete;
    Configuration& operator=(const Configuration&) = delete;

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
            problem_ = "Settings unreadable. The next save will set the file aside.";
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
                // The same preference used a boolean before Auto was added.
                const bool touch_flag = entry.key == "touch_controls" && entry.kind == JsonKind::boolean;
                const auto value = touch_flag ? (entry.scalar() == "true" ? "on" : "off") : entry.scalar();
                if ((touch_flag || field->number.json_kind() == entry.kind) && field->set(active_, value)) remember(*field);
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
        std::string notice;
        if (unreadable_) {
            if (!move_aside(notice)) return false;
            unreadable_ = false;
        }
        SettingsJsonWriter writer(0);
        for (const auto& [key, output] : saved_) writer.add(key, output.text, output.quoted);
        if (!write_settings_text(file_, std::move(writer).finish(), problem_)) return false;
        problem_ = std::move(notice);
        return true;
    }

private:
    struct Encoded { std::string text; bool quoted{}; };
    static const JsonMember* member(const SettingsJson& json, std::string_view key) {
        const auto match = std::find_if(json.members.rbegin(), json.members.rend(),
            [key](const auto& entry) { return entry.key == key; });
        return match == json.members.rend() ? nullptr : &*match;
    }
    static bool number(const SettingsJson& json, const char* key, int& number, int min, int max) {
        const auto* item = member(json, key);
        if (!item) return true;
        double value{};
        if (item->kind != JsonKind::number || !parse_setting_number(item->scalar(), value) ||
            value < min || value > max || value != std::floor(value)) return false;
        number = int(value);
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
    bool move_aside(std::string& notice) {
        std::error_code error;
        if (!std::filesystem::is_regular_file(file_, error)) {
            problem_ = "Could not set the unreadable settings file aside";
            return false;
        }
        auto backup = file_;
        backup += ".unreadable";
        for (unsigned suffix = 1; std::filesystem::exists(backup, error) && !error; ++suffix) {
            backup = file_;
            backup += ".unreadable." + std::to_string(suffix);
        }
        if (!error) std::filesystem::rename(file_, backup, error);
        if (error) {
            problem_ = "Could not set the unreadable settings file aside: " + error.message();
            return false;
        }
        notice = "Unreadable settings set aside as " + backup.filename().string();
        warnings_.push_back(notice);
        return true;
    }
    void remember_bindings() {
        SettingsJsonWriter out(0, 1);
        bool has_edits = false;
        for (std::size_t i = 0; i < Bindings::count; ++i) {
            const auto a = bindings_.binding(i);
            const auto d = default_bindings_[i];
            SettingsJsonWriter row(0, 2);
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
        auto rows = default_bindings_;
        for (auto& a : rows) {
            const auto* item = member(json, a.id);
            if (!item) continue;
            const auto child = parse_settings_json(item->raw_value);
            int key = a.key, key2 = a.alternate, pad = a.button, pad2 = a.alternate_button;
            if (!child.warning.empty() || !number(child, "key", key, 0, SDL_SCANCODE_COUNT - 1) ||
                (binding_slots<Bindings>(false) == 2 && !number(child, "key2", key2, 0, SDL_SCANCODE_COUNT - 1)) ||
                !number(child, "pad", pad, -1, 255) ||
                (binding_slots<Bindings>(true) == 2 && !number(child, "pad2", pad2, -1, 255))) {
                invalid(a.id);
                continue;
            }
            if ((key != a.key && key && reserved(SDL_Scancode(key))) ||
                (key2 != a.alternate && key2 && reserved(SDL_Scancode(key2))) ||
                (pad != a.button && pad >= 0 && reserved(SDL_GamepadButton(pad))) ||
                (pad2 != a.alternate_button && pad2 >= 0 && reserved(SDL_GamepadButton(pad2)))) {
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
        SettingsJsonWriter out(0, 1), controls(0, 2);
        put(out, "opacity", touch_->opacity());
        put_flag(out, "fixed", touch_->fixed_stick());
        put_flag(out, "mirrored", touch_->mirrored());
        for (std::size_t i = 0; i < touch_->size(); ++i) {
            const auto a = touch_->anchors()[i];
            SettingsJsonWriter row(0, 3);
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
    std::string problem_;
    bool unreadable_{};
};
} // namespace def::sdl

