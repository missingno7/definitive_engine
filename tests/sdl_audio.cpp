#include <definitive/sdl_audio_output.hpp>
#include <definitive/sdl_host.hpp>

#include <SDL3/SDL.h>

#include <array>
#include <chrono>
#include <cmath>
#include <future>
#include <iostream>
#include <limits>
#include <thread>
#include <vector>

namespace {
SDL_AudioStream* last_opened{};
std::promise<void>* pause_started{};
std::shared_future<void> finish_pause;
std::promise<void>* open_started{};
std::shared_future<void> finish_open;
bool fail_open{}, fail_format{}, fail_resume{};

SDL_AudioStream* open_dummy(SDL_AudioDeviceID device, const SDL_AudioSpec* format,
                            SDL_AudioStreamCallback callback, void* context) {
    if (open_started) {
        open_started->set_value();
        finish_open.wait();
    }
    if (fail_open) return nullptr;
    last_opened = SDL_OpenAudioDeviceStream(device, format, callback, context);
    return last_opened;
}

bool format_dummy(SDL_AudioDeviceID device, SDL_AudioSpec* format, int* frames) {
    return !fail_format && SDL_GetAudioDeviceFormat(device, format, frames);
}

bool resume_dummy(SDL_AudioStream* stream) {
    return !fail_resume && SDL_ResumeAudioStreamDevice(stream);
}

bool pause_dummy(SDL_AudioStream* stream) {
    if (pause_started) {
        pause_started->set_value();
        finish_pause.wait();
    }
    return SDL_PauseAudioStreamDevice(stream);
}
}

// Observe the dummy driver's actual logical ID and hold its device call
// without adding a test option to the playback interface.
#define SDL_OpenAudioDeviceStream open_dummy
#define SDL_PauseAudioStreamDevice pause_dummy
#define SDL_ResumeAudioStreamDevice resume_dummy
#define SDL_GetAudioDeviceFormat format_dummy
#include "../src/sdl_audio_output.cpp"
#undef SDL_OpenAudioDeviceStream
#undef SDL_PauseAudioStreamDevice
#undef SDL_ResumeAudioStreamDevice
#undef SDL_GetAudioDeviceFormat

