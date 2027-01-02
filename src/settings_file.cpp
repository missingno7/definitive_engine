#include <definitive/settings_file.hpp>
#include "settings_file_detail.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <utility>

namespace def {
namespace {

template<class Container, class Result>
Result read_file(const std::filesystem::path& path, std::size_t max_bytes) {
    std::error_code ec;
    const auto status = std::filesystem::status(path, ec);
    if (status.type() == std::filesystem::file_type::not_found)
        return {TextReadStatus::Missing, {}, {}};
    if (ec || !std::filesystem::is_regular_file(status))
        return {TextReadStatus::Failed, {}, ec ? ec : std::make_error_code(std::errc::invalid_argument)};

    std::ifstream file(path, std::ios::binary);
    if (!file)
        return {TextReadStatus::Failed, {}, std::make_error_code(std::errc::io_error)};

    Container contents;
    typename Container::value_type buffer[4096];
    contents.reserve(std::min(max_bytes, sizeof buffer));
    while (file) {
        const auto room = max_bytes - contents.size();
        const auto request = room < sizeof buffer ? room + 1 : sizeof buffer;
        file.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(request));
        const auto count = static_cast<std::size_t>(file.gcount());
        if (count > room)
            return {TextReadStatus::TooLarge, {}, {}};
        contents.insert(contents.end(), buffer, buffer + count);
    }
    if (file.bad())
        return {TextReadStatus::Failed, {}, std::make_error_code(std::errc::io_error)};
    return {TextReadStatus::Loaded, std::move(contents), {}};
}

// Directory creation claims the staging name even across processes.
struct Staging {
    std::filesystem::path directory, file;

    std::error_code create(const std::filesystem::path& parent) {
        static std::atomic_uint sequence{};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int attempt = 0; attempt < 32; ++attempt) {
            auto candidate = parent / (".def-write-" + std::to_string(stamp) + "-" +
                                       std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)));
            std::error_code error;
            if (std::filesystem::create_directory(candidate, error)) {
                directory = std::move(candidate);
                file = directory / "data";
                return {};
            }
            if (error && error != std::errc::file_exists)
                return error;
        }
        return std::make_error_code(std::errc::file_exists);
    }

    ~Staging() {
        std::error_code ignored;
        if (!file.empty()) std::filesystem::remove(file, ignored);
        if (!directory.empty()) std::filesystem::remove(directory, ignored);
    }
};

TextWriteResult write_bytes(const std::filesystem::path& path, std::span<const std::byte> bytes) {
#if defined(__vita__) || defined(__SWITCH__)
    constexpr bool remove_before_rename = true;
#else
    constexpr bool remove_before_rename = false;
#endif
    return detail::write_text_file(path, remove_before_rename, [bytes](std::ostream& file) mutable {
        while (!bytes.empty() && file) {
            const auto count = std::min<std::size_t>(bytes.size(), 64 * 1024);
            file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(count));
            bytes = bytes.subspan(count);
        }
    });
}
}

TextReadResult read_text_file(const std::filesystem::path& path, std::size_t max_bytes) {
    return read_file<std::string, TextReadResult>(path, max_bytes);
}

BinaryReadResult read_binary_file(const std::filesystem::path& path, std::size_t max_bytes) {
    return read_file<std::vector<std::uint8_t>, BinaryReadResult>(path, max_bytes);
}

TextWriteResult detail::write_text_file(const std::filesystem::path& path, bool remove_before_rename,
                                        const std::function<void(std::ostream&)>& write) {
    Staging staging;
    if (const auto error = staging.create(path.parent_path()))
        return {TextWriteStatus::CreateFailed, error};
    {
        std::ofstream file(staging.file, std::ios::binary);
        if (!file)
            return {TextWriteStatus::CreateFailed, std::make_error_code(std::errc::io_error)};
        write(file);
        file.close();
        if (!file)
            return {TextWriteStatus::WriteFailed, std::make_error_code(std::errc::io_error)};
    }

    std::error_code error;
    if (remove_before_rename && std::filesystem::is_regular_file(path, error))
        std::filesystem::remove(path, error);
    std::filesystem::rename(staging.file, path, error);
    if (error)
        return {TextWriteStatus::ReplaceFailed, error};
    return {TextWriteStatus::Written, {}};
}

TextWriteResult write_text_file_atomic(const std::filesystem::path& path, std::string_view text) {
    return write_bytes(path, std::as_bytes(std::span(text)));
}

TextWriteResult write_binary_file_atomic(const std::filesystem::path& path, ByteView bytes) {
    return write_bytes(path, std::as_bytes(bytes));
}

TextReadResult SettingsFile::read(std::vector<std::string>& warnings) const {
    auto file = read_text_file(path_, max_bytes_);
    if (file.status == TextReadStatus::TooLarge)
        warnings.emplace_back("settings: file too large; using defaults");
    if (file.status == TextReadStatus::Failed)
        warnings.emplace_back("settings: cannot read the file; using defaults");
    return file;
}

SettingsSave SettingsFile::write(std::string_view text, std::string& error) const {
    if (text.size() > max_bytes_) {
        error = "settings file too large";
        return SettingsSave::invalid;
    }
    const auto result = write_text_file_atomic(path_, text);
    switch (result.status) {
    case TextWriteStatus::Written: return SettingsSave::saved;
    case TextWriteStatus::CreateFailed: error = "cannot create the settings file"; break;
    case TextWriteStatus::WriteFailed: error = "cannot write the settings file"; break;
    case TextWriteStatus::ReplaceFailed:
        error = "cannot replace the settings file: " + result.error.message();
        break;
    }
    return SettingsSave::io_error;
}

} // namespace def
