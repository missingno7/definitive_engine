#pragma once

#include "bytes.hpp"
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace def {

enum class TextReadStatus { Loaded, Missing, TooLarge, Failed };

struct TextReadResult {
    TextReadStatus status = TextReadStatus::Failed;
    std::string text;
    std::error_code error;
};

// Read at most max_bytes from a user-owned text file. The caller owns its format and defaults.
TextReadResult read_text_file(const std::filesystem::path& path, std::size_t max_bytes);

struct BinaryReadResult {
    TextReadStatus status = TextReadStatus::Failed;
    std::vector<std::uint8_t> bytes;
    std::error_code error;
};

BinaryReadResult read_binary_file(const std::filesystem::path& path, std::size_t max_bytes);

enum class TextWriteStatus { Written, CreateFailed, WriteFailed, ReplaceFailed };

struct TextWriteResult {
    TextWriteStatus status = TextWriteStatus::CreateFailed;
    std::error_code error;
};

// Stage beside the destination and replace it after the write completes.
// Vita and Switch remove an existing destination before renaming the closed temporary file.
// On those platforms a failed rename or an interruption after removal can lose the old file.
// A failed write preserves the destination. No power-loss durability.
TextWriteResult write_text_file_atomic(const std::filesystem::path& path, std::string_view text);
TextWriteResult write_binary_file_atomic(const std::filesystem::path& path, ByteView bytes);

enum class SettingsSave { saved, invalid, io_error };

class SettingsFile {
public:
    SettingsFile(std::filesystem::path path, std::size_t max_bytes)
        : path_(std::move(path)), max_bytes_(max_bytes) {}

    TextReadResult read(std::vector<std::string>& warnings) const;
    // Size is checked before replacement.
    SettingsSave write(std::string_view text, std::string& error) const;

private:
    std::filesystem::path path_;
    std::size_t max_bytes_;
};

} // namespace def
