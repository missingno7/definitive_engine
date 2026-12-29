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
    return 0;
}
