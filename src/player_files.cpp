#include <definitive/player_files.hpp>
#include "settings_file_detail.hpp"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <fstream>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif !defined(__vita__) && !defined(__SWITCH__)
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#endif
#endif

namespace def {
namespace {
namespace fs = std::filesystem;
constexpr std::string_view stage_prefix = ".def-stage-";
const auto io_error = std::make_error_code(std::errc::io_error);
const auto exists = std::make_error_code(std::errc::file_exists);
const auto busy = std::make_error_code(std::errc::device_or_resource_busy);

fs::path parent_of(const fs::path& path) {
    return path.has_parent_path() ? path.parent_path() : fs::path(".");
}

bool present(const fs::path& path, std::error_code& error) {
    const auto status = fs::symlink_status(path, error);
    if (status.type() == fs::file_type::not_found) error.clear();
    return fs::exists(status);
}

fs::path backup_for(fs::path path) {
    path += ".def-backup";
    return path;
}

#if defined(_WIN32)
std::error_code native_error() { return {static_cast<int>(GetLastError()), std::system_category()}; }

struct File {
    HANDLE handle = INVALID_HANDLE_VALUE;
    ~File() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }

    std::error_code claim(const fs::path& path, bool create) {
        handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                            create ? CREATE_NEW : OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return native_error();
        OVERLAPPED lock{};
        // The lock is outside the data written through the C++ stream.
        lock.OffsetHigh = 0x7fff'ffff;
        if (!LockFileEx(handle, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &lock))
            return GetLastError() == ERROR_LOCK_VIOLATION ? busy : native_error();
        File current;
        current.handle = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION own{}, named{};
        if (!GetFileInformationByHandle(handle, &own) ||
            !GetFileInformationByHandle(current.handle, &named) ||
            own.dwVolumeSerialNumber != named.dwVolumeSerialNumber ||
            own.nFileIndexHigh != named.nFileIndexHigh || own.nFileIndexLow != named.nFileIndexLow ||
            (own.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            return busy;
        return {};
    }

    std::error_code flush() const { return FlushFileBuffers(handle) ? std::error_code{} : native_error(); }
};

std::error_code publish(const fs::path& stage, const fs::path& path, bool replace) {
    const DWORD flags = MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0);
    return MoveFileExW(stage.c_str(), path.c_str(), flags) ? std::error_code{} : native_error();
}
#elif !defined(__vita__) && !defined(__SWITCH__)
std::error_code native_error() { return {errno, std::generic_category()}; }

struct File {
    int fd = -1;
    ~File() { if (fd >= 0) close(fd); }

    std::error_code claim(const fs::path& path, bool create) {
        fd = open(path.c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK |
                               (create ? O_CREAT | O_EXCL : 0), 0600);
        if (fd < 0) return native_error();
        if (flock(fd, LOCK_EX | LOCK_NB) != 0)
            return errno == EWOULDBLOCK ? busy : native_error();
        struct stat own{}, named{};
        // A cleaner may have won the lock just after exclusive creation.
        if (fstat(fd, &own) != 0 || lstat(path.c_str(), &named) != 0 ||
            !S_ISREG(own.st_mode) || own.st_dev != named.st_dev || own.st_ino != named.st_ino)
            return busy;
        return {};
    }

    std::error_code flush() const {
#if defined(__APPLE__)
        if (fcntl(fd, F_FULLFSYNC) == 0) return {};
        if (errno != EINVAL && errno != ENOTSUP) return native_error();
#endif
        int result;
        do { result = fsync(fd); } while (result < 0 && errno == EINTR);
        return result == 0 ? std::error_code{} : native_error();
    }
};

std::error_code publish(const fs::path& stage, const fs::path& path, bool replace) {
    if (replace)
        return rename(stage.c_str(), path.c_str()) == 0 ? std::error_code{} : native_error();
#if defined(__APPLE__)
    if (renamex_np(stage.c_str(), path.c_str(), RENAME_EXCL) == 0) return {};
    if (errno != ENOTSUP && errno != EINVAL) return native_error();
#elif defined(__linux__) && defined(SYS_renameat2)
    if (syscall(SYS_renameat2, AT_FDCWD, stage.c_str(), AT_FDCWD, path.c_str(), 1u /* RENAME_NOREPLACE */) == 0)
        return {};
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP) return native_error();
#endif
    // Both names refer to the same complete file until the stage is removed.
    return link(stage.c_str(), path.c_str()) == 0 ? std::error_code{} : native_error();
}
#endif

std::error_code sync_directory(const fs::path& directory) {
#if defined(_WIN32) || defined(__vita__) || defined(__SWITCH__)
    (void)directory;
    return {};
#else
    File parent;
    parent.fd = open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (parent.fd < 0) return native_error();
    int result;
    do { result = fsync(parent.fd); } while (result < 0 && errno == EINTR);
    return result == 0 ? std::error_code{} : native_error();
#endif
}

bool stage_name(const fs::path& path) {
    const auto filename = path.filename();
    std::basic_string_view<fs::path::value_type> name = filename.native();
#if defined(_WIN32)
    while (!name.empty() && (name.back() == '.' || name.back() == ' '))
        name.remove_suffix(1);
#endif
    if (name.size() <= stage_prefix.size()) return false;
    for (std::size_t i = 0; i < stage_prefix.size(); ++i) {
        auto c = name[i];
#if defined(_WIN32)
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
#endif
        if (c != stage_prefix[i]) return false;
    }
    return std::ranges::all_of(name.substr(stage_prefix.size()), [](auto c) {
        return (c >= '0' && c <= '9') || c == '-';
    });
}
} // namespace

