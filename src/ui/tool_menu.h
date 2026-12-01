#pragma once

#include <functional>
#include <string>
#include <vector>

#include "theme.h"

namespace ui {

// One tile of a tool's level-2 menu.
struct ToolAction {
    std::string label;
    std::function<void()> run;
    bool (*available)() = nullptr; // null = always enabled
};

// One category tile of a tool (level 1): its action tiles.
struct ToolCategory {
    std::string label;
    std::vector<ToolAction> actions;
};

// A tool's whole menu: categories, then the actions of each one (2 levels at most, spec §5.2).
struct ToolTree {
    ToolId id = ToolId::Settings;
    std::vector<ToolCategory> categories;
};

// Runs the tool's menu until Esc on its top level. After an action the menu shows the same action tiles
// again; Esc on the action tiles goes back to the categories. A tool with a single category shows its
// action tiles straight away, and a category holding one action runs it from the category tile.
void runToolMenu(const ToolTree &tree);

} // namespace ui
