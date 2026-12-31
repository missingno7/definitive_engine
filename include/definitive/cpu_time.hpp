#pragma once
#include <cstdint>

namespace def {
enum class CpuClock { process, thread };

// CPU time consumed, in nanoseconds. Zero if the platform supplies no sample.
std::uint64_t cpu_time(CpuClock clock);
}
