#include <definitive/spatial.hpp>
#include <array>
#include <limits>

using namespace def;
int main() {
    if (screen_pan(125, 25, 200) != 0 || screen_pan(-20, 10, 100) != -1 ||
        screen_pan(250, -20, 100) != 1 || screen_pan(75, 25, 200) != -0.5f)
        return 1;
    if (screen_balance(10, 10, 320) != StereoBalance{1, 0.25f} ||
        screen_balance(10, 10, 320, 0) != StereoBalance{} ||
        screen_balance(640, 320, 320, 1) != StereoBalance{0, 1})
        return 2;
    std::array<Stereo, 2> data{{{1, -1}, {0, 0.25f}}};
    apply_balance(data, screen_balance(0, 0, 320));
    if (data[0] != Stereo{1, -0.25f} || data[1] != Stereo{0, 0.0625f})
        return 3;
    for (int i = -10; i <= 10; ++i) {
        auto [l, r] = constant_power(i / 10.f, 0.5f);
        if (std::abs(l * l + r * r - 0.25f) > 1e-6f || (i < 0 && l < r) || (i > 0 && r < l))
            return 4;
    }
    for (double width : {0., -1., std::numeric_limits<double>::quiet_NaN()}) {
        try {
            screen_balance(0, 0, width);
            return 5;
        } catch (const std::invalid_argument&) {
        }
    }
    Mixer mixer;
    mixer.play(std::make_shared<const std::vector<float>>(2, 0.5f), 1, screen_pan(75, 25, 200));
    mixer.mix(data);
    if (data[0] != Stereo{0.5f, 0.25f})
        return 6;
    std::array<std::int16_t, 2> pcm{-32768, 16384};
    stereo_pcm(pcm, data, [](std::size_t i) { return i ? linear_balance(1) : StereoBalance{}; });
    if (data[0] != Stereo{-1, -1} || data[1] != Stereo{0, 0.5f})
        return 7;
    try {
        stereo_pcm(pcm, {}, [](std::size_t) { return StereoBalance{}; });
        return 8;
    } catch (const std::invalid_argument&) {
    }
}
