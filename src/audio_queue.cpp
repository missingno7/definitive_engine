#include <definitive/audio_queue.hpp>
#include <limits>

namespace def {
bool AudioQueue::write(std::size_t queued, std::span<const float> pcm, int source_channels,
                       int output_channels, float silence, std::vector<float>& out, QueueStats& stats,
                       bool audible, std::size_t skipped) {
    if (source_channels < 1 || output_channels < 1 ||
        (source_channels > 2 && source_channels != output_channels) ||
        pcm.size() % static_cast<std::size_t>(source_channels) ||
        (skipped && (audible || pcm.empty() || skipped > standby_budget(queued))))
        throw std::invalid_argument("invalid queued PCM block");
    out.clear();
    if (pcm.empty()) return false;
    const auto stride = static_cast<std::size_t>(source_channels);
    const auto lanes = static_cast<std::size_t>(output_channels);
    const auto count = pcm.size() / stride;
    if (skipped > max_frames - count)
        throw std::length_error("queued PCM interval too large");
    const auto peak = [stride](std::span<const float> frame) {
        float level = 0;
        for (const auto sample : frame.first(stride)) {
            if (!std::isfinite(sample))
                return std::numeric_limits<float>::infinity();
            level = std::max(level, std::fabs(sample));
        }
        return level;
    };
    const auto p = plan(queued, skipped + count,
                        previous_peak_ < silence && peak(pcm) < silence, stats);
    if (p.pad > max_frames - skipped - count ||
        (audible && p.pad + count > out.max_size() / lanes))
        throw std::length_error("queued PCM output too large");
    if (audible) {
        out.reserve((p.pad + count) * lanes);
        out.resize(p.pad * lanes, 0.0f);
    }
    if (p.pad) previous_peak_ = 0;
    stats.silence_inserted += p.pad;
    if (stride == lanes && (!p.drop || silence <= 0)) {
        if (audible)
            out.insert(out.end(), pcm.begin(), pcm.end());
        previous_peak_ = peak(pcm.last(stride));
        const auto emitted = p.pad + skipped + count;
        stats.frames_out += emitted;
        commit(p, emitted, stats);
        return p.clear;
    }
    auto drop = p.drop;
    auto emitted = p.pad + skipped;
    for (std::size_t i = 0; i < pcm.size(); i += stride) {
        const float l = pcm[i], r = pcm[i + stride - 1];
        const auto level = peak(pcm.subspan(i));
        if (drop && level < silence && previous_peak_ < silence) {
            --drop;
            ++stats.silence_dropped;
            continue;
        }
        if (audible) {
            if (stride == lanes) {
                const auto frame = pcm.subspan(i, stride);
                out.insert(out.end(), frame.begin(), frame.end());
            } else if (stride == 1) {
                for (std::size_t c = 0; c < lanes; ++c) out.push_back(l);
            } else if (lanes == 1) {
                out.push_back(0.5f * (l + r));
            } else {
                out.push_back(l);
                out.push_back(r);
                for (std::size_t c = 2; c < lanes; ++c) out.push_back(0);
            }
        }
        previous_peak_ = level;
        ++emitted;
    }
    stats.frames_out += emitted;
    commit(p, emitted, stats);
    return p.clear;
}
} // namespace def
