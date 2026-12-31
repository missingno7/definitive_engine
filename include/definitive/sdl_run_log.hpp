#pragma once

#include <SDL3/SDL_log.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <streambuf>
#include <string>
#include <string_view>

namespace def::sdl {

// Connects the standard streams to whoever started the program: a pipe or a
// file it was redirected to, else the terminal it was started from. Returns
// false for apps without a terminal, including Android, Vita and Switch.
bool connect_terminal();

// std::cout and std::cerr go both to the terminal (when there is one) and
// to the log file (once it is open); on Android also, line by line, to the
// system log (logcat). SDL's messages (SDL_Log and SDL's own) join them.
// Install for the lifetime of the program, before starting its workers.
class RunLog {
public:
    static constexpr std::uintmax_t kRunLimit = 1024 * 1024;  // bytes per run

    RunLog(bool terminal, std::string_view stem, std::string_view title);
    ~RunLog();

    RunLog(const RunLog&) = delete;
    RunLog& operator=(const RunLog&) = delete;

    bool terminal() const { return terminal_; }
    const std::filesystem::path& path() const { return path_; }

    // Open <stem>.log once and rotate the previous run to <stem>.old.log.
    void open(const std::filesystem::path& folder);

private:
    class Tee : public std::streambuf {
    public:
        Tee(RunLog* log, std::streambuf* terminal) : log_(log), terminal_(terminal) {}

    protected:
        int overflow(int c) override;
        std::streamsize xsputn(const char* s, std::streamsize n) override;
        int sync() override;

    private:
        RunLog* log_;
        std::streambuf* terminal_;
    };

    void write(const char* s, std::streamsize n);
    void flush();

    bool terminal_;
    std::string stem_, title_;
    SDL_LogOutputFunction previous_output_ = nullptr;
    void* previous_userdata_ = nullptr;
    std::mutex mutex_;
    Tee out_, err_;
    std::streambuf* old_out_ = nullptr;
    std::streambuf* old_err_ = nullptr;
    std::ofstream file_;
    std::filesystem::path path_;
    std::uintmax_t written_ = 0;
    bool full_ = false;
#if defined(__ANDROID__)
    std::string line_;   // the unfinished line for the system log
#endif
};

} // namespace def::sdl
