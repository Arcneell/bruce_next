#include "ConfigMenu.h"
#include "../mykeyboard.h"
#include "core/display.h"
#include "core/i2c_finder.h"
#include "core/main_menu.h"
#include "core/settings.h"
#include "core/utils.h"
#include "core/massStorage.h"
#include "core/wifi/wifi_common.h"
#include "core/wifi/webInterface.h"
#include "core/led_control.h"
#include "hw/cap_detect.h"

/*********************************************************************
**  Function: redetectCap
**  Re-runs the cap bus probes and shows which cap was found
**********************************************************************/
static void redetectCap() {
    ocho::CapResult r = hw::detectAndApplyCap();
    switch (r.type) {
        case ocho::CapType::RF: displayInfo("Cap RF détecté", true); break;
        case ocho::CapType::LoRa: displayInfo("Cap LoRa détecté", true); break;
        default: displayInfo("Aucun cap détecté", true); break;
    }
}

/*********************************************************************
**  Function: optionsMenu
**  Main Config menu entry point
**********************************************************************/
void ConfigMenu::optionsMenu() { ui::runToolMenu(tree()); }

ui::ToolTree ConfigMenu::tree() {
    std::vector<ui::ToolAction> apropos{{"À propos", showDeviceInfo}};
    if (bruceConfig.devMode) apropos.push_back({"Mode dev", [this]() { devMenu(); }});

    return {
        ui::ToolId::Settings,
        {
         {"Affichage", {{"Affichage & interface", [this]() { displayUIMenu(); }}}},
         {"Ocho", {{"Régler l'heure", []() { setClock(); }}}},
         {"Système",
             {{"LED", [this]() { ledMenu(); }},
              {"Audio", [this]() { audioMenu(); }},
              {"Système", [this]() { systemMenu(); }},
              {"Alimentation", [this]() { powerMenu(); }}}},
         {"Transfert", {{"Interface Web", loopOptionsWebUi}, {"Stockage USB", []() { MassStorage(); }}}},
         {"Cap", {{"Redétecter le cap", []() { redetectCap(); }}}},
         {"À propos", apropos},
         }
    };
}

/*********************************************************************
**  Function: displayUIMenu
**  Display & UI configuration submenu with auto-rebuild
**********************************************************************/
void ConfigMenu::displayUIMenu() {
    while (true) {
        std::vector<Option> localOptions = {
            {"Luminosité",  [this]() { setBrightnessMenu(); }               },
            {"Mise en veille", [this]() { setDimmerTimeMenu(); }            },
            {"Orientation", [this]() { lambdaHelper(gsetRotation, true)(); }},
            {"Couleur",     [this]() { setUIColor(); }                      },
            {"Thème",       [this]() { setTheme(); }                        },
            {"Back",        []() {}                                         },
        };

        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Affichage & interface");

        // Exit only if user pressed Back or ESC
        if (selected == -1 || selected == localOptions.size() - 1) { return; }
        // Otherwise loop continues and menu rebuilds
    }
}

/*********************************************************************
**  Function: ledMenu
**  LED configuration submenu with auto-rebuild for toggles
**********************************************************************/
void ConfigMenu::ledMenu() {
    while (true) {
        std::vector<Option> localOptions = {
            {"Couleur LED",
             [this]() {
                 beginLed();
                 setLedColorConfig();
             }                                                                            },
            {"Effet LED",
             [this]() {
                 beginLed();
                 setLedEffectConfig();
             }                                                                            },
            {"Luminosité LED",
             [this]() {
                 beginLed();
                 setLedBrightnessConfig();
             }                                                                            },
            {String("Clignotement LED : ") + (bruceConfig.ledBlinkEnabled ? "oui" : "non"),
             [this]() {
                 // Toggle LED blink setting
                 bruceConfig.ledBlinkEnabled = !bruceConfig.ledBlinkEnabled;
                 bruceConfig.saveFile();
             }                                                                            },
            {"Back",                                                               []() {}},
        };

        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Config LED");

        // Exit only if user pressed Back or ESC
        if (selected == -1 || selected == localOptions.size() - 1) { return; }
        // Menu rebuilds to update toggle label
    }
}
/*********************************************************************
**  Function: audioMenu
**  Audio configuration submenu with auto-rebuild for toggles
**********************************************************************/
void ConfigMenu::audioMenu() {
    while (true) {
        std::vector<Option> localOptions = {
            {String("Son : ") + (bruceConfig.soundEnabled ? "oui" : "non"),
                                                                [this]() {
                 // Toggle sound setting
                 bruceConfig.soundEnabled = !bruceConfig.soundEnabled;
                 bruceConfig.saveFile();
             }                                                                            },
            {"Volume",                                                      [this]() { setSoundVolume(); }},
            {"Back",                                                        []() {}                       },
        };

        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Config audio");

        // Exit only if user pressed Back or ESC
        if (selected == -1 || selected == localOptions.size() - 1) { return; }
        // Menu rebuilds to update toggle label
    }
}

