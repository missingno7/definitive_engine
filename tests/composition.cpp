#include <definitive/composition.hpp>
#include <definitive/pack.hpp>
#include <definitive/scene_text.hpp>
#include <array>
#include <sstream>

int main() {
    using namespace def;
    // Both arms can use the same source image. Neither its ID nor its
    // position in the draw list identifies the arm.
    std::array parts{PosePart{"left", "body", 7, -4, 1, true},
                     PosePart{"body", "", 4, 0, 0},
                     PosePart{"right", "body", 7, 4, 1}};
    PoseView pose{"actor", "reach", "normal", parts};
    std::ostringstream out;
    write_pose_header(out);
    write_pose(out, pose);
    if (out.str().find("actor\treach\tnormal\t0\tleft\tbody\t7\t-4\t1\t1\t0\n") == std::string::npos)
        return 1;
    std::swap(parts.front(), parts.back());
    validate_pose(pose);
    auto invalid = [&](auto change) {
        auto copy = parts;
        change(copy);
        std::ostringstream target;
        try {
            write_pose(target, {"actor", "reach", "normal", copy});
        } catch (const std::invalid_argument&) {
            return target.str().empty();
        }
        return false;
    };
    if (!invalid([](auto& p) { p[0].role = p[2].role; }) ||
        !invalid([](auto& p) { p[0].parent = "missing"; }) ||
        !invalid([](auto& p) { p[0].parent = ""; }) ||
        !invalid([](auto& p) { p[0].role = "bad\tkey"; }) ||
        !invalid([](auto& p) { p[0].parent = p[2].role; p[2].parent = p[0].role; }))
        return 2;
    if (!invalid([](auto& p) { p[0].asset.reset(); })) return 3;
    parts[1].asset.reset();
    parts[0].asset = 0;
    std::ostringstream anchored;
    write_pose(anchored, pose);
    if (anchored.str().find("\tbody\t\t-\t0\t0\t") == std::string::npos ||
        anchored.str().find("\tright\tbody\t0\t") == std::string::npos)
        return 4;

    // The logical root has no draw slot. Asset IDs may repeat, roles may not.
    std::array observed{CompositePart{1, 4}, CompositePart{0, 5}};
    using D = CompositeDraw;
    using S = CompositeStatus;
    auto plan = plan_composite(2, observed);
    if (plan.status != S::ready || plan.draw(3, true) != D::original ||
        plan.draw(4, true) != D::replacement || plan.draw(5, true) != D::suppressed ||
        plan.draw(6, true) != D::original || plan.draw(4, false) != D::original ||
        plan.draw(5, false) != D::original) return 5;
    if (plan_composite(3, observed).status != S::incomplete ||
        plan_composite(2, {}).status != S::incomplete ||
        plan_composite(0, {}).status != S::invalid) return 6;
    observed[1].order = 6;
    plan = plan_composite(2, observed);
    if (plan.status != S::interleaved || plan.draw(4, true) != D::original ||
        plan.draw(5, true) != D::original || plan.draw(6, true) != D::original) return 7;
    for (auto bad : {CompositePart{1, 5}, CompositePart{2, 5},
                     CompositePart{0, 4}, CompositePart{0, 3}}) {
        observed[1] = bad;
        if (plan_composite(2, observed).status != S::invalid) return 8;
    }

    // The front run includes a part outside the viewport. The draw between
    // the front and back runs belongs to a different owner.
    const CompositePass first_opaque{{{0, 0, 8, 8}}, 2, 1, 1};
    const CompositePass rear{{{1, 0, 8, 8}}, 3, 0, 1};
    std::array native{CompositePart{1, 4, first_opaque}, CompositePart{0, 5, first_opaque},
                      CompositePart{2, 7, rear}};
    constexpr std::array<std::size_t, 3> all{0, 1, 2};
    constexpr std::array<std::size_t, 2> front_roles{1, 0};
    constexpr std::array<std::size_t, 1> rear_roles{2};
    const std::array joined{CompositeSlice{{31, {3, 2}}, all}};
    const std::array slices{CompositeSlice{{32, {3, 2}}, rear_roles},
                            CompositeSlice{{31, {3, 2}}, front_roles}};
    if (plan_composite(3, native, joined).status != S::interleaved ||
        plan_composite(3, std::span(native).subspan(1), slices).status != S::incomplete) return 9;
    auto split = plan_composite(3, native, slices);
    if (split.status != S::ready || split.runs[0].pass != first_opaque || split.runs[1].pass != rear) return 10;
    native[1].pass.palette = 5;
    if (plan_composite(3, native, slices).status != S::incompatible) return 11;

    PackLayer layer;
    const Color red{255, 0, 0}, blue{0, 0, 255}, green{0, 255, 0};
    const auto put = [&](unsigned key, Color ink) {
        auto& item = layer.replacements[key];
        item.width = 3;
        item.height = 2;
        item.pivot_x = 1;
        item.pivot_y = 0;
        item.frames.push_back(std::make_shared<Image>(3, 2, std::vector<Color>(6, ink)));
    };
    ScenePack pack;
    pack.use(nullptr, std::span(&layer, 1));
    put(31, red);
    if (!pack.pose(split, {5, 6}, true, true).empty()) return 12;
    put(32, blue);
    const auto resolved = pack.pose(split, {5, 6}, true, true);
    if (resolved.size() != 2 || resolved[0].origin != Point2{3, 4} ||
        !resolved[0].mirror_x || !resolved[0].mirror_y ||
        resolved[0].run.draws.draw(5, true) != D::suppressed) return 13;

    // Sample one overlap using the two native draw contracts. The first
    // opaque sprite claims the pixel before comparison to a plane's priority.
    Color first{}, last{};
    int priority = -1;
    for (std::size_t order = 4; order <= 7; ++order) {
        for (const auto& run : resolved) {
            if (run.run.draws.draw(order, true) != D::replacement) continue;
            last = run.image->pixel(0, 0);
            if (priority < 0 && last.a) {
                first = last;
                priority = run.run.pass.depth;
            }
        }
        if (order == 6) last = green;
    }
    const auto plane = [&](int depth) { return priority >= depth ? first : green; };
    if (plane(2) != green || plane(1) != red || last != blue) return 14;

    std::vector<SceneText> runs;
    append_scene_glyph(scene_text_run(runs, "caption", "test/font", {7, 9}, 8, 2), 219, cp437_character(219));
    append_scene_glyph(scene_text_run(runs, "caption", "test/font", {15, 9}, 8, 2), 10, U'A');
    runs.front().revealed_bytes = 3;
    if (runs.size() != 1 || runs.front().text != "\xe2\x96\x88" "A" ||
        runs.front().glyphs != std::vector<std::uint32_t>{219, 10} || runs.front().revealed_bytes != 3) return 15;
}
