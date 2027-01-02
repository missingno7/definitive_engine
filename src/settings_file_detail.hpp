#pragma once

#include <definitive/settings_file.hpp>
namespace def::detail {

std::error_code recover_console_file(const std::filesystem::path& path);
std::error_code publish_console_file(const std::filesystem::path& stage,
                                    const std::filesystem::path& path, bool replace);

} // namespace def::detail
