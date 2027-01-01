#include <definitive/touch_layout.hpp>
#include <memory>
#include <stdexcept>

namespace def {
TouchLayout::TouchLayout(std::span<const Anchor> controls, std::span<const float> radii, int opacity,
                         std::span<const Anchor> stock, bool mirrored, std::span<const TouchShape> shapes)
    : area_{0, 0, 1, 1}, shapes_(shapes.begin(), shapes.end()), anchors_(controls.begin(), controls.end()),
      stock_anchors_(stock.empty() ? anchors_ : std::vector<Anchor>(stock.begin(), stock.end())),
      radii_(radii.begin(), radii.end()) {
    if (controls.size() != radii.size() || stock_anchors_.size() != controls.size())
        throw std::invalid_argument("invalid anchored controls");
    style_.opacity = std::clamp(opacity, 20, 100);
    stock_opacity_ = style_.opacity;
    style_.mirrored = mirrored;
}

touch::Circle TouchLayout::project_anchor(Anchor spot, float radius, Projection area) {
    const float unit = std::min(area.width, area.height);
    auto circle = touch::anchor({spot.x * unit / 1000.f, spot.y * unit / 1000.f,
                                std::min(radius * unit * spot.size / 100.f, .5f * unit)},
                                area.width, area.height, spot.right, spot.bottom);
    if (area.mirrored) circle.x = area.width - circle.x;
    return circle;
}

TouchLayout::Anchor TouchLayout::anchor_at(Anchor spot, float x, float y, Projection area) {
    if (area.mirrored) x = area.width - x;
    spot.right = x > .5f * area.width;
    spot.bottom = y > .5f * area.height;
    const float unit = std::max(1.f, std::min(area.width, area.height));
    const auto offset = [&](float distance) {
        return static_cast<std::uint16_t>(std::clamp(std::lround(1000.f * distance / unit), 0l, long(Anchor::kMost)));
    };
    spot.x = offset(spot.right ? area.width - x : x);
    spot.y = offset(spot.bottom ? area.height - y : y);
    return spot;
}

bool TouchLayout::move_anchor(std::size_t control, float x, float y, Projection area,
                              std::span<const bool> obstacles) {
    if (!editing_ || control >= draft_anchors_.size() || obstacles.size() != radii_.size()) return false;
    const auto point = touch::Circle{x, y, project_anchor(draft_anchors_[control], radii_[control], area).radius};
    auto candidate = std::optional(touch::clamp_inside(point, area.width, area.height));
    if (obstacles[control]) {
        std::vector<touch::Circle> circles;
        auto active = std::make_unique<bool[]>(obstacles.size());
        for (std::size_t i = 0; i < obstacles.size(); ++i) {
            circles.push_back(project_anchor(draft_anchors_[i], radii_[i], area));
            active[i] = obstacles[i] && i != control;
        }
        candidate = touch::slide(point, circles, {active.get(), obstacles.size()}, area.width, area.height,
                                 .004f * std::min(area.width, area.height));
    }
    if (!candidate) return false;
    draft_anchors_[control] = anchor_at(draft_anchors_[control], candidate->x, candidate->y, area);
    return true;
}

bool TouchLayout::arrange_anchors(std::span<const Anchor> controls, Projection area,
                                  std::span<const bool> obstacles) {
    if (!editing_ || controls.size() != radii_.size() || obstacles.size() != controls.size()) return false;
    std::vector<touch::Circle> circles;
    auto pushed = std::make_unique<bool[]>(controls.size());
    for (std::size_t i = 0; i < controls.size(); ++i)
        circles.push_back(project_anchor(controls[i], radii_[i], area));
    if (!touch::separate(circles, obstacles, area.width, area.height, .004f * std::min(area.width, area.height),
                         300, .25f, {pushed.get(), controls.size()}))
        return false;
    reset_anchors(controls);
    for (std::size_t i = 0; i < controls.size(); ++i)
        if (pushed[i]) draft_anchors_[i] = anchor_at(controls[i], circles[i].x, circles[i].y, area);
    return true;
}

void TouchLayout::reset_anchors(std::span<const Anchor> controls) {
    if (editing_ && controls.size() == radii_.size()) draft_anchors_.assign(controls.begin(), controls.end());
}
bool TouchLayout::restore_anchors(std::span<const Anchor> anchors, int opacity, bool fixed, bool mirrored) {
    if (editing_ || anchors.size() != radii_.size() || opacity < 20 || opacity > 100)
        return false;
    for (const auto& a : anchors)
        if (a.x > Anchor::kMost || a.y > Anchor::kMost || a.size < Anchor::kMinSize || a.size > Anchor::kMaxSize)
            return false;
    anchors_.assign(anchors.begin(), anchors.end());
    style_.opacity = opacity;
    style_.fixed_stick = fixed;
    style_.mirrored = mirrored;
    automatic_ = false;
    return true;
}
void TouchLayout::project(Box area) {
    if (area.w <= 0 || area.h <= 0 || std::int64_t(area.x) + area.w > INT32_MAX ||
        std::int64_t(area.y) + area.h > INT32_MAX)
        throw std::invalid_argument("invalid control projection");
    if (area != area_) lost();
    area_ = area;
}

Box TouchLayout::screen(std::size_t index) const {
    if (index >= size())
        throw std::out_of_range("control index");
    const auto c = project_anchor(anchors()[index], radii_[index], anchor_projection());
    const int d = std::clamp(int(std::lround(2 * c.radius)), 1, std::min(area_.w, area_.h));
    return {area_.x + std::clamp(int(c.x) - d / 2, 0, area_.w - d),
            area_.y + std::clamp(int(c.y) - d / 2, 0, area_.h - d), d, d};
}
std::optional<std::size_t> TouchLayout::screen_hit(int x, int y) const {
    if (kept_ && contains(*kept_, screen(*kept_), x, y)) return kept_;
    for (std::size_t i = 0; i < size(); ++i)
        if ((editing_ || !hidden(i)) && contains(i, screen(i), x, y))
            return i;
    return {};
}
bool TouchLayout::screen_grab(std::uint64_t id, int x, int y) {
    auto i = screen_hit(x, y);
    if (!editing_ || capture_.active() || !i || !capture_.acquire(id))
        return false;
    const auto c = project_anchor(anchors()[*i], radii_[*i], anchor_projection());
    drag_ = Drag{*i, x - area_.x - int(c.x), y - area_.y - int(c.y)};
    return true;
}

void TouchLayout::screen_move(std::uint64_t id, int x, int y) {
    if (!drag_ || !capture_.owns(id)) return;
    auto active = std::make_unique<bool[]>(size());
    for (std::size_t i = 0; i < size(); ++i) active[i] = !hidden(i);
    move_anchor(drag_->index, float(x - area_.x - drag_->dx), float(y - area_.y - drag_->dy),
                anchor_projection(), {active.get(), size()});
}

namespace {
touch::Circle circle(Box b) {
    return {float(b.x) + b.w * .5f, float(b.y) + b.h * .5f, std::min(b.w, b.h) * .5f};
}

} // namespace

bool TouchLayout::contains(std::size_t index, Box bounds, int x, int y) const {
    return shape(index) == TouchShape::box ? bounds.contains(x, y)
        : touch::contains(circle(bounds), float(x), float(y), 1.0f);
}

void TouchLayout::begin() {
    edit_changed_ = false;
    lost();
    draft_style_ = style_;
    draft_anchors_ = anchors_;
    editing_ = true;
}

void TouchLayout::reset() {
    lost();
    if (editing_) {
        draft_style_ = {stock_opacity_};
        draft_anchors_ = stock_anchors_;
    }
}

bool TouchLayout::reset(std::size_t control) {
    return editing_ && control < size() && edit_anchor(control, stock_anchors_[control]);
}

void TouchLayout::finish(bool apply) {
    lost();
    if (editing_ && apply) {
        const bool at_stock = draft_anchors_ == stock_anchors_ &&
            draft_style_.opacity == stock_opacity_ && !draft_style_.fixed_stick && !draft_style_.mirrored;
        edit_changed_ = draft_style_ != style_ || draft_anchors_ != anchors_ || automatic_ != at_stock;
        automatic_ = at_stock;
        style_ = draft_style_;
        anchors_ = draft_anchors_;
    }
    editing_ = false;
}

void TouchLayout::update_stock(std::span<const Anchor> stock) {
    const bool draft_at_stock = editing_ && draft_anchors_ == stock_anchors_;
    stock_anchors_.assign(stock.begin(), stock.end());
    if (automatic_) anchors_ = stock_anchors_;
    if (draft_at_stock) draft_anchors_ = stock_anchors_;
}

void TouchLayout::release(std::uint64_t id) {
    if (drag_ && capture_.release(id))
        lost();
}
void TouchLayout::set_opacity(int value) {
    if (editing_)
        draft_style_.opacity = std::clamp(value, 20, 100);
}
void TouchLayout::toggle(std::size_t i) {
    if (!editing_ || i >= size() || kept(i)) return;
    auto next = draft_anchors_[i];
    next.hidden = !next.hidden;
    edit_anchor(i, next);
}

void TouchLayout::mirror() {
    lost();
    if (editing_) draft_style_.mirrored = !draft_style_.mirrored;
}

bool TouchLayout::resize(std::size_t i, int percent) {
    if (!editing_ || i >= size() || percent < Anchor::kMinSize || percent > Anchor::kMaxSize) return false;
    auto next = draft_anchors_[i];
    next.size = static_cast<std::uint8_t>(percent);
    return edit_anchor(i, next);
}

bool TouchLayout::edit_anchor(std::size_t control, Anchor next) {
    auto proposed = draft_anchors_;
    proposed[control] = next;
    auto active = std::make_unique<bool[]>(size());
    for (std::size_t i = 0; i < size(); ++i) active[i] = !proposed[i].hidden || kept(i);
    return arrange_anchors(proposed, anchor_projection(), {active.get(), size()});
}
} // namespace def
