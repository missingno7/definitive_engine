#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <iosfwd>
#include <memory>
#include <string_view>

#include "settings_file.hpp"

namespace def {
enum class FilePublish { replace, create_new };

// An unfinished recording is private to this writer. Finish the format
// before publishing, or destroy the writer to discard it.
class StagedFile {
public:
    explicit StagedFile(const std::filesystem::path& destination);
    ~StagedFile();
    StagedFile(const StagedFile&) = delete;
    StagedFile& operator=(const StagedFile&) = delete;

    std::ostream& stream();
    TextWriteResult publish(FilePublish mode);

private:
    struct State;
    std::unique_ptr<State> state_;
};

// Call at startup for each directory holding writes. On Vita and Switch,
// call before starting any writers. Backup recovery also runs on reads.
std::error_code cleanup_player_writes(const std::filesystem::path& directory);

inline bool player_name_equal(std::string_view left, std::string_view right) {
    const auto fold = [](char ch) { return ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch; };
    return std::ranges::equal(left, right, {}, fold, fold);
}

inline std::filesystem::path player_child(const std::filesystem::path& folder, std::string_view name) {
    namespace fs = std::filesystem;
    std::error_code error;
    if (folder.empty()) return {};
    const auto exact = folder / std::u8string_view(reinterpret_cast<const char8_t*>(name.data()), name.size());
    if (fs::exists(exact, error)) return exact;
    for (fs::directory_iterator item(folder, fs::directory_options::skip_permission_denied, error);
         !error && item != fs::directory_iterator(); item.increment(error)) {
        const auto candidate = item->path().filename().u8string();
        if (player_name_equal({reinterpret_cast<const char*>(candidate.data()), candidate.size()}, name))
            return item->path();
    }
    return {};
}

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
