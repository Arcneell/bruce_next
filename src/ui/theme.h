#pragma once

#include <cstdint>
#include <ocho_core.h>

class MenuItemInterface;

namespace ui {

// Palette (RGB565). Tool colours live in the tool table below.
namespace col {
constexpr uint16_t kPink = ocho::rgb565(0xff5ca8);
constexpr uint16_t kYellow = ocho::rgb565(0xffd34d);
constexpr uint16_t kCyan = ocho::rgb565(0x5ef2ff);
constexpr uint16_t kGreen = ocho::rgb565(0x58e08f); // success / captured
constexpr uint16_t kViolet = ocho::rgb565(0xb26bff);
constexpr uint16_t kText = ocho::rgb565(0xe6e6e6);    // main text
constexpr uint16_t kTextDim = ocho::rgb565(0xc4c4cc); // secondary text (mockup: opacity .85)
constexpr uint16_t kInk = ocho::rgb565(0x0b0e14);     // text on a coloured capsule
constexpr uint16_t kMuted = ocho::rgb565(0x555555);   // unavailable radio
constexpr uint16_t kWhite = ocho::rgb565(0xffffff);
constexpr uint16_t kNightInner = ocho::rgb565(0x2a1f4a); // violet nuit
constexpr uint16_t kNightOuter = ocho::rgb565(0x0c0a1a);
constexpr uint16_t kBlueInner = ocho::rgb565(0x123a4a); // bleu nuit
constexpr uint16_t kBlueOuter = ocho::rgb565(0x0a1220);
} // namespace col

enum class ToolId : uint8_t { SubGhz, Nrf24, Lora, Gps, Wifi, Ble, Ir, BadUsb, Settings, Count };
constexpr int kToolCount = static_cast<int>(ToolId::Count);

struct ToolInfo {
    ToolId id;
    const char *name;
    const char *desc;
    char letter; // '\0' = no shortcut
    uint16_t color;
    ocho::CapType needs; // None = works without a cap
    MenuItemInterface *menu;
};

const ToolInfo &tool(ToolId);          // table in enum order
bool toolAvailable(ToolId);            // via hw::currentCap()
const char *capMissingMessage(ToolId); // "" when the tool needs no cap
// Tool whose shortcut letter is `letter` (either case); false when no tool uses it.
bool toolForLetter(char letter, ToolId &out);

} // namespace ui
