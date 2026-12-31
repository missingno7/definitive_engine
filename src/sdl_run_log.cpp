#include <definitive/sdl_run_log.hpp>

#include <cstdio>
#include <ctime>
#include <iostream>
#include <system_error>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace def::sdl {

namespace {

// SDL's messages (SDL_Log and SDL's own) join the rest.
void SDLCALL sdl_output(void*, int, SDL_LogPriority priority, const char* message) {
    if (priority >= SDL_LOG_PRIORITY_ERROR) {
        std::cerr << "error: ";
    } else if (priority == SDL_LOG_PRIORITY_WARN) {
        std::cerr << "warning: ";
    }
    std::cerr << message << std::endl;
}

} // namespace

bool connect_terminal() {
#if defined(_WIN32)
    const auto sent_somewhere = [](DWORD which) {
        const HANDLE h = GetStdHandle(which);
        if (h == nullptr || h == INVALID_HANDLE_VALUE) return false;
        const DWORD type = GetFileType(h);
        return type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE;
    };
    if (sent_somewhere(STD_OUTPUT_HANDLE) || sent_somewhere(STD_ERROR_HANDLE)) return true;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return false;
    FILE* reopened = nullptr;
    (void)freopen_s(&reopened, "CONOUT$", "w", stdout);
    (void)freopen_s(&reopened, "CONOUT$", "w", stderr);
    std::cout.clear();
    std::cerr.clear();
    return true;
#elif defined(__ANDROID__) || defined(__vita__) || defined(__SWITCH__)
    return false;   // the standard streams of an app go nowhere
#else
    return true;
#endif
}

RunLog::RunLog(bool terminal, std::string_view stem, std::string_view title)
    : terminal_(terminal), stem_(stem), title_(title),
      out_(this, terminal ? std::cout.rdbuf() : nullptr),
      err_(this, terminal ? std::cerr.rdbuf() : nullptr) {
    old_out_ = std::cout.rdbuf(&out_);
    old_err_ = std::cerr.rdbuf(&err_);
    SDL_GetLogOutputFunction(&previous_output_, &previous_userdata_);
    SDL_SetLogOutputFunction(&sdl_output, nullptr);
}

RunLog::~RunLog() {
    SDL_SetLogOutputFunction(previous_output_, previous_userdata_);
    std::cout.flush();
    std::cerr.flush();
    std::cout.rdbuf(old_out_);
    std::cerr.rdbuf(old_err_);
}

void RunLog::open(const std::filesystem::path& folder) {
    if (folder.empty()) return;
    std::scoped_lock lock(mutex_);
    if (file_.is_open()) return;
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) return;
    const auto path = folder / (stem_ + ".log");
    const auto previous = folder / (stem_ + ".old.log");
    const bool exists = std::filesystem::exists(path, error);
    if (error) return;
    if (exists) {
        if (!std::filesystem::is_regular_file(path, error) || error) return;
        std::filesystem::remove(previous, error);
        if (error) return;
        std::filesystem::rename(path, previous, error);
        if (error) return;
    }
    file_.open(path, std::ios::binary | std::ios::trunc);
    if (!file_) return;
    path_ = path;
    char when[32] = {};
    const std::time_t now = std::time(nullptr);
    if (const std::tm* local = std::localtime(&now))
        std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", local);
    file_ << title_ << " log, " << when << '\n';
    file_.flush();
}

int RunLog::Tee::overflow(int c) {
    if (c == traits_type::eof()) return traits_type::not_eof(c);
    const char ch = traits_type::to_char_type(c);
    xsputn(&ch, 1);
    return c;
}

std::streamsize RunLog::Tee::xsputn(const char* s, std::streamsize n) {
    if (terminal_) terminal_->sputn(s, n);
    log_->write(s, n);
    return n;
}

int RunLog::Tee::sync() {
    if (terminal_) terminal_->pubsync();
    log_->flush();
    return 0;
}

void RunLog::write(const char* s, std::streamsize n) {
    if (n <= 0) return;
    std::scoped_lock lock(mutex_);
#if defined(__ANDROID__)
    // Complete lines to the system log, through SDL's own output (logcat tag "SDL/APP").
    for (std::streamsize i = 0; i < n; ++i) {
        if (s[i] != '\n') {
            line_ += s[i];
            continue;
        }
        if (const SDL_LogOutputFunction system_log = SDL_GetDefaultLogOutputFunction())
            system_log(nullptr, SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, line_.c_str());
        line_.clear();
    }
#endif
    if (!file_.is_open() || full_) return;
    if (std::uintmax_t(n) > kRunLimit - written_) {
        full_ = true;
        file_ << "\n[log stopped at 1 MiB]\n";
        file_.flush();
        return;
    }
    file_.write(s, n);
    written_ += std::uintmax_t(n);
    if (s[n - 1] == '\n') file_.flush();   // a console or a phone ends the program without asking it
}

void RunLog::flush() {
    std::scoped_lock lock(mutex_);
    if (file_.is_open()) file_.flush();
}

} // namespace def::sdl
