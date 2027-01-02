#include <definitive/player_files.hpp>
#include "settings_file_detail.hpp"

#include <algorithm>
#include <fstream>
#include <utility>

namespace def {
namespace {

template<class Container, class Result>
Result read_file(const std::filesystem::path& path, std::size_t max_bytes) {
    std::error_code ec;
#if defined(__vita__) || defined(__SWITCH__)
    if (const auto recovery = detail::recover_console_file(path))
        return {TextReadStatus::Failed, {}, recovery};
#endif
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

TextWriteResult write_bytes(const std::filesystem::path& path, std::span<const std::byte> bytes) {
    StagedFile stage(path);
    auto& file = stage.stream();
    while (!bytes.empty() && file) {
        const auto count = std::min<std::size_t>(bytes.size(), 64 * 1024);
        file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(count));
        bytes = bytes.subspan(count);
    }
    return stage.publish(FilePublish::replace);
}
}

TextReadResult read_text_file(const std::filesystem::path& path, std::size_t max_bytes) {
    return read_file<std::string, TextReadResult>(path, max_bytes);
}

BinaryReadResult read_binary_file(const std::filesystem::path& path, std::size_t max_bytes) {
    return read_file<std::vector<std::uint8_t>, BinaryReadResult>(path, max_bytes);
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
    case TextWriteStatus::SyncFailed:
        error = "settings published but its directory could not be flushed: " + result.error.message();
        break;
    case TextWriteStatus::Exists:
    case TextWriteStatus::ReplaceFailed:
        error = "cannot replace the settings file: " + result.error.message();
        break;
    }
    return SettingsSave::io_error;
}

} // namespace def
