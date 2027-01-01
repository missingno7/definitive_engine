#pragma once

#include <cstdint>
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
    void render_stereo(std::span<std::int16_t> interleaved);
private:
    struct Destroy { void operator()(nuked_opl3*) const; };
    std::unique_ptr<nuked_opl3, Destroy> chip_;
};

}
