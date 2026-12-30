#include <definitive/inspection.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>

namespace fs = std::filesystem;

int main() try {
    using namespace def;
    const auto dir = fs::current_path() /
                     ("inspection-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const std::array<Color, 1> pixels{{{3, 5, 7, 11}}};
    InspectedPart part;
    part.object.id = {7, 1ull << 60};
    part.object.size = {1, 1};
    part.object.animation = AnimationPhase{8, .25, 4};
    part.object.effect_phase = EffectPhase{EffectKind::Blink, 9, .75};
    part.role = "Marker";
    part.available = "clip, blink";
    const std::array parts{part};
    InspectionWriter writer(dir);
    try {
        writer.frame("Invalid", 2, 1, pixels, parts);
        return 1;
    } catch (const std::invalid_argument&) {
    }
    writer.frame("A", 1, 1, pixels, parts);
    if (fs::exists(dir / "complete"))
        return 2;
    writer.finish();
    try {
        InspectionWriter duplicate(dir);
        return 3;
    } catch (const std::runtime_error&) {
    }
    {
        std::ifstream draws(dir / "parts.tsv"), frames(dir / "frames.tsv"), done(dir / "complete");
        std::ifstream image(dir / "0.rgba", std::ios::binary);
        std::string header, row, count;
        std::array<Color, 1> loaded{};
        if (!std::getline(done, count) || count != "1" || !std::getline(frames, header) ||
            !std::getline(frames, row) || row != "0\tA\t1\t1\t1\tShown" ||
            !image.read(reinterpret_cast<char*>(loaded.data()), sizeof(Color)) || loaded != pixels)
            return 4;
        if (!std::getline(draws, header) || !std::getline(draws, row) ||
            std::ranges::count(header, '\t') != std::ranges::count(row, '\t') ||
            row.find("7.1152921504606846976") == row.npos || !row.ends_with("clip, blink") ||
            row.find("8\t0.25\t4\tblink\t9\t0.75") == row.npos)
            return 5;
    }
    for (const auto* file : {"complete", "frames.tsv", "parts.tsv", "0.rgba"})
        fs::remove(dir / file);
    fs::remove(dir);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 6;
}
