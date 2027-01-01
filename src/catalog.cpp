#include <definitive/catalog.hpp>

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

namespace def {
namespace {

std::size_t pixel_count(int width, int height) {
    constexpr int max_dimension = 8192;
    if (width <= 0 || height <= 0 || width > max_dimension || height > max_dimension)
        throw std::invalid_argument("invalid indexed image dimensions");
    return std::size_t(width) * std::size_t(height);
}

} // namespace

void IndexedCatalog::add(std::uint64_t id, int width, int height, ByteView pixels) {
    const auto count = pixel_count(width, height);
    if (pixels.size() != count)
        throw std::invalid_argument("indexed image has the wrong pixel count");
    if (images_.contains(id))
        throw std::invalid_argument("duplicate indexed asset ID");

    IndexedBitmap image{width, height, std::vector<std::uint8_t>(pixels.begin(), pixels.end())};
    images_.emplace(id, std::move(image));
}

const IndexedBitmap* IndexedCatalog::find(std::uint64_t id) const noexcept {
    const auto found = images_.find(id);
    return found == images_.end() ? nullptr : &found->second;
}

Sprite indexed_sprite(const IndexedBitmap& image, int width, int height, std::span<const Color> palette,
                      const IndexedBitmap* mask) {
    const auto count = pixel_count(width, height);
    auto fits = [&](const IndexedBitmap& bitmap) {
        return width <= bitmap.width && height <= bitmap.height &&
               bitmap.pixels.size() == pixel_count(bitmap.width, bitmap.height);
    };
    if (!fits(image) || (mask && !fits(*mask)) || palette.empty() || palette.size() > 256)
        throw std::invalid_argument("invalid indexed sprite");
    std::vector<std::uint8_t> pixels(count), cutout(mask ? count : 0);
    for (int y = 0; y < height; ++y) {
        std::copy_n(image.pixels.data() + y * image.width, width, pixels.data() + y * width);
        if (mask)
            std::copy_n(mask->pixels.data() + y * mask->width, width, cutout.data() + y * width);
    }
    auto art = std::make_shared<Image>(width, height, std::move(pixels),
                                       std::vector<Color>(palette.begin(), palette.end()), std::move(cutout));
    return {std::move(art), width, height, 0, 0};
}

} // namespace def
