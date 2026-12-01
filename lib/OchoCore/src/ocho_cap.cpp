#include "ocho_cap.h"

namespace ocho {

namespace {
bool run(const std::function<bool()> &f) { return f ? f() : false; }
} // namespace

CapResult detectCap(const CapProbes &p) {
    if (p.setSharedPinsSafe) p.setSharedPinsSafe();

    // Safe on both caps (GPIO13 is the GPS RX on the LoRa cap). The CC1101 probe resets the chip,
    // which restores the default GDO0 clock output even after a warm reboot.
    bool cc1101 = run(p.cc1101OnCs13);
    // The CC1101 GDO0 clock on GPIO5 proves the Cap RF (the LoRa cap's NSS input never toggles). A
    // VERSION read alone is not enough to drive GPIO6, which is the SX1262 BUSY output on the LoRa
    // cap: the NRF24 is probed only once GPIO5 toggled, and the LoRa pins are never driven then.
    if (run(p.gpio5Toggles)) {
        bool nrf = run(p.nrf24OnCs6); // safe: LoRa cap excluded
        return {CapType::RF, cc1101, nrf, false, false};
    }

    bool gps = run(p.nmeaOnRx15);
    bool sx = run(p.sx1262OnCs5);
    if (gps || sx) return {CapType::LoRa, false, false, gps, sx};
    return {CapType::None, false, false, false, false};
}

} // namespace ocho
