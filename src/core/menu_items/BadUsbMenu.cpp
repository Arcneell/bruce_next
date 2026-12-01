#include "BadUsbMenu.h"

#include "core/display.h"
#include "core/utils.h"
#include "modules/badusb_ble/ducky_typer.h"
#include "modules/others/clicker.h"
#include "modules/others/u2f.h"

void BadUsbMenu::optionsMenu() { ui::runToolMenu(tree()); }

ui::ToolTree BadUsbMenu::tree() {
    return {
        ui::ToolId::BadUsb,
        {
         {"HID",
             {{"BadUSB", []() { ducky_setup(hid_usb, false); }},
              {"Clavier USB", []() { ducky_keyboard(hid_usb, false); }},
              {"Clicker USB", clicker_setup}}},
         {"Sécurité", {{"Clé U2F", u2f_setup}}},
         }
    };
}

void BadUsbMenu::drawIcon(float scale) {
    clearIconArea();

    // Dynamic radius calculation based on scale for responsive rendering
    int radius = scale * 7;

    // Center circle
    tft.fillCircle(iconCenterX, iconCenterY, radius, bruceConfig.priColor);

    // Concentric arcs - dynamically scaled for different screen sizes
    tft.drawArc(
        iconCenterX, iconCenterY, 2.5 * radius, 2 * radius, 0, 340, bruceConfig.priColor, bruceConfig.bgColor
    );

    tft.drawArc(
        iconCenterX, iconCenterY, 3.5 * radius, 3 * radius, 20, 360, bruceConfig.priColor, bruceConfig.bgColor
    );

    tft.drawArc(
        iconCenterX, iconCenterY, 4.5 * radius, 4 * radius, 0, 200, bruceConfig.priColor, bruceConfig.bgColor
    );

    tft.drawArc(
        iconCenterX,
        iconCenterY,
        4.5 * radius,
        4 * radius,
        240,
        360,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
}
