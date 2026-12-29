#include "assets.hpp"
#include <cmath>
#include <utility>

namespace demo {
namespace {
using def::be16;
using def::checked_span;
using def::Color;
using Byte = std::uint8_t;

void put16(Bytes& b, unsigned n) {
    b.push_back(Byte(n >> 8));
    b.push_back(Byte(n));
}

void put_color(Bytes& b, Color c) { b.insert(b.end(), {c.r, c.g, c.b, c.a}); }

Color read_color(def::ByteView b) { return {b[0], b[1], b[2], b[3]}; }

// Four curved vanes, with a metal rim and contrasting hub.
int rotor(int x, int y, int size) {
    int u = 2 * x + 1 - size, v = 2 * y + 1 - size;
    int r = (u * u + v * v) * 256 / (size * size);
    if (r > 250)
        return 0;
    if (r < 10)
        return 1;
    if (r < 28)
        return 2;
    if (r > 194)
        return v < 0 ? 3 : 2;
    if (u * v < 0)
        std::swap(u, v);
    int bend = std::abs(u) * 16 / size + r / 40;
    return bend < 7 ? 1 : bend < 10 ? 3 : 4;
}
} // namespace

Pack generate(bool replacement) {
    Pack p;
    const int size = replacement ? 64 : 16;
    constexpr Color base[] = {{0, 0, 0, 0}, {255, 188, 48}, {132, 57, 38}, {255, 247, 189}, {62, 34, 41}};
    put16(p.rotor, size);
    put16(p.rotor, size);
    if (!replacement) {
        p.rotor.push_back(5);
        for (auto c : base)
            put_color(p.rotor, c);
    }
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            int k = rotor(x, y, size);
            if (replacement) {
                const Color hd[] = {
                    {0, 0, 0, 0}, {56, Byte(255 - y), 248}, {38, 66, 156}, {207, 255, 255}, {23, 31, 78}};
                put_color(p.rotor, hd[k]);
            } else
                p.rotor.push_back(Byte(k));
        }
    }

    // Damped mechanical pulses. The replacement rings longer than the logical wait.
    int count = replacement ? 42000 : 18000;
    put16(p.click, count);
    for (int i = 0; i < count; ++i) {
        int period = replacement ? 192 : 96;
        int triangle = 4 * std::abs(i % period - period / 2) - period;
        int amplitude = replacement ? -16384 : 64;
        int value = (triangle * amplitude / period) * (count - i) / count;
        if (replacement)
            put16(p.click, std::uint16_t(value));
        else
            p.click.push_back(Byte(value + 128));
    }
    return p;
}

def::Image decode_image(def::ByteView b, bool replacement) {
    int w = be16(b, 0), h = be16(b, 2);
    if (w != h || w != (replacement ? 64 : 16))
        throw std::invalid_argument("invalid dimensions");
    auto n = std::size_t(w) * h;
    std::vector<Color> colors;
    if (replacement) {
        auto pixels = checked_span(b, 4, n * 4);
        if (b.size() != 4 + n * 4)
            throw std::invalid_argument("extra RGBA bytes");
        for (std::size_t i = 0; i < n; ++i)
            colors.push_back(read_color(pixels.subspan(i * 4, 4)));
        return {w, h, std::move(colors)};
    }
    auto count = checked_span(b, 4, 1)[0];
    if (!count || count > 16)
        throw std::invalid_argument("invalid palette size");
    auto table = checked_span(b, 5, count * 4);
    auto indices = checked_span(b, 5 + table.size(), n);
    if (b.size() != 5 + table.size() + n)
        throw std::invalid_argument("extra indexed bytes");
    for (int i = 0; i < count; ++i)
        colors.push_back(read_color(table.subspan(i * 4, 4)));
    return {w, h, Bytes(indices.begin(), indices.end()), std::move(colors)};
}

def::Sample decode_sample(def::ByteView b, bool replacement) {
    auto frames = be16(b, 0);
    if (!frames || frames > def::sample_rate || b.size() != 2u + frames * (replacement ? 2u : 1u))
        throw std::invalid_argument("invalid sample length");
    std::vector<float> mono(frames);
    for (unsigned i = 0; i < frames; ++i) {
        if (replacement) {
            int v = be16(b, 2 + i * 2);
            mono[i] = (v >= 32768 ? v - 65536 : v) / 32768.f;
        } else
            mono[i] = (b[2 + i] - 128) / 128.f;
    }
    return std::make_shared<const std::vector<float>>(std::move(mono));
}

Media import_base(const Pack& p) {
    if (p.rotor.empty() || p.click.empty())
        throw std::invalid_argument(std::string("missing required keys:") +
                                    (p.rotor.empty() ? " fixture.rotor" : "") +
                                    (p.click.empty() ? " fixture.click" : ""));
    return {{std::make_shared<const def::Image>(decode_image(p.rotor, false)), 16, 16, 8, 8},
            decode_sample(p.click, false),
            {},
            {}};
}

Media resolve(const Media& base, const Pack& pack, Profile request) {
    Media m = base;
    auto attempt = [&](const char* key, const Bytes& entry, auto apply) {
        try {
            if (entry.empty())
                throw std::invalid_argument("missing entry");
            apply();
        } catch (const std::invalid_argument& e) {
            m.diagnostics.push_back(std::string(key) + " replacement rejected: " + e.what() + ", using base");
        }
    };
    if (request.art)
        attempt("fixture.rotor", pack.rotor, [&] {
            m.rotor.image = std::make_shared<const def::Image>(decode_image(pack.rotor, true));
            m.selected.art = true;
        });
    if (request.sound)
        attempt("fixture.click", pack.click, [&] {
            m.click = decode_sample(pack.click, true);
            m.selected.sound = true;
        });
    return m;
}
} // namespace demo
