#pragma once

#include <cstdint>
#include <string>

#include "ocho_cap.h"
#include "ocho_model.h"

// Ocho's French bubble lines and the clock helpers around them. Pure, host-testable.
namespace ocho {

// Night window 23h..7h on a local-time epoch (the firmware keeps the system clock in local time).
bool isNightEpoch(uint32_t localEpoch);

// Number of lines available for an animation (>= 3).
int lineCount(Anim);

// Deterministic choice: `seed` selects the line (seed % lineCount). "{n}" is replaced by `level`.
std::string lineFor(Anim, uint32_t seed, int level);

// Line shown right after the cap detection.
const char *capLine(CapType);

} // namespace ocho
