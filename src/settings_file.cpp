#include <definitive/settings_file.hpp>

#include <algorithm>
#include <fstream>
#include <utility>

namespace def {

TextReadResult read_text_file(const std::filesystem::path& path, std::size_t max_bytes) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        return {ec ? TextReadStatus::Failed : TextReadStatus::Missing, {}, ec};
    }

    std::ifstream file(path, std::ios::binary);
    if (!file)
        return {TextReadStatus::Failed, {}, std::make_error_code(std::errc::io_error)};

    std::string text;
    text.reserve(std::min<std::size_t>(max_bytes, 4096));
    char buffer[4096];
    while (file) {
        file.read(buffer, static_cast<std::streamsize>(sizeof buffer));
        const auto count = static_cast<std::size_t>(file.gcount());
        const std::size_t room = max_bytes - text.size();
        const std::size_t accepted = std::min(room, count);
        text.append(buffer, accepted);
        if (accepted != count)
            return {TextReadStatus::TooLarge, {}, {}};
    }
    if (file.bad())
        return {TextReadStatus::Failed, {}, std::make_error_code(std::errc::io_error)};
    return {TextReadStatus::Loaded, std::move(text), {}};
}

TextWriteResult write_text_file_atomic(const std::filesystem::path& path, std::string_view text) {
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file)
            return {TextWriteStatus::CreateFailed, std::make_error_code(std::errc::io_error)};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        file.close();
        if (!file) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return {TextWriteStatus::WriteFailed, std::make_error_code(std::errc::io_error)};
        }
    }

    std::error_code error;
#if defined(__vita__) || defined(__SWITCH__)
    // These filesystems cannot rename over an existing entry.
    if (std::filesystem::is_regular_file(path, error))
        std::filesystem::remove(path, error);
    error.clear();
#endif
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return {TextWriteStatus::ReplaceFailed, error};
    }
    return {TextWriteStatus::Written, {}};
}

} // namespace def
