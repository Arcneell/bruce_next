#include "BleMenu.h"
#include "core/display.h"
#include "core/utils.h"
#include "modules/badusb_ble/ducky_typer.h"
#include "modules/ble/ble_common.h"
#include "modules/ble/ble_ninebot.h"
#include "modules/ble/ble_spam.h"
#include "modules/ble/BLE_Suite.h"
#include <globals.h>

void BleMenu::optionsMenu() { ui::runToolMenu(tree()); }

ui::ToolTree BleMenu::tree() {
    ui::ToolTree t{
        ui::ToolId::Ble,
        {
         {"Scan", {{"Scan BLE", ble_scan}}},
         {"HID",
             {{"Clavier BLE", [=]() { ducky_keyboard(hid_ble, true); }},
              {"Commandes média", [=]() { MediaCommands(hid_ble, true); }},
              {"Mode présentateur", [=]() { PresenterMode(hid_ble, true); }},
              {"Bad BLE", [=]() { ducky_setup(hid_ble, true); }}}},
         {"Spam", {{"BLE Spam", [=]() { spamMenu(); }}}},
         {"Divers",
             {{"BLE Suite", [=]() { BleSuiteMenu(); }},
              {"Ninebot", [=]() { BLENinebot(); }},
              {"iBeacon", [=]() { ibeacon("Bruce", "e4c159a0-8c82-11e6-bdf4-0800200c9a66", 0x004C); }}}},
         }
    };
    if (BLEConnected) {
        t.categories[3].actions.push_back({"Déconnecter", [=]() {
                                               BLEDevice::deinit();
                                               BLEConnected = false;
                                               delete hid_ble;
                                               hid_ble = nullptr;
                                           }});
    }
    return t;
}

void BleMenu::drawIcon(float scale) {
    clearIconArea();

    int lineWidth = scale * 5;
    int iconW = scale * 36;
    int iconH = scale * 60;
    int radius = scale * 5;
    int deltaRadius = scale * 10;

    if (iconW % 2 != 0) iconW++;
    if (iconH % 4 != 0) iconH += 4 - (iconH % 4);

    tft.drawWideLine(
        iconCenterX,
        iconCenterY + iconH / 4,
        iconCenterX - iconW,
        iconCenterY - iconH / 4,
        lineWidth,
        bruceConfig.priColor,
        bruceConfig.priColor
    );
    tft.drawWideLine(
        iconCenterX,
        iconCenterY - iconH / 4,
        iconCenterX - iconW,
        iconCenterY + iconH / 4,
        lineWidth,
        bruceConfig.priColor,
        bruceConfig.priColor
    );
    tft.drawWideLine(
        iconCenterX,
        iconCenterY + iconH / 4,
        iconCenterX - iconW / 2,
        iconCenterY + iconH / 2,
        lineWidth,
        bruceConfig.priColor,
        bruceConfig.priColor
    );
    tft.drawWideLine(
        iconCenterX,
        iconCenterY - iconH / 4,
        iconCenterX - iconW / 2,
        iconCenterY - iconH / 2,
        lineWidth,
        bruceConfig.priColor,
        bruceConfig.priColor
    );

    tft.drawWideLine(
        iconCenterX - iconW / 2,
        iconCenterY - iconH / 2,
        iconCenterX - iconW / 2,
        iconCenterY + iconH / 2,
        lineWidth,
        bruceConfig.priColor,
        bruceConfig.priColor
    );

    tft.drawArc(
        iconCenterX,
        iconCenterY,
        2.5 * radius,
        2 * radius,
        210,
        330,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
    tft.drawArc(
        iconCenterX,
        iconCenterY,
        2.5 * radius + deltaRadius,
        2 * radius + deltaRadius,
        210,
        330,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
    tft.drawArc(
        iconCenterX,
        iconCenterY,
        2.5 * radius + 2 * deltaRadius,
        2 * radius + 2 * deltaRadius,
        210,
        330,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
}
