#pragma once

#include <string>

namespace def {

struct SettingRow {
    std::string label;
    std::string value{}; // Empty for a label or an action without a value.
    bool enabled = true;
};

// Tabs and rows are indices into client-owned page definitions.
inline int step_tab(int tab, int count, int direction) {
    if (count < 1)
        return 0;
    return (tab + count + (direction > 0) - (direction < 0)) % count;
}

} // namespace def