/*********************************************************************
**  Function: systemMenu
**  System configuration submenu with auto-rebuild for toggles
**********************************************************************/
void ConfigMenu::systemMenu() {
    while (true) {
        std::vector<Option> localOptions = {
            {String("Démarrage rapide : ") + (bruceConfig.instantBoot ? "oui" : "non"),
             [this]() {
                 // Toggle InstaBoot setting
                 bruceConfig.instantBoot = !bruceConfig.instantBoot;
                 bruceConfig.saveFile();
             }                                                                                                           },
            {String("WiFi au démarrage : ") + (bruceConfig.wifiAtStartup ? "oui" : "non"),
             [this]() {
                 // Toggle WiFi at startup setting
                 bruceConfig.wifiAtStartup = !bruceConfig.wifiAtStartup;
                 bruceConfig.saveFile();
             }                                                                                                           },
            {"App au démarrage",                                                    [this]() { setStartupApp(); }        },
            {"Afficher/masquer apps",                                               [this]() { mainMenu.hideAppsMenu(); }},
            {"Clock",                                                               [this]() { setClock(); }             },
            {String("Langue du clavier : ") + bruceConfig.keyboardLang,             [this]() { setKeyboardLanguage(); }  },
            {"Avancé",                                                              [this]() { advancedMenu(); }         },
            {"Back",                                                                []() {}                              },
        };

        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Config système");

        // Exit only if user pressed Back or ESC
        if (selected == -1 || selected == localOptions.size() - 1) { return; }
        // Menu rebuilds to update toggle labels
    }
}

/*********************************************************************
**  Function: advancedMenu
**  Advanced settings submenu (nested under System Config)
**********************************************************************/
void ConfigMenu::advancedMenu() {
    while (true) {
        std::vector<Option> localOptions = {
            {"Broches appareil", [this]() { pinsMenu(); }          },
            {"Basculer API BLE", [this]() { enableBLEAPI(); }      },
            {"BadUSB / BLE",     [this]() { setBadUSBBLEMenu(); }  },
            {"BLE name",
             [this]() {
                 String name = keyboard(bruceConfigPins.bleName, 30, "BLE device name");
                 if (name.length() > 0 && name != "\x1B") bruceConfigPins.setBleName(name);
             }                                                     },
            {"Identifiants réseau", [this]() { setNetworkCredsMenu(); }},
            {"Réinit. usine",
             []() {
                 // Confirmation dialog for destructive action
                 drawMainBorder(true);
                 int8_t choice = displayMessage(
                     "Confirmer la réinitialisation\nusine ?\nToutes les données seront perdues !",
                     "Non",
                     nullptr,
                     "Oui",
                     TFT_RED
                 );

                 if (choice == 1) {
                     // User confirmed - perform factory reset
                     bruceConfigPins.factoryReset();
                     bruceConfig.factoryReset(); // Restarts ESP
                 }
                 // If cancelled, loop continues and menu rebuilds
             }                                                     },
            {"Back",            []() {}                            },
        };

        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Avancé");

        // Exit to System Config menu
        if (selected == -1 || selected == localOptions.size() - 1) { return; }
        // Menu rebuilds after each action
    }
}
/*********************************************************************
**  Function: powerMenu
**  Power management submenu with auto-rebuild
**********************************************************************/
void ConfigMenu::powerMenu() {
    while (true) {
        std::vector<Option> localOptions = {
            {"Veille profonde", goToDeepSleep     },
            {"Veille",      setSleepMode          },
            {"Redémarrer",  []() { ESP.restart(); }},
            {"Éteindre",
             []() {
                 // Confirmation dialog for power off
                 drawMainBorder(true);
                 int8_t choice = displayMessage("Éteindre l'appareil ?", "Non", nullptr, "Oui", TFT_RED);

                 if (choice == 1) { powerOff(); }
             }                                    },
            {"Back",       []() {}                },
        };

        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Alimentation");

        // Exit to Config menu
        if (selected == -1 || selected == localOptions.size() - 1) { return; }
        // Menu rebuilds after each action
    }
}

/*********************************************************************
**  Function: devMenu
**  Developer mode menu for advanced hardware configuration
**********************************************************************/
void ConfigMenu::devMenu() {
    while (true) {
        std::vector<Option> localOptions = {
            {"Série via USB",  [this]() { switchToUSBSerial(); }          },
            {"Série via UART", [this]() { switchToUARTSerial(); }         },
            {"Désactiver mode dev", [this]() { bruceConfig.setDevMode(false); }},
            {"Back",            []() {}                                    },
        };

        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Mode dev");

        // Check if "Disable DevMode" was pressed (second-to-last option)
        if (selected == localOptions.size() - 2) {
            returnToMenu = true; // Signal to exit all Config menus
            return;
        }

        // Exit to Config menu on Back or ESC
        if (selected == -1 || selected == localOptions.size() - 1) { return; }
        // Menu rebuilds after each action
    }
}

