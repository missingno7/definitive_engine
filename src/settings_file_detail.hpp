#pragma once

#include <definitive/settings_file.hpp>
#include <functional>
#include <iosfwd>

namespace def::detail {

TextWriteResult write_text_file(const std::filesystem::path& path, bool remove_before_rename,
                                const std::function<void(std::ostream&)>& write);

} // namespace def::detail
