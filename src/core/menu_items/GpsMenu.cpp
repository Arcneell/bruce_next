#include "GpsMenu.h"
#include "core/display.h"
#include "core/settings.h"
#include "core/utils.h"
#include "modules/gps/gps_tracker.h"
#include "modules/gps/wardriving.h"
#include <math.h>

void GpsMenu::optionsMenu() { ui::runToolMenu(tree()); }

// The GPS UART pins come from the cap detection (hw/cap_detect), so only the baud rate is editable.
ui::ToolTree GpsMenu::tree() {
    return {
        ui::ToolId::Gps,
        {
         {"Wardriving",
             {{"WiFi", []() { Wardriving(true, false); }},
              {"BLE", []() { Wardriving(false, true); }},
              {"Les deux", []() { Wardriving(true, true); }}}},
         {"Position", {{"Tracker", []() { GPSTracker(); }}}},
         {"Réglages", {{"Débit série", setGpsBaudrateMenu}}},
         }
    };
}

void GpsMenu::drawIcon(float scale) {
    clearIconArea();
    int radius = scale * 18;
    if (radius % 2 != 0) radius++;

    int tangentX = sqrt(radius * radius - (radius / 2 * radius / 2));
    int32_t tangentY = radius / 2;

    tft.fillCircle(iconCenterX, iconCenterY - radius / 2, radius, bruceConfig.priColor);
    tft.fillTriangle(
        iconCenterX - tangentX,
        iconCenterY - radius / 2 + tangentY,
        iconCenterX + tangentX,
        iconCenterY - radius / 2 + tangentY,
        iconCenterX,
        iconCenterY + 1.5 * radius,
        bruceConfig.priColor
    );
    tft.fillCircle(iconCenterX, iconCenterY - radius / 2, radius / 2, bruceConfig.bgColor);

    tft.drawEllipse(iconCenterX, iconCenterY + 1.5 * radius, 1.5 * radius, radius / 2, bruceConfig.priColor);
}
