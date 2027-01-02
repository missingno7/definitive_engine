#include <definitive/audio_queue.hpp>
int main() {
    def::QueueStats stats;
    def::AudioQueue q(48000, 2880, 960);
    // The first KMS present took 87 ms on the Pi. Keep all 4176 produced frames.
    auto start = q.plan(0, 4176, false, stats);
    if (start.pad || start.drop || start.clear || stats.underruns)
        return 1;
    q.commit(start, 4176, stats);
    if (q.plan(0, 960, false, stats).pad != 1920 || stats.underruns != 1)
        return 2;
    if (q.plan(100, 800, false, stats).pad || q.plan(100, 800, true, stats).pad != 1980)
        return 3;
    auto clear = q.plan(48001, 800, false, stats);
    if (!clear.clear || clear.queued || clear.pad != 2080 || stats.clears != 1 || stats.underruns != 1)
        return 4;
    auto high = q.plan(8000, 800, false, stats);
    if (high.drop != 5920)
        return 5;
    for (int i = 0; i < 900; ++i)
        q.commit(high, 800, stats);
    if (stats.trim != 1000 || stats.queue_min || stats.queue_max != 48001)
        return 6;
    def::AudioQueue normal(48000, 2880, 960);
    if (normal.plan(0, 960, false, stats).pad != 2880)
        return 7;
    def::AudioQueue output(100, 2, 1);
    def::QueueStats written;
    std::vector<float> out;
    const float stereo[] = {1, -0.5f};
    const float mono[] = {0, 0, 1};
    output.write(0, stereo, 2, 4, .001f, out, written);
    if (out != std::vector<float>{0,0,0,0, 0,0,0,0, 1,-0.5f,0,0}) return 8;
    output.write(4, mono, 1, 2, .001f, out, written);
    if (out != std::vector<float>{0,0,1,1} || written.silence_dropped != 1) return 9;
    output.write(2, stereo, 2, 1, .001f, out, written);
    if (out != std::vector<float>{0.25f} || written.frames_out != 6) return 10;
    output.write(2, stereo, 2, 2, .001f, out, written, false, 1);
    if (!out.empty() || written.frames_out != 8 || written.silence_inserted != 2) return 11;
    if (!output.write(101, stereo, 2, 2, .001f, out, written) || written.clears != 1) return 12;

    constexpr auto max = std::numeric_limits<std::size_t>::max();
    def::AudioQueue large(max, max / 2, 1);
    def::QueueStats large_stats;
    large.plan(0, 0, true, large_stats);
    if (large.plan(max, max, true, large_stats).drop != max) return 13;
    def::AudioQueue oversized_target(max, max - 1, 0);
    oversized_target.plan(0, 0, true, large_stats);
    if (oversized_target.plan(max - 1, 1, false, large_stats).drop ||
        oversized_target.plan(max, max, false, large_stats).drop != max ||
        oversized_target.standby_budget(max / 2) != max)
        return 14;
    return 0;
}
