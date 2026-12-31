#include "chip.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(_WIN32) && defined(__i386__) && defined(__GNUC__)
#define COUNT_INSTRUCTIONS 1
#include <windows.h>
#endif

using Sample = std::int16_t;
using Frame = std::uint64_t;
using Clock = std::chrono::steady_clock;

struct Core {
    void (*reset)(std::uint32_t);
    void (*write)(std::uint16_t, std::uint8_t, int);
    void (*render)(Sample*, std::uint32_t);
};

static nuked_opl3* chip;
static const Core candidate{
    [](std::uint32_t rate) {
        if (!nuked_opl3_reset(chip, rate)) throw std::runtime_error("invalid sample rate");
    },
    [](std::uint16_t reg, std::uint8_t value, int buffered) { nuked_opl3_write(chip, reg, value, buffered); },
    [](Sample* samples, std::uint32_t frames) { nuked_opl3_stereo(chip, samples, frames); },
};

#ifdef HAVE_reference
extern "C" void reference_reset(std::uint32_t);
extern "C" void reference_write(std::uint16_t, std::uint8_t, int);
extern "C" void reference_stereo(Sample*, std::uint32_t);
static const Core reference{reference_reset, reference_write, reference_stereo};
#endif
#ifdef HAVE_baseline
extern "C" void baseline_reset(std::uint32_t);
extern "C" void baseline_write(std::uint16_t, std::uint8_t, int);
extern "C" void baseline_stereo(Sample*, std::uint32_t);
static const Core baseline{baseline_reset, baseline_write, baseline_stereo};
#endif

struct Write {
    Frame frame;
    std::uint16_t reg;
    std::uint8_t value;
    bool buffered;
};

struct Tape {
    std::string name;
    std::vector<Write> writes;
    unsigned rate = 48000;
    Frame first = 0;
    Frame end = 0;
};

static Tape read_tape(const char* path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error(std::string("cannot open ") + path);
    Tape tape{path};
    bool marked = false;
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        char kind;
        Frame frame;
        if (!(row >> kind >> frame) || frame < tape.end) {
            throw std::runtime_error(std::string("invalid tape ") + path);
        }
        tape.end = frame;
        if (kind == 'M' && !marked) {
            tape.first = frame;
            marked = true;
        } else if (kind != 'T') {
            unsigned reg, value;
            if ((kind != 'W' && kind != 'D') || !(row >> reg >> value) || reg > 511 || value > 255) {
                throw std::runtime_error(std::string("invalid tape event in ") + path);
            }
            tape.writes.push_back({frame, std::uint16_t(reg), std::uint8_t(value), kind == 'W'});
        }
        if (row >> std::ws && !row.eof()) throw std::runtime_error("extra tape fields: " + line);
    }
    if (input.bad()) throw std::runtime_error(std::string("could not read ") + path);
    return tape;
}

static Tape tones(unsigned rate, unsigned channels, bool rhythm, bool four_op) {
    Tape tape{std::to_string(channels) + "ch-" + std::to_string(rate)
              + (rhythm ? "-rhythm" : "") + (four_op ? "-4op" : "")};
    tape.rate = rate;
    const auto write = [&](unsigned reg, unsigned value) {
        tape.writes.push_back({0, std::uint16_t(reg), std::uint8_t(value), false});
    };
    if (channels == 18) write(0x105, 1);
    if (four_op) write(0x104, 0x3f);
    constexpr std::array offsets{0, 1, 2, 8, 9, 10, 16, 17, 18};
    for (unsigned i = 0; i < channels; ++i) {
        const unsigned bank = i >= 9 ? 0x100 : 0;
        const unsigned channel = bank + i % 9;
        for (auto offset : {offsets[i % 9], offsets[i % 9] + 3}) {
            const unsigned slot = bank + offset;
            write(0x20 + slot, 0x21 + i % 4);
            write(0x40 + slot, 0x10 + i % 5);
            write(0x60 + slot, 0xf3);
            write(0x80 + slot, 0x43);
            write(0xe0 + slot, i % 4);
        }
        write(0xc0 + channel, 0x30 + i % 14);
        write(0xa0 + channel, 0x71 + i * 7);
        write(0xb0 + channel, 0x31);
    }
    if (rhythm) write(0xbd, 0x3f);
    tape.first = rate / 4;
    tape.end = tape.first + rate * 4;
    return tape;
}

