#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <memory>
#include <string>

namespace def::sdl {
inline std::filesystem::path directory(const char* utf8) {
    if (!utf8) {
        SDL_ClearError();
        return {};
    }
    std::filesystem::path path(std::u8string(reinterpret_cast<const char8_t*>(utf8)));
    return path.has_filename() ? path : path.parent_path();
}

inline std::filesystem::path preferences(const char* organization, const char* application) {
    std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath(organization, application), SDL_free);
    return directory(path.get());
}
} // namespace def::sdl
