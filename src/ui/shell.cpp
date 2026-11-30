#include "shell.h"

#include <MenuItemInterface.h>
#include <globals.h>

#include "canvas.h"
#include "core/display.h"
#include "core/mykeyboard.h"
#include "ocho/ocho_service.h"

namespace ui {

namespace {

ToolId gCurrentTool = ToolId::Settings;

// Interim tools list until the tools ring (Task 12): the legacy Bruce list, Esc goes back home.
// Returns the picked tool, or ToolId::Count on Esc.
ToolId toolList() {
    static int index = 0;
    ToolId chosen = ToolId::Count;
    // The global list keeps the remote control (`options`, WebUI) working; the lambdas only record
    // the choice, the tool runs once loopOptions() has returned.
    options.clear();
    for (int i = 0; i < kToolCount; i++) {
        const ToolId id = static_cast<ToolId>(i);
        options.push_back({tool(id).name, [&chosen, id]() { chosen = id; }});
    }
    tft.fillScreen(bruceConfig.bgColor);
    const int picked = loopOptions(options, MENU_TYPE_SUBMENU, "Outils", index);
    if (picked >= 0) index = picked;
    options.clear();
    flushInput();
    return chosen;
}

} // namespace

void flushInput() {
    check(SelPress);
    check(EscPress);
    check(NextPress);
    check(PrevPress);
    check(UpPress);
    check(DownPress);
    check(NextPagePress);
    check(PrevPagePress);
    check(FnTapPress);
    check(AnyKeyPress);
    _getKeyPress(); // clears the typed keystroke under the input lock
}

void setCurrentTool(ToolId id) { gCurrentTool = id; }

ToolId currentTool() { return gCurrentTool; }

void launchTool(ToolId id) {
    if (static_cast<int>(id) >= kToolCount) return;
    if (!toolAvailable(id)) {
        displayWarning(capMissingMessage(id), true); // restyled by Task 14
        flushInput();
        return;
    }
    ocho_svc::flush();
    Frame::get().releaseBuffers(); // the tool gets the RAM of the frame sprite
    setCurrentTool(id);
    flushInput();
    returnToMenu = false;
    tft.fillScreen(bruceConfig.bgColor);
    tool(id).menu->optionsMenu();
    returnToMenu = false;
    flushInput();
}

void runShell() {
    // A tool goes back to the screen it was launched from: home or the tools list.
    bool inList = false;
    while (true) {
        const ToolId id = inList ? toolList() : homeScreen();
        if (id == ToolId::Count) inList = !inList; // OK from home, Esc from the list
        else launchTool(id);
    }
}

} // namespace ui
