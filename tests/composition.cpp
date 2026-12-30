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
}
