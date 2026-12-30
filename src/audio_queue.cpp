#include <definitive/audio_queue.hpp>

namespace def {
bool AudioQueue::write(std::size_t queued, std::span<const float> pcm, int source_channels,
                       int output_channels, float silence, std::vector<float>& out, QueueStats& stats,
                       bool audible, std::size_t skipped) {
    if ((source_channels != 1 && source_channels != 2) || output_channels < 1 ||
        (source_channels == 2 && pcm.size() % 2) ||
        (skipped && (audible || pcm.empty() || skipped > standby_budget(queued))))
        throw std::invalid_argument("invalid queued PCM block");
    out.clear();
    if (pcm.empty()) return false;
    const auto stride = static_cast<std::size_t>(source_channels);
    const auto lanes = static_cast<std::size_t>(output_channels);
    const auto count = pcm.size() / stride;
    const auto quiet = [silence](float l, float r) {
        return std::fabs(l) < silence && std::fabs(r) < silence;
    };
    const auto p = plan(queued, skipped + count,
                        quiet(previous_l_, previous_r_) && quiet(pcm[0], pcm[stride - 1]), stats);
    if (audible) {
        out.reserve((p.pad + count) * lanes);
        out.resize(p.pad * lanes, 0.0f);
    }
    if (p.pad) previous_l_ = previous_r_ = 0;
    stats.silence_inserted += p.pad;
    auto drop = p.drop;
    auto emitted = p.pad + skipped;
    for (std::size_t i = 0; i < pcm.size(); i += stride) {
        const float l = pcm[i], r = pcm[i + stride - 1];
        if (drop && quiet(l, r) && quiet(previous_l_, previous_r_)) {
            --drop;
            ++stats.silence_dropped;
            continue;
        }
        if (audible) {
            if (stride == 1) {
                for (std::size_t c = 0; c < lanes; ++c) out.push_back(l);
            } else if (lanes == 1) {
                out.push_back(0.5f * (l + r));
            } else {
                out.push_back(l);
                out.push_back(r);
                for (std::size_t c = 2; c < lanes; ++c) out.push_back(0);
            }
        }
        previous_l_ = l;
        previous_r_ = r;
        ++emitted;
    }
    stats.frames_out += emitted;
    commit(p, emitted, stats);
    return p.clear;
}
} // namespace def