namespace {
bool loss_at_each_cut() {
    for (int cut = 0; cut != 3; ++cut) {
        def::sdl::AudioOutput output({48000, 2, true});
        if (!output.available() || !output.set_gain(.25f) || !output.set_frequency_ratio(1.0625f)) return false;
        const auto old = SDL_GetAudioStreamDevice(last_opened);
        def::sdl::Lifecycle life(output);
        const auto dispatch = [&](Uint32 type, SDL_AudioDeviceID device = 0) {
            SDL_Event e{};
            e.type = type;
            if (type == SDL_EVENT_AUDIO_DEVICE_REMOVED) e.adevice.which = device;
            if (!SDL_PushEvent(&e)) return false;
            def::Diagnostics stats;
            def::sdl::poll(stats, [&](const auto& queued) { life.device_event(queued); });
            return true;
        };
        const std::array<float, 96> pcm{};
        if (!output.queue(pcm) || output.queued_frames() != 48) return false;
        if (cut == 0 && !dispatch(SDL_EVENT_AUDIO_DEVICE_REMOVED, old)) return false;
        if (!dispatch(SDL_EVENT_WILL_ENTER_BACKGROUND) || !life.suspended()) return false;
        if (cut == 1 && (!dispatch(SDL_EVENT_AUDIO_DEVICE_REMOVED, old) || output.available())) return false;
        if (!dispatch(SDL_EVENT_DID_ENTER_FOREGROUND) || life.suspended()) return false;
        if (cut == 2 && !dispatch(SDL_EVENT_AUDIO_DEVICE_REMOVED, old)) return false;
        if (!output.available() || !old || SDL_GetAudioStreamDevice(last_opened) == old ||
            output.queued_frames() || SDL_GetAudioStreamGain(last_opened) != .25f ||
            SDL_GetAudioStreamFrequencyRatio(last_opened) != 1.0625f ||
            !SDL_AudioStreamDevicePaused(last_opened) || !output.queue(pcm) ||
            output.queued_frames() != 48) return false;
    }
    return true;
}

bool submission_during_pause() {
    def::sdl::SoundOutput output({{48000, 2}, 1200, 480});
    def::sdl::Lifecycle life(output);
    std::promise<void> entered, released;
    auto starting = entered.get_future();
    pause_started = &entered;
    finish_pause = released.get_future().share();
    auto watch = std::async(std::launch::async, [] {
        SDL_Event e{};
        e.type = SDL_EVENT_WILL_ENTER_BACKGROUND;
        return SDL_PushEvent(&e);
    });
    const bool waiting = starting.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
    const std::array<def::Stereo, 480> pcm{};
    auto submission = std::async(std::launch::async, [&] { return output.push(pcm); });
    const bool returned = submission.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
    released.set_value();
    const bool sent = watch.get(), accepted = submission.get();
    pause_started = nullptr;
    return waiting && returned && sent && accepted && life.suspended() && output.queued_frames() == 0;
}

bool startup_without_device() {
    fail_open = fail_format = true;
    def::sdl::AudioOutput output({0, 0});
    fail_open = fail_format = false;
    if (output.available() || output.channels() != 2 || output.sample_rate() != 48000 ||
        !output.set_gain(.25f) || !output.set_frequency_ratio(1.0625f) ||
        output.update(true, true, 0)) return false;
    SDL_Event added{};
    added.type = SDL_EVENT_AUDIO_DEVICE_ADDED;
    if (!output.device_event(added) || !output.available() || !SDL_AudioStreamDevicePaused(last_opened) ||
        SDL_GetAudioStreamGain(last_opened) != .25f || SDL_GetAudioStreamFrequencyRatio(last_opened) != 1.0625f)
        return false;
    fail_resume = true;
    const bool running = output.update(true, false, 0);
    fail_resume = false;
    return !running && !output.available() && output.device_event(added) && output.available() &&
        !SDL_AudioStreamDevicePaused(last_opened);
}

bool submission_during_reopen() {
    def::sdl::SoundOutput output({{48000, 2}, 1200, 480});
    const auto old = SDL_GetAudioStreamDevice(last_opened);
    std::promise<void> entered, released;
    auto starting = entered.get_future();
    open_started = &entered;
    finish_open = released.get_future().share();
    auto poll = std::async(std::launch::async, [&] {
        SDL_Event e{};
        e.type = SDL_EVENT_AUDIO_DEVICE_REMOVED;
        e.adevice.which = old;
        output.device_event(e);
    });
    const bool waiting = starting.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
    const std::array<def::Stereo, 480> pcm{};
    auto submission = std::async(std::launch::async, [&] { return output.push(pcm); });
    const bool returned = submission.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
    released.set_value();
    poll.get();
    const bool accepted = submission.get();
    open_started = nullptr;
    return waiting && returned && accepted && output.available() && output.stats().pushes == 0 &&
        output.push(pcm) && output.stats().pushes == 1;
}
}

