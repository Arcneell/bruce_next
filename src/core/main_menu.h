#ifndef __MAIN_MENU_H__
#define __MAIN_MENU_H__

#include <MenuItemInterface.h>

#include "menu_items/BadUsbMenu.h"
#include "menu_items/BleMenu.h"
#include "menu_items/ConfigMenu.h"
#include "menu_items/GpsMenu.h"
#include "menu_items/IRMenu.h"
#include "menu_items/LoRaMenu.h"
#include "menu_items/NRF24.h"
#include "menu_items/RFMenu.h"
#include "menu_items/WifiMenu.h"
class MainMenu {
public:
    WifiMenu wifiMenu;
    BleMenu bleMenu;
    RFMenu rfMenu;
    NRF24Menu nrf24Menu;
    LoRaMenu loraMenu;
    IRMenu irMenu;
    GpsMenu gpsMenu;
    BadUsbMenu badUsbMenu;
    ConfigMenu configMenu;

    MainMenu();
    ~MainMenu();

    void begin(void);
    std::vector<MenuItemInterface *> getItems(void) { return _menuItems; }
    void hideAppsMenu();

private:
    int _currentIndex = 0;
    int _totalItems = 0;
    std::vector<MenuItemInterface *> _menuItems;
};
extern MainMenu mainMenu;

#endif
