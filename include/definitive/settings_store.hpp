#pragma once
#include "settings_file.hpp"
#include <span>

namespace def {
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
