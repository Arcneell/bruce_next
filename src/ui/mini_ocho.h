#pragma once

#include <cstdint>
#include <ocho_core.h>

#include "canvas.h"

namespace ui {

constexpr int kMiniOchoSize = ocho::kSprite; // the 32x32 sprite at scale 1

// Ocho in a corner of an action screen (spec §5.4): hunting = narrowed eyes and data pulses running up
// the cable of `radio`, whose plug is lit; otherwise he idles. Top-left at (x, y).
void drawMiniOcho(Canvas &, int x, int y, bool hunting, ocho::Radio radio, uint32_t ms);

} // namespace ui