int main() {
    if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_EVENTS)) {
        std::cerr << SDL_GetError() << '\n';
        return 1;
    }
    {
        def::sdl::AudioOutput output({48000, 2, true, 500});
        if (!output.available() || output.sample_rate() != 48000 || output.channels() != 2)
            return 2;
        if (!output.stats().startup_ns || output.stats().startup_timeout || output.queued_frames())
            return 10;
        if (output.try_queued_frames() != 0 || !output.set_gain(0.5f) ||
            !output.set_frequency_ratio(1.005f) || output.set_frequency_ratio(0) ||
            output.set_frequency_ratio(std::numeric_limits<float>::quiet_NaN()) ||
            !output.set_frequency_ratio(1.0f))
            return 14;
        output.suspend(true);
        if (!output.pause(false) || !output.pause(true))
            return 15;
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
        if (!output.clear()) return 16;
        if (output.queued_frames() != 0 || output.stats().queue_min_frames != 0)
            return 7;
        if (!output.queue(stereo) || !output.update(true, false, 1))
            return 8;
        if (output.update(true, true, 1) || output.queued_frames() != 0)
            return 9;
        if (!output.queue(stereo) || output.queued_frames() != 480) return 28;
        output.suspend(true);
        const auto pushes = output.stats().pushes;
        if (output.queued_frames() || !output.queue(stereo) || output.stats().pushes != pushes ||
            output.update(true, false, 0)) return 29;
        output.suspend(false);
        if (output.queued_frames() || !output.queue(stereo) || output.queued_frames() != 480)
            return 30;
    }
    {
        def::sdl::AudioOutput output({48000, 0, true, 500});
        if (!output.available() || output.channels() < 1 || output.channels() > 8)
            return 12;
        const std::array<std::int16_t, 2> mono{1000, -1000};
        std::vector<float> interleaved(std::size_t(output.channels()) * mono.size());
        def::mix_spatial_mono(mono, interleaved, def::standard_speaker_layout(output.channels()), {100, 100}, {100, 0});
        if (!output.queue(interleaved))
            return 13;
    }
    {
        def::sdl::AudioOutput missing({48000, 9});
        if (missing.available() || missing.try_queued_frames() || missing.queued_frames() ||
            missing.clear() || missing.pause(false) || missing.set_gain(0.5f) ||
            missing.set_frequency_ratio(1.0f) || missing.stats().queue_samples)
            return 17;
    }
    {
        def::sdl::SoundOutput sound({{48000, 4, true, 0}, 1200, 480});
        std::array<float, 480 * 4> quad{};
        quad[3] = .25f;
        if (!sound.available() || sound.try_queued_frames() != 0 || !sound.push(quad) || sound.stats().pushes != 0 ||
            !sound.pause(false) || !sound.push(quad) || sound.stats().pushed_frames != 1680)
            return 18;
        if (!sound.try_queued_frames() || !sound.set_gain(.5f) ||
            sound.set_gain(std::numeric_limits<float>::quiet_NaN()) || sound.stats().pushed_frames != 1680)
            return 22;
        sound.suspend(true);
        if (!sound.push(quad) || sound.stats().pushes != 1 || sound.queued_frames() != 0)
            return 19;
        if (!sound.pause(true))
            return 20;
        sound.suspend(false);
        if (!sound.push(quad) || sound.stats().pushes != 1 || !sound.reset())
            return 21;
    }
    {
        def::sdl::SoundOutput missing({{48000, 9}, 0, 0});
        if (missing.available() || missing.try_queued_frames() || missing.set_gain(.5f))
            return 23;
    }
    {
        def::sdl::AudioOutput output({48000, 2, true});
        constexpr std::size_t count = 2048;
        const std::array<std::int16_t, 4> frames{11, -11, 22, -22};
        const auto queue = [&](bool& ok) {
            for (std::size_t i = 0; i < count; ++i)
                ok = output.queue(frames) && ok;
        };
        bool first = true, second = true;
        std::thread a(queue, std::ref(first)), b(queue, std::ref(second));
        a.join();
        b.join();
        const auto stats = output.stats();
        if (!first || !second || stats.pushes != 2 * count ||
            stats.pushed_frames != 4 * count || output.queued_frames() != 4 * count)
            return 24;
    }
    {
        def::sdl::SoundOutput sound({{48000, 2}, 1200, 480});
        def::sdl::Lifecycle life(sound);
        std::array<def::Stereo, 480> pcm{};
        bool sent = false;
        std::thread watch([&] {
            SDL_Event e{};
            e.type = SDL_EVENT_WILL_ENTER_BACKGROUND;
            sent = SDL_PushEvent(&e);
        });
        const bool pushed = sound.push(pcm);
        watch.join();
        if (!pushed || !sent || !life.suspended() || sound.queued_frames() != 0)
            return 25;
        const auto suspended = sound.stats().pushes;
        if (!sound.push(pcm) || sound.stats().pushes != suspended || !sound.pause(true))
            return 26;
        SDL_Event e{};
        e.type = SDL_EVENT_DID_ENTER_FOREGROUND;
        if (!SDL_PushEvent(&e) || life.suspended() || !sound.push(pcm) ||
            sound.stats().pushes != suspended || !sound.pause(false) ||
            !sound.push(pcm) || sound.stats().pushes != suspended + 1)
            return 27;
    }
    if (!loss_at_each_cut()) return 31;
    if (!submission_during_pause()) return 32;
    if (!startup_without_device()) return 33;
    if (!submission_during_reopen()) return 34;
    SDL_Quit();
    std::cout << "SDL PCM queue ok\n";
    return 0;
}
