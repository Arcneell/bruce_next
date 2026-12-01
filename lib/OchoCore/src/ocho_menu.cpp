#include "ocho_menu.h"

namespace ocho {

namespace {
int clampIndex(int i, int count) {
    if (count <= 0 || i < 0) return 0;
    return i >= count ? count - 1 : i;
}
} // namespace

MenuStep toolMenuStep(MenuNav &nav, int catCount, int actCount, bool sel, bool esc, bool actionReturnedExit) {
    MenuStep step{MenuResult::None, -1, -1};
    if (actionReturnedExit) {
        // The action wanted out: show its action tiles again, never leave the tool from here.
        if (nav.level == 1) clampNav(nav, catCount, actCount);
        return step;
    }
    if (esc) {
        if (nav.level == 1) nav.level = 0;
        else step.result = MenuResult::ExitTool;
        return step;
    }
    if (!sel || catCount <= 0) return step;
    if (nav.level == 0) {
        if (actCount <= 0) return step;
        if (actCount == 1) {
            step.result = MenuResult::RunAction;
            step.catOut = nav.cat;
            step.actOut = 0;
            return step;
        }
        nav.level = 1;
        nav.act = 0;
        return step;
    }
    step.result = MenuResult::RunAction;
    step.catOut = nav.cat;
    step.actOut = nav.act;
    return step;
}

void clampNav(MenuNav &nav, int catCount, int actCount) {
    nav.cat = clampIndex(nav.cat, catCount);
    nav.act = clampIndex(nav.act, actCount);
}

} // namespace ocho
