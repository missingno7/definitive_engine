#include <definitive/touch_layout.hpp>
#include <memory>
#include <stdexcept>

namespace def {
namespace {
touch::Circle circle(Box b) {
    return {float(b.x) + b.w * .5f, float(b.y) + b.h * .5f, std::min(b.w, b.h) * .5f};
}

bool overlaps(Box a, TouchShape a_shape, Box b, TouchShape b_shape) {
    if (!a.w || !b.w || a.x >= b.x + b.w || b.x >= a.x + a.w ||
        a.y >= b.y + b.h || b.y >= a.y + a.h) return false;
    if (a_shape == TouchShape::box && b_shape == TouchShape::box) return true;
    if (a_shape == TouchShape::box) std::swap(a, b);
    const auto c = circle(a);
    const float limit = c.radius + (a_shape == b_shape ? circle(b).radius : 0.f);
    const float x = a_shape == b_shape ? circle(b).x : std::clamp(c.x, float(b.x), float(b.x + b.w));
    const float y = a_shape == b_shape ? circle(b).y : std::clamp(c.y, float(b.y), float(b.y + b.h));
    const float dx = c.x - x, dy = c.y - y;
    return dx * dx + dy * dy < limit * limit;
}
}

TouchLayout::TouchLayout(std::span<const Anchor> controls, std::span<const float> radii, int opacity,
                         std::span<const Anchor> stock, bool mirrored, std::span<const TouchShape> shapes)
    : area_{0, 0, 1, 1}, shapes_(shapes.begin(), shapes.end()), anchors_(controls.begin(), controls.end()),
      stock_anchors_(stock.empty() ? anchors_ : std::vector<Anchor>(stock.begin(), stock.end())),
      radii_(radii.begin(), radii.end()) {
    if (controls.size() != radii.size() || stock_anchors_.size() != controls.size() ||
        (!shapes.empty() && shapes.size() != controls.size()) ||
        std::ranges::any_of(radii, [](float radius) { return !std::isfinite(radius) || radius < 0; }))
        throw std::invalid_argument("invalid anchored controls");
    style_.opacity = std::clamp(opacity, 20, 100);
    stock_opacity_ = style_.opacity;
    style_.mirrored = mirrored;
    update_screen();
}

touch::Circle TouchLayout::project_anchor(Anchor spot, float radius, Projection area) {
    const float unit = std::min(area.width, area.height);
    const float scaled = spot.size ? std::min(radius * unit * spot.size / 100.f, .5f * unit) : 0.f;
    auto circle = touch::anchor({spot.x * unit / 1000.f, spot.y * unit / 1000.f,
                                scaled},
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
    update_screen();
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
    draft_anchors_.assign(controls.begin(), controls.end());
    for (std::size_t i = 0; i < controls.size(); ++i)
        if (pushed[i]) draft_anchors_[i] = anchor_at(controls[i], circles[i].x, circles[i].y, area);
    update_screen();
    return true;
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
    update_screen();
    return true;
}
void TouchLayout::project(Box area) {
    if (area.w <= 0 || area.h <= 0 || std::int64_t(area.x) + area.w > INT32_MAX ||
        std::int64_t(area.y) + area.h > INT32_MAX)
        throw std::invalid_argument("invalid control projection");
    if (area == area_) return;
    lost();
    area_ = area;
    update_screen();
}

Box TouchLayout::screen(std::size_t index) const {
    return screens_.at(index);
}
void TouchLayout::update_screen() {
    using Pixel = std::int64_t;
    std::vector<Box> wanted(size());
    std::vector<std::size_t> order;
    if (kept_) order.push_back(*kept_);
    for (std::size_t i = 0; i < size(); ++i) {
        const auto c = project_anchor(anchors()[i], radii_[i], anchor_projection());
        const auto d = int(std::clamp<Pixel>(std::llround(2 * c.radius), 1, std::min(area_.w, area_.h)));
        const auto x = int(std::clamp<Pixel>(Pixel(c.x) - d / 2, 0, area_.w - d));
        const auto y = int(std::clamp<Pixel>(Pixel(c.y) - d / 2, 0, area_.h - d));
        wanted[i] = {area_.x + x, area_.y + y, d, d};
        if (!kept(i)) order.push_back(i);
    }
    screens_.assign(size(), {});
    for (const auto i : order) {
        const auto w = wanted[i];
        std::vector<Pixel> xs{w.x}, ys{w.y};
        for (const auto b : screens_) if (b.w) {
            xs.insert(xs.end(), {Pixel(b.x) - w.w, Pixel(b.x) + b.w});
            ys.insert(ys.end(), {Pixel(b.y) - w.h, Pixel(b.y) + b.h});
        }
        double distance = std::numeric_limits<double>::max();
        for (auto x : xs) for (auto y : ys) {
            if (x < area_.x || y < area_.y || x > area_.x + area_.w - w.w || y > area_.y + area_.h - w.h)
                continue;
            const double dx = double(x) - w.x, dy = double(y) - w.y, d = dx * dx + dy * dy;
            if (d >= distance) continue;
            const Box candidate{int(x), int(y), w.w, w.h};
            bool occupied = false;
            for (std::size_t j = 0; j < screens_.size() && !occupied; ++j)
                occupied = overlaps(candidate, shape(i), screens_[j], shape(j));
            if (occupied) continue;
            distance = d;
            screens_[i] = candidate;
        }
        if (!screens_[i].w) break;
    }
    if (std::ranges::all_of(screens_, [](Box b) { return b.w > 0; })) return;

    // A dense or tiny viewport can need smaller controls. Use the largest
    // square cells that fit everyone and keep the nearest available cell.
    screens_.assign(size(), {});
    int lo = 1, hi = std::min(area_.w, area_.h);
    while (lo < hi) {
        const int mid = lo + (hi - lo + 1) / 2;
        if (std::int64_t(area_.w / mid) * (area_.h / mid) >= std::ssize(order)) lo = mid;
        else hi = mid - 1;
    }
    const int cols = area_.w / lo, rows = area_.h / lo;
    const int reach = static_cast<int>(order.size());
    std::vector<std::pair<int, int>> used;
    for (const auto i : order) {
        const auto w = wanted[i];
        const int cx = (w.x - area_.x + w.w / 2) / lo, cy = (w.y - area_.y + w.h / 2) / lo;
        std::pair<int, int> best{};
        double distance = std::numeric_limits<double>::max();
        for (int y = std::max(0, cy - reach); y < std::min(rows, cy + reach + 1); ++y)
            for (int x = std::max(0, cx - reach); x < std::min(cols, cx + reach + 1); ++x) {
                const double dx = double(x) - cx, dy = double(y) - cy, d = dx * dx + dy * dy;
                if (d < distance && std::ranges::find(used, std::pair{x, y}) == used.end()) {
                    best = {x, y};
                    distance = d;
                }
            }
        if (distance == std::numeric_limits<double>::max()) break;
        const int side = std::min(lo, w.w);
        const int pad = (lo - side) / 2;
        screens_[i] = {area_.x + best.first * lo + pad, area_.y + best.second * lo + pad, side, side};
        used.push_back(best);
    }
}
std::optional<std::size_t> TouchLayout::screen_hit(int x, int y) const {
    if (kept_ && contains(*kept_, screen(*kept_), x, y)) return kept_;
    std::optional<std::size_t> nearest;
    double distance = std::numeric_limits<double>::max();
    for (std::size_t i = 0; i < size(); ++i) {
        const auto b = screen(i);
        if (!b.w || (!editing_ && hidden(i)) || !contains(i, b, x, y)) continue;
        const double dx = double(x) - b.x - b.w * .5, dy = double(y) - b.y - b.h * .5;
        const auto d = dx * dx + dy * dy;
        if (d < distance) { distance = d; nearest = i; }
    }
    return nearest;
}
bool TouchLayout::screen_grab(std::uint64_t id, int x, int y) {
    auto i = screen_hit(x, y);
    if (!editing_ || capture_.active() || !i || !capture_.acquire(id))
        return false;
    const auto b = screen(*i);
    drag_ = Drag{*i, std::int64_t(x) - b.x - b.w / 2, std::int64_t(y) - b.y - b.h / 2};
    return true;
}

void TouchLayout::screen_move(std::uint64_t id, int x, int y) {
    if (!drag_ || !capture_.owns(id)) return;
    auto active = std::make_unique<bool[]>(size());
    for (std::size_t i = 0; i < size(); ++i) active[i] = !hidden(i);
    move_anchor(drag_->index, float(std::int64_t(x) - area_.x - drag_->dx),
                float(std::int64_t(y) - area_.y - drag_->dy),
                anchor_projection(), {active.get(), size()});
}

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
        update_screen();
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
    update_screen();
}

void TouchLayout::update_stock(std::span<const Anchor> stock) {
    if (stock.size() != size())
        throw std::invalid_argument("invalid stock controls");
    const bool draft_at_stock = editing_ && draft_anchors_ == stock_anchors_;
    stock_anchors_.assign(stock.begin(), stock.end());
    if (automatic_) anchors_ = stock_anchors_;
    if (draft_at_stock) draft_anchors_ = stock_anchors_;
    update_screen();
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
    if (editing_) {
        draft_style_.mirrored = !draft_style_.mirrored;
        update_screen();
    }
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
