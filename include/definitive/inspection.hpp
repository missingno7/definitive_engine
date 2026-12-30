#pragma once
#include "media.hpp"
#include "scene.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <string>
#include <string_view>

namespace def {
// One original submission, including those suppressed by an owner. The
// projected rectangle is in output pixels before viewport clipping.
struct InspectedPart {
    PresentedObject object;
    std::string role;
    std::string source = "original";
    std::string reason;
    int x{}, y{}, width{}, height{};
    int tex_width{}, tex_height{};
    unsigned frame{}, frames{};
    SpriteEffect applied = SpriteEffect::Normal;
    bool mirror{};
    bool culled{};
    std::string available;
};

// Local development captures only. Keep pixels out of game state, asset
// manifests and replay files. Each capture owns a fresh directory.
class InspectionWriter {
    std::filesystem::path dir_;
    std::ofstream frames_, parts_;
    unsigned count_{};

    static std::string_view text(std::string_view value) {
        for (unsigned char c : value)
            if (c < 32 || c > 126)
                throw std::invalid_argument("expected printable inspection label");
        return value;
    }
    static const char* pass(SpriteEffect effect) {
        return effect == SpriteEffect::Normal ? "normal" : effect == SpriteEffect::Flash ? "flash" : "black";
    }
    static std::string id(VisualId v) {
        return std::to_string(v.slot) + "." + std::to_string(v.generation);
    }

public:
    explicit InspectionWriter(const std::filesystem::path& directory) : dir_(directory) {
        if (!std::filesystem::create_directories(dir_))
            throw std::runtime_error("choose a new inspection directory");
        for (auto* out : {&frames_, &parts_}) {
            out->exceptions(std::ios::failbit | std::ios::badbit);
            out->imbue(std::locale::classic());
            *out << std::setprecision(17);
        }
        frames_.open(dir_ / "frames.tsv", std::ios::binary);
        parts_.open(dir_ / "parts.tsv", std::ios::binary);
        frames_ << "index\tlabel\twidth\theight\tparts\ttrack\n";
        parts_ << "index\torder\tid\towner\tparent\trole\tasset\tleft\ttop\tw\th\textent\tspan_w\tspan_h"
                  "\tclip\tcycles\tplayback\teffect\tinstance\tprogress\tpass\tapplied\tsource\treason"
                  "\tx\ty\twidth\theight\ttex_width\ttex_height\tframe\tframes\tmirror\tculled\tavailable\n";
    }

    void frame(std::string_view label, int width, int height, std::span<const Color> pixels,
               std::span<const InspectedPart> parts, std::string_view track = "Shown") {
        static_assert(sizeof(Color) == 4);
        if (!frames_.is_open() || label.empty() || track.empty() || width <= 0 || height <= 0 ||
            width > 8192 || height > 8192 || pixels.size() != std::size_t(width) * height)
            throw std::invalid_argument("invalid inspection frame");
        frames_ << count_ << '\t' << text(label) << '\t' << width << '\t' << height << '\t'
                << parts.size() << '\t' << text(track) << '\n';
        unsigned order = 0;
        for (const auto& p : parts) {
            const auto& o = p.object;
            auto& out = parts_;
            out << count_ << '\t' << order++ << '\t' << id(o.id) << '\t' << id(o.visual_owner()) << '\t'
                << (o.parent ? id(*o.parent) : "") << '\t' << text(p.role) << '\t' << o.asset << '\t'
                << o.position.x << '\t' << o.position.y << '\t' << o.size.width << '\t' << o.size.height << '\t';
            if (o.extent)
                out << o.extent->key << '\t' << o.extent->size.width << '\t' << o.extent->size.height;
            else
                out << "\t\t";
            out << '\t';
            if (o.animation)
                out << o.animation->clip << '\t' << o.animation->cycles << '\t' << o.animation->instance;
            else
                out << "\t\t";
            out << '\t';
            if (o.effect_phase)
                out << (o.effect_phase->kind == EffectKind::Hit ? "hit" : "blink") << '\t'
                    << o.effect_phase->instance << '\t' << o.effect_phase->progress;
            else
                out << "\t\t";
            out << '\t' << pass(o.effect) << '\t' << pass(p.applied) << '\t' << text(p.source) << '\t'
                << text(p.reason) << '\t' << p.x << '\t' << p.y << '\t' << p.width << '\t' << p.height
                << '\t' << p.tex_width << '\t' << p.tex_height << '\t' << p.frame << '\t' << p.frames
                << '\t' << p.mirror << '\t' << p.culled << '\t' << text(p.available) << '\n';
        }
        std::ofstream image;
        image.exceptions(std::ios::failbit | std::ios::badbit);
        image.open(dir_ / (std::to_string(count_) + ".rgba"), std::ios::binary);
        image.write(reinterpret_cast<const char*>(pixels.data()), std::streamsize(pixels.size_bytes()));
        image.close();
        ++count_;
    }

    void finish() {
        if (!count_)
            throw std::runtime_error("empty inspection");
        parts_.close();
        frames_.close();
        std::ofstream done;
        done.exceptions(std::ios::failbit | std::ios::badbit);
        done.open(dir_ / "complete");
        done << count_ << '\n';
        done.close();
    }
};
} // namespace def
