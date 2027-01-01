#include <algorithm>
#include <cmath>
#include <definitive/framebuffer.hpp>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace def {
namespace {
using Wide = std::int64_t;
Wide right(Box b) { return Wide(b.x) + b.w; }
Wide bottom(Box b) { return Wide(b.y) + b.h; }
void validate_dimensions(Box out, int w, int h) {
    if (out.w <= 0 || out.h <= 0 || w <= 0 || h <= 0 || right(out) > INT32_MAX || bottom(out) > INT32_MAX)
        throw std::invalid_argument("invalid display dimensions");
}
} // namespace

bool Box::contains(int px, int py) const {
    return x <= px && px < right(*this) && y <= py && py < bottom(*this);
}

Box fit(Box out, int w, int h) {
    validate_dimensions(out, w, h);
    int width = int(std::min<Wide>(out.w, (Wide(out.h) * w + h / 2) / h));
    int height = int(std::min<Wide>(out.h, (Wide(out.w) * h + w / 2) / w));
    width = std::max(1, width);
    height = std::max(1, height);
    return {out.x + (out.w - width) / 2, out.y + (out.h - height) / 2, width, height};
}

std::optional<FramePoint> frame_point(Box picture, int width, int height, float x, float y) {
    return FrameBounds{float(picture.x), float(picture.y), float(picture.w), float(picture.h)}
        .point(width, height, x, y);
}

std::optional<FramePoint> FrameBounds::point(int width, int height, float px, float py) const {
    if (w <= 0 || h <= 0 || width <= 0 || height <= 0)
        return std::nullopt;
    FramePoint result{(px - x) * float(width) / w, (py - y) * float(height) / h};
    if (!std::isfinite(result.x) || !std::isfinite(result.y))
        return std::nullopt;
    return result;
}

Box fit_frame(Box out, int w, int h, double pixel_aspect, bool integer_scaling) {
    return fit_frame(out, w, h, pixel_aspect, integer_scaling ? FrameScale::integer : FrameScale::fit);
}

static std::pair<double, double> frame_size(Box out, int w, int h, double pixel_aspect, FrameScale mode) {
    validate_dimensions(out, w, h);
    const double width = w * pixel_aspect;
    if (!(width > 0) || !std::isfinite(width))
        throw std::invalid_argument("invalid pixel aspect");
    if (mode == FrameScale::stretch)
        return {out.w, out.h};
    if (mode != FrameScale::fit && mode != FrameScale::integer)
        throw std::invalid_argument("invalid frame scale");
    double scale = std::min(out.w / width, double(out.h) / h);
    if (mode == FrameScale::integer && scale >= 1.0)
        scale = std::floor(scale);
    return {width * scale, h * scale};
}

Box fit_frame(Box out, int w, int h, double pixel_aspect, FrameScale mode) {
    if (mode == FrameScale::fit && pixel_aspect == 1.0)
        return fit(out, w, h);
    auto [width, height] = frame_size(out, w, h, pixel_aspect, mode);
    const int fw = int(std::clamp(std::round(width), 1.0, double(out.w)));
    const int fh = int(std::clamp(std::round(height), 1.0, double(out.h)));
    return {out.x + (out.w - fw) / 2, out.y + (out.h - fh) / 2, fw, fh};
}

FrameBounds project_frame(Box out, int w, int h, double aspect, FrameScale mode, FrameAlignment alignment) {
    if (alignment == FrameAlignment::pixel) {
        auto r = fit_frame(out, w, h, aspect, mode);
        return {float(r.x), float(r.y), float(r.w), float(r.h)};
    }
    const auto [width, height] = frame_size(out, w, h, aspect, mode);
    const float fw = float(width), fh = float(height);
    return {float(out.x) + (float(out.w) - fw) / 2, float(out.y) + (float(out.h) - fh) / 2, fw, fh};
}

