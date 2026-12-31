#pragma once
#include "bitmap_menu.hpp"

namespace def {
enum class BindingDevice { keyboard, gamepad };

// A timed capture closes after a rejected input. An untimed capture keeps
// waiting, and input from the other device leaves it alone.
template <class Id> class BindingEditor {
    std::optional<Id> target_;
    BindingDevice device_{};
    std::int64_t remaining_{};
    bool timed_{};
    std::string note_;

public:
    std::size_t slot{};
    bool waiting() const { return target_.has_value(); }
    std::optional<Id> target() const { return target_; }
    const std::string& note() const { return note_; }
    void start(Id id, BindingDevice device, std::int64_t timeout_ns = 0) {
        target_ = id;
        device_ = device;
        remaining_ = timeout_ns;
        timed_ = timeout_ns > 0;
        note_.clear();
    }
    void cancel() { target_.reset(); note_.clear(); }
    void tick(std::int64_t elapsed_ns) {
        if (waiting() && timed_ && (remaining_ -= elapsed_ns) <= 0) cancel();
    }
    template <class Apply> std::optional<Id> input(BindingDevice device, Apply apply) {
        if (!waiting() || (!timed_ && device != device_)) return {};
        const Id id = *target_;
        note_ = device == device_ ? apply(id, slot)
            : device_ == BindingDevice::keyboard ? "This page is for the keyboard" : "This page is for the gamepad's buttons";
        const bool changed = note_.empty();
        if (changed || timed_) target_.reset();
        return changed ? std::optional(id) : std::nullopt;
    }
    Box draw_prompt(Canvas8& canvas, std::string_view action) const;
};

Box binding_prompt(Canvas8&, std::string_view action, BindingDevice, std::size_t slot, std::int64_t remaining);
void binding_columns(Canvas8&, Box);
int binding_row(Canvas8&, Box, std::string_view label, std::span<const std::string> values,
                int selected_slot = -1, bool waiting = false);

template <class Id> Box BindingEditor<Id>::draw_prompt(Canvas8& canvas, std::string_view action) const {
    return binding_prompt(canvas, action, device_, slot, remaining_);
}
} // namespace def
