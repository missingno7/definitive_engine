#pragma once
#include <algorithm>
#include "binding_editor.hpp"
#include "menu.hpp"
#include "menu_input.hpp"
#include "settings_rows.hpp"
#include "ui_canvas.hpp"
#include <initializer_list>

namespace def {
namespace dialog_colour {
inline constexpr std::uint32_t kDim = 0x96000000;
inline constexpr std::uint32_t kPanel = 0xF01C2230;
inline constexpr std::uint32_t kBorder = 0xFF8090B0;
inline constexpr std::uint32_t kTitle = 0xFFFFE080;
inline constexpr std::uint32_t kText = 0xFFE8E8E8;
inline constexpr std::uint32_t kMuted = 0xFF8890A0;
inline constexpr std::uint32_t kValue = 0xFF90D0FF;
inline constexpr std::uint32_t kSelected = 0xFF3A4A70;
}

enum class MenuRowKind { text, value, action, step_action, binding, binding_header, status };

struct MenuRow {
    MenuRowKind kind = MenuRowKind::action;
    std::string label{}, value{}, reason{}, secondary{};
    int slots = 1;
    BindingDevice device{};
    std::int64_t capture_ns{};
    std::string hint{};
    std::string_view id{};
    bool operator==(const MenuRow&) const = default;
    bool selectable() const { return kind != MenuRowKind::text && kind != MenuRowKind::binding_header; }
};

struct MenuPage {
    std::string_view title;
    std::vector<MenuRow> rows;
    std::string_view short_title{};
    bool binding_columns = false;
    std::string_view id{};
    bool operator==(const MenuPage&) const = default;
};

struct MenuStyle {
    int row_height = 12, max_width = 400, footer_rows = 2, max_rows = 100;
    bool list = false, skip_disabled = false, outside_closes = true, autosize = false;
    bool binding_label_activates = true;
    int row_gap = 0, list_margin = 4;
    double pixels_per_mm = 0; // Physical output pixels per mm, expressed in this layout's coordinates.
    bool touch = false;
    int title_pixels = 0;
    bool responsive = false;
    UiFont type{};
    bool operator==(const MenuStyle&) const = default;
};

struct MenuHints {
    std::string help, navigation, pages, save_problem;
};

// The same grid supplies the draw commands and the pointer targets.
class Menu {
public:
    enum class Kind { none, close, adjust, activate, clear };
    struct Result { Kind kind{}; int direction = 1; };
    struct BindingTarget {
        // Legacy indexed capture. SystemMenu reads id only.
        int legacy_row;
        std::string_view id;
        operator int() const { return legacy_row; }
    };
    BindingEditor<BindingTarget> capture;

    void pages(std::vector<MenuPage> pages);
    void open(int tab = -1);
    void close() { open_ = false; capture.cancel(); }
    bool is_open() const { return open_; }
    int tab() const { return tab_; }
    int row() const { return cursor_.row; }
    std::string_view page_id() const { return tab_ < int(pages_.size()) ? pages_[tab_].id : std::string_view{}; }
    std::string_view row_id() const { return row() < int(rows().size()) ? rows()[row()].id : std::string_view{}; }
    std::string_view capture_id() const { return capture.waiting() ? capture.target()->id : std::string_view{}; }
    std::string_view reason() const { return row() < int(rows().size()) ? rows()[row()].reason : std::string_view{}; }
    void focus(std::string_view page, std::string_view row);
    std::vector<Box> targets() const;
    Box row_bounds(std::string_view id) const;
    int row_height() const { return height_; }
    int row_stride() const { return height_ + style_.row_gap; }
    Box row_bounds(int row) const;
    Box tab_bounds(std::size_t tab) const { return tabs_.at(tab); }
    Box close_bounds() const { return close_; }
    void layout(Box safe, MenuStyle style, std::optional<Box> output = {});
    std::vector<UiDraw> draw(std::string_view title, const MenuHints& hints = {}) const;
    Result command(MenuCommand command);
    Result tap(int x, int y);
    void scroll(int by);

private:
    const std::vector<MenuRow>& rows() const;
    bool selectable(int row) const;
    bool visible_tab(int tab) const;
    int next_tab(int tab, int direction) const;
    void first_row();
    void layout_panel();
    void layout_responsive();
    std::vector<UiDraw> draw_responsive(std::string_view title, const MenuHints& hints) const;
    void reveal();
    int visible_end() const { return std::min(cursor_.first + cursor_.visible, int(rows().size())); }
    const MenuRow* captured_row() const;
    void select_tab(int tab);
    Result edit(MenuCommand command);
    int binding_split(Box row) const;
    int value_middle(Box box, const MenuRow& item) const;
    int font() const { return style_.responsive ? row_font_ : style_.autosize ? std::max(10, height_ / 2) : 8; }
    int binding_start(Box row) const;

    bool open_{};
    int tab_{}, height_{12}, lines_{1};
    MenuCursor cursor_{};
    MenuStyle style_{};
    std::optional<Box> safe_;
    Box output_{}, panel_{}, close_{}, prompt_{}, clear_{}, cancel_{}, up_{}, down_{};
    int content_{}, footer_{};
    int header_height_{}, tab_font_{}, title_font_{}, row_font_{}, value_start_{};
    int primary_width_{}, secondary_width_{};
    bool stacked_{};
    std::vector<Box> tabs_;
    std::vector<MenuPage> pages_;
};

// Legacy pause adapter. Remove after the clients adopt sdl_system_menu.hpp.
template<class Action>
class ActionMenu : public Menu {
public:
    struct Row { std::string_view label; Action action; bool available = true; };

    void open(std::initializer_list<Row> rows, Action back) {
        back_ = back;
        actions_.clear();
        MenuPage page{"", {}};
        for (const auto& row : rows) {
            if (!row.available) continue;
            actions_.push_back(row.action);
            page.rows.push_back({MenuRowKind::action, std::string(row.label)});
        }
        pages({std::move(page)});
        Menu::open(0);
    }
    int item() const { return row(); }
    int item_count() const { return static_cast<int>(actions_.size()); }
    Action item_at(int index) const { return actions_[index]; }
    Action command(MenuCommand input) {
        const auto result = Menu::command(input);
        return result.kind == Kind::close ? back_ : action(result);
    }
    Action tap(int x, int y) { return action(Menu::tap(x, y)); }
    void layout(Box output, int width, bool touch, double pixels_per_mm = 0) {
        Menu::layout(output, {.row_height = touch ? 26 : 16, .max_width = width, .footer_rows = 0,
                        .list = true, .outside_closes = false, .row_gap = touch ? 8 : 4,
                        .list_margin = 16, .pixels_per_mm = pixels_per_mm, .touch = touch});
    }
    void draw(Canvas8& canvas) const { canvas.paint(Menu::draw("PAUSED")); }

private:
    Action action(Result result) const {
        return result.kind == Kind::activate ? item_at(item()) : Action{};
    }
    std::vector<Action> actions_;
    Action back_{};
};
} // namespace def
