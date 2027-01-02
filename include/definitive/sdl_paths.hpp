#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include "player_files.hpp"

namespace def::sdl {
inline std::filesystem::path directory(const char* utf8) {
    if (!utf8) {
        SDL_ClearError();
        return {};
    }
    const std::string_view bytes(utf8);
    std::filesystem::path path(std::u8string(bytes.begin(), bytes.end()));
    return path.has_filename() ? path : path.parent_path();
}

inline std::filesystem::path preferences(const char* organization, const char* application) {
    std::filesystem::path folder;
#if !defined(__ANDROID__) && !defined(__vita__) && !defined(__SWITCH__)
    if (const char* override_path = SDL_getenv("DEFINITIVE_PREFS_DIR"); override_path && *override_path) {
        folder = directory(override_path);
        std::filesystem::create_directories(folder);
    } else
#endif
    {
        std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath(organization, application), SDL_free);
        folder = directory(path.get());
    }
    if (!folder.empty()) {
        if (const auto error = cleanup_player_writes(folder))
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not clean unfinished player writes: %s",
                        error.message().c_str());
    }
    return folder;
}

// Read-only application folder, when there is an accessible folder beside the executable.
inline std::filesystem::path base_path() {
#if defined(__ANDROID__) || defined(__vita__) || defined(__SWITCH__)
    return {};
#else
    return directory(SDL_GetBasePath());
#endif
}

// Android app-specific external storage for imported files. Empty elsewhere.
inline std::filesystem::path external_storage_path() {
#if defined(__ANDROID__)
    return directory(SDL_GetAndroidExternalStoragePath());
#else
    return {};
#endif
}

} // namespace def::sdl
