#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace def {
struct QueueStats {
    std::uint64_t underruns{}, clears{}, pumps_measured{};
    std::size_t queue_min{}, queue_max{};
    int trim{}, trim_min{}, trim_max{};
    std::uint64_t frames_out{}, silence_inserted{}, silence_dropped{};
};

// All amounts are PCM frames. Only the producer can decide which samples are
// silent enough to remove. A discontinuity beyond one second requests a clear.
struct QueuePlan {
    std::size_t queued{}, pad{}, drop{};
    bool clear{};
};

class AudioQueue {
    std::size_t rate_, target_, period_;
    double average_;
    bool started_{};
    float previous_peak_{};

public:
    static constexpr int max_trim_ppm = 1000;
    AudioQueue(std::size_t rate, std::size_t target, std::size_t period)
        : rate_(rate), target_(target), period_(period), average_(static_cast<double>(target)) {
        if (!rate || target > rate || period > rate)
            throw std::invalid_argument("invalid PCM queue");
    }
    bool started() const { return started_; }
    std::size_t target() const { return target_; }
    void reset() { *this = AudioQueue(rate_, target_, period_); }
    // A standby producer may skip synthesis only within this budget.
    // It still supplies the last frame for the next silence junction.
    std::size_t standby_budget(std::size_t queued) const {
        return started_ && queued >= target_ / 2 && queued < 2 * target_ ? 2 * target_ - queued : 0;
    }

    // One controller per producer. Mono fills all lanes, stereo uses the
    // front pair or folds to mono. Equal channel counts preserve all lanes.
    // Returns whether to clear the device. A zero threshold disables quiet edits.
    bool write(std::size_t queued, std::span<const float> pcm, int source_channels,
               int output_channels, float silence, std::vector<float>& out, QueueStats& stats,
               bool audible = true, std::size_t skipped = 0);
    QueuePlan plan(std::size_t queued, std::size_t produced, bool quiet, QueueStats& stats) {
        QueuePlan p{queued};
        if (!started_) {
            started_ = true;
            // A slow first present can already have produced an entire queue.
            // Shorten the startup silence only, never the first block of sound.
            const auto extra = produced - std::min(produced, period_);
            p.pad = target_ - std::min(extra, target_);
            return p;
        }
        const bool first = stats.pumps_measured++ == 0;
        stats.queue_min = first ? queued : std::min(stats.queue_min, queued);
        stats.queue_max = first ? queued : std::max(stats.queue_max, queued);
        if (queued > rate_) {
            p.clear = true;
            ++stats.clears;
            p.queued = 0;
        }
        if (!p.queued) {
            if (!p.clear)
                ++stats.underruns;
            p.pad = target_ - std::min(produced, target_);
        } else if (p.queued + produced < target_ / 2 && quiet) {
            p.pad = target_ - p.queued - produced;
        } else if (p.queued + produced > 2 * target_) {
            p.drop = p.queued + produced - target_;
        }
        return p;
    }
    // Two-second averaging, 20 ppm per millisecond of error. Positive trim
    // means produce fewer frames. The simulation clock is never adjusted.
    void commit(QueuePlan plan, std::size_t emitted, QueueStats& stats) {
        const double rate = static_cast<double>(rate_);
        const double weight = std::min(1.0, static_cast<double>(emitted) / (2.0 * rate));
        average_ += weight * (static_cast<double>(plan.queued + emitted) - average_);
        const double error_ms = (average_ - static_cast<double>(target_)) * 1000.0 / rate;
        stats.trim = static_cast<int>(
            std::lround(std::clamp(error_ms * 20.0, -1.0 * max_trim_ppm, 1.0 * max_trim_ppm)));
        stats.trim_min = std::min(stats.trim_min, stats.trim);
        stats.trim_max = std::max(stats.trim_max, stats.trim);
    }
};
} // namespace def
