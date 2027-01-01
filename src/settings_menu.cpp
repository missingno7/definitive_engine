#include "definitive/settings_menu.hpp"
#include <cmath>

namespace def {
using namespace dialog_colour;
namespace {
constexpr std::uint32_t kTabOn = 0xFF4A5A88, kWarn = 0xFFFF9070;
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
    const auto page = page_id(), selected = row_id();
    const bool geometry_changed = !std::ranges::equal(pages_, pages, [](const auto& a, const auto& b) {
        return a.rows.size() == b.rows.size() && a.binding_columns == b.binding_columns;
    });
    pages_ = std::move(pages);
    if (!page.empty()) {
        const auto found = std::ranges::find(pages_, page, &MenuPage::id);
        tab_ = found == pages_.end() ? 0 : int(found - pages_.begin());
        const auto item = std::ranges::find(rows(), selected, &MenuRow::id);
        cursor_.row = item == rows().end() ? 0 : int(item - rows().begin());
        if (const auto* row = captured_row(); !capture_id().empty() && (page_id() != page || !row || !row->reason.empty()))
            capture.cancel();
    }
    if (tab_ >= int(pages_.size())) select_tab(0);
    if (safe_ && geometry_changed) layout_panel();
    else reveal();
}

Box Menu::row_bounds(std::string_view id) const {
    const auto item = std::ranges::find(rows(), id, &MenuRow::id);
    if (item == rows().end()) return {};
    const int row = int(item - rows().begin());
    return row >= cursor_.first && row < visible_end() ? row_bounds(row) : Box{};
}

void Menu::open(int tab) {
    open_ = true;
    capture.cancel();
    if (tab >= 0) select_tab(tab);
}

void Menu::focus(std::string_view page, std::string_view row) {
    const auto tab = std::ranges::find(pages_, page, &MenuPage::id);
    if (tab == pages_.end()) return;
    select_tab(int(tab - pages_.begin()));
    const auto item = std::ranges::find(rows(), row, &MenuRow::id);
    if (item != rows().end())
        cursor_.select(int(item - rows().begin()), int(rows().size()), [&](int i) { return selectable(i); });
}

std::vector<Box> Menu::targets() const {
    if (capture.waiting()) return {clear_};
    auto targets = tabs_;
    if (!style_.list) targets.push_back(close_);
    for (int i = cursor_.first; i < visible_end(); ++i)
        if (selectable(i)) targets.push_back(row_bounds(i));
    if (cursor_.first > 0) targets.push_back(up_);
    if (visible_end() < int(rows().size())) targets.push_back(down_);
    return targets;
}

void Menu::select_tab(int tab) {
    tab_ = tab;
    capture.cancel();
    capture.slot = 0;
    cursor_ = {};
    reveal();
}

void Menu::reveal() {
    if (row() >= int(rows().size()) || !selectable(row()))
        cursor_.home(int(rows().size()), [&](int i) { return selectable(i); });
    cursor_.reveal(int(rows().size()), lines_);
}

Box Menu::row_bounds(int row) const {
    const int margin = style_.list ? style_.list_margin : 4;
    const int gutter = style_.responsive && int(rows().size()) > lines_ ? std::max(12, font() + 4) + 4 : 0;
    return {panel_.x + margin, content_ + (row - cursor_.first) * row_stride(), panel_.w - 2 * margin - gutter, height_};
}

void Menu::layout(Box safe, MenuStyle style, std::optional<Box> output) {
    const auto full = output.value_or(safe);
    if (safe_ == safe && style_ == style && output_ == full) return;
    safe_ = safe;
    style_ = style;
    output_ = full;
    layout_panel();
}

void Menu::layout_panel() {
    const auto& safe = *safe_;
    const auto& style = style_;
    int count = 1;
    bool columns = false;
    for (const auto& page : pages_) {
        count = std::max(count, int(page.rows.size()));
        columns |= page.binding_columns;
    }
    count = std::min(count, style.max_rows);
    const int reserved = columns ? 6 : 5;
    height_ = style.autosize ? std::max(12, std::min(safe.h / (count + reserved), safe.w / 14)) : style.row_height;
    if (style.touch) {
        const int physical = style.pixels_per_mm > 0 ? int(std::ceil(style.pixels_per_mm * 7)) : 0;
        height_ = std::max({height_, style.list ? 26 : style.row_height, physical});
    }
    if (style.responsive)
        height_ = std::min(height_, std::max(16, safe.h / (style.list ? 5 : 8)));
    const int header = style.list ? height_ + style.list_margin : (columns ? 3 : 2) * height_ + 6;
    const int foot = style.footer_rows * height_ + (style.list ? style.list_margin : 4);
    const int width = style.responsive ? style.max_width
        : style.autosize ? std::max(216, height_ * (style.list ? 9 : 19)) : style.max_width;
    const int margin = style.responsive ? std::max(4, std::min(safe.w, safe.h) / 24) : 2;
    const int w = std::max(1, std::min(safe.w - 2 * margin, width));
    const int h = std::max(1, std::min(safe.h - 2 * margin, header + count * row_stride() - style.row_gap + foot));
    panel_ = {safe.x + (safe.w - w) / 2, safe.y + (safe.h - h) / 2, w, h};
    content_ = panel_.y + header;
    footer_ = panel_.y + h - foot + 2;
    const int close_width = std::max(56, height_ * 3);
    close_ = {panel_.x + w - close_width - 6, panel_.y + 2, close_width, height_};
    lines_ = std::min(count, std::max(1, (h - header - foot + style.row_gap) / row_stride()));
    reveal();
    const int arrow = std::max(12, font() + 4);
    const int arrow_x = panel_.x + panel_.w - arrow - 4;
    up_ = {arrow_x, style.responsive ? content_ : content_ - 7, arrow, arrow};
    down_ = {arrow_x, content_ + (lines_ - 1) * row_stride() + height_ - (style.responsive ? arrow : 7), arrow, arrow};
    if (style.responsive && lines_ == 1) down_.y = up_.y + arrow;
    const int prompt_w = std::min(output_.w - 4, std::max(272, font() * 31));
    const int prompt_h = std::max(86, height_ * 4);
    prompt_ = {output_.x + (output_.w - prompt_w) / 2, output_.y + (output_.h - prompt_h) / 2,
               prompt_w, prompt_h};
    clear_ = {prompt_.x + prompt_w / 2 - 36, prompt_.y + prompt_h - 26, 72, 20};
    tabs_.resize(style.list ? 0 : pages_.size());
    if (!tabs_.empty()) {
        const int tw = (w - 8) / int(tabs_.size());
        for (int i = 0; i < int(tabs_.size()); ++i)
            tabs_[i] = {panel_.x + 4 + i * tw, panel_.y + height_ + 4, tw - 2, height_};
    }
}

const MenuRow* Menu::captured_row() const {
    const auto target = capture.target();
    if (!target) return nullptr;
    if (target->id.empty())
        return *target >= 0 && *target < int(rows().size()) ? &rows()[*target] : nullptr;
    const auto row = std::ranges::find(rows(), target->id, &MenuRow::id);
    return row == rows().end() ? nullptr : &*row;
}

int Menu::binding_split(Box box) const {
    return box.x + std::min(box.w * 2 / 3, 232 * std::max(1, height_ / 18));
}

int Menu::binding_start(Box box) const {
    return std::min(box.x + box.w * 4 / 11, binding_split(box) - 16);
}

// Between the arrows of "< value >", wherever the row's width puts them.
int Menu::value_middle(Box box, const MenuRow& item) const {
    const bool arrows = !style_.list || item.value.starts_with('<');
    if (!arrows) return box.x + box.w * 3 / 4;
    const auto line = inset(box, std::max(4, height_ / 3));
    const int go = item.kind == MenuRowKind::step_action ? height_ * 2 - 4 : 0;
    const int characters = int(item.value.size()) + (style_.list ? 0 : 4);
    const int width = std::min(characters * std::max(8, font() / 2), line.w * 2 / 3);
    return line.x + line.w - go - width / 2;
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
            capture.start({row(), item.id}, item.device, item.capture_ns);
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
    if (!open_ || !safe_) return {};
    if (capture.waiting()) {
        const auto* item = captured_row();
        const bool clear = item && item->slots == 2 && clear_.contains(x, y);
        capture.cancel();
        return {clear ? Kind::clear : Kind::none};
    }
    if (!style_.list && close_.contains(x, y)) return {Kind::close};
    if (!panel_.contains(x, y)) return {style_.outside_closes ? Kind::close : Kind::none};
    const bool up = cursor_.first > 0 && up_.contains(x, y);
    if (up || (visible_end() < int(rows().size()) && down_.contains(x, y))) {
        scroll(up ? 1 : -1);
        return {};
    }
    if (auto tab = first_hit(tabs_.size(), x, y, [&](auto i) { return tabs_[i]; })) {
        if (tab_ != int(*tab) && *tab < pages_.size()) select_tab(int(*tab));
        return {};
    }
    for (int i = cursor_.first; i < visible_end(); ++i) {
        auto box = row_bounds(i);
        if (!box.contains(x, y)) continue;
        if (!cursor_.select(i, int(rows().size()), [&](int r) { return selectable(r); })) return {};
        const auto& item = rows()[i];
        if (item.kind == MenuRowKind::binding) {
            if (!style_.binding_label_activates && x < binding_start(box)) return {};
            capture.slot = item.slots == 2 && x >= binding_split(box);
        } else if (item.kind == MenuRowKind::value ||
                   (item.kind == MenuRowKind::step_action && x < box.x + box.w - height_ * 2)) {
            return edit(x < value_middle(box, item) ? MenuCommand::Left : MenuCommand::Right);
        }
        return edit(MenuCommand::Activate);
    }
    return {};
}

std::vector<UiDraw> Menu::draw(std::string_view title, const MenuHints& hints) const {
    std::vector<UiDraw> drawing;
    if (!open_ || !safe_ || panel_.w < 12) return drawing;
    using enum UiDraw::Align;
    const int font = this->font();
    const auto fill = [&](Box b, std::uint32_t c) { drawing.push_back({UiDraw::Kind::fill, b, c}); };
    const auto text = [&](Box b, std::string_view s, std::uint32_t c, UiDraw::Align align = left, int size = 0) {
        if (!s.empty()) drawing.push_back({UiDraw::Kind::text, b, c, std::string(s), 0, align, size ? size : font});
    };
    using Surface = UiDraw::Surface;
    const auto card = [&](Box b, std::uint32_t c, Surface role, std::uint32_t border = 0) {
        drawing.push_back(UiDraw::card(b, c, role, border));
    };
    fill(output_, kDim);
    card(panel_, kPanel, Surface::panel, kBorder);
    text({panel_.x + 8, panel_.y + 2, (style_.responsive && !style_.list ? close_.x - panel_.x : panel_.w) - 16, height_}, title, kTitle,
         style_.list ? center : left, style_.title_pixels);
    if (!style_.list) {
        card(close_, kPanel, Surface::button, kBorder);
        text(close_, "Close", kText, center);
    }
    for (int i = 0; i < int(tabs_.size()); ++i) {
        card(tabs_[i], i == tab_ ? kTabOn : kPanel, Surface::button, kBorder);
        const auto& page = pages_[i];
        const int glyph = std::max(8, font / 8 * 8);
        const auto label = !page.short_title.empty() && int(page.title.size()) * glyph > tabs_[i].w - 2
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
                card(cell, selected ? kTabOn : kPanel, Surface::button, selected ? kTitle : kBorder);
            }
            text(inset(cell, 2), slot ? second : first, kValue, center);
        }
    };
    if (tab_ < int(pages_.size()) && pages_[tab_].binding_columns)
        columns({panel_.x + 4, content_ - height_, panel_.w - 8, height_},
                "Action", "Primary", "Secondary", true, false);
    const int end = visible_end();
    const bool center_list = style_.list && std::ranges::none_of(rows(), [](const MenuRow& r) {
        return !r.value.empty() || !r.hint.empty() || !r.reason.empty();
    });
    for (int i = cursor_.first; i < end; ++i) {
        const auto& item = rows()[i];
        Box b = row_bounds(i);
        const bool focus = i == row() && item.selectable();
        if (focus || style_.list)
            card(b, focus ? kSelected : kPanel, focus ? Surface::selection : Surface::button,
                 style_.list ? kBorder : 0);
        const auto line = inset(b, std::max(4, height_ / 3));
        const auto kind = item.kind;
        if (kind == MenuRowKind::binding_header || (kind == MenuRowKind::binding && item.slots == 2)) {
            columns(b, item.label, item.value, item.secondary, kind == MenuRowKind::binding_header, focus);
            continue;
        }
        const bool disabled = !item.reason.empty() || kind == MenuRowKind::status;
        std::string value = !item.reason.empty() ? item.reason : !item.value.empty() ? item.value : item.hint;
        if (style_.responsive && disabled && int(value.size()) * 8 > line.w / 2)
            value.clear(); // The focused row puts its full reason in the footer.
        auto label = line;
        if (!value.empty()) {
            const auto ink = disabled || item.value.empty() ? kMuted : kValue;
            if (!disabled && !style_.list && (kind == MenuRowKind::value || kind == MenuRowKind::step_action))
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
        text(label, item.label, disabled || kind == MenuRowKind::text ? kMuted
             : !style_.list && kind == MenuRowKind::action ? kValue : kText, center_list ? center : left);
    }
    const auto arrow = [&](Box box, bool up) {
        card(box, kSelected, Surface::button, kBorder);
        for (int i = 0; i < 4; ++i)
            fill({box.x + box.w / 2 - i, box.y + box.h / 2 + (up ? i - 2 : 1 - i), 2 * i + 1, 1}, kTitle);
    };
    if (cursor_.first > 0) arrow(up_, true);
    if (end < int(rows().size())) arrow(down_, false);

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
    if (const auto* item = captured_row()) {
        card(prompt_, kPanel | 0xFF000000, Surface::panel, kTitle);
        const int ph = prompt_.h / 5;
        auto line = inset(Box{prompt_.x, prompt_.y + 3, prompt_.w, ph}, 4);
        text(line, item->label + (item->slots == 1 ? "" : capture.slot ? ", secondary" : ", primary"), kTitle, center);
        line.y += ph;
        text(line, capture.device() == BindingDevice::keyboard ? "Press the new key" : "Press the new gamepad button", kText, center);
        line.y += ph;
        auto note = capture.note();
        if (note.empty()) {
            note = capture.timed()
                ? "Cancel or wait " + std::to_string((capture.remaining() + 999'999'999) / 1'000'000'000) + " s"
                : hints.capture_cancel.empty() ? "Esc or Start: cancel" : std::string(hints.capture_cancel);
        }
        text(line, note, kMuted, center);
        if (item->slots == 2) {
            card(clear_, kPanel, Surface::button, kBorder);
            text(clear_, "Clear", kText, center);
        }
    }
    return drawing;
}
} // namespace def
