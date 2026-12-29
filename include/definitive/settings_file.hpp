#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace def {

enum class TextReadStatus { Loaded, Missing, TooLarge, Failed };

struct TextReadResult {
    TextReadStatus status = TextReadStatus::Failed;
    std::string text;
    std::error_code error;
};

// Read at most max_bytes from a user-owned text file. The caller owns its format and defaults.
TextReadResult read_text_file(const std::filesystem::path& path, std::size_t max_bytes);

enum class TextWriteStatus { Written, CreateFailed, WriteFailed, ReplaceFailed };

struct TextWriteResult {
    TextWriteStatus status = TextWriteStatus::CreateFailed;
    std::error_code error;
};

// Write a sibling temporary file and replace the destination after the write completes.
// Vita and Switch require removal before replacement. No power-loss durability.
TextWriteResult write_text_file_atomic(const std::filesystem::path& path, std::string_view text);

} // namespace def
