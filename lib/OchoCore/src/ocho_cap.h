#pragma once

#include <cstdint>
#include <functional>

namespace ocho {

enum class CapType : uint8_t { None, RF, LoRa, Unknown };

// Injected probes: real hardware probes on device, fakes in tests.
// An empty (unset) function is treated as a probe that returned false / a no-op.
struct CapProbes {
    std::function<void()> setSharedPinsSafe; // 5,6,3 INPUT_PULLUP ; 4 INPUT_PULLDOWN ; 13 INPUT_PULLUP
    std::function<bool()> cc1101OnCs13;      // drives only GPIO13 as output; reads VERSION
    std::function<bool()> nrf24OnCs6;        // drives GPIO6 (CS) and GPIO4 (CE low)
    std::function<bool()> gpio5Toggles;      // samples GPIO5 as input for ~3 ms
    std::function<bool()> nmeaOnRx15;        // listens on UART RX15 115200 up to 1500 ms
    std::function<bool()> sx1262OnCs5;       // drives 3 (RST), reads BUSY 6; GPIO5 (NSS) only once BUSY low
};

struct CapResult {
    CapType type;
    bool cc1101, nrf24, gps, sx1262;
};

// The probe ORDER is a hardware-safety requirement (shared GPIOs are outputs on one cap and
// inputs on the other). Do not reorder.
CapResult detectCap(const CapProbes &p);

} // namespace ocho
