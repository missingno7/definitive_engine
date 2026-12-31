#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <span>

struct nuked_opl3;

namespace def {

class Opl3 {
public:
    enum class Write { buffered, immediate };

    explicit Opl3(std::uint32_t rate = 48000);
    void reset(std::uint32_t rate);
    void write(std::uint16_t reg, std::uint8_t value, Write mode = Write::buffered);
    // Schedule at an absolute output frame since reset. Equal frames keep insertion order.
    void write_at(std::uint64_t frame, std::uint16_t reg, std::uint8_t value,
                  Write mode = Write::buffered);
    void render_stereo(std::span<std::int16_t> interleaved);
    void render_mono(std::span<std::int16_t> samples);
    std::uint64_t frame() const { return frame_; }

private:
    struct Destroy { void operator()(nuked_opl3*) const; };
    struct Event {
        std::uint64_t frame;
        std::uint16_t reg;
        std::uint8_t value;
        Write mode;
    };

    std::unique_ptr<nuked_opl3, Destroy> chip_;
    std::deque<Event> events_;
    std::uint64_t frame_ = 0;
};

}
