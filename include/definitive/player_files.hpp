#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <initializer_list>

namespace def {
// A host can probe candidate files without attaching game-specific names to discovery.
template<class Accept>
bool find_player_file(const std::filesystem::path& directory, bool recursive,
                      std::initializer_list<std::uintmax_t> sizes, Accept accept) {
    namespace fs = std::filesystem;
    std::error_code error;
    fs::recursive_directory_iterator item(directory, fs::directory_options::skip_permission_denied, error);
    unsigned files = 0, folders = 0;
    for (; !error && item != fs::recursive_directory_iterator(); item.increment(error)) {
        if (!recursive) item.disable_recursion_pending();
        std::error_code entry_error;
        if (item->is_directory(entry_error)) {
            if (++folders > 3000) break;
        } else if (item->is_regular_file(entry_error)) {
            if (++files > 20000) break;
            const auto size = item->file_size(entry_error);
            if (!entry_error && std::find(sizes.begin(), sizes.end(), size) != sizes.end() &&
                accept(item->path())) return true;
        }
    }
    return false;
}
}
