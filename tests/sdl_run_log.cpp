#include <definitive/sdl_run_log.hpp>

#include <chrono>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;
using def::sdl::RunLog;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::string read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    check(bool(file), "open log for reading");
    return {std::istreambuf_iterator<char>(file), {}};
}
} // namespace

int main() {
    const auto root = fs::temp_directory_path() /
        ("definitive-log-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directory(root);
    const auto current = root / "demo.log";
    const auto previous = root / "demo.old.log";
    std::ofstream(current, std::ios::binary) << "previous run\n";
    std::ofstream(previous, std::ios::binary) << "obsolete\n";

    SDL_LogOutputFunction previous_output = nullptr;
    void* previous_data = nullptr;
    SDL_GetLogOutputFunction(&previous_output, &previous_data);
    std::ostringstream terminal;
    auto* out = std::cout.rdbuf(terminal.rdbuf());
    auto* err = std::cerr.rdbuf(terminal.rdbuf());
    {
        RunLog log(true, "demo", "Demo game");
        log.open({});
        check(log.path().empty(), "skip missing preferences folder");
        log.open(root);
        check(log.terminal() && log.path() == current, "open current log");
        log.open(root);
        std::cout << "standard output\n";
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", "SDL message");
        check(read(current).ends_with("standard output\nwarning: SDL message\n"), "file lines flushed");
    }
    check(std::cout.rdbuf() == terminal.rdbuf() && std::cerr.rdbuf() == terminal.rdbuf(), "restore streams");
    std::cout.rdbuf(out);
    std::cerr.rdbuf(err);
    SDL_LogOutputFunction output = nullptr;
    void* data = nullptr;
    SDL_GetLogOutputFunction(&output, &data);
    check(output == previous_output && data == previous_data, "restore SDL callback");
    check(terminal.str() == "standard output\nwarning: SDL message\n", "tee both streams");
    check(read(current).starts_with("Demo game log, "), "log header");
    check(read(previous) == "previous run\n", "rotate one generation");

    const std::string payload(static_cast<std::size_t>(RunLog::kRunLimit), 'x');
    {
        RunLog log(false, "demo", "Demo game");
        log.open(root);
        std::cout.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        std::cout << 'y' << 'z';
    }
    const std::string capped = read(current);
    check(capped.substr(capped.find('\n') + 1) == payload + "\n[log stopped at 1 MiB]\n", "cap output once");
    {
        RunLog log(false, "demo", "Demo game");
        log.open(current / "not-a-folder");
        check(log.path().empty(), "cannot create log folder");
        fs::remove(previous);
        fs::create_directory(previous);
        std::ofstream(previous / "occupied") << 'x';
        log.open(root);
        check(log.path().empty(), "rotation failure");
    }
    check(read(current) == capped, "rotation failure leaves current log intact");
    fs::remove_all(root);
}
