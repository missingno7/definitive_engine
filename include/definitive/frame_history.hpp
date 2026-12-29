#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <vector>

namespace def {
// Keep game time in its original type. Palette or HUD updates can publish
// another picture of the same simulation view without restarting its motion.
template <class Scene, class Time> class FrameHistory {
public:
    struct Record {
        Scene scene;
        Time shown_at{};
        Time view_at{};
    };
    struct Window {
        std::size_t index;
        std::size_t available;
        Time time;
    };

    explicit FrameHistory(std::size_t capacity) : records_(capacity) {
        if (!capacity)
            throw std::invalid_argument("empty frame history");
    }

    void reset() {
        head_ = count_ = 0;
        clear_ahead();
    }
    void clear_ahead() { predicted_ = false; }
    std::size_t size() const { return count_; }
    const Record& at(std::size_t i) const {
        if (i < count_)
            return records_[(head_ + i) % records_.size()];
        if (i == count_ && predicted_)
            return ahead_;
        throw std::out_of_range("frame history");
    }
    const Record* latest() const { return count_ ? &at(count_ - 1) : nullptr; }

    void predict(const Scene& scene, Time time, Time view_time) {
        ahead_.scene = scene;
        ahead_.shown_at = time;
        ahead_.view_at = view_time;
        predicted_ = true;
    }

    // A repeat may refresh metadata without changing either timestamp.
    template <class Repeat>
    void publish(const Scene& scene, Time time, Time view_time, Repeat refresh_repeat) {
        clear_ahead();
        if (count_ && time < latest()->shown_at) {
            reset();
            view_time = time;
        }
        if (count_ && refresh_repeat(records_[(head_ + count_ - 1) % records_.size()].scene, scene))
            return;
        if (count_ == records_.size()) {
            head_ = (head_ + 1) % records_.size();
            --count_;
        }
        auto& next = records_[(head_ + count_) % records_.size()];
        next.scene = scene;
        next.shown_at = time;
        next.view_at = view_time;
        ++count_;
    }

    void publish(const Scene& scene, Time time) {
        publish(scene, time, time, [](Scene&, const Scene&) { return false; });
    }

    // A prediction can only be the later endpoint. Never show it as a committed frame.
    std::optional<Window> select(Time now, Time target, bool allow_prediction) const {
        std::size_t n = count_;
        while (n && now < at(n - 1).shown_at)
            --n;
        if (!n)
            return std::nullopt;
        if (allow_prediction && predicted_ && n == count_ && now < ahead_.shown_at)
            ++n;
        const Time t = std::clamp(target, at(0).shown_at, now);
        std::size_t i = 0;
        while (i + 1 < n && !(t < at(i + 1).shown_at))
            ++i;
        return Window{i, n, t};
    }

private:
    std::vector<Record> records_;
    std::size_t head_ = 0, count_ = 0;
    Record ahead_;
    bool predicted_ = false;
};
} // namespace def
