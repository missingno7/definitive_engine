#pragma once

#include <utility>

namespace def {

// Coalesce edges until the next input read. The caller chooses its read point
// and clears stale presses on its own clock or when the input context changes.
template<class Mask> class PressLatch {
public:
    void remember(Mask pressed) { pending_ |= pressed; }
    Mask pending() const { return pending_; }
    Mask take() { return std::exchange(pending_, Mask{}); }
    void clear() { pending_ = {}; }

private:
    Mask pending_{};
};

} // namespace def
