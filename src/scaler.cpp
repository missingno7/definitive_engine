#include <algorithm>
#include <definitive/scaler.hpp>
#include <functional>
#include <stdexcept>

namespace def {
namespace {
// Replication before bilinear sampling confines the transition to a
// fraction of a source pixel. Works on renderers without pixel-art sampling.
void crisp(int w, int h, std::span<const Color> src, std::span<Color> dst) {
    for (int y = 0; y < h; ++y) {
        auto row = dst.data() + y * 4 * w;
        for (int x = 0; x < w; ++x)
            row[2 * x] = row[2 * x + 1] = src[y * w + x];
        std::copy_n(row, w * 2, row + w * 2);
    }
}
// Reconstruct a diagonal only when adjacent edges agree. Keep the centre,
// crossings, isolated dots and thin parallel lines in their source palette.
void contour(int w, int h, std::span<const Color> src, std::span<Color> dst) {
    const int stride = 3 * w;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            auto read = [&](int i, int j) {
                return src[std::clamp(y + j, 0, h - 1) * w + std::clamp(x + i, 0, w - 1)];
            };
            auto c = read(0, 0);
            auto p = dst.data() + (3 * y + 1) * stride + 3 * x + 1;
            for (int j = -1; j <= 1; ++j)
                std::fill_n(p + j * stride - 1, 3, c);
            if (read(0, -1) == read(0, 1) || read(-1, 0) == read(1, 0))
                continue;
            for (int i : {-1, 1})
                for (int j : {-1, 1}) {
                    auto a = read(i, 0);
                    if (a == c || a != read(0, j))
                        continue;
                    // Keep deliberate right angles with uninterrupted solid sides.
                    int support = (read(-i, j) == c) + (read(i, -j) == c);
                    if (!support && read(i, j) == a)
                        continue;
                    p[i + j * stride] = a;
                }
        }
}
constexpr std::array modes{
    Scaler{"Nearest", 1, Sampling::nearest, nullptr, "Keeps sharp pixel edges."},
    Scaler{"Linear", 1, Sampling::linear, nullptr, "Blends adjacent pixels."},
    Scaler{"Pixel art", 2, Sampling::linear, crisp, "Softens edges between pixels."},
    Scaler{"Contour 3x", 3, Sampling::nearest, contour, "Rounds corners using nearby colours."}};
static_assert(modes.size() == std::size(filter_keys));
} // namespace
std::optional<Filter> parse_filter(std::string_view text) {
    for (std::size_t i = 0; i < modes.size(); ++i)
        if (text == filter_keys[i] || text == modes[i].name)
            return static_cast<Filter>(i);
    return std::nullopt;
}
std::span<const Scaler> scalers() { return modes; }
const Scaler& scaler(Filter filter) { return modes.at(static_cast<std::size_t>(filter)); }
std::span<const Color> prepare(const Scaler& s, int w, int h, std::span<const Color> pixels,
                               std::vector<Color>& scratch) {
    if (w < 1 || h < 1 || s.factor < 1 || s.factor > 8 || w > 8192 / s.factor || h > 8192 / s.factor ||
        pixels.size() != std::size_t(w) * h || (!s.expand && s.factor != 1))
        throw std::invalid_argument("invalid scaler input");
    if (!s.expand)
        return pixels;
    if (!scratch.empty() && std::less<const Color*>{}(pixels.data(), scratch.data() + scratch.size()) &&
        std::less<const Color*>{}(scratch.data(), pixels.data() + pixels.size()))
        throw std::invalid_argument("scaler buffers overlap");
    scratch.resize(pixels.size() * s.factor * s.factor);
    s.expand(w, h, pixels, scratch);
    return scratch;
}
} // namespace def
