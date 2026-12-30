#include <definitive/sdl_audio_output.hpp>

#include <SDL3/SDL.h>

#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>
#include <vector>

int main() {
    if (!SDL_Init(SDL_INIT_AUDIO)) {
        std::cerr << SDL_GetError() << '\n';
        return 1;
    }
    {
        def::sdl::AudioOutput output({48000, 2, true, 500});
        if (!output.available() || output.sample_rate() != 48000 || output.channels() != 2)
            return 2;
        if (!output.stats().startup_ns || output.stats().startup_timeout || output.queued_frames())
            return 10;
        output.suspend(true);
        output.suspend(false);
        std::array<float, 960> stereo{};
        for (std::size_t i = 0; i < stereo.size(); ++i)
            stereo[i] = 0.125f * std::sin(float(i) * 0.03f);
        if (!output.queue(stereo) || output.queued_frames() != 480)
            return 3;
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        if (output.queued_frames() != 480)
            return 11;
        std::array<std::int16_t, 3> incomplete{1, 2, 3};
        if (output.queue(incomplete))
            return 4;
        if (output.update(true, false, 481) || !output.update(true, false, 480))
            return 5;
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        const auto stats = output.stats();
        if (stats.pushes != 1 || stats.pushed_frames != 480 || stats.queue_max_frames < 480 ||
            stats.rejected_samples != 1)
            return 6;
        output.clear();
        if (output.queued_frames() != 0 || output.stats().queue_min_frames != 0)
            return 7;
        if (!output.queue(stereo) || !output.update(true, false, 1))
            return 8;
        if (output.update(true, true, 1) || output.queued_frames() != 0)
            return 9;
    }
    {
        def::sdl::AudioOutput output({48000, 0, true, 500});
        if (!output.available() || output.channels() < 1 || output.channels() > 8 ||
            output.speaker_layout().size() != std::size_t(output.channels()))
            return 12;
        const std::array<std::int16_t, 2> mono{1000, -1000};
        std::vector<float> interleaved(std::size_t(output.channels()) * mono.size());
        def::mix_spatial_mono(mono, interleaved, output.speaker_layout(), {100, 100}, {100, 0});
        if (!output.queue(interleaved))
            return 13;
    }
    SDL_Quit();
    std::cout << "SDL PCM queue ok\n";
    return 0;
}
