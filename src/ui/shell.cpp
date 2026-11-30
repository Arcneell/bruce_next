#include "shell.h"

#include <LittleFS.h>
#include <MenuItemInterface.h>
#include <atomic>
#include <cstring>
#include <globals.h>
#include <strings.h>

#include "canvas.h"
#include "core/display.h"
#include "core/mykeyboard.h"
#include "core/sd_functions.h"
#include "core/wifi/webInterface.h"
#include "ocho/ocho_service.h"

namespace ui {

namespace {

ToolId gCurrentTool = ToolId::Settings;

// Pending `loader open` request: -1 none, 0..kToolCount-1 a tool, then the extra apps.
constexpr int kAppWebUi = kToolCount, kAppLittleFs = kToolCount + 1;
std::atomic<int> gLoaderRequest{-1};

struct LoaderName {
    const char *name;
    int app;
};
// clang-format off
constexpr LoaderName kLoaderNames[] = {
    {"rf",       static_cast<int>(ToolId::SubGhz)  }, // legacy menu name
    {"subghz",   static_cast<int>(ToolId::SubGhz)  },
    {"sub-ghz",  static_cast<int>(ToolId::SubGhz)  },
    {"nrf24",    static_cast<int>(ToolId::Nrf24)   },
    {"nrf",      static_cast<int>(ToolId::Nrf24)   },
    {"lora",     static_cast<int>(ToolId::Lora)    },
    {"gps",      static_cast<int>(ToolId::Gps)     },
    {"wifi",     static_cast<int>(ToolId::Wifi)    },
    {"ble",      static_cast<int>(ToolId::Ble)     },
    {"ir",       static_cast<int>(ToolId::Ir)      },
    {"badusb",   static_cast<int>(ToolId::BadUsb)  },
    {"config",   static_cast<int>(ToolId::Settings)}, // legacy menu name
    {"settings", static_cast<int>(ToolId::Settings)},
    {"reglages", static_cast<int>(ToolId::Settings)},
    {"webui",    kAppWebUi                         },
    {"littlefs", kAppLittleFs                      },
};
// clang-format on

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

bool requestLoaderApp(const char *name) {
    if (!name) return false;
    for (const LoaderName &n : kLoaderNames) {
        if (strcasecmp(name, n.name) == 0) {
            gLoaderRequest.store(n.app);
            return true;
        }
    }
    return false;
}

bool takeLoaderRequest(ToolId &id) {
    const int app = gLoaderRequest.exchange(-1);
    if (app < 0) return false;
    id = ToolId::Count;
    if (app < kToolCount) {
        id = static_cast<ToolId>(app);
        return true;
    }
    // Extra apps: same preparation as a tool (Ocho saved, frame RAM handed over).
    ocho_svc::flush();
    Frame::get().releaseBuffers();
    flushInput();
    returnToMenu = false;
    tft.fillScreen(bruceConfig.bgColor);
    if (app == kAppWebUi) loopOptionsWebUi();
    else if (app == kAppLittleFs) loopSD(LittleFS);
    returnToMenu = false;
    flushInput();
    return true;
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
