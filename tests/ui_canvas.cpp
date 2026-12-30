#include <definitive/ui_canvas.hpp>
int main() {
    def::Canvas8::Font font{};
    font[16][0] = 0x80;
    def::Canvas8 raster(&font), commands;
    for (auto* c : {&raster, &commands}) {
        c->resize(6, 6);
        c->fill({-1, -1, 3, 3}, 0xff0000ff);
        c->fill({0, 0, 1, 1}, 0x80ff0000);
        c->disc(4, 4, 1, 0xffffffff);
        if (c->text(2, 0, "\x10", 0xff00ff00, 2) != 16) return 1;
    }
    if (!raster.drawing().empty() || raster.at(0, 0) != 0xff80007f ||
        raster.at(1, 1) != 0xff0000ff || raster.at(3, 1) != 0xff00ff00 ||
        raster.at(4, 4) != 0xffffffff || raster.at(5, 5)) return 2;
    if (!commands.pixels().empty() || commands.drawing().size() != 4 ||
        commands.drawing()[3].label != ">") return 3;
    const auto first = raster.publish();
    if (first.argb.size() != 36 || !first.drawing.empty() ||
        raster.publish().version != first.version) return 4;
    raster.clear();
    if (raster.publish().version == first.version) return 5;
    const auto blank = raster.layer();
    raster.resize(9, 4);
    if (raster.publish().version == blank.version) return 6;
    if (!commands.publish().argb.empty() || commands.layer().drawing.size() != 4) return 7;
    commands.clear();
    raster.clear();
    return !commands.drawing().empty() || raster.at(0, 0);
}
