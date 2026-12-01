#include "theme.h"

#include <cctype>

#include "core/main_menu.h"
#include "hw/cap_detect.h"

namespace ui {

namespace {

using ocho::CapType;
using ocho::rgb565;

// Order must follow ToolId (checked below).
// clang-format off
constexpr ToolInfo kTools[kToolCount] = {
    {ToolId::SubGhz,  "Sub-GHz", "CC1101 · capturer, rejouer, scanner", 'S', rgb565(0x58e08f), CapType::RF,
     &mainMenu.rfMenu},
    {ToolId::Nrf24,   "NRF24",   "2.4 GHz · scanner, mousejack",        'N', rgb565(0x7aa8ff), CapType::RF,
     &mainMenu.nrf24Menu},
    {ToolId::Lora,    "LoRa",    "SX1262 · écoute, Meshtastic, chat",   'L', rgb565(0xcfa3ff), CapType::LoRa,
     &mainMenu.loraMenu},
    {ToolId::Gps,     "GPS",     "position, wardriving",                'G', rgb565(0x7dffcf), CapType::LoRa,
     &mainMenu.gpsMenu},
    {ToolId::Wifi,    "WiFi",    "scan, evil portal, handshakes",       'W', rgb565(0xffb86b), CapType::None,
     &mainMenu.wifiMenu},
    {ToolId::Ble,     "BLE",     "scan, spam, HID",                     'B', rgb565(0x5ef2ff), CapType::None,
     &mainMenu.bleMenu},
    {ToolId::Ir,      "IR",      "télécommandes, TV-B-Gone",            'I', rgb565(0xff5ca8), CapType::None,
     &mainMenu.irMenu},
    {ToolId::BadUsb,  "BadUSB",  "clavier USB, scripts ducky",          'U', rgb565(0xff6b6b), CapType::None,
     &mainMenu.badUsbMenu},
    {ToolId::Settings, "Réglages", "thème, Ocho, radios, système",      '\0', rgb565(0x8a93a6), CapType::None,
     &mainMenu.configMenu},
};
// clang-format on

constexpr bool tableInEnumOrder() {
    for (int i = 0; i < kToolCount; i++)
        if (static_cast<int>(kTools[i].id) != i) return false;
    return true;
}
static_assert(tableInEnumOrder(), "kTools must follow ToolId order");

const char *const kCapMissing[kToolCount] = {
    "Branche le Cap RF pour utiliser Sub-GHz",
    "Branche le Cap RF pour utiliser NRF24",
    "Branche le Cap LoRa pour utiliser LoRa",
    "Branche le Cap LoRa pour utiliser GPS",
    "",
    "",
    "",
    "",
    "",
};

int indexOf(ToolId id) {
    int i = static_cast<int>(id);
    return (i >= 0 && i < kToolCount) ? i : static_cast<int>(ToolId::Settings);
}

} // namespace

const ToolInfo &tool(ToolId id) { return kTools[indexOf(id)]; }

bool toolAvailable(ToolId id) {
    const CapType needs = tool(id).needs;
    if (needs == CapType::None) return true;
    // The RF cap may be detected from the GDO0 clock alone (cc1101 == false): type is what counts.
    return hw::currentCap().type == needs;
}

const char *capMissingMessage(ToolId id) { return kCapMissing[indexOf(id)]; }

bool toolForLetter(char letter, ToolId &out) {
    const char up = static_cast<char>(toupper(static_cast<unsigned char>(letter)));
    for (const ToolInfo &t : kTools) {
        if (t.letter != '\0' && t.letter == up) {
            out = t.id;
            return true;
        }
    }
    return false;
}

} // namespace ui
