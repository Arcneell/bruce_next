#include "shell.h"

#include <LittleFS.h>
#include <MenuItemInterface.h>
#include <atomic>
#include <cstring>
#include <globals.h>
#include <strings.h>

#include "canvas.h"
#include "tool_menu.h"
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
    setCurrentTool(ToolId::Settings); // the apps' menus take the neutral Réglages colours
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
    const ToolTree tree = tool(id).menu->tree();
    if (tree.categories.empty()) tool(id).menu->optionsMenu();
    else runToolMenu(tree);
    // XP earned inside the tool is applied and saved right away, not up to a minute later.
    ocho_svc::update();
    ocho_svc::flush();
    setCurrentTool(ToolId::Settings); // no tool context outside the tool
    returnToMenu = false;
    flushInput();
}

void runShell() {
    // A tool goes back to the screen it was launched from: home, or the ring with that tool selected.
    bool inRing = false;
    ToolId ringTool = ToolId::SubGhz;
    while (true) {
        if (!inRing) {
            const ToolId id = homeScreen();
            if (id == ToolId::Count) inRing = true; // OK: tools ring
            else launchTool(id);
            continue;
        }
        const ToolId id = ringScreen(ringTool);
        if (id == ToolId::Count) {
            inRing = false; // Esc: back home
            continue;
        }
        ringTool = id;
        launchTool(id);
    }
}

} // namespace ui
