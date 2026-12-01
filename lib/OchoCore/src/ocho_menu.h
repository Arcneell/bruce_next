#pragma once

// Navigation in a tool's two-level menu: category tiles (level 0), then the action tiles of one category
// (level 1). Pure state machine; the device loop (ui/tool_menu.cpp) draws the tiles and runs the actions.

namespace ocho {

struct MenuNav {
    int level; // 0 categories, 1 actions of `cat`
    int cat;   // selected category
    int act;   // selected action inside `cat`
};

enum class MenuResult { None, RunAction, ExitTool };

struct MenuStep {
    MenuResult result;
    int catOut; // action to run when result == RunAction
    int actOut;
};

// Applies one input to `nav` and says what the caller has to do.
//   actCount            action count of category nav.cat
//   sel / esc           OK / Esc pressed on the current level
//   actionReturnedExit  the last action asked to leave (legacy returnToMenu): back to its action tiles
// Level 0: OK opens the category, or runs its action straight away when it holds a single one; Esc leaves.
// Level 1: OK runs the action (the menu stays on the action tiles); Esc goes back to the categories.
MenuStep toolMenuStep(MenuNav &nav, int catCount, int actCount, bool sel, bool esc, bool actionReturnedExit);

// Keeps cat in [0, catCount) and act in [0, actCount) (0 when a count is 0).
void clampNav(MenuNav &nav, int catCount, int actCount);

} // namespace ocho
