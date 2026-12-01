#include "tool_menu.h"

#include <globals.h>
#include <ocho_menu.h>

#include "menus.h"
#include "ocho/ocho_service.h"
#include "shell.h"

namespace ui {

namespace {

// Tiles only carry labels: the tile menu returns the index picked and this loop decides what runs.
std::vector<Option> categoryTiles(const ToolTree &tree) {
    std::vector<Option> opts;
    for (const ToolCategory &c : tree.categories) opts.push_back({c.label.c_str(), []() {}});
    return opts;
}

std::vector<Option> actionTiles(const ToolCategory &cat) {
    std::vector<Option> opts;
    for (const ToolAction &a : cat.actions) {
        Option o{a.label.c_str(), []() {}};
        o.enabled = a.available ? a.available() : true;
        opts.push_back(o);
    }
    return opts;
}

int actionCount(const ToolTree &tree, int cat) {
    if (cat < 0 || cat >= static_cast<int>(tree.categories.size())) return 0;
    return static_cast<int>(tree.categories[cat].actions.size());
}

} // namespace

void runToolMenu(const ToolTree &tree) {
    const int catCount = static_cast<int>(tree.categories.size());
    if (catCount == 0) return;
    const std::string toolName = tool(tree.id).name;
    const bool flat = catCount == 1; // a single category: its action tiles are the top level
    ocho::MenuNav nav{flat ? 1 : 0, 0, 0};

    while (true) {
        std::vector<Option> opts;
        std::string title;
        int picked;
        if (nav.level == 0) {
            opts = categoryTiles(tree);
            title = toolName;
            picked = runTileMenu(opts, title.c_str(), nav.cat);
            if (picked >= 0) nav.cat = picked;
        } else {
            const ToolCategory &cat = tree.categories[nav.cat];
            opts = actionTiles(cat);
            title = flat ? toolName : toolName + " › " + cat.label;
            picked = runTileMenu(opts, title.c_str(), nav.act);
            if (picked >= 0) nav.act = picked;
        }
        const bool esc = picked < 0;
        const ocho::MenuStep step =
            ocho::toolMenuStep(nav, catCount, actionCount(tree, nav.cat), !esc, esc, false);
        if (step.result == ocho::MenuResult::ExitTool) return;
        if (flat && nav.level == 0) return; // Esc on the only level leaves the tool
        if (step.result != ocho::MenuResult::RunAction) continue;

        const ToolAction &action = tree.categories[step.catOut].actions[step.actOut];
        returnToMenu = false;
        if (action.run) action.run();
        const bool exitAsked = returnToMenu; // legacy "back to the menu": back to these action tiles
        returnToMenu = false;
        flushInput();
        ocho_svc::update(); // XP earned by the action is applied and saved right away
        ocho_svc::flush();
        ocho::toolMenuStep(nav, catCount, actionCount(tree, nav.cat), false, false, exitAsked);
    }
}

} // namespace ui
