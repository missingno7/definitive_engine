#include <definitive/cpu_time.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <ctime>
#endif

std::uint64_t def::cpu_time(CpuClock clock) {
#ifdef _WIN32
    FILETIME created{}, exited{}, kernel{}, user{};
    const auto ok = clock == CpuClock::process ? GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)
                                                : GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user);
    if (!ok) return 0;
    const auto ticks = [](FILETIME t) { return (std::uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    return (ticks(kernel) + ticks(user)) * 100;
#elif defined(CLOCK_PROCESS_CPUTIME_ID) && defined(CLOCK_THREAD_CPUTIME_ID)
    timespec elapsed{};
    const auto id = clock == CpuClock::process ? CLOCK_PROCESS_CPUTIME_ID : CLOCK_THREAD_CPUTIME_ID;
    if (clock_gettime(id, &elapsed) != 0) return 0;
    return std::uint64_t(elapsed.tv_sec) * 1'000'000'000 + elapsed.tv_nsec;
#else
    (void)clock;
    return 0;
#endif
}
