#include <algorithm>
#include <cmath>
#include <definitive/media.hpp>
#include <stdexcept>
#include <utility>

namespace def {
namespace {
std::size_t area(int w, int h) {
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192)
        throw std::invalid_argument("invalid dimensions");
    return std::size_t(w) * h;
}
void check_alpha(std::span<const Color> colors) {
    for (auto c : colors)
        if (c.a != 0 && c.a != 255)
            throw std::invalid_argument("expected cutout alpha");
}
} // namespace

Image::Image(int w, int h, std::vector<Color> rgba) : w_(w), h_(h), colors_(std::move(rgba)) {
    if (area(w, h) != colors_.size())
        throw std::invalid_argument("wrong RGBA length");
    check_alpha(colors_);
}

Image::Image(int w, int h, std::vector<std::uint8_t> indices, std::vector<Color> palette)
    : w_(w), h_(h), colors_(std::move(palette)), indices_(std::move(indices)) {
    if (area(w, h) != indices_.size())
        throw std::invalid_argument("wrong index count");
    if (colors_.empty() || colors_.size() > 256)
        throw std::invalid_argument("invalid palette size");
    for (auto i : indices_)
        if (i >= colors_.size())
            throw std::invalid_argument("palette index overflow");
    check_alpha(colors_);
}

Color Image::pixel(int x, int y) const {
    if (x < 0 || y < 0 || x >= w_ || y >= h_)
        throw std::out_of_range("pixel");
    auto i = std::size_t(y) * w_ + x;
    return colors_[indices_.empty() ? i : indices_[i]];
}

void draw(std::span<Color> target, int width, int height, int scale, std::span<const Draw> list) {
    if (area(width, height) != target.size() || scale < 1 || scale > 64)
        throw std::invalid_argument("invalid render target");
    for (const auto& [sprite, x, y] : list) {
        const auto& [image, w, h, px, py] = sprite;
        if (!image)
            throw std::invalid_argument("missing image");
        area(w, h);
        const auto left = (std::int64_t(x) - px) * scale;
        const auto top = (std::int64_t(y) - py) * scale;
        const auto right = std::min<std::int64_t>(width, left + w * scale);
        const auto bottom = std::min<std::int64_t>(height, top + h * scale);
        for (auto j = std::max<std::int64_t>(0, top); j < bottom; ++j) {
            int v = int((j - top) * image->height() / (h * scale));
            for (auto i = std::max<std::int64_t>(0, left); i < right; ++i) {
                int u = int((i - left) * image->width() / (w * scale));
                auto c = image->pixel(u, v);
                if (c.a)
                    target[j * width + i] = c;
            }
        }
    }
}

void Mixer::play(Sample mono, float gain, float pan) {
    if (!mono || mono->empty() || !std::isfinite(gain) || gain < 0 || !std::isfinite(pan) ||
        std::abs(pan) > 1)
        throw std::invalid_argument("invalid voice");
    // Linear balance. Center sends unity gain to both channels.
    voices_.push_back({std::move(mono), gain * std::min(1.f, 1 - pan), gain * std::min(1.f, 1 + pan)});
}

void Mixer::mix(std::span<Stereo> output) {
    std::fill(output.begin(), output.end(), Stereo{});
    for (auto& v : voices_) {
        auto count = std::min(output.size(), v.sample->size() - v.cursor);
        for (auto& out : output.first(count)) {
            const float s = (*v.sample)[v.cursor++];
            out.left += s * v.left;
            out.right += s * v.right;
        }
    }
    std::erase_if(voices_, [](const Voice& v) { return v.cursor == v.sample->size(); });
    for (auto& s : output) {
        s.left = std::clamp(s.left, -1.f, 1.f);
        s.right = std::clamp(s.right, -1.f, 1.f);
    }
}
} // namespace def
