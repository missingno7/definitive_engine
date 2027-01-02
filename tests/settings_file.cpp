#include <definitive/player_files.hpp>
#include "../src/settings_file_detail.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif !defined(__vita__) && !defined(__SWITCH__)
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
#if !defined(__vita__) && !defined(__SWITCH__)
int abandoned_writer(const std::filesystem::path& directory) {
    def::StagedFile stage(directory / "settings.json");
    stage.stream() << "unpublished";
    stage.stream().flush();
    if (!stage.stream()) return 1;
    std::ofstream(directory / "writer-ready") << "1";
    std::this_thread::sleep_for(std::chrono::seconds(10));
    return 1;
}

void check_interruption(const std::filesystem::path& root) {
#ifdef _WIN32
    std::wstring exe(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
    if (!length || length == exe.size()) throw std::runtime_error("cannot resolve test executable");
    exe.resize(length);
    wchar_t command[] = L"settings_file_tests child";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        root.c_str(), &startup, &process))
        throw std::runtime_error("cannot start the interrupted writer");
    CloseHandle(process.hThread);
#else
    const auto pid = fork();
    if (pid < 0) throw std::runtime_error("cannot start the interrupted writer");
    if (!pid) _exit(abandoned_writer(root));
#endif
    const auto marker = root / "writer-ready";
    const auto timeout = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    std::error_code error;
    while (!std::filesystem::exists(marker, error) && !error && std::chrono::steady_clock::now() < timeout)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    const bool ready = std::filesystem::exists(marker, error);
    const bool live_safe = ready && !def::cleanup_player_writes(root) &&
        std::distance(std::filesystem::directory_iterator(root, error), std::filesystem::directory_iterator{}) == 3;
#ifdef _WIN32
    const bool killed = TerminateProcess(process.hProcess, 31) &&
        WaitForSingleObject(process.hProcess, 5000) == WAIT_OBJECT_0;
    CloseHandle(process.hProcess);
#else
    const bool killed = kill(pid, SIGKILL) == 0 && waitpid(pid, nullptr, 0) == pid;
#endif
    if (!live_safe || !killed || def::read_text_file(root / "settings.json", 8).text != "replaced" ||
        def::cleanup_player_writes(root) ||
        std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}) != 2)
        throw std::runtime_error("interrupted stage was published, lost or left behind");
    std::filesystem::remove(marker);
}
#endif
}

int main(int argc, char**) try {
#if !defined(__vita__) && !defined(__SWITCH__)
    if (argc == 2) return abandoned_writer(std::filesystem::current_path());
#else
    (void)argc;
#endif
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
    if (SettingsFile(root / "absent", 8).read(warnings).status != TextReadStatus::Missing ||
        settings.read(warnings).text != "replaced" ||
        SettingsFile(path, 7).read(warnings).status != TextReadStatus::TooLarge ||
        SettingsFile(root, 8).read(warnings).status != TextReadStatus::Failed ||
        settings.write("too big for this file", error) != SettingsSave::invalid ||
        settings.read(warnings).text != "replaced" || warnings.size() != 2)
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
        settings.read(warnings).text != "replaced")
        throw std::runtime_error("failed replacement lost old contents");
#endif
    if (std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}) != 1)
        throw std::runtime_error("staging files left behind");
#if !defined(__vita__) && !defined(__SWITCH__)
    check_interruption(root);
#endif

    const auto console = root / "console.json";
    const auto stage = root / "test-stage";
    const auto backup = root / "console.json.def-backup";
    std::ofstream(stage) << "first";
    if (detail::publish_console_file(stage, console, true))
        throw std::runtime_error("first console save");
    std::ofstream(stage) << "second";
    if (detail::publish_console_file(stage, console, false) != std::errc::file_exists ||
        read_text_file(console, 8).text != "first" ||
        detail::publish_console_file(stage, console, true) ||
        read_text_file(console, 8).text != "second")
        throw std::runtime_error("second console save");
    if (!detail::publish_console_file(stage, console, true) ||
        read_text_file(console, 8).text != "second" || std::filesystem::exists(backup))
        throw std::runtime_error("failed console rename did not restore backup");
    std::filesystem::rename(console, backup);
    if (detail::recover_console_file(console) || read_text_file(console, 8).text != "second")
        throw std::runtime_error("console startup did not restore missing destination");
    std::ofstream(backup) << "stale";
    if (detail::recover_console_file(console) || std::filesystem::exists(backup) ||
        read_text_file(console, 8).text != "second")
        throw std::runtime_error("console startup replaced published destination");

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
    {
        StagedFile outer(path);
        outer.stream() << "first";
        const auto inner = write_text_file_atomic(path, "second");
        if (inner.status != TextWriteStatus::Written || read_text_file(path, 8).text != "second")
            throw std::runtime_error("one writer disturbed another's staging");
        written = outer.publish(FilePublish::replace);
    }
    if (written.status != TextWriteStatus::Written || read_text_file(path, 8).text != "first")
        throw std::runtime_error("outer writer could not publish");

    try {
        StagedFile interrupted(path);
        interrupted.stream() << "partial";
        throw 7;
    } catch (int value) {
        if (value != 7) throw;
    }
    if (read_text_file(path, 8).text != "first" ||
        std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}) != 3)
        throw std::runtime_error("failed write altered destination or left staging");

    {
        StagedFile failed(path);
        failed.stream() << "partial";
        failed.stream().setstate(std::ios::badbit);
        if (failed.publish(FilePublish::replace).status != TextWriteStatus::WriteFailed ||
            read_text_file(path, 8).text != "first")
            throw std::runtime_error("failed writer damaged the destination");
    }
    const auto recording = root / u8"z\u00e1znam.tape";
    {
        StagedFile a(recording), b(recording);
        a.stream() << "a";
        b.stream() << "b";
#if !defined(__vita__) && !defined(__SWITCH__)
        std::ofstream(root / ".def-stage-100-100") << "abandoned";
        if (cleanup_player_writes(root) || std::filesystem::exists(root / ".def-stage-100-100"))
            throw std::runtime_error("cleanup left an abandoned stage");
#endif
        if (std::filesystem::exists(recording) || a.publish(FilePublish::create_new).status != TextWriteStatus::Written ||
            b.publish(FilePublish::create_new).status != TextWriteStatus::Exists ||
            read_text_file(recording, 8).text != "a")
            throw std::runtime_error("exclusive publication lost the winning recording");
    }
    if (player_child(root, "z\xc3\xa1znam.tape") != recording ||
        !std::filesystem::equivalent(player_child(root, "Z\xc3\xa1znam.TAPE"), recording))
        throw std::runtime_error("UTF-8 player filename or ASCII folding");

    for (const auto* name : {".def-stage-100-100",
#ifdef _WIN32
                             ".DEF-STAGE-100-100. ",
#endif
                             ".def-stage-0-0"}) {
        if (write_text_file_atomic(root / name, "recording").status != TextWriteStatus::CreateFailed ||
            std::filesystem::exists(root / name))
            throw std::runtime_error("player write accepted a reserved stage name");
    }

    std::filesystem::remove_all(root, ec);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
