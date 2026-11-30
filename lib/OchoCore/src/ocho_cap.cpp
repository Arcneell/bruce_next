#include "ocho_cap.h"

namespace ocho {

namespace {
bool run(const std::function<bool()> &f) { return f ? f() : false; }
} // namespace

CapResult detectCap(const CapProbes &p) {
    if (p.setSharedPinsSafe) p.setSharedPinsSafe();

    // Safe on both caps (GPIO13 is the GPS RX on the LoRa cap).
    if (run(p.cc1101OnCs13)) {
        bool nrf = run(p.nrf24OnCs6); // safe: LoRa cap excluded
        return {CapType::RF, true, nrf, false, false};
    }

    bool gps = run(p.nmeaOnRx15);
    // The CC1101 GDO0 clock on GPIO5 proves the Cap RF even when its register read failed (the
    // LoRa cap's NSS input never toggles). Never drive the LoRa pins in that case.
    if (run(p.gpio5Toggles)) {
        bool nrf = run(p.nrf24OnCs6); // safe: LoRa cap excluded
        return {CapType::RF, false, nrf, gps, false};
    }

    bool sx = run(p.sx1262OnCs5);
    if (gps || sx) return {CapType::LoRa, false, false, gps, sx};
    return {CapType::None, false, false, false, false};
}

} // namespace ocho
