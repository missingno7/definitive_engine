#include <definitive/ui_canvas.hpp>

#include <algorithm>
#include <cmath>

namespace def {

UiLayer Canvas8::publish() {
    if (commands() || resized_ || published_ != pixels_) {
        published_ = pixels_;
        ++version_;
        resized_ = false;
    }
    return layer();
}

void Canvas8::resize(int width, int height) {
    resized_ = resized_ || width_ != width || height_ != height;
    drawing_.clear();
    width_ = std::max(0, width);
    height_ = std::max(0, height);
    if (font_) pixels_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), 0u);
}

void Canvas8::clear() { drawing_.clear(); std::fill(pixels_.begin(), pixels_.end(), 0u); }

int Canvas8::text_cell(const UiDraw& text) {
    if (text.label.empty()) return 0;
    const int height = std::min(text.bounds.h, text.text_pixels ? text.text_pixels : text.bounds.h);
    return std::min(height >= 8 ? height / 8 * 8 : height, text.bounds.w / static_cast<int>(text.label.size()));
}

void Canvas8::paint(std::span<const UiDraw> items) {
    if (!font_) {
        drawing_.insert(drawing_.end(), items.begin(), items.end());
        return;
    }
    for (const auto& item : items) {
        const auto b = item.bounds;
        if (item.kind == UiDraw::Kind::fill) fill(b, item.argb);
        else if (item.kind == UiDraw::Kind::surface) {
            fill(b, item.argb);
            if (item.outline) frame(b, item.outline);
        }
        else if (item.kind == UiDraw::Kind::ring)
            ring(b.x + b.w / 2.0, b.y + b.h / 2.0, std::min(b.w, b.h) / 2.0, item.thickness, item.argb);
        else {
            if (item.label.empty() || b.w <= 0 || b.h <= 0) continue;
            const int count = static_cast<int>(item.label.size());
            const int cell = text_cell(item);
            if (cell <= 0) continue;
            const int extra = b.w - count * cell;
            const int x = b.x + (item.align == UiDraw::Align::left ? 0
                : item.align == UiDraw::Align::right ? extra : extra / 2);
            const int y = b.y + (b.h - cell) / 2;
            if (cell % 8 == 0) text(x, y, item.label, item.argb, cell / 8);
            else for (int i = 0; i < count; ++i) {
                const auto c = static_cast<unsigned char>(item.label[i]);
                const auto& glyph = (*font_)[c < 127 ? c : '?'];
                for (int row = 0; row < cell; ++row)
                    for (int col = 0; col < cell; ++col)
                        if (glyph[row * 8 / cell] & (0x80u >> (col * 8 / cell)))
                            blend(x + i * cell + col, y + row, item.argb);
            }
        }
    }
}

// Straight-alpha "over".
void Canvas8::blend(int x, int y, std::uint32_t c) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
    std::uint32_t& d = pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)];
    const std::uint32_t sa = c >> 24;
    if (sa == 255 || (d >> 24) == 0) {
        d = c;
        return;
    }
    if (sa == 0) return;
    const std::uint32_t da = d >> 24;
    const std::uint32_t db = da * (255 - sa) / 255;   // destination weight
    const std::uint32_t oa = sa + db;
    const auto component = [&](int shift) {
        const std::uint32_t s = (c >> shift) & 0xFF, t = (d >> shift) & 0xFF;
        return ((s * sa + t * db) / oa) << shift;
    };
    d = (oa << 24) | component(16) | component(8) | component(0);
}

void Canvas8::fill(Box r, std::uint32_t color) {
    if (!font_) return drawing_.push_back({def::UiDraw::Kind::fill, {r.x, r.y, r.w, r.h}, color});
    const int x0 = std::max(0, r.x), y0 = std::max(0, r.y);
    const int x1 = std::min(width_, r.x + r.w), y1 = std::min(height_, r.y + r.h);
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) blend(x, y, color);
}

void Canvas8::frame(Box r, std::uint32_t color, int t) {
    fill({r.x, r.y, r.w, t}, color);
    fill({r.x, r.y + r.h - t, r.w, t}, color);
    fill({r.x, r.y + t, t, r.h - 2 * t}, color);
    fill({r.x + r.w - t, r.y + t, t, r.h - 2 * t}, color);
}

void Canvas8::disc(double centre_x, double centre_y, double radius, std::uint32_t color) { ring(centre_x, centre_y, radius, radius, color); }

void Canvas8::ring(double centre_x, double centre_y, double radius, double thickness, std::uint32_t color) {
    if (radius <= 0) return;
    const double inner = std::max(0.0, radius - thickness);
    const int x0 = static_cast<int>(std::floor(centre_x - radius)), x1 = static_cast<int>(std::ceil(centre_x + radius));
    const int y0 = static_cast<int>(std::floor(centre_y - radius)), y1 = static_cast<int>(std::ceil(centre_y + radius));
    if (!font_) return drawing_.push_back({def::UiDraw::Kind::ring, {x0, y0, x1 - x0, y1 - y0}, color, {}, float(thickness)});
    for (int y = std::max(0, y0); y <= std::min(height_ - 1, y1); ++y)
        for (int x = std::max(0, x0); x <= std::min(width_ - 1, x1); ++x) {
            const double off_x = x + 0.5 - centre_x, off_y = y + 0.5 - centre_y;
            const double d2 = off_x * off_x + off_y * off_y;
            if (d2 <= radius * radius && d2 >= inner * inner) blend(x, y, color);
        }
}

int Canvas8::text(int x, int y, std::string_view s, std::uint32_t color, int scale, def::UiDraw::Align alignment) {
    scale = std::max(1, scale);
    if (!font_) {
        std::string label(s);
        for (char& ch : label) {
            switch (ch) {
                case 16: ch = '>'; break;
                case 17: ch = '<'; break;
                case 24: case 30: ch = '^'; break;
                case 25: case 31: ch = 'v'; break;
                default: if (static_cast<unsigned char>(ch) >= 127 || ch < 32) ch = '?'; break;
            }
        }
        const int w = text_width(s, scale);
        drawing_.push_back({def::UiDraw::Kind::text, {x, y - 2 * scale, w, 12 * scale}, color, label, 0, alignment});
        return w;
    }
    int pen_x = x;
    for (const char character : s) {
        auto c = static_cast<unsigned char>(character);
        // Printable ASCII, and the code page 437 triangles and arrows (10h, 11h, 18h, 19h, 1Eh, 1Fh).
        if (c >= 0x7F || (c < 0x20 && c != 0x10 && c != 0x11 && c != 0x18 && c != 0x19 && c != 0x1E && c != 0x1F)) c = '?';
        const std::uint8_t* g = (*font_)[c];
        for (int row = 0; row < 8; ++row)
            for (int col = 0; col < 8; ++col)
                if (g[row] & (0x80u >> col)) fill({pen_x + col * scale, y + row * scale, scale, scale}, color);
        pen_x += 8 * scale;
    }
    return pen_x - x;
}

} // namespace def
