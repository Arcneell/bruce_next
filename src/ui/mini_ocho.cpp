#include "mini_ocho.h"

#include "ocho_view.h"

namespace ui {

namespace {

// Plug of the sprite (see ocho::Pose) wired to a radio; -1 = no plug (BadUSB).
int plugOf(ocho::Radio r) {
    switch (r) {
        case ocho::Radio::SubGhz: return 0;
        case ocho::Radio::Nrf24: return 1;
        case ocho::Radio::Lora:
        case ocho::Radio::Gps: return 2; // the GPS rides on the LoRa cap
        case ocho::Radio::Wifi: return 3;
        case ocho::Radio::Ble: return 4;
        case ocho::Radio::Ir: return 5;
        default: return -1;
    }
}

} // namespace

void drawMiniOcho(Canvas &c, int x, int y, bool hunting, ocho::Radio radio, uint32_t ms) {
    if (!c.hits(y, kMiniOchoSize)) return;
    ocho::Pose pose = ochoPose(ms); // plugs follow the cap in place
    pose.anim = hunting ? ocho::Anim::Hunting : ocho::Anim::Idle;
    const int plug = plugOf(radio);
    if (plug >= 0) pose.plugs[plug] = hunting ? ocho::Plug::Active : ocho::Plug::Available;
    drawOcho(c, pose, x, y, 1);
}

} // namespace ui
