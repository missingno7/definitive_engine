#include "definitive/settings_menu.hpp"
#include <array>
#include <cmath>

namespace def {
using namespace dialog_colour;
namespace {
constexpr std::uint32_t kTabOn = 0xFF4A5A88, kWarn = 0xFFFF9070;
Box inset(Box box, int x, int y = 0) {
    return {box.x + x, box.y + y, box.w - 2 * x, box.h - 2 * y};
}

std::string value_with_arrows(std::string_view value) {
    return "< " + std::string(value) + " >";
}
}

const std::vector<MenuRow>& Menu::rows() const {
    static const std::vector<MenuRow> empty;
    return tab_ >= int(pages_.size()) ? empty : pages_[tab_].rows;
}

bool Menu::visible_tab(int tab) const {
    return !pages_[tab].rows.empty();
}

int Menu::next_tab(int tab, int direction) const {
    const int count = int(pages_.size());
    for (int i = 0; i < count; ++i) {
        tab = (tab + count + direction) % count;
        if (visible_tab(tab)) return tab;
    }
    return 0;
}

void Menu::first_row() {
    const int count = int(rows().size());
    cursor_.home(count, [&](int i) { return rows()[i].reason.empty(); });
    if (cursor_.row == count)
        cursor_ = {};
}

void Menu::pages(std::vector<MenuPage> pages) {
    const auto page = page_id(), selected = row_id();
    const bool geometry_changed = pages != pages_;
    pages_ = std::move(pages);
    if (!page.empty()) {
        const auto found = std::ranges::find(pages_, page, &MenuPage::id);
        tab_ = found == pages_.end() ? 0 : int(found - pages_.begin());
        const auto item = std::ranges::find(rows(), selected, &MenuRow::id);
        if (item != rows().end()) cursor_.row = int(item - rows().begin());
        else first_row();
        if (const auto* row = captured_row(); !capture_id().empty() && (page_id() != page || !row || !row->reason.empty()))
            capture.cancel();
    }
    if (tab_ >= int(pages_.size())) select_tab(0);
    if (tab_ < int(pages_.size()) && !visible_tab(tab_)) select_tab(next_tab(tab_, 1));
    if (safe_ && (geometry_changed || !open_)) layout_panel();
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
        cursor_.select(int(item - rows().begin()), int(rows().size()));
}

std::vector<Box> Menu::targets() const {
    if (capture.waiting()) return {clear_, cancel_};
    std::vector<Box> targets;
    for (int i = 0; i < int(tabs_.size()); ++i)
        if (visible_tab(i)) targets.push_back(tabs_[i]);
    if (!style_.list) targets.push_back(close_);
    for (int i = cursor_.first; i < visible_end(); ++i)
        targets.push_back(row_bounds(i));
    if (cursor_.first > 0) targets.push_back(up_);
    if (visible_end() < int(rows().size())) targets.push_back(down_);
    return targets;
}

void Menu::select_tab(int tab) {
    if (tab < int(pages_.size()) && !visible_tab(tab)) tab = next_tab(tab, 1);
    tab_ = tab;
    capture.cancel();
    capture.slot = 0;
    cursor_ = {};
    first_row();
    if (safe_) layout_panel();
    else reveal();
}

void Menu::reveal() {
    cursor_.reveal(int(rows().size()), lines_);
}

Box Menu::row_bounds(int row) const {
    const int pad = std::max(4, header_height_ / 6);
    const int gutter = int(rows().size()) > lines_ ? up_.w + pad : 0;
    return {panel_.x + pad, content_ + (row - cursor_.first) * row_stride(),
            panel_.w - 2 * pad - gutter, height_};
}

void Menu::layout(Box safe, MenuStyle style, std::optional<Box> output) {
    const auto full = output.value_or(safe);
    if (safe_ == safe && style_ == style && output_ == full) return;
    safe_ = safe;
    style_ = style;
    output_ = full;
    panel_ = {};
    layout_panel();
}

void Menu::layout_panel() {
    const auto safe = *safe_;
    const auto type = style_.type;
    const int outer = std::max(4, std::min(safe.w, safe.h) / 28);
    const int max_width = std::max(1, safe.w - 2 * outer);
    const int max_height = std::max(1, safe.h - 2 * outer);
    const int physical = style_.touch && style_.pixels_per_mm > 0 ? int(std::lround(7 * style_.pixels_per_mm)) : 0;
    int base = physical ? std::max(1, std::min(physical, max_height / 8)) : std::clamp(max_height / 10, 22, 64);
    if (physical && !style_.list) {
        const int columns_heading = std::ranges::any_of(pages_, &MenuPage::binding_columns) ? 1 : 0;
        const auto room = [&](int row) {
            const int heading = std::max(16, 2 * row / 3);
            return (max_height - (2 + columns_heading + style_.footer_rows) * heading -
                    2 * std::max(4, heading / 6)) / row;
        };
        for (int shorter = base - 1; shorter > 0 && shorter * 100 >= base * 90; --shorter)
            if (room(shorter) > room(base)) { base = shorter; break; }
    }
    header_height_ = std::max(16, 2 * base / 3);
    const int pad = std::max(4, header_height_ / 6);
    const int arrow = std::max(12, header_height_ / 2);
    const bool bindings = tab_ < int(pages_.size()) && pages_[tab_].binding_columns;
    const auto tab_width = [&](int px) {
        int width = 2 * pad;
        if (!style_.list) for (const auto& page : pages_) width += type.extent(page.title, px).w + 2 * pad;
        return width;
    };
    const auto has_secondary = [](const MenuPage& page) {
        return std::ranges::any_of(page.rows, [](const auto& row) { return row.kind == MenuRowKind::binding && row.slots == 2; });
    };
    const auto measure_rows = [&](const MenuPage& page, int px) {
        std::array<int, 3> widths{};
        const auto add = [&](int col, std::string_view text) {
            widths[col] = std::max(widths[col], type.extent(text, px).w);
        };
        if (page.binding_columns) { add(0, "Action"); add(1, has_secondary(page) ? "Primary" : "Binding"); if (has_secondary(page)) add(2, "Secondary"); }
        for (const auto& row : page.rows) {
            add(0, row.label);
            if (row.kind == MenuRowKind::binding) {
                add(1, row.value); add(2, row.secondary);
            } else if (row.kind == MenuRowKind::value) add(1, value_with_arrows(row.value));
        }
        return widths;
    };
    const int padding = 6 * pad + arrow;
    const auto needed = [&](const MenuPage& page, int px, bool stack) {
        const auto [label, value, secondary] = measure_rows(page, px);
        return padding + (stack ? std::max(label, value + secondary + pad) : label + value + secondary);
    };
    const int min = type.minimum();
    const bool keep_panel = open_ && panel_.w > 0;
    int width = panel_.w;
    if (!keep_panel) {
        width = std::max(style_.max_width, tab_width(min));
        for (const auto& page : pages_) width = std::max(width, needed(page, min, false));
        width = std::min(max_width, width);
    }
    const MenuPage empty{};
    const auto& active = tab_ < int(pages_.size()) ? pages_[tab_] : empty;
    secondary_ = has_secondary(active);
    stacked_ = needed(active, min, false) > width;
    title_font_ = type.largest(std::max(min, header_height_ * 3 / 5), [&](int px) {
        return type.extent("Settings", px).h <= header_height_ - 2;
    });
    tab_font_ = type.largest(title_font_, [&](int px) {
        return tab_width(px) <= width && type.extent("Gamepad", px).h <= header_height_ - 2;
    });
    const auto row_font = [&](const MenuPage& page, bool stack) {
        return type.largest(title_font_, [&](int px) {
            return needed(page, px, stack) <= width && type.extent("Primary", px).h <= base - 4;
        });
    };
    const auto row_height = [&](bool stack, int font) {
        return stack ? std::max(base, 2 * type.extent("Primary", font).h + pad) : base;
    };
    row_font_ = row_font(active, stacked_);
    const auto widths = measure_rows(active, row_font_);
    value_start_ = stacked_ ? 0 : widths[0] + 2 * pad;
    primary_width_ = widths[1] + 2;
    secondary_width_ = widths[2] + 2;
    height_ = row_height(stacked_, row_font_);
    const int main_header = pad + header_height_ * (style_.list ? 1 : 2);
    const int header = main_header + (bindings ? header_height_ : 0);
    const int foot = style_.footer_rows * header_height_ + pad;
    if (!keep_panel) {
        int body = base;
        for (const auto& page : pages_) {
            if (page.rows.empty()) {
                if (page.binding_columns) body = std::max(body, base + header_height_);
                continue;
            }
            const bool stack = needed(page, min, false) > width;
            const int stride = row_height(stack, row_font(page, stack));
            const int column_header = page.binding_columns ? header_height_ : 0;
            const int room = (max_height - main_header - foot - column_header) / stride;
            const int count = std::min(style_.max_rows, int(page.rows.size()));
            body = std::max(body, column_header + std::clamp(room, 1, count) * stride);
        }
        const int h = main_header + body + foot;
        panel_ = {safe.x + (safe.w - width) / 2, safe.y + (safe.h - h) / 2, width, h};
    }
    lines_ = std::clamp((panel_.h - header - foot) / row_stride(), 1, style_.max_rows);
    content_ = panel_.y + header;
    footer_ = panel_.y + panel_.h - foot;
    const int close_width = type.extent("Close", tab_font_).w + 2 * pad;
    close_ = {panel_.x + width - pad - close_width, panel_.y + pad, close_width, header_height_};
    tabs_.clear();
    if (!style_.list) {
        const int remaining = std::max(0, width - tab_width(tab_font_));
        const int extra = pages_.empty() ? 0 : remaining / int(pages_.size());
        int x = panel_.x + pad;
        for (const auto& page : pages_) {
            const int w = type.extent(page.title, tab_font_).w + 2 * pad + extra;
            tabs_.push_back({x, panel_.y + pad + header_height_, w - 1, header_height_});
            x += w;
        }
    }
    up_ = {panel_.x + width - arrow - pad, content_, arrow, arrow};
    down_ = {up_.x, content_ + lines_ * row_stride() - arrow, arrow, arrow};
    const int prompt_height = 3 * height_ + 2 * pad;
    prompt_ = {panel_.x, panel_.y + (panel_.h - prompt_height) / 2, width, prompt_height};
    const int button_width = (width - 3 * pad) / 2;
    clear_ = {prompt_.x + pad, prompt_.y + pad + 2 * height_, button_width, height_};
    cancel_ = {clear_.x + button_width + pad, clear_.y, button_width, height_};
    reveal();
}

const MenuRow* Menu::captured_row() const {
    const auto target = capture.target();
    if (!target) return nullptr;
    const auto row = std::ranges::find(rows(), *target, &MenuRow::id);
    return row == rows().end() ? nullptr : &*row;
}

int Menu::binding_split(Box box) const {
    if (!secondary_) return box.x + box.w;
    const int room = box.w - value_start_;
    const int split = std::clamp(room / 2, primary_width_, std::max(primary_width_, room - secondary_width_));
    return box.x + value_start_ + split;
}

int Menu::binding_start(Box box) const { return box.x + value_start_; }
int Menu::value_middle(Box box, const MenuRow&) const { return box.x + (box.w + value_start_) / 2; }

void Menu::scroll(int by) {
    if (is_open() && !capture.waiting())
        cursor_.scroll(int(rows().size()), by, [](int) { return true; });
}

Menu::Result Menu::edit(MenuCommand command) {
    if (row() >= int(rows().size())) return {};
    const auto& item = rows()[row()];
    if (!item.reason.empty()) return {};
    const bool activate = command == MenuCommand::Activate;
    const int direction = command == MenuCommand::Left ? -1 : 1;
    if (item.kind == MenuRowKind::binding) {
        if (command == MenuCommand::Clear) return {Kind::clear};
        if (activate)
            capture.start(item.id, item.device, item.capture_ns);
        else if (item.slots == 2)
            capture.slot = direction > 0;
    } else if (item.kind == MenuRowKind::value) {
        if (command != MenuCommand::Clear) return {Kind::adjust, direction};
    } else if (activate && item.kind == MenuRowKind::action) {
        return {Kind::activate};
    }
    return {};
}

Menu::Result Menu::command(MenuCommand command) {
    if (!open_) return {};
    if (capture.waiting()) {
        if (command == MenuCommand::Close) capture.cancel();
        return {};
    }
    if (!capture.note().empty()) capture.cancel();
    switch (command) {
    case MenuCommand::Up: case MenuCommand::Down:
        cursor_.step(int(rows().size()), command == MenuCommand::Up ? -1 : 1);
        return {};
    case MenuCommand::NextTab: case MenuCommand::PrevTab:
        select_tab(next_tab(tab_, command == MenuCommand::NextTab ? 1 : -1));
        return {};
    case MenuCommand::Close: return {Kind::close};
    default: return edit(command);
    }
}

Menu::Result Menu::tap(int x, int y) {
    if (!open_ || !safe_) return {};
    if (capture.waiting()) {
        const auto* item = captured_row();
        const bool clear = item && clear_.contains(x, y);
        if (!clear && !cancel_.contains(x, y)) return {};
        capture.cancel();
        return {clear ? Kind::clear : Kind::none};
    }
    if (!style_.list && close_.contains(x, y)) return {Kind::close};
    if (!panel_.contains(x, y)) return {Kind::none};
    const bool up = cursor_.first > 0 && up_.contains(x, y);
    if (up || (visible_end() < int(rows().size()) && down_.contains(x, y))) {
        scroll(up ? 1 : -1);
        return {};
    }
    if (auto tab = first_hit(tabs_.size(), x, y, [&](auto i) { return visible_tab(int(i)) ? tabs_[i] : Box{}; })) {
        if (tab_ != int(*tab) && *tab < pages_.size()) select_tab(int(*tab));
        return {};
    }
    for (int i = cursor_.first; i < visible_end(); ++i) {
        auto box = row_bounds(i);
        if (!box.contains(x, y)) continue;
        if (!cursor_.select(i, int(rows().size()))) return {};
        const auto& item = rows()[i];
        if (item.kind == MenuRowKind::binding) {
            if (x < binding_start(box)) return {};
            capture.slot = item.slots == 2 && x >= binding_split(box);
        } else if (item.kind == MenuRowKind::value) {
            return edit(x < value_middle(box, item) ? MenuCommand::Left : MenuCommand::Right);
        }
        return edit(MenuCommand::Activate);
    }
    return {};
}

std::vector<UiDraw> Menu::draw(std::string_view title, const MenuHints& hints) const {
    std::vector<UiDraw> drawing;
    if (!open_ || !safe_ || panel_.w < 16) return drawing;
    using Role = UiDraw::TextRole;
    using Surface = UiDraw::Surface;
    const int pad = std::max(4, header_height_ / 6);
    const int row_font = row_font_;
    const auto text = [&](Box b, std::string_view label, std::uint32_t color, UiDraw::Align align,
                          int pixels, Role role) {
        if (label.empty() || b.w <= 0 || b.h <= 0) return;
        drawing.push_back({UiDraw::Kind::text, b, color, std::string(label), 0, align, pixels,
                           Surface::button, 0, role});
    };
    const auto button = [&](Box b, std::string_view label, bool active, int pixels, Role role) {
        drawing.push_back(UiDraw::card(b, active ? kTabOn : kPanel, Surface::button, kBorder));
        text(b, label, active ? kTitle : kText, UiDraw::Align::center, pixels, role);
    };
    const auto one_line = [&](Box b, std::string message, int pixels, std::uint32_t color) {
        pixels = style_.type.largest(pixels, [&](int size) {
            const auto ink = style_.type.extent(message, size);
            return ink.w <= b.w && ink.h <= b.h;
        });
        const auto fits = [&](std::string_view s) { return style_.type.extent(s, pixels).w <= b.w; };
        if (!message.empty() && !fits(message)) {
            std::size_t end = message.size();
            do {
                --end;
                while (end && (static_cast<unsigned char>(message[end]) & 0xC0u) == 0x80u) --end;
                message.resize(end);
                message.append("...");
            } while (end && !fits(message));
            if (!fits(message)) return;
        }
        text(b, message, color, style_.list ? UiDraw::Align::center : UiDraw::Align::left, pixels, Role::help);
    };
    drawing.push_back({UiDraw::Kind::fill, output_, kDim});
    drawing.push_back(UiDraw::card(panel_, kPanel, Surface::panel, kBorder));
    const int title_width = style_.list ? panel_.w - 2 * pad : close_.x - panel_.x - 2 * pad;
    text({panel_.x + pad, panel_.y + pad, title_width, header_height_}, title, kTitle,
         style_.list ? UiDraw::Align::center : UiDraw::Align::left, title_font_, Role::title);
    if (!style_.list) button(close_, "Close", false, tab_font_, Role::tab);
    for (std::size_t i = 0; i < tabs_.size(); ++i)
        if (visible_tab(int(i))) button(tabs_[i], pages_[i].title, i == std::size_t(tab_), tab_font_, Role::tab);

    const auto binding_columns = [&](Box box, std::string_view label, std::string_view primary,
                                     std::string_view secondary, bool heading, bool focused) {
        Box name = inset(box, pad);
        if (stacked_ && !heading) {
            name.h = box.h / 2;
            box.y += name.h;
            box.h -= name.h;
        } else name.w = std::max(0, binding_start(box) - name.x - 1);
        if (!heading || !stacked_) text(name, label, heading ? kMuted : kText, UiDraw::Align::left, row_font, Role::row);
        const int start = binding_start(box), split = binding_split(box);
        const Box first{start, box.y, split - start, box.h};
        const Box second{split, box.y, box.x + box.w - split, box.h};
        if (focused)
            drawing.push_back(UiDraw::card(capture.slot ? second : first, kTabOn, Surface::selection, kBorder));
        text(inset(first, 1), primary, heading ? kMuted : kValue, UiDraw::Align::center, row_font, Role::row);
        text(inset(second, 1), secondary, heading ? kMuted : kValue, UiDraw::Align::center, row_font, Role::row);
    };
    if (!pages_.empty() && pages_[tab_].binding_columns) {
        const auto line = row_bounds(cursor_.first);
        binding_columns({line.x, content_ - header_height_, line.w, header_height_},
                        "Action", secondary_ ? "Primary" : "Binding", secondary_ ? "Secondary" : "", true, false);
    }
    for (int i = cursor_.first; i < visible_end(); ++i) {
        const auto& item = rows()[i];
        const auto box = row_bounds(i);
        const bool selected = i == row(), disabled = !item.reason.empty();
        if (selected) drawing.push_back(UiDraw::card(box, kSelected, Surface::selection));
        if (item.kind == MenuRowKind::binding) {
            binding_columns(box, item.label, item.value, item.secondary, false, selected);
            continue;
        }
        auto label = inset(box, pad);
        const auto ink = disabled ? kMuted : kText;
        if (item.kind != MenuRowKind::value) {
            text(label, item.label, ink, style_.list ? UiDraw::Align::center : UiDraw::Align::left, row_font, Role::row);
            continue;
        }
        Box value = label;
        if (stacked_) {
            label.h = box.h / 2;
            value.y += label.h;
            value.h -= label.h;
        } else {
            label.w = value_start_ - pad;
            value.x = box.x + value_start_;
            value.w = box.x + box.w - pad - value.x;
        }
        text(label, item.label, ink, UiDraw::Align::left, row_font, Role::row);
        text(value, disabled ? item.value : value_with_arrows(item.value), disabled ? kMuted : kValue,
             UiDraw::Align::right, row_font, Role::row);
    }
    const auto arrow = [&](Box b, bool up) {
        drawing.push_back(UiDraw::card(b, kPanel, Surface::button, kBorder));
        const int half = std::max(2, b.w / 5);
        const int middle = b.x + b.w / 2;
        const int top = b.y + (b.h - half) / 2;
        for (int i = 0; i < half; ++i) {
            const int radius = up ? i : half - i - 1;
            drawing.push_back({UiDraw::Kind::fill, {middle - radius, top + i, 2 * radius + 1, 1}, kText});
        }
    };
    if (cursor_.first > 0) arrow(up_, true);
    if (visible_end() < int(rows().size())) arrow(down_, false);
    const auto& help = !hints.save_problem.empty() ? hints.save_problem : !hints.help.empty() ? hints.help : hints.pages;
    if (style_.footer_rows)
        one_line({panel_.x + pad, footer_, panel_.w - 2 * pad, header_height_},
                 help, row_font, hints.save_problem.empty() ? kMuted : kWarn);

    if (const auto* item = captured_row()) {
        drawing.push_back(UiDraw::card(prompt_, kPanel | 0xFF000000, Surface::panel, kTitle));
        Box line{prompt_.x + pad, prompt_.y + pad, prompt_.w - 2 * pad, height_};
        text(line, item->label + (item->slots == 1 ? "" : capture.slot ? ", secondary" : ", primary"), kTitle, UiDraw::Align::center, row_font, Role::row);
        line.y += height_;
        auto prompt = capture.note();
        if (prompt.empty()) {
            prompt = capture.device() == BindingDevice::keyboard ? "Press the new key" : "Press the new gamepad button";
            if (capture.timed())
                prompt += " (" + std::to_string((capture.remaining() + 999'999'999) / 1'000'000'000) + " s)";
        }
        text(line, prompt, kText, UiDraw::Align::center, row_font, Role::row);
        button(clear_, "Clear", false, row_font, Role::row);
        button(cancel_, "Cancel", false, row_font, Role::row);
    }
    return drawing;
}
} // namespace def
