#include <definitive/frame_history.hpp>

int main() {
    def::FrameHistory<int, int> h(3);
    if (h.select(5, 5, true))
        return 1;
    h.publish(1, 10);
    h.publish(2, 20);
    h.predict(3, 35, 35);
    auto w = h.select(25, 25, true);
    if (!w || w->available != 3 || w->index != 1 || h.at(2).scene != 3)
        return 2;
    if (h.select(35, 35, true)->available != 2 || h.select(25, 25, false)->available != 2)
        return 3;
    if (h.select(9, 0, true) || h.select(19, 30, true)->available != 1)
        return 4;
    auto repeat = [](int& last, int value) { return last == value; };
    h.publish(2, 22, 22, repeat);
    if (h.latest()->shown_at != 20 || h.select(25, 25, true)->available != 2)
        return 5;
    h.publish(3, 23, 20, repeat);
    h.publish(4, 24);
    if (h.size() != 3 || h.at(0).scene != 2 || h.at(1).view_at != 20)
        return 6;
    if (h.select(24, 0, false)->time != 20 || h.select(24, 23, false)->index != 1)
        return 7;
    h.publish(5, 24);
    if (h.at(h.select(24, 24, false)->index).scene != 5)
        return 8;
    h.publish(5, 2, 24, repeat);
    if (h.size() != 1 || h.latest()->view_at != 2)
        return 9;
    h.predict(6, 3, 3);
    h.reset();
    if (h.latest() || h.select(2, 2, true))
        return 10;
    try {
        h.at(0);
        return 11;
    } catch (const std::out_of_range&) {
    }
}
