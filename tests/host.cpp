#include <definitive/menu.hpp>
#include <definitive/replay.hpp>
#include <vector>

int main() {
    def::MenuCursor cursor;
    auto item = [](int i) { return i % 3 != 0; };
    cursor.reveal(8, 3);
    cursor.step(8, -1, item);
    if (cursor.row != 7 || cursor.first != 5)
        return 1;
    cursor.scroll(8, 5, item);
    if (cursor.row != 2 || cursor.first != 0)
        return 2;
    cursor.step(8, 1, item);
    if (cursor.row != 4 || cursor.first != 2)
        return 3;
    cursor.step(0, 1);
    cursor.reveal(0, 0);
    if (cursor.row || cursor.first || cursor.visible != 1)
        return 4;
    for (unsigned rate : {0, 60, 120}) {
        def::ReplayFrames frames(1000, rate);
        std::vector<def::Tick> inputs{0, 1, 1, 120, 999, 1000, 1001};
        std::size_t next = 0;
        def::Tick now = 0;
        unsigned count = 0;
        while (now < 1000) {
            auto end = frames.next(1000);
            frames.run_to(
                end, [&] { return inputs.at(next); }, [&](auto t) { now = t; },
                [&] {
                    if (now != inputs.at(next++))
                        throw std::runtime_error("poll time");
                    return true;
                });
            ++count;
        }
        if (next != 6 || (rate && count != rate))
            return 5;
    }
}