TouchLayout::TouchLayout(Box safe, std::vector<Box> controls, std::vector<TouchShape> shapes)
    : safe_(safe), area_(safe), defaults_(std::move(controls)), committed_(defaults_), shapes_(std::move(shapes)) {
    if (safe.w <= 0 || safe.h <= 0 || right(safe) > INT32_MAX || bottom(safe) > INT32_MAX)
        throw std::invalid_argument("invalid safe area");
    style_.items.resize(defaults_.size());
    if (shapes_.empty()) shapes_.resize(defaults_.size(), TouchShape::box);
    if (shapes_.size() != defaults_.size()) throw std::invalid_argument("invalid control shapes");
    for (std::size_t i = 0; i < defaults_.size(); ++i)
        if (!fits(i, defaults_[i]))
            throw std::invalid_argument("invalid control layout");
}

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
    if (editing_ || !anchored() || anchors.size() != radii_.size() || opacity < 20 || opacity > 100)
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
void TouchLayout::project(Box area, double max_scale) {
    if (area.w <= 0 || area.h <= 0 || right(area) > INT32_MAX || bottom(area) > INT32_MAX ||
        !std::isfinite(max_scale) || max_scale <= 0)
        throw std::invalid_argument("invalid control projection");
    const double s = radii_.empty() ? std::min({max_scale, double(area.w) / safe_.w, double(area.h) / safe_.h}) : 1;
    if (area != area_ || s != scale_)
        lost();
    area_ = area;
    scale_ = s;
}
Box TouchLayout::screen(std::size_t index) const {
    if (index >= size())
        throw std::out_of_range("control index");
    if (!radii_.empty()) {
        const auto c = project_anchor(anchors()[index], radii_[index], anchor_projection());
        const int d = std::clamp(int(std::lround(2 * c.radius)), 1, std::min(area_.w, area_.h));
        return {area_.x + std::clamp(int(c.x) - d / 2, 0, area_.w - d),
                area_.y + std::clamp(int(c.y) - d / 2, 0, area_.h - d), d, d};
    }
    auto b = boxes()[index];
    auto axis = [&](int origin, int available, int offset, int units, int extent) {
        double center = (offset + extent * 0.5) * available / units;
        double half = extent * scale_ * 0.5;
        int first = int(std::round(center - half));
        int last = int(std::round(center + half));
        return std::pair{origin + first, last - first};
    };
    auto [x, w] = axis(area_.x, area_.w, b.x - safe_.x, safe_.w, b.w);
    auto [y, h] = axis(area_.y, area_.h, b.y - safe_.y, safe_.h, b.h);
    if (kept(index)) {
        w = std::clamp(w, 1, area_.w);
        h = std::clamp(h, 1, area_.h);
        x = std::clamp(x, area_.x, area_.x + area_.w - w);
        y = std::clamp(y, area_.y, area_.y + area_.h - h);
    }
    return {x, y, w, h};
}
std::optional<std::size_t> TouchLayout::screen_hit(int x, int y) const {
    if (kept_ && contains(*kept_, screen(*kept_), x, y)) return kept_;
    for (std::size_t i = 0; i < size(); ++i)
        if ((editing_ || !hidden(i)) && contains(i, screen(i), x, y))
            return i;
    return {};
}
namespace {
int relative(int p, int start, int pixels, int units) {
    auto value = std::round((double(p) - start) * units / pixels);
    return int(std::clamp(value, 0.0, double(units - 1)));
}
} // namespace
bool TouchLayout::screen_grab(std::uint64_t id, int x, int y) {
    auto i = screen_hit(x, y);
    if (!editing_ || capture_.active() || !i || !capture_.acquire(id))
        return false;
    if (!radii_.empty()) {
        const auto c = project_anchor(anchors()[*i], radii_[*i], anchor_projection());
        drag_ = Drag{*i, x - area_.x - int(c.x), y - area_.y - int(c.y)};
        return true;
    }
    auto b = boxes()[*i];
    drag_ = Drag{*i, relative(x, area_.x, area_.w, safe_.w) - (b.x - safe_.x),
                 relative(y, area_.y, area_.h, safe_.h) - (b.y - safe_.y)};
    return true;
}
void TouchLayout::screen_move(std::uint64_t id, int x, int y) {
    if (!radii_.empty()) {
        if (drag_ && capture_.owns(id)) {
            auto active = std::make_unique<bool[]>(size());
            for (std::size_t i = 0; i < size(); ++i) active[i] = !hidden(i);
            move_anchor(drag_->index, float(x - area_.x - drag_->dx), float(y - area_.y - drag_->dy),
                        anchor_projection(), {active.get(), size()});
        }
        return;
    }
    move(id, safe_.x + relative(x, area_.x, area_.w, safe_.w),
         safe_.y + relative(y, area_.y, area_.h, safe_.h));
}