static Tape randomized(unsigned rate, unsigned channels, bool rhythm, bool four_op) {
    auto tape = tones(rate, channels, rhythm, four_op);
    std::mt19937 rng(0xa57b3271);
    Frame frame = 7001;
    for (unsigned i = 0; i < 16000; ++i) {
        unsigned reg = rng() & (channels == 18 ? 511 : 255);
        unsigned value = rng() & 255;
        if (channels == 18 && i % 97 == 0) reg = 0x104;
        if (rhythm && i % 31 == 0) reg = 0xbd;
        tape.writes.push_back({frame, std::uint16_t(reg), std::uint8_t(value), i % 7 != 0});
        if (i % 5 == 0) frame += 1 + rng() % 600;
    }
    // Overflow the hardware-write queue without advancing the output frame.
    for (unsigned i = 0; i < 4096; ++i) {
        tape.writes.push_back({frame, std::uint16_t(rng() & (channels == 18 ? 511 : 255)),
            std::uint8_t(rng()), true});
    }
    tape.end = frame + 11000;
    return tape;
}

static void reset(const Core& core, unsigned rate) {
    core.reset(rate);
    core.write(0x105, 0, false);
}

static void write(const Core& core, const Write& event) {
    core.write(event.reg, event.value, event.buffered);
}

template<class Render, class Apply>
static void replay(const Tape& tape, Frame end, Render render, Apply apply) {
    Frame position = 0;
    auto advance = [&](Frame frame) {
        while (position < frame) {
            const auto count = std::uint32_t(std::min<Frame>(1024, frame - position));
            render(position, count);
            position += count;
        }
    };
    for (const auto& event : tape.writes) {
        if (event.frame > end) break;
        advance(event.frame);
        apply(event);
    }
    advance(end);
}

#ifdef HAVE_reference
static Frame verify(const Tape& tape) {
    reset(reference, tape.rate);
    reset(candidate, tape.rate);
    std::array<Sample, 2048> expected, actual;
    auto render = [&](Frame frame, std::uint32_t count) {
        reference.render(expected.data(), count);
        candidate.render(actual.data(), count);
        const auto limit = expected.begin() + count * 2;
        const auto difference = std::mismatch(expected.begin(), limit, actual.begin());
        if (difference.first != limit) {
            const auto index = difference.first - expected.begin();
            std::cerr << tape.name << " frame " << frame + index / 2 << " channel " << index % 2
                      << " expected " << *difference.first << " got " << *difference.second << '\n';
            throw std::runtime_error("PCM mismatch");
        }
    };
    const Frame end = tape.end + 2048;
    replay(tape, end, render, [&](const Write& event) {
        write(reference, event);
        write(candidate, event);
    });
    return end;
}
#endif

#ifdef HAVE_baseline
static double measure(const Core& core, const Tape& tape) {
    reset(core, tape.rate);
    std::array<Sample, 2048> output;
    Clock::time_point start;
    auto render = [&](Frame frame, std::uint32_t count) {
        if (frame < tape.first) {
            const auto prefix = std::uint32_t(std::min<Frame>(count, tape.first - frame));
            core.render(output.data(), prefix);
            frame += prefix;
            count -= prefix;
        }
        if (frame == tape.first && start == Clock::time_point{}) start = Clock::now();
        if (count) core.render(output.data(), count);
    };
    replay(tape, tape.end, render, [&](const Write& event) { write(core, event); });
    const auto duration = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    return duration * tape.rate / (tape.end - tape.first);
}

static void benchmark(const Tape& tape) {
    if (tape.first >= tape.end) throw std::runtime_error("empty benchmark interval");
    std::array<double, 5> old, fresh;
    for (unsigned i = 0; i < old.size(); ++i) {
        if (i % 2 == 0) {
            old[i] = measure(baseline, tape);
            fresh[i] = measure(candidate, tape);
        } else {
            fresh[i] = measure(candidate, tape);
            old[i] = measure(baseline, tape);
        }
    }
    std::ranges::sort(old);
    std::ranges::sort(fresh);
    std::cout << std::fixed << std::setprecision(3) << tape.name << " old " << old[2]
              << " new " << fresh[2] << " ms/s, " << old[2] / fresh[2] << "x\n";
}

