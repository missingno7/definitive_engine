#include "definitive/opl3.hpp"
#include "chip.h"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>

namespace def {

void Opl3::Destroy::operator()(nuked_opl3* chip) const {
    nuked_opl3_destroy(chip);
}

Opl3::Opl3(std::uint32_t rate) : chip_(nuked_opl3_create()) {
    if (!chip_) {
        throw std::bad_alloc();
    }
    reset(rate);
}

void Opl3::reset(std::uint32_t rate) {
    if (!nuked_opl3_reset(chip_.get(), rate)) {
        throw std::invalid_argument("unsupported OPL3 sample rate");
    }
    events_.clear();
    frame_ = 0;
}

void Opl3::write(std::uint16_t reg, std::uint8_t value, Write mode) {
    if (reg > 0x1ff) {
        throw std::invalid_argument("OPL3 register is out of range");
    }
    nuked_opl3_write(chip_.get(), reg, value, mode == Write::buffered);
}

void Opl3::write_at(std::uint64_t frame, std::uint16_t reg, std::uint8_t value, Write mode) {
    if (frame < frame_ || reg > 0x1ff) {
        throw std::invalid_argument("OPL3 register or output frame is out of range");
    }
    const auto position = std::upper_bound(events_.begin(), events_.end(), frame,
        [](auto time, const Event& event) { return time < event.frame; });
    events_.insert(position, Event{frame, reg, value, mode});
}

void Opl3::render_stereo(std::span<std::int16_t> interleaved) {
    if (interleaved.size() % 2 != 0) {
        throw std::invalid_argument("OPL3 stereo requires pairs of samples");
    }
    while (!interleaved.empty()) {
        while (!events_.empty() && events_.front().frame == frame_) {
            const auto event = events_.front();
            events_.pop_front();
            write(event.reg, event.value, event.mode);
        }
        constexpr auto max_frames = std::numeric_limits<std::uint32_t>::max() / 4;
        auto frames = std::min<std::uint64_t>(interleaved.size() / 2, max_frames);
        if (!events_.empty()) {
            frames = std::min(frames, events_.front().frame - frame_);
        }
        nuked_opl3_stereo(chip_.get(), interleaved.data(), static_cast<std::uint32_t>(frames));
        frame_ += frames;
        interleaved = interleaved.subspan(static_cast<std::size_t>(frames) * 2);
    }
}

void Opl3::render_mono(std::span<std::int16_t> samples) {
    std::array<std::int16_t, 512> stereo;
    while (!samples.empty()) {
        const auto frames = std::min(samples.size(), stereo.size() / 2);
        render_stereo(std::span(stereo).first(frames * 2));
        for (std::size_t i = 0; i < frames; ++i) {
            samples[i] = static_cast<std::int16_t>((int(stereo[2 * i]) + stereo[2 * i + 1]) / 2);
        }
        samples = samples.subspan(frames);
    }
}

}
