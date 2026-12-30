#include <definitive/composition.hpp>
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
}