#if COUNT_INSTRUCTIONS
static volatile LONG stepping;
static DWORD thread_id;
static std::uint64_t instructions;

static LONG CALLBACK step_handler(EXCEPTION_POINTERS* exception) {
    if (exception->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP ||
        GetCurrentThreadId() != thread_id) return EXCEPTION_CONTINUE_SEARCH;
    if (stepping) {
        ++instructions;
        exception->ContextRecord->EFlags |= 0x100;
    } else {
        exception->ContextRecord->EFlags &= ~0x100;
    }
    return EXCEPTION_CONTINUE_EXECUTION;
}

static std::uint64_t count_instructions(const Core& core, const Tape& tape, Frame end) {
    reset(core, tape.rate);
    instructions = 0;
    std::array<Sample, 2048> output;
    replay(tape, end, [&](Frame frame, std::uint32_t count) {
        if (frame < tape.first) {
            const auto prefix = std::uint32_t(std::min<Frame>(count, tape.first - frame));
            core.render(output.data(), prefix);
            count -= prefix;
        }
        if (count) {
            stepping = 1;
            __asm__ volatile("pushfl; orl $0x100,(%%esp); popfl" ::: "cc", "memory");
            core.render(output.data(), count);
            stepping = 0;
        }
    }, [&](const Write& event) { write(core, event); });
    return instructions;
}

static void instruction_report(const Tape& tape) {
    const auto end = std::min(tape.first + 128, tape.end);
    if (end <= tape.first) throw std::runtime_error("empty instruction interval");
    thread_id = GetCurrentThreadId();
    const auto handler = AddVectoredExceptionHandler(1, step_handler);
    if (!handler) throw std::runtime_error("cannot install instruction counter");
    const auto old = count_instructions(baseline, tape, end);
    const auto fresh = count_instructions(candidate, tape, end);
    RemoveVectoredExceptionHandler(handler);
    if (!old || !fresh) throw std::runtime_error("instruction counter collected no data");
    std::cout << tape.name << " old " << old << " new " << fresh << " instructions / "
              << end - tape.first << " frames, " << double(old) / double(fresh) << "x\n";
}
#endif
#endif

int main(int argc, char** argv) {
    try {
        if (argc < 2) throw std::runtime_error("usage: opl_bench verify|bench|instructions [tape ...]");
        chip = nuked_opl3_create();
        if (!chip) throw std::bad_alloc();
        const std::string mode = argv[1];
        std::vector<Tape> tapes;
        for (int i = 2; i < argc; ++i) tapes.push_back(read_tape(argv[i]));
#ifdef HAVE_reference
        if (mode == "verify") {
            Frame frames = 0;
            std::uint64_t writes = 0;
            for (const auto& tape : tapes) {
                frames += verify(tape);
                writes += tape.writes.size();
            }
            for (auto rate : {44100, 48000}) {
                for (const auto options : {std::array{9, 0, 0}, std::array{9, 1, 0},
                                           std::array{18, 0, 0}, std::array{18, 1, 1}}) {
                    const auto tape = randomized(rate, options[0], options[1], options[2]);
                    frames += verify(tape);
                    writes += tape.writes.size();
                }
            }
            std::cout << tapes.size() << " tapes + 8 randomized modes, " << frames
                      << " exact stereo frames, " << writes << " writes\n";
        } else
#endif
#ifdef HAVE_baseline
        if (mode == "bench" || mode == "instructions") {
            tapes.push_back(tones(48000, 9, false, false));
            tapes.push_back(tones(48000, 18, false, false));
            for (const auto& tape : tapes) {
                if (mode == "bench") {
                    benchmark(tape);
                } else {
#if COUNT_INSTRUCTIONS
                    instruction_report(tape);
#else
                    throw std::runtime_error("instruction counting requires Windows i686 GCC");
#endif
                }
            }
        } else
#endif
        {
            throw std::runtime_error("unavailable mode: " + mode);
        }
        nuked_opl3_destroy(chip);
    } catch (const std::exception& error) {
        nuked_opl3_destroy(chip);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
