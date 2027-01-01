#include <algorithm>
#include <array>
#include <cmath>
#include <definitive/media.hpp>
#include <definitive/spatial.hpp>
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
Color over(Color src, Color dst) {
    if (src.a == 255 || !dst.a)
        return src;
    const int front = src.a * 255;
    const int back = (255 - src.a) * dst.a;
    const int sum = front + back;
    const auto channel = [&](int s, int d) { return std::uint8_t((s * front + d * back + sum / 2) / sum); };
    return {channel(src.r, dst.r), channel(src.g, dst.g), channel(src.b, dst.b), std::uint8_t((sum + 127) / 255)};
}
} // namespace

Image::Image(int w, int h, std::vector<Color> rgba) : w_(w), h_(h), colors_(std::move(rgba)) {
    if (area(w, h) != colors_.size())
        throw std::invalid_argument("wrong RGBA length");
}

Image::Image(int w, int h, std::vector<std::uint8_t> indices, std::vector<Color> palette,
             std::vector<std::uint8_t> mask)
    : w_(w), h_(h), colors_(std::move(palette)), indices_(std::move(indices)), mask_(std::move(mask)) {
    if (area(w, h) != indices_.size())
        throw std::invalid_argument("wrong index count");
    if (colors_.empty() || colors_.size() > 256)
        throw std::invalid_argument("invalid palette size");
    if (!mask_.empty() && mask_.size() != indices_.size())
        throw std::invalid_argument("wrong mask length");
    std::array<bool, 256> seen{};
    for (auto i : indices_) {
        if (i >= colors_.size())
            throw std::invalid_argument("palette index overflow");
        seen[i] = true;
    }
    for (std::size_t i = 0; i < colors_.size(); ++i)
        if (seen[i])
            used_.push_back(std::uint8_t(i));
    check_alpha(colors_);
}

Color Image::pixel(int x, int y, std::span<const Color> palette) const {
    if (x < 0 || y < 0 || x >= w_ || y >= h_)
        throw std::out_of_range("pixel");
    auto i = std::size_t(y) * w_ + x;
    if (indices_.empty())
        return colors_[i];
    auto index = indices_[i];
    auto color = colors_[index];
    if (!palette.empty()) {
        if (index >= palette.size())
            throw std::invalid_argument("sprite palette too small");
        color = {palette[index].r, palette[index].g, palette[index].b, color.a};
    }
    if (!mask_.empty() && mask_[i])
        color.a = 0;
    return color;
}

void draw(std::span<Color> target, int width, int height, int scale, std::span<const Draw> list,
          std::span<const Color> palette) {
    if (area(width, height) != target.size() || scale < 1 || scale > 64)
        throw std::invalid_argument("invalid render target");
    for (const auto& [sprite, x, y, effect] : list) {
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
                auto c = image->pixel(u, v, palette);
                if (c.a) {
                    auto& dst = target[j * width + i];
                    if (effect != SpriteEffect::Normal)
                        c.r = c.g = c.b = effect == SpriteEffect::Black ? 0 : 255;
                    dst = over(c, dst);
                }
            }
        }
    }
}

void Mixer::play(Sample mono, float gain, float pan) {
    if (!mono || mono->empty() || !std::isfinite(gain) || gain < 0)
        throw std::invalid_argument("invalid voice");
    const auto balance = linear_balance(pan);
    voices_.push_back({std::move(mono), gain * balance.left, gain * balance.right});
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
