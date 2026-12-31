#pragma once
#include "binding_editor.hpp"
#include "menu.hpp"
#include "menu_input.hpp"
#include "settings_rows.hpp"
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
inline constexpr std::uint32_t kTabOn = 0xFF4A5A88;
inline constexpr std::uint32_t kWarn = 0xFFFF9070;
}

inline std::string fit_menu_text(std::string_view text, int limit) {
    if (limit <= 0) return {};
    return std::string(text.substr(0, static_cast<std::size_t>(limit)));
}


enum class MenuRowKind { text, value, action, step_action, binding, binding_header, status };

struct MenuRow {
    MenuRowKind kind = MenuRowKind::action;
    std::string label{}, value{}, reason{}, secondary{};
    int slots = 1;
    BindingDevice device{};
    std::int64_t capture_ns{};
    bool selectable() const { return kind != MenuRowKind::text && kind != MenuRowKind::binding_header; }
};

struct MenuPage {
    std::string_view title;
    std::vector<MenuRow> rows;
    std::string_view short_title{};
    bool binding_columns = false;
};

struct MenuStyle {
    int row_height = 12, max_width = 400, footer_rows = 2, max_rows = 100;
    bool list = false, skip_disabled = false, outside_closes = true, autosize = false;
    bool binding_label_activates = true;
};

struct MenuHints {
    std::string help, navigation, pages, save_problem;
};

// Row indices go back to the client for persistence and game-specific actions.
// The same grid supplies the draw commands and the pointer targets.
class Menu {
public:
    enum class Kind { none, close, adjust, activate, clear };
    struct Result { Kind kind{}; int direction = 1; };
    BindingEditor<int> capture;

    void pages(std::vector<MenuPage> pages);
    void open(int tab = -1);
    void close() { open_ = false; capture.cancel(); }
    bool is_open() const { return open_; }
    int tab() const { return tab_; }
    int row() const { return cursor_.row; }
    int row_height() const { return height_; }
    Box row_bounds(int row) const;
    void layout(Box safe, MenuStyle style);
    std::span<const UiDraw> draw(Box output, std::string_view title, const MenuHints& hints = {});
    Result command(MenuCommand command);
    Result tap(int x, int y);
    void scroll(int by);

private:
    const std::vector<MenuRow>& rows() const;
    bool selectable(int row) const;
    void select_tab(int tab);
    Result edit(MenuCommand command);
    int binding_split(Box row) const;
    int binding_start(Box row) const;

    bool open_{};
    int tab_{}, height_{12}, lines_{1};
    MenuCursor cursor_{};
    MenuStyle style_{};
    Box panel_{}, close_{}, clear_{};
    int content_{}, footer_{};
    std::vector<Box> tabs_;
    std::vector<MenuPage> pages_;
    std::vector<UiDraw> drawing_;
};
} // namespace def
