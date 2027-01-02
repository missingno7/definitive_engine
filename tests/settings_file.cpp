#include <definitive/settings_file.hpp>
#include "../src/settings_file_detail.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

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

    const SettingsFile settings(path, 8);
    std::vector<std::string> warnings;
    std::string error;
    auto decode = [](std::string_view text) { return text == "replaced"; };
    if (SettingsFile(root / "absent", 8).load(decode, warnings) != SettingsLoad::missing ||
        settings.load(decode, warnings) != SettingsLoad::loaded ||
        settings.load([](auto) { return false; }, warnings) != SettingsLoad::invalid ||
        SettingsFile(path, 7).load(decode, warnings) != SettingsLoad::invalid ||
        SettingsFile(root, 8).load(decode, warnings) != SettingsLoad::io_error ||
        settings.save([] { return "too big for this file"; }, error) != SettingsSave::invalid ||
        settings.load(decode, warnings) != SettingsLoad::loaded)
        throw std::runtime_error("settings file status");

#ifdef _WIN32
    // A real replacement failure against an existing file.
    const HANDLE lock = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock == INVALID_HANDLE_VALUE)
        throw std::runtime_error("cannot lock settings fixture");
    written = write_text_file_atomic(path, "new");
    CloseHandle(lock);
    if (written.status != TextWriteStatus::ReplaceFailed ||
        settings.load(decode, warnings) != SettingsLoad::loaded)
        throw std::runtime_error("failed replacement lost old contents");
#endif
    if (std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}) != 1)
        throw std::runtime_error("staging files left behind");

    const auto console = root / "console.json";
    if (detail::write_text_file(console, true, [](std::ostream& out) { out << "first"; }).status !=
        TextWriteStatus::Written)
        throw std::runtime_error("first console save");
    if (detail::write_text_file(console, true, [](std::ostream& out) { out << "second"; }).status !=
            TextWriteStatus::Written ||
        read_text_file(console, 8).text != "second")
        throw std::runtime_error("second console save");
    written = detail::write_text_file(console, true, [](std::ostream& out) {
        out << "partial";
        out.setstate(std::ios::badbit);
    });
    loaded = read_text_file(console, 8);
    if (written.status != TextWriteStatus::WriteFailed ||
        loaded.status != TextReadStatus::Loaded || loaded.text != "second" ||
        std::filesystem::exists(root / "console.json.tmp"))
        throw std::runtime_error("failed console write lost old contents or left the temporary file");

    const auto binary = root / "scores.bin";
    const std::array<std::uint8_t, 4> expected{0, '\n', 0x80, 0xff};
    if (read_binary_file(binary, 4).status != TextReadStatus::Missing ||
        write_binary_file_atomic(binary, expected).status != TextWriteStatus::Written)
        throw std::runtime_error("binary create");
    const auto bytes = read_binary_file(binary, expected.size());
    if (bytes.status != TextReadStatus::Loaded || !std::ranges::equal(bytes.bytes, expected) ||
        read_binary_file(binary, expected.size() - 1).status != TextReadStatus::TooLarge)
        throw std::runtime_error("binary round trip or limit");
    if (write_binary_file_atomic(binary, {}).status != TextWriteStatus::Written ||
        read_binary_file(binary, 0).status != TextReadStatus::Loaded)
        throw std::runtime_error("empty binary file");

    // Interleave two writes to the same destination before either closes its stream.
    written = detail::write_text_file(path, false, [&](std::ostream& out) {
        out << "first";
        const auto inner = write_text_file_atomic(path, "second");
        if (inner.status != TextWriteStatus::Written || read_text_file(path, 8).text != "second")
            throw std::runtime_error("one writer disturbed another's staging");
    });
    if (written.status != TextWriteStatus::Written || read_text_file(path, 8).text != "first")
        throw std::runtime_error("outer writer could not publish");

    try {
        detail::write_text_file(path, false, [](std::ostream& out) {
            out << "partial";
            throw 7;
        });
        throw std::runtime_error("lost writer exception");
    } catch (int value) {
        if (value != 7) throw;
    }
    if (read_text_file(path, 8).text != "first" ||
        std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}) != 3)
        throw std::runtime_error("failed write altered destination or left staging");

    std::filesystem::remove_all(root, ec);
}