/*********************************************************************
**  Function: pinsMenu
**  Developer mode menu for advanced hardware configuration
**********************************************************************/
void ConfigMenu::pinsMenu() {
    while (true) {
        std::vector<Option> localOptions = {
            {"I2C Finder",     [this]() { find_i2c_addresses(); }                       },
            {"CC1101 Pins",    [this]() { setSPIPinsMenu(bruceConfigPins.CC1101_bus); } },
            {"NRF24  Pins",    [this]() { setSPIPinsMenu(bruceConfigPins.NRF24_bus); }  },
            {"LoRa Pins",      [this]() { setSPIPinsMenu(bruceConfigPins.LoRa_bus); }   },
            {"W5500 Pins",     [this]() { setSPIPinsMenu(bruceConfigPins.W5500_bus); }  },
            {"SDCard Pins",    [this]() { setSPIPinsMenu(bruceConfigPins.SDCARD_bus); } },
            {"I2C Pins",       [this]() { setI2CPinsMenu(bruceConfigPins.i2c_bus); }    },
            {"UART Pins",      [this]() { setUARTPinsMenu(bruceConfigPins.uart_bus); }  },
            {"GPS Pins",       [this]() { setUARTPinsMenu(bruceConfigPins.gps_bus); }   },
            {"BadUSB Pins",    [this]() { setUARTPinsMenu(bruceConfigPins.badusb_bus); }},
            {"Speaker Pins",   []() { setSpeakerPinsMenu(bruceConfigPins.speaker_bus); }},
#if defined(HAS_MICROPHONE)
            {"Mic Pins",       []() { setMicPinsMenu(bruceConfigPins.mic_bus); }        },
#endif
            //{"Serial use USB",  [this]() { switchToUSBSerial(); }                       },
            //{"Serial use UART", [this]() { switchToUARTSerial(); }                      },
            {"Back",           []() {}                                                  },
        };

        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Broches");

        // Exit to Config menu on Back or ESC
        if (selected == -1 || selected == localOptions.size() - 1) { return; }
        // Menu rebuilds after each action
    }
}

/*********************************************************************
**  Function: switchToUSBSerial
**  Switch serial output to USB Serial
**********************************************************************/
void ConfigMenu::switchToUSBSerial() {
    USBserial.setSerialOutput(&Serial);
    Serial1.end();
}

/*********************************************************************
**  Function: switchToUARTSerial
**  Switch serial output to UART (handles pin conflicts)
**********************************************************************/
void ConfigMenu::switchToUARTSerial() {
    // Check and resolve SD card pin conflicts
    if (bruceConfigPins.SDCARD_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
        bruceConfigPins.SDCARD_bus.checkConflict(bruceConfigPins.uart_bus.tx)) {
        sdcardSPI.end();
    }

    // Check and resolve CC1101/NRF24 pin conflicts
    if (bruceConfigPins.CC1101_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
        bruceConfigPins.CC1101_bus.checkConflict(bruceConfigPins.uart_bus.tx) ||
        bruceConfigPins.NRF24_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
        bruceConfigPins.NRF24_bus.checkConflict(bruceConfigPins.uart_bus.tx)) {
        AUX_SPI.end();
    }

    // Configure UART pins and switch serial output
    pinMode(bruceConfigPins.uart_bus.rx, INPUT);
    pinMode(bruceConfigPins.uart_bus.tx, OUTPUT);
    Serial1.begin(115200, SERIAL_8N1, bruceConfigPins.uart_bus.rx, bruceConfigPins.uart_bus.tx);
    USBserial.setSerialOutput(&Serial1);
}
/*********************************************************************
**  Function: drawIcon
**  Draw config gear icon
**********************************************************************/
void ConfigMenu::drawIcon(float scale) {
    clearIconArea();
    int radius = scale * 9;

    // Draw 6 gear teeth segments
    for (int i = 0; i < 6; i++) {
        tft.drawArc(
            iconCenterX,
            iconCenterY,
            3.5 * radius,
            2 * radius,
            15 + 60 * i,
            45 + 60 * i,
            bruceConfig.priColor,
            bruceConfig.bgColor,
            true
        );
    }

    // Draw inner circle
    tft.drawArc(
        iconCenterX,
        iconCenterY,
        2.5 * radius,
        radius,
        0,
        360,
        bruceConfig.priColor,
        bruceConfig.bgColor,
        false
    );
}
