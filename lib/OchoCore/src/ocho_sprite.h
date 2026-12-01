#pragma once

#include <stdint.h>

#include "ocho_model.h"

namespace ocho {

// Palette indices of the 32x32 sprite buffer (the device maps them to colors).
enum Px : uint8_t {
    T = 0,
    BODY,
    SHADE,
    RIM,
    RIM_DIM,
    OUTLINE,
    EYE,
    EYE_HI,
    EYE_SHUT,
    CABLE,
    PRONG,
    PLUG_OFF,
    PLUG0,  // PLUG0 .. PLUG0+5
    PULSE0 = PLUG0 + 6,  // PULSE0 .. PULSE0+5
    CHARGE = PULSE0 + 6
};

enum class Plug : uint8_t { Absent, Available, Active };

// Plug order, left to right: SubGhz, Nrf24, Lora, Wifi, Ble, Ir.
struct Pose {
    float t;
    Anim anim;
    Plug plugs[6];
    uint8_t chargeLevel;  // 0..12
};

constexpr int kSprite = 32;

// Procedural "Ombre" Ocho. Writes kSprite*kSprite palette indices (row-major). No allocation.
void renderOcho(const Pose &, uint8_t out[kSprite * kSprite]);

// Bounding box [x0, x1) x [y0, y1) of the pixels that differ between two sprite buffers, so the
// device only redraws what moved. Returns false (box untouched) when the buffers are identical.
bool spriteDiff(
    const uint8_t a[kSprite * kSprite], const uint8_t b[kSprite * kSprite], int &x0, int &y0, int &x1, int &y1
);

}  // namespace ocho
