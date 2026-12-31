#include <definitive/touch_pad.hpp>
#include <array>
#include <stdexcept>

#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(#condition); } while (false)

int main() {
    using def::touch::Circle;
    def::touch::Pad<3> pad;
    pad.set_stick({100, 100, 40});
    const std::array<Circle, 3> buttons{{{400, 200, 30}, {500, 200, 30}, {600, 200, 30}}};
    const std::array<bool, 3> enabled{{true, true, true}};

    CHECK(pad.down(1, 200, 200, buttons, enabled, true));
    CHECK(pad.stick_active());
    CHECK(pad.base_x() == 200 && pad.base_y() == 200);
    CHECK(!pad.down(10, 250, 200, buttons, enabled, true));
    CHECK(pad.down(11, 400, 200, buttons, enabled, true));
    pad.move(1, 320, 80, buttons, enabled, 0);
    CHECK(pad.directions().right && pad.directions().up && pad.held(0));
    pad.up(11);
    CHECK(pad.held(0) && pad.directions().right);
    pad.consume(0);
    CHECK(!pad.held(0));
    CHECK(pad.directions(0.28f, 0.34f).left == false);
    pad.move(1, 100, 200, buttons, enabled, 2);
    CHECK(pad.directions(0.28f, 0.34f).left);
    pad.up(1);
    CHECK(!pad.stick_active());

    CHECK(pad.down(2, 410, 200, buttons, enabled, false));
    CHECK(pad.held(0));
    pad.up(2);
    CHECK(pad.held(0));
    pad.consume(0);
    CHECK(!pad.held(0));

    CHECK(pad.down(3, 410, 200, buttons, enabled, false));
    CHECK(pad.held(0));
    pad.consume(0);
    pad.cancel(3);
    CHECK(!pad.held(0));

    CHECK(pad.down(4, 200, 200, buttons, enabled, true, true));
    CHECK(pad.base_x() == 100 && pad.base_y() == 100);
    pad.reset();
    CHECK(!pad.stick_active() && !pad.held(0));

    CHECK(pad.down(5, 200, 200, buttons, enabled, true));
    pad.move(5, 400, 200, buttons, enabled, 2);
    CHECK(pad.knob_x() == 240);
    pad.set_stick({100, 100, 20});
    CHECK(pad.knob_x() == 220);
    pad.cancel(5);

    def::touch::Pad<2> sliding;
    const std::array<Circle, 2> close{{{300, 100, 40}, {380, 100, 40}}};
    const std::array<bool, 2> active{{true, true}};
    CHECK(sliding.down(8, 300, 100, close, active, false));
    sliding.move(8, 380, 100, close, active, 2);
    CHECK(sliding.held(0) && sliding.held(1));
    sliding.consume(0);
    sliding.consume(1);
    sliding.up(8);
    CHECK(!sliding.held(0) && !sliding.held(1));

    const std::array<bool, 2> disabled{{false, true}};
    CHECK(sliding.down(9, 300, 100, close, disabled, true));
    CHECK(sliding.stick_active());
    CHECK(!sliding.held(0) && !sliding.held(1));
    sliding.cancel(9);
}
