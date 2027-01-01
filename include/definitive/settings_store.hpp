#pragma once
#include "settings_file.hpp"
#include "setting_fields.hpp"
#include <span>

namespace def {
// Legacy document hooks. Remove with SettingsStore after the remaining games migrate to Configuration.
template<class Document, class Id, class Field, std::size_t N, class Legacy, class Finish>
bool parse_settings_document(std::string_view text, const decltype(Document::values)& defaults,
                             Document& out, std::vector<std::string>& warnings, int current_version,
                             const Field (&fields)[N], Legacy legacy, Finish finish) {
    out = Document{};
    out.values = defaults;
    auto parsed = parse_settings_json(text);
    if (!parsed.warning.empty()) {
        warnings.push_back(std::move(parsed.warning));
        out.keep_file = true;
        return false;
    }
    double version = 1;
    for (const auto& member : parsed.members) {
        Id id{};
        if (member.key == "version") {
            double value{};
            if (member.kind != JsonKind::number || !parse_setting_number(member.scalar(), value) ||
                value != std::floor(value) || value < 1) {
                warnings.push_back("settings: invalid version; ignored");
            } else if (value > current_version) {
                warnings.push_back("settings: the file was written by a newer version; changes apply to this run only");
                out.keep_file = true;
            }
            if (member.kind == JsonKind::number && value >= 1) version = value;
        } else if (legacy(out, member)) {
            continue;
        } else if (find_setting_field(fields, member.key, id) && member.key == setting_key(id)) {
            const auto index = static_cast<std::size_t>(id);
            if (member.kind != fields[index].number.json_kind() || !set_setting(out.values, id, member.scalar())) {
                copy_setting(out.values, defaults, id);
                warnings.push_back("settings: invalid value for " + member.key + "; using the default");
            } else if constexpr (requires { out.stored; }) {
                out.stored[index] = true;
            }
        } else {
            preserve_json_member(out.unknown, member);
        }
    }
    finish(out, defaults, version);
    return true;
}

template<class Id, class Document, class Field, std::size_t N>
std::string serialize_settings_document(const Document& doc, int version, const Field (&fields)[N]) {
    SettingsJsonWriter writer(version);
    for (std::size_t i = 0; i < N; ++i) {
        if constexpr (requires { doc.stored; })
            if (!doc.stored[i]) continue;
        writer.add(fields[i].key, setting_text(doc.values, static_cast<Id>(i)), fields[i].number.quoted());
    }
    for (const auto& member : doc.unknown) writer.add_raw(member.raw_key, member.raw_value);
    return std::move(writer).finish();
}

template<class Document>
SettingsLoad load_settings_document(const std::filesystem::path& path, const decltype(Document::values)& defaults,
                                   Document& document, std::vector<std::string>& warnings) {
    document = Document{};
    document.values = defaults;
    const auto status = SettingsFile(path, kSettingsMaxBytes).load(
        [&](std::string_view text) { return parse_settings(text, defaults, document, warnings); }, warnings);
    if (status == SettingsLoad::invalid || status == SettingsLoad::io_error) document.keep_file = true;
    return status;
}

// A settings document supplies values, its preservation flag, and optionally
// a field mask for formats that store only the player's explicit choices.
// The game's existing codec is found in the document and field types' namespace.
template <class Document, class Id> class SettingsStore {
    using Values = decltype(Document::values);
    std::filesystem::path path_;
    Values defaults_;
    Document saved_{};
    Values active_;
    std::vector<std::string> warnings_;
    std::string save_problem_;

public:
    SettingsStore(std::filesystem::path path, const Values& defaults = Values{})
        : path_(std::move(path)), defaults_(defaults), active_(defaults) {
        saved_.values = defaults;
    }

    void load() {
        if (path_.empty()) {
            save_problem_ = "no user data folder: changes apply to this run only";
            warnings_.push_back("settings: " + save_problem_);
            return;
        }
        const auto result = load_settings(path_, defaults_, saved_, warnings_);
        if (saved_.keep_file) {
            const bool unreadable = result == SettingsLoad::invalid || result == SettingsLoad::io_error;
            save_problem_ = unreadable ? "settings file unreadable: not saved" : "settings file is newer: not saved";
        }
        active_ = saved_.values;
    }

    bool override_setting(std::string_view key, std::string_view value, std::string& error) {
        Id id{};
        if (!find_setting(key, id)) {
            error = "unknown setting " + std::string(key);
            return false;
        }
        if (!set_setting(active_, id, value)) {
            error = "invalid value for " + std::string(key) + ": " + std::string(value);
            return false;
        }
        return true;
    }

    bool commit(Id id) { return commit(std::span(&id, 1)); }
    bool commit(std::span<const Id> ids) {
        for (const Id id : ids) {
            copy_setting(saved_.values, active_, id);
            if constexpr (requires { saved_.stored; })
                saved_.stored[static_cast<std::size_t>(id)] = true;
        }
        if (path_.empty() || saved_.keep_file) return false;
        if (!save_settings(path_, saved_, save_problem_)) {
            warnings_.push_back("settings: " + save_problem_);
            return false;
        }
        save_problem_.clear();
        return true;
    }

    const Values& active() const { return active_; }
    Values& active() { return active_; }
    const Document& saved() const { return saved_; }
    const std::filesystem::path& path() const { return path_; }
    const Values& defaults() const { return defaults_; }
    const std::vector<std::string>& warnings() const { return warnings_; }
    const std::string& save_problem() const { return save_problem_; }
};
} // namespace def
