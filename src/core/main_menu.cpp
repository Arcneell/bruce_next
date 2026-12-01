#include "main_menu.h"
#include "display.h"
#include "utils.h"
#include <globals.h>

MainMenu::MainMenu() {
    _menuItems = {
        &wifiMenu, &bleMenu, &rfMenu, &nrf24Menu, &loraMenu, &irMenu, &gpsMenu, &badUsbMenu, &configMenu,
    };

    _totalItems = _menuItems.size();
}

MainMenu::~MainMenu() {}

// Legacy main menu, only reached by the USE_DUMMY_TFT loop (main.cpp): the Ocho shell (ui/shell.h)
// replaces it on the device.
void MainMenu::begin(void) {
    returnToMenu = false;
    options = {};

    std::vector<String> l = bruceConfig.disabledMenus;
    for (int i = 0; i < _totalItems; i++) {
        String itemName = _menuItems[i]->getName();
        if (find(l.begin(), l.end(), itemName) == l.end()) { // If menu item is not disabled
            options.push_back({itemName, [this, i]() { _menuItems[i]->optionsMenu(); }});
        }
    }

    _currentIndex = loopOptions(options, MENU_TYPE_SUBMENU, "Main Menu", _currentIndex);
};

/*********************************************************************
**  Function: hideAppsMenu
**  Menu to Hide or show menus
**********************************************************************/

void MainMenu::hideAppsMenu() {
    auto items = this->getItems();
    int index = 0;
RESTART: // using gotos to avoid stackoverflow after many choices
    options.clear();
    for (auto item : items) {
        String label = item->getName();
        std::vector<String> l = bruceConfig.disabledMenus;
        bool enabled = find(l.begin(), l.end(), label) == l.end();
        options.push_back(
            {label,
             [this, label, enabled]() {
                 if (enabled) bruceConfig.addDisabledMenu(label);
                 else bruceConfig.removeDisabledMenu(label);
             },
             enabled}
        );
    }
    options.push_back({"Show All", [=]() { bruceConfig.disabledMenus.clear(); }, true});
    addOptionToMainMenu();
    index = loopOptions(options, index);
    bruceConfig.saveFile();
    // Esc (-1): the "Main Menu" option is hidden and not run on Esc, so leave here too
    if (!returnToMenu && index >= 0) goto RESTART;
}
