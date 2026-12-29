#include <definitive/settings_file.hpp>

#include <filesystem>
#include <chrono>
#include <fstream>
#include <stdexcept>
#include <string>

int main() {
    using namespace def;
    const auto root = std::filesystem::temp_directory_path() /
                      ("definitive-settings-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directory(root)) throw std::runtime_error("cannot create test directory");
    const auto path = root / "settings.json";

    if (read_text_file(path, 8).status != TextReadStatus::Missing)
        throw std::runtime_error("missing file");
    auto written = write_text_file_atomic(path, "{\"x\":1}");
    if (written.status != TextWriteStatus::Written)
        throw std::runtime_error("atomic write");
    auto loaded = read_text_file(path, 8);
    if (loaded.status != TextReadStatus::Loaded || loaded.text != "{\"x\":1}")
        throw std::runtime_error("bounded read");
    if (read_text_file(path, 7).status != TextReadStatus::Loaded)
        throw std::runtime_error("exact size limit");
    if (read_text_file(path, 6).status != TextReadStatus::TooLarge)
        throw std::runtime_error("size limit");

    written = write_text_file_atomic(path, "replaced");
    loaded = read_text_file(path, 8);
    if (written.status != TextWriteStatus::Written || loaded.text != "replaced")
        throw std::runtime_error("replace existing file");

    const auto blocked = root / "missing-parent" / "settings.json";
    if (write_text_file_atomic(blocked, "new").status != TextWriteStatus::CreateFailed)
        throw std::runtime_error("write failure");
    auto unchanged = read_text_file(path, 8);
    if (unchanged.status != TextReadStatus::Loaded || unchanged.text != "replaced")
        throw std::runtime_error("failed write changed destination");

    std::filesystem::remove_all(root, ec);
}
