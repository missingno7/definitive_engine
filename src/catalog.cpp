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

bool overlaps(const std::uint8_t* a, std::size_t a_size, const std::uint8_t* b, std::size_t b_size) {
    if (!a_size || !b_size)
        return false;
    const auto* a_end = a + a_size;
    const auto* b_end = b + b_size;
    std::less<const void*> before;
    return before(a, b_end) && before(b, a_end);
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

void stamp_sprite(IndexSurface dst, int x, int y, IndexedSpriteView image, SpriteInk ink) {
    if (dst.pixels.size() != pixel_count(dst.width, dst.height) ||
        image.pixels.size() != pixel_count(image.width, image.height))
        throw std::invalid_argument("invalid indexed sprite storage");
    if (overlaps(dst.pixels.data(), dst.pixels.size(), image.pixels.data(), image.pixels.size()))
        throw std::invalid_argument("indexed sprite buffers overlap");
    if (x <= -image.width || x >= dst.width || y <= -image.height || y >= dst.height)
        return;

    const int left = std::max(0, -x);
    const int right = std::min(image.width, dst.width - x);
    const int bottom = std::min(image.height, dst.height - y);
    for (int row = std::max(0, -y); row < bottom; ++row) {
        const auto* source = image.pixels.data() + row * image.width;
        auto* output = dst.pixels.data() + (y + row) * dst.width;
        for (int col = left; col < right; ++col) {
            const auto index = source[ink.mirror ? image.width - 1 - col : col];
            if (index == ink.transparent)
                continue;
            auto& pixel = output[x + col];
            pixel = static_cast<std::uint8_t>((pixel & ~ink.write_mask) |
                                              (ink.silhouette.value_or(index) & ink.write_mask));
        }
    }
}

void stamp(IndexSurface dst, int x, int y, const IndexedBitmap& image, IndexBlend blend,
           const IndexedBitmap* mask, int rows, int top, int bottom, bool linear_spill) {
    const auto image_count = pixel_count(image.width, image.height);
    if (image.pixels.size() != image_count)
        throw std::invalid_argument("invalid indexed image storage");

    const auto destination_count = pixel_count(dst.width, dst.height);
    if (dst.pixels.size() != destination_count)
        throw std::invalid_argument("invalid indexed surface storage");

    if (blend != IndexBlend::Copy && blend != IndexBlend::Xor && blend != IndexBlend::Mask)
        throw std::invalid_argument("invalid indexed blend mode");
    if (blend == IndexBlend::Mask) {
        if (!mask || mask->width != image.width || mask->height != image.height ||
            mask->pixels.size() != image_count)
            throw std::invalid_argument("mask does not match indexed image");
    } else if (mask) {
        throw std::invalid_argument("mask supplied for a non-mask blend");
    }

    const int source_rows = rows == -1 ? image.height : rows;
    if (source_rows < 0 || source_rows > image.height)
        throw std::invalid_argument("invalid indexed row count");

    if (overlaps(dst.pixels.data(), dst.pixels.size(), image.pixels.data(), image.pixels.size()) ||
        (mask && overlaps(dst.pixels.data(), dst.pixels.size(), mask->pixels.data(), mask->pixels.size())))
        throw std::invalid_argument("indexed stamp buffers overlap");

    const auto vertical_top = std::max<std::int64_t>(0, top);
    const auto vertical_bottom = std::min<std::int64_t>(dst.height, bottom);
    if (vertical_top >= vertical_bottom || source_rows == 0)
        return;

    const auto screen_width = std::int64_t(dst.width);
    const auto screen_size = std::int64_t(destination_count);
    const auto draw_x = std::int64_t(x);
    const auto draw_y = std::int64_t(y);
    if (blend == IndexBlend::Copy && !linear_spill) {
        if (draw_y + source_rows <= vertical_top || draw_y >= vertical_bottom)
            return;
        auto clipped = dst.pixels.subspan(vertical_top * screen_width,
                                          (vertical_bottom - vertical_top) * screen_width);
        copy_indexed(clipped, dst.width, int(vertical_bottom - vertical_top), x, int(draw_y - vertical_top),
                     image.pixels, image.width, source_rows, image.width);
        return;
    }

    for (int sy = 0; sy < source_rows; ++sy) {
        const auto dy = draw_y + sy;
        if (dy < vertical_top || dy >= vertical_bottom)
            continue;

        const auto source_row = std::size_t(sy) * std::size_t(image.width);
        const auto row_start = dy * screen_width;
        for (int sx = 0; sx < image.width; ++sx) {
            const auto dx = draw_x + sx;
            std::int64_t target;
            if (linear_spill) {
                target = row_start + dx;
                if (target < 0 || target >= screen_size)
                    continue;
            } else {
                if (dx < 0 || dx >= screen_width)
                    continue;
                target = row_start + dx;
            }

            auto& out = dst.pixels[std::size_t(target)];
            const auto source = image.pixels[source_row + std::size_t(sx)];
            switch (blend) {
            case IndexBlend::Copy:
                out = source;
                break;
            case IndexBlend::Xor:
                out ^= source;
                break;
            case IndexBlend::Mask:
                out = std::uint8_t((out & mask->pixels[source_row + std::size_t(sx)]) | source);
                break;
            }
        }
    }
}

} // namespace def