std::error_code detail::recover_console_file(const fs::path& path) {
    std::error_code error;
    const auto backup = backup_for(path);
    if (present(path, error)) {
        if (!fs::is_regular_file(fs::symlink_status(path, error))) return error ? error : exists;
        if (fs::is_regular_file(fs::symlink_status(backup, error))) fs::remove(backup, error);
        return {};
    }
    if (error) return error;
    if (!present(backup, error)) return error;
    if (!fs::is_regular_file(fs::symlink_status(backup, error)))
        return error ? error : exists;
    fs::rename(backup, path, error);
    return error;
}

std::error_code detail::publish_console_file(const fs::path& stage, const fs::path& path, bool replace) {
    if (const auto error = recover_console_file(path)) return error;
    std::error_code error;
    const bool occupied = present(path, error);
    if (error) return error;
    if (occupied && !replace) return exists;
    const auto backup = backup_for(path);
    if (occupied) {
        if (present(backup, error)) return exists;
        if (error) return error;
        if (!fs::is_regular_file(fs::symlink_status(path, error))) return error ? error : exists;
        fs::rename(path, backup, error);
        if (error) return error;
    }
    fs::rename(stage, path, error);
    if (occupied) {
        std::error_code ignored;
        if (error) fs::rename(backup, path, ignored);
        else fs::remove(backup, ignored);
    }
    return error;
}

struct StagedFile::State {
    fs::path path, directory, stage;
    std::ofstream output;
    std::error_code creation_error;
    bool finished{};
#if !defined(__vita__) && !defined(__SWITCH__)
    std::unique_ptr<File> lease;
#endif

    explicit State(const fs::path& destination) : path(destination) {
        if (!path.has_filename() || stage_name(path)) {
            creation_error = std::make_error_code(std::errc::invalid_argument);
            return;
        }
#if !defined(__vita__) && !defined(__SWITCH__)
        path = fs::absolute(path, creation_error);
        if (creation_error) return;
#endif
        directory = parent_of(path);
        static std::atomic_uint sequence{};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int attempt = 0; attempt < 32; ++attempt) {
            auto candidate = directory / (std::string(stage_prefix) + std::to_string(stamp) + "-" +
                                           std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)));
#if defined(__vita__) || defined(__SWITCH__)
            if (!fs::create_directory(candidate, creation_error) && !creation_error) creation_error = exists;
#else
            auto file = std::make_unique<File>();
            creation_error = file->claim(candidate, true);
#endif
            if (!creation_error) {
#if !defined(__vita__) && !defined(__SWITCH__)
                lease = std::move(file);
#endif
                stage = std::move(candidate);
                output.open(data(), std::ios::binary);
                if (!output) creation_error = io_error;
                return;
            }
            if (creation_error != exists && creation_error != busy) return;
        }
    }

    fs::path data() const {
#if defined(__vita__) || defined(__SWITCH__)
        return stage / "data";
#else
        return stage;
#endif
    }

    void discard() {
        if (stage.empty()) return;
        std::error_code ignored;
#if defined(__vita__) || defined(__SWITCH__)
        fs::remove(data(), ignored);
#endif
        fs::remove(stage, ignored);
        stage.clear();
#if !defined(__vita__) && !defined(__SWITCH__)
        lease.reset();
#endif
    }

    ~State() {
        if (output.is_open()) {
            output.exceptions(std::ios::goodbit);
            output.close();
        }
        discard();
    }
};

StagedFile::StagedFile(const fs::path& destination) : state_(std::make_unique<State>(destination)) {
    if (state_->creation_error) state_->output.setstate(std::ios::failbit);
}
StagedFile::~StagedFile() = default;
std::ostream& StagedFile::stream() { return state_->output; }

TextWriteResult StagedFile::publish(FilePublish mode) {
    auto& file = *state_;
    if (file.finished) return {TextWriteStatus::WriteFailed, std::make_error_code(std::errc::invalid_argument)};
    file.finished = true;
    if (file.creation_error) return {TextWriteStatus::CreateFailed, file.creation_error};
    file.output.close();
    if (!file.output) return {TextWriteStatus::WriteFailed, io_error};
    const bool replace = mode == FilePublish::replace;
#if defined(__vita__) || defined(__SWITCH__)
    const auto error = detail::publish_console_file(file.data(), file.path, replace);
#else
    if (const auto error = file.lease->flush()) return {TextWriteStatus::WriteFailed, error};
    const auto error = def::publish(file.stage, file.path, replace);
#endif
    if (error)
        return {!replace && error == std::errc::file_exists ? TextWriteStatus::Exists : TextWriteStatus::ReplaceFailed, error};
    file.discard();
    if (const auto sync = sync_directory(file.directory)) return {TextWriteStatus::SyncFailed, sync};
    return {TextWriteStatus::Written, {}};
}

std::error_code cleanup_player_writes(const fs::path& directory) {
    std::error_code error, first;
    for (fs::directory_iterator item(directory.empty() ? fs::path(".") : directory, error);
         !error && item != fs::directory_iterator(); item.increment(error)) {
        const auto& path = item->path();
        if (!stage_name(path)) continue;
        std::error_code entry_error;
        const auto type = item->symlink_status(entry_error).type();
#if defined(__vita__) || defined(__SWITCH__)
        if (type != fs::file_type::directory) continue;
        fs::remove(path / "data", entry_error);
        if (!entry_error) fs::remove(path, entry_error);
#else
        if (type != fs::file_type::regular) continue;
        File lease;
        entry_error = lease.claim(path, false);
        if (!entry_error) fs::remove(path, entry_error);
#endif
        if (entry_error && entry_error != busy && entry_error != std::errc::no_such_file_or_directory && !first)
            first = entry_error;
    }
    if (error == std::errc::no_such_file_or_directory) error.clear();
    return first ? first : error;
}
} // namespace def
