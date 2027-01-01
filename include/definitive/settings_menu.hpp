#pragma once
#include <algorithm>
#include "binding_editor.hpp"
#include "menu.hpp"
#include "menu_input.hpp"
#include "ui_canvas.hpp"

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

enum class MenuRowKind { value, action, binding };

struct MenuRow {
    MenuRowKind kind = MenuRowKind::action;
    std::string label{}, value{}, reason{}, secondary{};
    int slots = 1;
    BindingDevice device{};
    std::int64_t capture_ns{};
    std::string_view id{};
    bool operator==(const MenuRow&) const = default;
};

struct MenuPage {
    std::string_view title;
    std::vector<MenuRow> rows;
    bool binding_columns = false;
    std::string_view id{};
    bool operator==(const MenuPage&) const = default;
};

struct MenuStyle {
    int max_width = 400, footer_rows = 2, max_rows = 100;
    bool list = false;
    double pixels_per_mm = 0; // Physical output pixels per mm, expressed in this layout's coordinates.
    bool touch = false;
    UiFont type{};
    bool operator==(const MenuStyle&) const = default;
};

struct MenuHints {
    std::string help, pages, save_problem;
};

// The same grid supplies the draw commands and the pointer targets.
class Menu {
public:
    enum class Kind { none, close, adjust, activate, clear };
    struct Result { Kind kind{}; int direction = 1; };
    BindingEditor<std::string_view> capture;

    void pages(std::vector<MenuPage> pages);
    void open(int tab = -1);
    void close() { open_ = false; capture.cancel(); }
    bool is_open() const { return open_; }
    int tab() const { return tab_; }
    int row() const { return cursor_.row; }
    std::string_view page_id() const { return tab_ < int(pages_.size()) ? pages_[tab_].id : std::string_view{}; }
    std::string_view row_id() const { return row() < int(rows().size()) ? rows()[row()].id : std::string_view{}; }
    std::string_view capture_id() const { return capture.waiting() ? *capture.target() : std::string_view{}; }
    std::string_view reason() const { return row() < int(rows().size()) ? rows()[row()].reason : std::string_view{}; }
    void focus(std::string_view page, std::string_view row);
    std::vector<Box> targets() const;
    Box row_bounds(std::string_view id) const;
    int row_height() const { return height_; }
    int row_stride() const { return height_; }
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
    bool visible_tab(int tab) const;
    int next_tab(int tab, int direction) const;
    void first_row();
    void layout_panel();
    void reveal();
    int visible_end() const { return std::min(cursor_.first + cursor_.visible, int(rows().size())); }
    const MenuRow* captured_row() const;
    void select_tab(int tab);
    Result edit(MenuCommand command);
    int binding_split(Box row) const;
    int value_middle(Box box, const MenuRow& item) const;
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
    bool stacked_{}, secondary_{};
    std::vector<Box> tabs_;
    std::vector<MenuPage> pages_;
};

} // namespace def
