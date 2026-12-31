#include <definitive/settings_file.hpp>
#include "settings_file_detail.hpp"

#include <algorithm>
#include <fstream>
#include <utility>

namespace def {

TextReadResult read_text_file(const std::filesystem::path& path, std::size_t max_bytes) {
    std::error_code ec;
    const auto status = std::filesystem::status(path, ec);
    if (status.type() == std::filesystem::file_type::not_found)
        return {TextReadStatus::Missing, {}, {}};
    if (ec || !std::filesystem::is_regular_file(status))
        return {TextReadStatus::Failed, {}, ec ? ec : std::make_error_code(std::errc::invalid_argument)};

    std::ifstream file(path, std::ios::binary);
    if (!file)
        return {TextReadStatus::Failed, {}, std::make_error_code(std::errc::io_error)};

    std::string text;
    text.reserve(std::min<std::size_t>(max_bytes, 4096));
    char buffer[4096];
    while (file) {
        const std::size_t room = max_bytes - text.size();
        const auto request = room < sizeof buffer ? room + 1 : sizeof buffer;
        file.read(buffer, static_cast<std::streamsize>(request));
        const auto count = static_cast<std::size_t>(file.gcount());
        const std::size_t accepted = std::min(room, count);
        text.append(buffer, accepted);
        if (accepted != count)
            return {TextReadStatus::TooLarge, {}, {}};
    }
    if (file.bad())
        return {TextReadStatus::Failed, {}, std::make_error_code(std::errc::io_error)};
    return {TextReadStatus::Loaded, std::move(text), {}};
}

TextWriteResult detail::write_text_file(const std::filesystem::path& path, bool remove_before_rename,
                                        const std::function<void(std::ostream&)>& write) {
    auto temporary = path;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file)
            return {TextWriteStatus::CreateFailed, std::make_error_code(std::errc::io_error)};
        write(file);
        file.close();
        if (!file) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return {TextWriteStatus::WriteFailed, std::make_error_code(std::errc::io_error)};
        }
    }

    std::error_code error;
    if (remove_before_rename && std::filesystem::is_regular_file(path, error))
        std::filesystem::remove(path, error);
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return {TextWriteStatus::ReplaceFailed, error};
    }
    return {TextWriteStatus::Written, {}};
}

TextWriteResult write_text_file_atomic(const std::filesystem::path& path, std::string_view text) {
#if defined(__vita__) || defined(__SWITCH__)
    constexpr bool remove_before_rename = true;
#else
    constexpr bool remove_before_rename = false;
#endif
    return detail::write_text_file(path, remove_before_rename, [text](std::ostream& file) mutable {
        while (!text.empty() && file) {
            const auto count = std::min<std::size_t>(text.size(), 64 * 1024);
            file.write(text.data(), static_cast<std::streamsize>(count));
            text.remove_prefix(count);
        }
    });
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
