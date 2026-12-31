#include "definitive/settings_menu.hpp"

namespace def {
using namespace dialog_colour;
namespace {
Box inset(Box box, int x, int y = 0) {
    return {box.x + x, box.y + y, box.w - 2 * x, box.h - 2 * y};
}
}

const std::vector<MenuRow>& Menu::rows() const {
    static const std::vector<MenuRow> empty;
    return tab_ >= int(pages_.size()) ? empty : pages_[tab_].rows;
}

bool Menu::selectable(int row) const {
    const auto& item = rows()[row];
    return item.selectable() && (!style_.skip_disabled || item.reason.empty());
}

void Menu::pages(std::vector<MenuPage> pages) {
    pages_ = std::move(pages);
    if (tab_ >= int(pages_.size())) select_tab(0);
    if (row() >= int(rows().size()) || !selectable(row()))
        cursor_.home(int(rows().size()), [&](int i) { return selectable(i); });
    cursor_.reveal(int(rows().size()), lines_);
}

void Menu::open(int tab) {
    open_ = true;
    capture.cancel();
    if (tab >= 0) select_tab(tab);
}

void Menu::select_tab(int tab) {
    tab_ = tab;
    capture.cancel();
    capture.slot = 0;
    cursor_ = {};
    cursor_.home(int(rows().size()), [&](int i) { return selectable(i); });
    cursor_.reveal(int(rows().size()), lines_);
}

Box Menu::row_bounds(int row) const {
    return {panel_.x + 4, content_ + (row - cursor_.first) * height_, panel_.w - 8, height_};
}

void Menu::layout(Box safe, MenuStyle style) {
    style_ = style;
    int count = 1;
    bool columns = false;
    for (const auto& page : pages_) {
        count = std::max(count, int(page.rows.size()));
        columns |= page.binding_columns;
    }
    count = std::min(count, style.max_rows);
    const int reserved = columns ? 6 : 5;
    height_ = style.autosize ? std::max(12, std::min(safe.h / (count + reserved), safe.w / 14)) : style.row_height;
    const int header = style.list ? height_ + 4 : (columns ? 3 : 2) * height_ + 6;
    const int foot = style.footer_rows * height_ + 4;
    const int width = style.autosize ? std::max(216, height_ * (style.list ? 9 : 19)) : style.max_width;
    const int w = std::max(1, std::min(safe.w - 4, width));
    const int h = std::max(1, std::min(safe.h - 4, header + count * height_ + foot));
    panel_ = {safe.x + (safe.w - w) / 2, safe.y + (safe.h - h) / 2, w, h};
    content_ = panel_.y + header;
    footer_ = panel_.y + h - foot + 2;
    const int close_width = std::max(56, height_ * 3);
    close_ = {panel_.x + w - close_width - 6, panel_.y + 2, close_width, height_};
    lines_ = std::min(count, std::max(1, (h - header - foot) / height_));
    cursor_.reveal(int(rows().size()), lines_);
    tabs_.resize(style.list ? 0 : pages_.size());
    if (!tabs_.empty()) {
        const int tw = (w - 8) / int(tabs_.size());
        for (int i = 0; i < int(tabs_.size()); ++i)
            tabs_[i] = {panel_.x + 4 + i * tw, panel_.y + height_ + 4, tw - 2, height_};
    }
}

int Menu::binding_split(Box box) const {
    return box.x + std::min(box.w * 2 / 3, 232 * std::max(1, height_ / 18));
}

int Menu::binding_start(Box box) const {
    return std::min(box.x + box.w * 4 / 11, binding_split(box) - 16);
}

void Menu::scroll(int by) {
    if (is_open() && !capture.waiting())
        cursor_.scroll(int(rows().size()), by, [&](int i) { return selectable(i); });
}

Menu::Result Menu::edit(MenuCommand command) {
    if (row() >= int(rows().size()) || !selectable(row())) return {};
    const auto& item = rows()[row()];
    if (!item.reason.empty()) return {};
    const bool activate = command == MenuCommand::Activate;
    const int direction = command == MenuCommand::Left ? -1 : 1;
    if (item.kind == MenuRowKind::binding) {
        if (command == MenuCommand::Clear) return {Kind::clear};
        if (activate)
            capture.start(row(), item.device, item.capture_ns);
        else if (item.slots == 2)
            capture.slot = direction > 0;
    } else if (item.kind == MenuRowKind::value || (item.kind == MenuRowKind::step_action && !activate)) {
        if (command != MenuCommand::Clear) return {Kind::adjust, direction};
    } else if (activate && (item.kind == MenuRowKind::action || item.kind == MenuRowKind::step_action)) {
        return {Kind::activate};
    }
    return {};
}

Menu::Result Menu::command(MenuCommand command) {
    if (!open_) return {};
    using enum MenuCommand;
    if (capture.waiting()) {
        if (command == Close) capture.cancel();
        return {};
    }
    if (!capture.note().empty()) capture.cancel();
    switch (command) {
    case Up: case Down:
        cursor_.step(int(rows().size()), command == Up ? -1 : 1, [&](int i) { return selectable(i); });
        return {};
    case NextTab: case PrevTab:
        select_tab(step_tab(tab_, int(pages_.size()), command == NextTab ? 1 : -1));
        return {};
    case Close: return {Kind::close};
    default: return edit(command);
    }
}

Menu::Result Menu::tap(int x, int y) {
    if (!open_) return {};
    if (capture.waiting()) {
        capture.cancel();
        return {clear_.contains(x, y) ? Kind::clear : Kind::none};
    }
    if (!style_.list && close_.contains(x, y)) return {Kind::close};
    if (!panel_.contains(x, y)) return {style_.outside_closes ? Kind::close : Kind::none};
    if (auto tab = first_hit(tabs_.size(), x, y, [&](auto i) { return tabs_[i]; })) {
        if (tab_ != int(*tab) && *tab < pages_.size()) select_tab(int(*tab));
        return {};
    }
    for (int i = cursor_.first; i < std::min(cursor_.first + cursor_.visible, int(rows().size())); ++i) {
        auto box = row_bounds(i);
        if (!box.contains(x, y)) continue;
        if (!cursor_.select(i, int(rows().size()), [&](int r) { return selectable(r); })) return {};
        const auto& item = rows()[i];
        const int middle = box.x + box.w * 3 / 4;
        if (item.kind == MenuRowKind::binding) {
            if (!style_.binding_label_activates && x < binding_start(box)) return {};
            capture.slot = item.slots == 2 && x >= binding_split(box);
        } else if (item.kind == MenuRowKind::value ||
                   (item.kind == MenuRowKind::step_action && x < box.x + box.w - height_ * 2)) {
            return edit(x < middle ? MenuCommand::Left : MenuCommand::Right);
        }
        return edit(MenuCommand::Activate);
    }
    return {};
}

std::span<const UiDraw> Menu::draw(Box output, std::string_view title, const MenuHints& hints) {
    drawing_.clear();
    clear_ = {};
    if (!open_) return drawing_;
    using enum UiDraw::Align;
    const int font = std::max(style_.autosize ? 10 : 8, height_ / 2);
    const auto fill = [&](Box b, std::uint32_t c) { drawing_.push_back({UiDraw::Kind::fill, b, c}); };
    const auto text = [&](Box b, std::string_view s, std::uint32_t c, UiDraw::Align align = left) {
        if (!s.empty()) drawing_.push_back({UiDraw::Kind::text, b, c, std::string(s), 0, align, font});
    };
    const auto frame = [&](Box b, std::uint32_t c) {
        fill({b.x, b.y, b.w, 1}, c);
        fill({b.x, b.y + b.h - 1, b.w, 1}, c);
        fill({b.x, b.y + 1, 1, b.h - 2}, c);
        fill({b.x + b.w - 1, b.y + 1, 1, b.h - 2}, c);
    };
    fill(output, kDim);
    fill(panel_, kPanel);
    frame(panel_, kBorder);
    text({panel_.x + 8, panel_.y + 2, panel_.w - 16, height_}, title, kTitle, style_.list ? center : left);
    if (!style_.list) {
        frame(close_, kBorder);
        text(close_, "Close", kText, center);
    }
    for (int i = 0; i < int(tabs_.size()); ++i) {
        if (i == tab_) fill(tabs_[i], kTabOn);
        frame(tabs_[i], kBorder);
        const auto& page = pages_[i];
        const auto label = !page.short_title.empty() && int(page.title.size()) * font > tabs_[i].w - 2
            ? page.short_title : page.title;
        text(inset(tabs_[i], 1), label, i == tab_ ? kTitle : kText, center);
    }
    const auto columns = [&](Box b, std::string_view label, std::string_view first,
                             std::string_view second, bool header, bool focus) {
        const int split = binding_split(b), start = binding_start(b);
        text({b.x + 4, b.y, start - b.x - 6, b.h}, label, header ? kMuted : kText);
        for (int slot = 0; slot < 2; ++slot) {
            const int x = slot ? split : start, right_edge = slot ? b.x + b.w - 2 : split;
            const Box cell{x, b.y + 1, right_edge - x - 2, b.h - 2};
            if (!header) {
                const bool selected = focus && int(capture.slot) == slot;
                if (selected) fill(cell, kTabOn);
                frame(cell, selected ? kTitle : kBorder);
            }
            text(inset(cell, 2), slot ? second : first, kValue, center);
        }
    };
    if (!pages_.empty() && pages_[tab_].binding_columns)
        columns({panel_.x + 4, content_ - height_, panel_.w - 8, height_},
                "Action", "Primary", "Secondary", true, false);
    const int end = std::min(cursor_.first + cursor_.visible, int(rows().size()));
    for (int i = cursor_.first; i < end; ++i) {
        const auto& item = rows()[i];
        Box b = row_bounds(i);
        const bool focus = i == row() && item.selectable();
        if (focus) fill(b, kSelected);
        if (style_.list) frame(b, kBorder);
        const auto line = inset(b, 4);
        const auto kind = item.kind;
        if (kind == MenuRowKind::binding_header || (kind == MenuRowKind::binding && item.slots == 2)) {
            columns(b, item.label, item.value, item.secondary, kind == MenuRowKind::binding_header, focus);
            continue;
        }
        const bool disabled = !item.reason.empty() || kind == MenuRowKind::status;
        std::string value = item.reason.empty() ? item.value : item.reason;
        auto label = line;
        if (!value.empty()) {
            const auto ink = disabled ? kMuted : kValue;
            if (!disabled && (kind == MenuRowKind::value || kind == MenuRowKind::step_action))
                value = "< " + value + " >";
            const int value_width = std::clamp(int(value.size()) * std::max(8, font / 2), line.w / 3, line.w * 2 / 3);
            label.w -= value_width + 4;
            if (kind == MenuRowKind::step_action && !disabled) {
                const int go = height_ * 2 - 4;
                label.w -= go;
                text({line.x + line.w - go, line.y, go, line.h}, "Go", kTitle, right);
                text({line.x + label.w + 4, line.y, value_width, line.h}, value, ink, right);
            } else {
                text({line.x + line.w - value_width, line.y, value_width, line.h}, value, ink, right);
            }
        }
        text(label, item.label, disabled || kind == MenuRowKind::text ? kMuted : kText, style_.list ? center : left);
    }
    const auto arrow = [&](int y, std::string_view label) {
        const Box box{panel_.x + panel_.w - 12, y, 10, 8};
        fill(box, kPanel);
        text(box, label, kTitle, center);
    };
    if (cursor_.first > 0) arrow(content_ - 5, "^");
    if (end < int(rows().size())) arrow(content_ + (end - cursor_.first) * height_ - 3, "v");

    int y = footer_;
    const auto foot = [&](std::string_view label, std::uint32_t ink) {
        text({panel_.x + 8, y, panel_.w - 16, height_}, label, ink, style_.list ? center : left);
        y += height_;
    };
    if (style_.footer_rows) {
        foot(capture.note().empty() ? hints.help : capture.note(), capture.note().empty() ? kText : kWarn);
        if (style_.footer_rows > 2) foot(hints.navigation, kMuted);
        if (style_.footer_rows > 1)
            foot(hints.save_problem.empty() ? hints.pages : hints.save_problem, hints.save_problem.empty() ? kMuted : kWarn);
    }
    if (capture.waiting() && capture.target().value() < int(rows().size())) {
        const auto& item = rows()[capture.target().value()];
        const int w = std::min(output.w - 4, std::max(272, font * 31));
        const int h = std::max(86, height_ * 4);
        const Box prompt{output.x + (output.w - w) / 2, output.y + (output.h - h) / 2, w, h};
        fill(prompt, kPanel | 0xFF000000);
        frame(prompt, kTitle);
        const int ph = h / 5;
        auto line = inset(Box{prompt.x, prompt.y + 3, w, ph}, 4);
        text(line, item.label + (item.slots == 1 ? "" : capture.slot ? ", secondary" : ", primary"), kTitle, center);
        line.y += ph;
        text(line, capture.device() == BindingDevice::keyboard ? "Press the new key" : "Press the new gamepad button", kText, center);
        line.y += ph;
        auto note = capture.note();
        if (note.empty()) {
            note = capture.timed()
                ? "Cancel or wait " + std::to_string((capture.remaining() + 999'999'999) / 1'000'000'000) + " s"
                : "Esc or Start: cancel";
        }
        text(line, note, kMuted, center);
        if (item.slots == 2) {
            clear_ = {prompt.x + w / 2 - 36, prompt.y + h - 26, 72, 20};
            frame(clear_, kBorder);
            text(clear_, "Clear", kText, center);
        }
    }
    return drawing_;
}
} // namespace def
