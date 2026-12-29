#include <algorithm>
#include <definitive/overlay.hpp>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace def {
namespace {
using Wide = std::int64_t;
Wide right(Box b) { return Wide(b.x) + b.w; }
Wide bottom(Box b) { return Wide(b.y) + b.h; }
} // namespace

bool Box::contains(int px, int py) const {
    return x <= px && px < right(*this) && y <= py && py < bottom(*this);
}

TouchLayout::TouchLayout(Box safe, std::vector<Box> controls)
    : safe_(safe), defaults_(std::move(controls)), committed_(defaults_) {
    if (safe.w <= 0 || safe.h <= 0 || right(safe) > INT32_MAX || bottom(safe) > INT32_MAX)
        throw std::invalid_argument("invalid safe area");
    for (std::size_t i = 0; i < defaults_.size(); ++i)
        if (!fits(i, defaults_[i]))
            throw std::invalid_argument("invalid control layout");
}

bool TouchLayout::fits(std::size_t index, Box b) const {
    if (b.w <= 0 || b.h <= 0 || b.x < safe_.x || b.y < safe_.y || right(b) > right(safe_) ||
        bottom(b) > bottom(safe_))
        return false;
    auto list = boxes();
    for (std::size_t i = 0; i < list.size(); ++i) {
        auto other = list[i];
        if (i != index && b.x < right(other) && other.x < right(b) && b.y < bottom(other) &&
            other.y < bottom(b))
            return false;
    }
    return true;
}

std::optional<std::size_t> TouchLayout::hit(int x, int y) const {
    auto list = boxes();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].contains(x, y))
            return i;
    return {};
}

void TouchLayout::begin() {
    lost();
    draft_ = committed_;
    editing_ = true;
}

void TouchLayout::reset() {
    lost();
    if (editing_)
        draft_ = defaults_;
}

void TouchLayout::finish(bool apply) {
    lost();
    if (editing_ && apply)
        committed_ = draft_;
    editing_ = false;
}

bool TouchLayout::grab(std::uint64_t id, int x, int y) {
    if (!editing_ || drag_)
        return false;
    auto i = hit(x, y);
    if (!i)
        return false;
    drag_ = Drag{id, *i, x - draft_[*i].x, y - draft_[*i].y};
    return true;
}

void TouchLayout::move(std::uint64_t id, int x, int y) {
    if (!drag_ || drag_->id != id)
        return;
    auto b = draft_[drag_->index];
    b.x = int(std::clamp<Wide>(Wide(x) - drag_->dx, safe_.x, right(safe_) - b.w));
    b.y = int(std::clamp<Wide>(Wide(y) - drag_->dy, safe_.y, bottom(safe_) - b.h));
    if (fits(drag_->index, b))
        draft_[drag_->index] = b;
}

void TouchLayout::release(std::uint64_t id) {
    if (drag_ && drag_->id == id)
        lost();
}
std::string TouchLayout::save() const {
    std::string result = "layout-v1";
    for (auto b : committed_) {
        result.push_back(' ');
        result += std::to_string(b.x);
        result.push_back(' ');
        result += std::to_string(b.y);
    }
    return result;
}

bool TouchLayout::restore(std::string_view positions) {
    if (editing_ || positions.size() > 32 + 32 * defaults_.size())
        return false;
    std::istringstream input{std::string(positions)};
    std::string schema;
    if (!(input >> schema) || schema != "layout-v1")
        return false;
    auto proposed = defaults_;
    for (auto& b : proposed)
        if (!(input >> b.x >> b.y))
            return false;
    if (input >> schema)
        return false;
    try {
        TouchLayout checked(safe_, std::move(proposed));
        committed_ = std::move(checked.committed_);
        return true;
    } catch (const std::invalid_argument&) {
        return false;
    }
}
} // namespace def
