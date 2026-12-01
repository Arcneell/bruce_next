#include "RFMenu.h"
#include "core/display.h"
#include "core/settings.h"
#include "core/utils.h"
#include "modules/rf/record.h"
#include "modules/rf/rf_bruteforce.h"
#include "modules/rf/rf_jammer.h"
#include "modules/rf/rf_listen.h"
#include "modules/rf/rf_scan.h"
#include "modules/rf/rf_send.h"
#include "modules/rf/rf_spectrum.h"
#include "modules/rf/rf_utils.h"
#include "modules/rf/rf_waterfall.h"
#include "modules/rf/rf_protopirate.h"

void RFMenu::optionsMenu() { ui::runToolMenu(tree()); }

// The CC1101 module and its pins come from the cap detection (hw/cap_detect); only the frequency is
// left to set by hand.
ui::ToolTree RFMenu::tree() {
    return {
        ui::ToolId::SubGhz,
        {
         {"Capturer",
             {
                 {"Scan / copie", [=]() { RFScan(); }},
                 {"ProtoPirate", rf_protopirate},
                 {"Enregistrer RAW", rf_raw_record},
#if defined(RF_LISTEN_H)
                 {"Écouter", rf_listen},
#endif
             }},
         {"Émettre",
             {{"Envoi perso", sendCustomRF},
              {"Bruteforce", rf_bruteforce},
              {"Brouilleur", [=]() { RFJammer(true); }}}},
         {"Spectre",
             {{"Spectre", rf_spectrum},
              {"Spectre RSSI", rf_CC1101_rssi},
              {"Onde carrée", rf_SquareWave},
              {"Spectrogramme", rf_waterfall}}},
         {"Réglages", {{"Fréquence", setRFFreqMenu}}},
         }
    };
}

void RFMenu::drawIcon(float scale) {
    clearIconArea();
    int radius = scale * 7;
    int deltaRadius = scale * 10;
    int triangleSize = scale * 30;

    if (triangleSize % 2 != 0) triangleSize++;

    // Body
    tft.fillCircle(iconCenterX, iconCenterY - radius, radius, bruceConfig.priColor);
    tft.fillTriangle(
        iconCenterX,
        iconCenterY,
        iconCenterX - triangleSize / 2,
        iconCenterY + triangleSize,
        iconCenterX + triangleSize / 2,
        iconCenterY + triangleSize,
        bruceConfig.priColor
    );

    // Left Arcs
    tft.drawArc(
        iconCenterX,
        iconCenterY - radius,
        2.5 * radius,
        2 * radius,
        40,
        140,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
    tft.drawArc(
        iconCenterX,
        iconCenterY - radius,
        2.5 * radius + deltaRadius,
        2 * radius + deltaRadius,
        40,
        140,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
    tft.drawArc(
        iconCenterX,
        iconCenterY - radius,
        2.5 * radius + 2 * deltaRadius,
        2 * radius + 2 * deltaRadius,
        40,
        140,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );

    // Right Arcs
    tft.drawArc(
        iconCenterX,
        iconCenterY - radius,
        2.5 * radius,
        2 * radius,
        220,
        320,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
    tft.drawArc(
        iconCenterX,
        iconCenterY - radius,
        2.5 * radius + deltaRadius,
        2 * radius + deltaRadius,
        220,
        320,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
    tft.drawArc(
        iconCenterX,
        iconCenterY - radius,
        2.5 * radius + 2 * deltaRadius,
        2 * radius + 2 * deltaRadius,
        220,
        320,
        bruceConfig.priColor,
        bruceConfig.bgColor
    );
}
