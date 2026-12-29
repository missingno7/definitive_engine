#include <algorithm>
#include <definitive/scaler.hpp>
#include <stdexcept>
int main() {
    using namespace def;
    Color a{5, 6, 7}, b{120, 160, 40};
    std::array<Color, 9> src{a, a, b, a, b, b, b, b, b};
    std::vector<Color> scratch;
    auto modes = scalers();
    for (std::size_t i = 0; i < modes.size(); ++i)
        if (parse_filter(filter_keys[i]) != Filter(i) || parse_filter(modes[i].name) != Filter(i) ||
            modes[i].description.empty())
            return 8;
    if (parse_filter("") || parse_filter("missing"))
        return 9;
    for (auto& mode : modes) {
        auto result = prepare(mode, 3, 3, src, scratch);
        if (result.size() != 9u * mode.factor * mode.factor)
            return 1;
        if (mode.factor == 1 && result.data() != src.data())
            return 2;
        if (mode.factor == 2 && (result[2] != a || result[3] != a || result[4] != b || result[14] != b))
            return 3;
        if (mode.factor == 3 && (result[30] != a || result[40] != b || result[50] != b))
            return 4;
        std::array<Color, 1> dot{a};
        auto flat = prepare(mode, 1, 1, dot, scratch);
        if (!std::ranges::all_of(flat, [&](Color v) { return v == a; }))
            return 5;
    }
    Scaler game{"Swap", 1, Sampling::nearest, [](int, int, std::span<const Color> from, std::span<Color> to) {
                    std::reverse_copy(from.begin(), from.end(), to.begin());
                }};
    if (prepare(game, 3, 3, src, scratch)[0] != b || src[0] != a)
        return 6;
    try {
        prepare(game, 3, 3, scratch, scratch);
        return 7;
    } catch (const std::invalid_argument&) {
    }
    try {
        prepare(modes[3], 4096, 4096, src, scratch);
        return 8;
    } catch (const std::invalid_argument&) {
    }
}
