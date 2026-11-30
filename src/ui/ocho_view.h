#pragma once

#include <cstdint>
#include <ocho_core.h>

#include "canvas.h"

// Ocho on screen: palette, scaled drawing and the pose of the Ocho service.
namespace ui {

constexpr int kOchoPixels = ocho::kSprite * ocho::kSprite;

// RGB565 colour of every ocho::Px index (T is never drawn).
struct OchoPalette {
    uint16_t c[ocho::CHARGE + 1];
};
const OchoPalette &ochoPalette(); // resolved once

// Draws a 32x32 palette-index buffer with its top-left at (x, y), each pixel a scale x scale block.
// Only the rows and columns inside the canvas clip are drawn.
void drawOchoPixels(Canvas &, const uint8_t px[kOchoPixels], int x, int y, int scale, const OchoPalette &);

// Sprite buffers of the animated shell screens (home, tools ring): only one of them runs at a time, so
// they share these instead of keeping 2 KB each. shown = Ocho as on screen, px = the frame being built.
struct OchoFrameBuffers {
    uint8_t shown[kOchoPixels];
    uint8_t px[kOchoPixels];
};
OchoFrameBuffers &ochoFrameBuffers();

// Renders the pose (memoized: band mode replays the scene for each band) and draws it.
void drawOcho(Canvas &, const ocho::Pose &, int x, int y, int scale);

// Pose of the Ocho service at time `ms`: current animation, plugs and the charging sweep.
ocho::Pose ochoPose(uint32_t ms);

// French label of an animation state ("aux aguets", "en chasse"...).
const char *ochoStateLabel(ocho::Anim);
// Progress (0..100) from the current level to the next one; 100 at the top level.
uint8_t xpPercent(uint32_t xp);

} // namespace ui
