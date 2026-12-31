#pragma once

#include "sdl_paths.hpp"
#include "settings_file.hpp"
#include <atomic>
#include <exception>

namespace def::sdl {
namespace detail {
#if !defined(__ANDROID__) && !defined(__vita__) && !defined(__SWITCH__)
struct FolderDialog {
    std::string path;
    std::atomic<bool> ready{};

    static void SDLCALL chosen(void* context, const char* const* paths, int) {
        auto& result = *static_cast<FolderDialog*>(context);
        try {
            if (paths && *paths) result.path = *paths;
        } catch (const std::exception&) {
            // Treat a path we cannot retain as a cancelled selection.
        }
        result.ready.store(true, std::memory_order_release);
    }
};

struct FolderVideo {
    ~FolderVideo() { SDL_QuitSubSystem(SDL_INIT_VIDEO); }
};
#endif
} // namespace detail

// Invoke after the ordinary search has failed. The game admits a folder and
// returns its exact source path, or throws with the reason it is unusable.
// Remember the chosen directory so file-based clients can run admission again.
template<class Admit>
std::filesystem::path recover_data_folder(const char* title, std::string problem,
                                          const std::filesystem::path& preferences, Admit admit) {
#if !defined(__ANDROID__) && !defined(__vita__) && !defined(__SWITCH__)
    const auto remembered = preferences.empty() ? preferences : preferences / "game-folder.txt";
    if (!remembered.empty()) {
        const auto text = read_text_file(remembered, 32 * 1024);
        if (text.status == TextReadStatus::Loaded && !text.text.empty() && text.text.find('\0') == std::string::npos) {
            try {
                if (auto result = admit(directory(text.text.c_str())); !result.empty()) return result;
            } catch (const std::exception&) {
                // The old folder may have been moved. Keep the current startup report.
            }
        }
    }
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return {};
    const detail::FolderVideo video;
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver || SDL_strcmp(driver, "dummy") == 0 || SDL_strcmp(driver, "offscreen") == 0) return {};

    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"},
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose folder"},
    };
    for (;;) {
        int button = 0;
        const SDL_MessageBoxData message{SDL_MESSAGEBOX_INFORMATION, nullptr, title, problem.c_str(), 2, buttons, nullptr};
        if (!SDL_ShowMessageBox(&message, &button) || button != 1) return {};
        detail::FolderDialog dialog;
        SDL_ShowOpenFolderDialog(detail::FolderDialog::chosen, &dialog, nullptr, nullptr, false);
        SDL_Event event;
        while (!dialog.ready.load(std::memory_order_acquire)) SDL_WaitEventTimeout(&event, 50);
        if (dialog.path.empty()) return {};
        try {
            auto result = admit(directory(dialog.path.c_str()));
            if (result.empty()) return {};
            if (!remembered.empty() && write_text_file_atomic(remembered, dialog.path).status != TextWriteStatus::Written)
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not remember the chosen game folder.");
            return result;
        } catch (const std::exception& error) {
            problem = error.what();
        }
    }
#else
    static_cast<void>(title);
    static_cast<void>(problem);
    static_cast<void>(preferences);
    static_cast<void>(admit);
    return {};
#endif
}
} // namespace def::sdl
