#pragma once

#include "ocho_cap.h"

// Runtime detection of the cap plugged into the Cardputer ADV cap bus (Cap RF or M5 Cap LoRa)
// and mapping of the CC1101/NRF24/LoRa/GPS pins accordingly.
namespace hw {

// Puts every shared cap GPIO in a state that is electrically safe whichever cap is plugged:
// 3, 5, 6, 13 INPUT_PULLUP (keeps every chip select deasserted), 4 INPUT_PULLDOWN (NRF24 CE low).
void setCapPinsSafe();

// Last detection result (type None until detectAndApplyCap() ran).
const ocho::CapResult &currentCap();

// Probes the cap bus, overwrites bruceConfigPins' CC1101/NRF24/LoRa/GPS pins with the detected
// wiring and returns the result. Requires the SD card SPI bus to be up (call after
// begin_storage()).
ocho::CapResult detectAndApplyCap();

} // namespace hw
