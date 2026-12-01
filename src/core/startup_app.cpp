/**
 * @file startup_app.cpp
 * @author Rennan Cockles (https://github.com/rennancockles)
 * @brief Bruce startup apps
 * @version 0.1
 * @date 2024-11-20
 */

#include "startup_app.h"

#include "core/display.h" // displayWarning
#include "core/settings.h" // clock
#include "core/wifi/webInterface.h"
#include "hw/cap_detect.h"
#include "core/wifi/wifi_common.h"
#include "modules/gps/gps_tracker.h"
#include "modules/gps/wardriving.h"
#include "modules/pwnagotchi/pwnagotchi.h"
#include "modules/rf/rf_send.h"
#include "modules/wifi/sniffer.h"
#ifdef SOC_USB_OTG_SUPPORTED
#include "core/massStorage.h"
#endif

StartupApp::StartupApp() {
    _startupApps["Brucegotchi"] = []() { brucegotchi_start(); };
    _startupApps["Sniffer"] = []() { sniffer_setup(); };
    _startupApps["GPS Tracker"] = []() { GPSTracker(); };
    _startupApps["Custom SubGHz"] = []() { sendCustomRF(); };
#if defined(SOC_USB_OTG_SUPPORTED)
    _startupApps["Mass Storage"] = []() { MassStorage(); };
#endif
    _startupApps["Wardriving"] = []() { Wardriving(true, true); };
    _startupApps["WardrivingNoRadio"] = []() { Wardriving(); };
    _startupApps["WardrivingBTEOnly"] = []() { Wardriving(false, true); };
    _startupApps["WardrivingWifiOnly"] = []() { Wardriving(true, false); };
    _startupApps["WebUI"] = []() { startWebUi(!wifiConnecttoKnownNet()); };
}

bool StartupApp::startApp(const String &appName) const {
    auto it = _startupApps.find(appName);
    if (it == _startupApps.end()) {
        Serial.println("Invalid startup app: " + appName);
        return false;
    }

    // A startup app that drives a cap radio must not run when its cap is absent (same gate as the
    // tools, spec §5.1): tell the user to plug the cap instead of launching into a dead radio.
    const ocho::CapType cap = hw::currentCap().type;
    const bool needsRf = (appName == "Custom SubGHz");
    const bool needsLora = (appName == "GPS Tracker" || appName == "Wardriving" ||
                            appName == "WardrivingBTEOnly" || appName == "WardrivingWifiOnly" ||
                            appName == "WardrivingNoRadio");
    if ((needsRf && cap != ocho::CapType::RF) || (needsLora && cap != ocho::CapType::LoRa)) {
        displayWarning(needsRf ? "Branche le Cap RF" : "Branche le Cap LoRa", true);
        return false;
    }

    it->second();

    delay(200);
    tft.fillScreen(bruceConfig.bgColor);

    return true;
}

std::vector<String> StartupApp::getAppNames() const {
    std::vector<String> keys;
    for (const auto &pair : _startupApps) { keys.push_back(pair.first); }
    return keys;
}
