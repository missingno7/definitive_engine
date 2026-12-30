#include <definitive/catalog.hpp>

#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace def;

template <class F> bool rejects(F&& operation) {
    try {
        operation();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

int main() {
    IndexedCatalog catalog;
    std::array<std::uint8_t, 4> input{1, 2, 3, 4};
    catalog.add(42, 2, 2, input);
    input.fill(9);
    const auto* stable = catalog.find(42);
    if (!stable || stable->width != 2 || stable->height != 2 ||
        stable->pixels != std::vector<std::uint8_t>{1, 2, 3, 4} || catalog.find(99) || catalog.size() != 1)
        return 1;
    std::array<std::uint8_t, 1> extra{7};
    catalog.add(7, 1, 1, extra);
    if (catalog.find(42) != stable || catalog.find(7)->pixels[0] != 7 || catalog.size() != 2)
        return 2;
    if (!rejects([&] { catalog.add(42, 2, 2, input); }) || !rejects([&] { catalog.add(50, 2, 2, extra); }) ||
        !rejects([&] { catalog.add(51, 0, 2, input); }) || !rejects([&] { catalog.add(52, 8193, 1, input); }))
        return 3;

    IndexedBitmap image{3, 2, {1, 2, 3, 4, 5, 6}};
    std::array<std::uint8_t, 12> storage{};
    IndexSurface surface{storage, 4, 3};
    stamp(surface, -1, 0, image);
    if (storage != std::array<std::uint8_t, 12>{2, 3, 0, 0, 5, 6, 0, 0, 0, 0, 0, 0})
        return 4;

    storage.fill(0xf0);
    stamp(surface, 1, 1, image, IndexBlend::Xor, nullptr, 1);
    if (storage !=
        std::array<std::uint8_t, 12>{0xf0, 0xf0, 0xf0, 0xf0, 0xf0, 0xf1, 0xf2, 0xf3, 0xf0, 0xf0, 0xf0, 0xf0})
        return 5;

    storage.fill(0x55);
    IndexedBitmap mask{3, 2, {0xf0, 0x0f, 0xff, 0x00, 0xf0, 0x0f}};
    stamp(surface, 0, 0, image, IndexBlend::Mask, &mask, -1, 1, 2);
    if (storage !=
        std::array<std::uint8_t, 12>{0x55, 0x55, 0x55, 0x55, 4, 0x55, 7, 0x55, 0x55, 0x55, 0x55, 0x55})
        return 6;

    storage.fill(0);
    stamp(surface, 4, 0, image, IndexBlend::Copy, nullptr, -1, 0, 1, true);
    if (storage != std::array<std::uint8_t, 12>{0, 0, 0, 0, 1, 2, 3, 0, 0, 0, 0, 0})
        return 7;
    storage.fill(0);
    stamp(surface, -1, 1, image, IndexBlend::Copy, nullptr, 1, 0, 3, true);
    if (storage != std::array<std::uint8_t, 12>{0, 0, 0, 1, 2, 3, 0, 0, 0, 0, 0, 0})
        return 8;

    if (!rejects([&] { stamp({storage, 4, 4}, 0, 0, image); }) ||
        !rejects([&] { stamp(surface, 0, 0, image, IndexBlend::Mask); }) ||
        !rejects([&] { stamp(surface, 0, 0, image, IndexBlend::Mask, &image, -2); }) ||
        !rejects([&] { stamp(surface, 0, 0, image, IndexBlend::Copy, &mask); }) ||
        !rejects([&] { stamp(surface, 0, 0, image, IndexBlend::Copy, nullptr, 3); }))
        return 9;
    IndexedBitmap wrong_mask{2, 2, {1, 2, 3, 4}};
    if (!rejects([&] { stamp(surface, 0, 0, image, IndexBlend::Mask, &wrong_mask); }))
        return 10;
    IndexedBitmap malformed{2, 2, {1}};
    if (!rejects([&] { stamp(surface, 0, 0, malformed); }))
        return 11;

    IndexedBitmap aliased{2, 2, {0, 0, 0, 0}};
    aliased.pixels = {1, 2, 3, 4};
    auto alias_view = std::span<std::uint8_t>(aliased.pixels);
    if (!rejects([&] { stamp({alias_view, 2, 2}, 0, 0, aliased); }))
        return 12;
    if (!rejects([&] {
            IndexedBitmap bad{std::numeric_limits<int>::max(), 2, {}};
            stamp(surface, 0, 0, bad);
        }))
        return 13;
    std::array<Color, 5> palette{};
    palette[1] = {23, 45, 67, 0};
    palette[4] = {89, 11, 12};
    auto sprite = indexed_sprite(image, 1, 2, palette);
    if (sprite.width != 1 || sprite.image->pixel(0, 0) != palette[1] ||
        sprite.image->pixel(0, 1) != palette[4])
        return 14;
    IndexedBitmap stencil{1, 2, {0, 1}};
    if (indexed_sprite(image, 1, 2, palette, &stencil).image->pixel(0, 1).a != 0 ||
        !rejects([&] { indexed_sprite(image, 3, 2, palette); }) ||
        !rejects([&] { indexed_sprite(image, 2, 1, palette, &stencil); }))
        return 15;
    storage.fill(0);
    stamp(surface, -1, 0, image, IndexBlend::Copy, nullptr, -1, 1, 2);
    if (storage != std::array<std::uint8_t, 12>{0, 0, 0, 0, 5, 6, 0, 0, 0, 0, 0, 0})
        return 16;

    const std::array<std::uint8_t, 6> art{1, 0, 3, 0, 4, 5};
    const IndexedSpriteView pose{art, 3, 2};
    storage.fill(0xa6);
    stamp_sprite(surface, -1, 1, pose, {0, true, {}, 15});
    if (storage[4] != 0xa6 || storage[5] != 0xa1 || storage[8] != 0xa4 || storage[9] != 0xa6)
        return 17;
    stamp_sprite(surface, 2, -1, pose, {0, false, 0, 15});
    stamp_sprite(surface, 2, 2, pose, {1, false, 15});
    if (storage[2] != 0xa6 || storage[3] != 0xa0 || storage[10] != 0xa6 || storage[11] != 15)
        return 18;
    const auto before = storage;
    stamp_sprite(surface, INT_MIN, INT_MAX, pose);
    if (storage != before ||
        !rejects([&] { stamp_sprite(surface, 0, 0, {storage, 4, 3}); }) ||
        !rejects([&] { stamp_sprite(surface, 0, 0, {art, 3, 1}); }) ||
        !rejects([&] { stamp_sprite({storage, 2, 2}, 0, 0, pose); }))
        return 19;
}
