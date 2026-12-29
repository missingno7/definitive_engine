#include "scenario.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string_view>

int main(int argc, char** argv) try {
    using namespace demo;
    std::string_view mode = argc > 1 ? argv[1] : "";
    auto trace = run(single);
    if (mode == "--trace" && argc == 2) {
        write_trace(std::cout, trace);
        return 0;
    }
    if (mode == "--replay" && argc == 3) {
        std::ifstream input(argv[2]);
        require(bool(input), "cannot open scenario");
        trace = read_trace(input);
    } else {
        require(argc == 1 || (argc == 2 && mode == "--logic"),
                "usage: asset_demo [--logic | --trace | --replay FILE]");
        std::stringstream saved;
        write_trace(saved, trace);
        trace = read_trace(saved);
    }
    for (const auto& o : trace) {
        auto t = o.state.tick;
        Tick release = t >= 2 && t < 5 ? 5 : t >= 7 && t < 10 ? 10 : 0;
        require(o.state.release == release && o.state.x == 12 + int(t) * 6, "unexpected state");
        if (t == 2 || t == 7) {
            require(o.consumed == std::vector<Input>{{{t, 0}, 1, Action::press, 1}} &&
                        o.events == std::vector<Event>{{{t, 0}, Effect::activate}, {{t, 1}, Effect::click}},
                    "unexpected input or effect order");
        } else
            require(o.consumed.empty() && o.events.empty(), "unexpected input or event");
    }
    std::cout << "Replay OK | activate then click @2,7 | release @5,10 | x@12=84\n";
    if (mode != "--logic")
        matrix(trace, std::cout);
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
}
