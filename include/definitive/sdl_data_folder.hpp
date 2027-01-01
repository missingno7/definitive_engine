#pragma once

#include "sdl_paths.hpp"
#include "settings_file.hpp"
#include "player_files.hpp"
#include <atomic>
#include <exception>
#include <stdexcept>
#include <string_view>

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
                                          const std::filesystem::path& preferences, Admit admit,
                                          bool show_dialog = true) {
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
    if (!show_dialog || !SDL_InitSubSystem(SDL_INIT_VIDEO)) return {};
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
    static_cast<void>(show_dialog);
    return {};
#endif
}

// Admission may return a path to a file or directory and retain loaded data.
template<class Admit>
std::filesystem::path player_data(const char* title, std::string_view required,
                                  const std::filesystem::path& selection,
                                  const std::filesystem::path& preferences, bool show_dialog,
                                  Admit admit, const std::filesystem::path& previous = {}) {
    const auto message = "Choose a folder containing a valid copy of " + std::string(required) + ".";
    const auto probe = [&](const std::filesystem::path& path) {
        try {
            if (auto result = admit(path); !result.empty()) return result;
        } catch (const std::exception&) {
        }
        return std::filesystem::path{};
    };
    if (!selection.empty()) {
        if (auto result = probe(selection); !result.empty()) return result;
        if (show_dialog) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, message.c_str(), nullptr);
        return {};
    }
    if (const auto base = base_path(); !base.empty()) {
        if (auto result = probe(base); !result.empty()) return result;
        for (const auto* name : {"game_data", "gamedata", "data"})
            if (auto candidate = player_child(base, name); !candidate.empty())
                if (auto result = probe(candidate); !result.empty()) return result;
    }
    if (!previous.empty())
        if (auto result = probe(previous); !result.empty()) return result;
    return recover_data_folder(title, message, preferences, [&](const auto& folder) {
        if (auto result = probe(folder); !result.empty()) return result;
        throw std::runtime_error(message);
    }, show_dialog);
}
} // namespace def::sdl