namespace {
touch::Circle circle(Box b) {
    return {float(b.x) + b.w * .5f, float(b.y) + b.h * .5f, std::min(b.w, b.h) * .5f};
}

bool collides(Box a, TouchShape sa, Box b, TouchShape sb) {
    if (a.x >= right(b) || b.x >= right(a) || a.y >= bottom(b) || b.y >= bottom(a)) return false;
    if (sa == TouchShape::box && sb == TouchShape::box) return true;
    if (sa == TouchShape::round && sb == TouchShape::round) return touch::overlaps(circle(a), circle(b));
    if (sb == TouchShape::round) std::swap(a, b);
    const auto c = circle(a);
    return std::hypot(c.x - std::clamp(c.x, float(b.x), float(right(b))),
                      c.y - std::clamp(c.y, float(b.y), float(bottom(b)))) < c.radius;
}
} // namespace

bool TouchLayout::contains(std::size_t index, Box bounds, int x, int y) const {
    return shape(index) == TouchShape::box ? bounds.contains(x, y)
        : touch::contains(circle(bounds), float(x), float(y), 1.0f);
}

bool TouchLayout::fits(std::size_t index, Box b) const {
    if (b.w <= 0 || b.h <= 0 || b.x < safe_.x || b.y < safe_.y || right(b) > right(safe_) ||
        bottom(b) > bottom(safe_))
        return false;
    auto list = boxes();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (i != index && collides(b, shape(index), list[i], shape(i)))
            return false;
    }
    return true;
}

std::optional<std::size_t> TouchLayout::hit(int x, int y) const {
    auto list = boxes();
    for (std::size_t i = 0; i < list.size(); ++i)
        if ((editing_ || !hidden(i)) && contains(i, list[i], x, y))
            return i;
    return {};
}

void TouchLayout::begin() {
    edit_changed_ = false;
    lost();
    draft_ = committed_;
    draft_style_ = style_;
    draft_anchors_ = anchors_;
    editing_ = true;
}

void TouchLayout::reset() {
    lost();
    if (editing_) {
        draft_ = defaults_;
        draft_style_ = {stock_opacity_, std::vector<Item>(defaults_.size())};
        draft_anchors_ = stock_anchors_;
    }
}

bool TouchLayout::reset(std::size_t control) {
    if (!radii_.empty()) return editing_ && control < size() && edit_anchor(control, stock_anchors_[control]);
    if (!editing_ || control >= draft_.size() || !fits(control, defaults_[control])) return false;
    lost();
    draft_[control] = defaults_[control];
    draft_style_.items[control] = {};
    return true;
}

