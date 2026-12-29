#pragma once

#include <cstdint>
#include <optional>

namespace def {

// Own one active pointer gesture. Hosts keep the gesture owner across move and
// release events so another finger cannot complete or cancel the first one.
class PointerCapture {
public:
    bool acquire(std::uint64_t id) {
        if (owner_)
            return false;
        owner_ = id;
        return true;
    }
    bool owns(std::uint64_t id) const { return owner_ && *owner_ == id; }
    bool release(std::uint64_t id) {
        if (!owns(id))
            return false;
        owner_.reset();
        return true;
    }
    void cancel() { owner_.reset(); }
    bool active() const { return owner_.has_value(); }

private:
    std::optional<std::uint64_t> owner_;
};

} // namespace def
