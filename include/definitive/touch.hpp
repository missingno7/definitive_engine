#pragma once

#include <cstdint>
#include <optional>

namespace def {

enum class PointerPhase { down, move, up, cancel };

struct PointerSample {
    using Phase = PointerPhase;
    Phase phase = Phase::down;
    std::uint64_t id{};
    float x{}, y{};
    bool finger{};
};

// Own one active pointer gesture. Hosts keep the gesture owner across move and
// release events so another finger cannot complete or cancel the first one.
class PointerCapture {
public:
    bool acquire(std::uint64_t id, bool finger = false) {
        if (owner_)
            return false;
        owner_ = id;
        finger_ = finger;
        return true;
    }
    bool owns(std::uint64_t id, bool finger = false) const {
        return owner_ && *owner_ == id && finger_ == finger;
    }
    bool release(std::uint64_t id, bool finger = false) {
        if (!owns(id, finger))
            return false;
        owner_.reset();
        return true;
    }
    void cancel() { owner_.reset(); }
    bool active() const { return owner_.has_value(); }

private:
    std::optional<std::uint64_t> owner_;
    bool finger_{};
};

} // namespace def