void TouchLayout::finish(bool apply) {
    lost();
    if (editing_ && apply) {
        const bool at_stock = anchored() && draft_anchors_ == stock_anchors_ &&
            draft_style_.opacity == stock_opacity_ && !draft_style_.fixed_stick && !draft_style_.mirrored;
        const bool follows_stock = anchored() ? at_stock : automatic_ && draft_ == committed_ && draft_style_ == style_;
        edit_changed_ = draft_ != committed_ || draft_style_ != style_ || draft_anchors_ != anchors_ || automatic_ != follows_stock;
        automatic_ = follows_stock;
        committed_ = draft_;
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

bool TouchLayout::grab(std::uint64_t id, int x, int y) {
    if (!editing_ || capture_.active())
        return false;
    auto i = hit(x, y);
    if (!i || !capture_.acquire(id))
        return false;
    drag_ = Drag{*i, x - draft_[*i].x, y - draft_[*i].y};
    return true;
}

void TouchLayout::move(std::uint64_t id, int x, int y) {
    if (!drag_ || !capture_.owns(id))
        return;
    auto b = draft_[drag_->index];
    b.x = int(std::clamp<Wide>(Wide(x) - drag_->dx, safe_.x, right(safe_) - b.w));
    b.y = int(std::clamp<Wide>(Wide(y) - drag_->dy, safe_.y, bottom(safe_) - b.h));
    if (fits(drag_->index, b))
        draft_[drag_->index] = b;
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
    if (!radii_.empty() && editing_ && i < size() && !kept(i)) {
        auto next = draft_anchors_[i];
        next.hidden = !next.hidden;
        edit_anchor(i, next);
    }
    if (editing_ && i < draft_.size() && !kept(i))
        draft_style_.items[i].hidden = !draft_style_.items[i].hidden;
}
void TouchLayout::mirror(std::optional<std::pair<std::size_t, std::size_t>> pair) {
    lost();
    if (!editing_)
        return;
    draft_style_.mirrored = !draft_style_.mirrored;
    if (anchored()) return;
    if (pair) {
        auto [a, b] = *pair;
        if (defaults_.at(a).w != defaults_.at(b).w || defaults_.at(a).h != defaults_.at(b).h)
            throw std::invalid_argument("asymmetric button pair");
        std::swap(draft_[a], draft_[b]);
        std::swap(draft_style_.items[a].size, draft_style_.items[b].size);
    }
    for (auto& b : draft_)
        b.x = int(right(safe_) - (b.x - safe_.x) - b.w);
}
namespace {
int scaled(int size, int percent) {
    return int(std::clamp<Wide>((Wide(size) * percent + 50) / 100, 1, INT32_MAX));
}
} // namespace
bool TouchLayout::resize(std::size_t i, int size) {
    if (!radii_.empty()) {
        if (!editing_ || i >= this->size() || size < Anchor::kMinSize || size > Anchor::kMaxSize) return false;
        auto next = draft_anchors_[i];
        next.size = static_cast<std::uint8_t>(size);
        return edit_anchor(i, next);
    }
    if (!editing_ || i >= draft_.size() || size < 60 || size > 160)
        return false;
    lost();
    auto b = draft_[i];
    int w = scaled(defaults_[i].w, size), h = scaled(defaults_[i].h, size);
    if (w > safe_.w || h > safe_.h)
        return false;
    auto cx = Wide(b.x) + (b.w - w) / 2, cy = Wide(b.y) + (b.h - h) / 2;
    // First keep the center. If that collides, try anchoring one or both edges.
    for (auto x : {cx, Wide(b.x), right(b) - w})
        for (auto y : {cy, Wide(b.y), bottom(b) - h}) {
            Box next{int(std::clamp<Wide>(x, safe_.x, right(safe_) - w)),
                     int(std::clamp<Wide>(y, safe_.y, bottom(safe_) - h)), w, h};
            if (fits(i, next)) {
                draft_[i] = next;
                draft_style_.items[i].size = size;
                return true;
            }
        }
    return false;
}
bool TouchLayout::edit_anchor(std::size_t control, Anchor next) {
    auto proposed = draft_anchors_;
    proposed[control] = next;
    auto active = std::make_unique<bool[]>(size());
    for (std::size_t i = 0; i < size(); ++i) active[i] = !proposed[i].hidden || kept(i);
    return arrange_anchors(proposed, anchor_projection(), {active.get(), size()});
}
std::string TouchLayout::save() const {
    std::ostringstream result;
    result << "layout-v2 " << style_.opacity;
    for (std::size_t i = 0; i < committed_.size(); ++i) {
        auto b = committed_[i];
        result << ' ' << b.x << ' ' << b.y << ' ' << style_.items[i].size << ' '
               << int(style_.items[i].hidden);
    }
    return result.str();
}

bool TouchLayout::restore(std::string_view positions) {
    if (editing_ || positions.size() > 32 + 32 * defaults_.size())
        return false;
    std::istringstream input{std::string(positions)};
    std::string schema;
    if (!(input >> schema) || (schema != "layout-v1" && schema != "layout-v2"))
        return false;
    auto proposed = defaults_;
    Style style{70, std::vector<Item>(defaults_.size())};
    if (schema == "layout-v2" && (!(input >> style.opacity) || style.opacity < 20 || style.opacity > 100))
        return false;
    for (std::size_t i = 0; i < proposed.size(); ++i) {
        auto& b = proposed[i];
        if (!(input >> b.x >> b.y))
            return false;
        if (schema == "layout-v2") {
            auto& item = style.items[i];
            if (!(input >> item.size >> item.hidden) || item.size < 60 || item.size > 160)
                return false;
            b.w = scaled(b.w, item.size);
            b.h = scaled(b.h, item.size);
        }
    }
    if (input >> schema)
        return false;
    try {
        TouchLayout checked(safe_, std::move(proposed), shapes_);
        committed_ = std::move(checked.committed_);
        style_ = std::move(style);
        automatic_ = false;
        return true;
    } catch (const std::invalid_argument&) {
        return false;
    }
}
} // namespace def
