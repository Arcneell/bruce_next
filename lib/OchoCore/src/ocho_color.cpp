#include "ocho_color.h"

namespace ocho {

static inline int mix(int a, int b, int t) { return a + ((b - a) * t) / 255; }

uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t) {
    int r = mix((a >> 11) & 0x1F, (b >> 11) & 0x1F, t);
    int g = mix((a >> 5) & 0x3F, (b >> 5) & 0x3F, t);
    int bl = mix(a & 0x1F, b & 0x1F, t);
    return static_cast<uint16_t>((r << 11) | (g << 5) | bl);
}

float easeOutCubic(float x) {
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    float u = 1.0f - x;
    return 1.0f - u * u * u;
}

float tween(float from, float to, uint32_t elapsedMs, uint32_t durationMs) {
    if (durationMs == 0 || elapsedMs >= durationMs) return to;
    return from + (to - from) * easeOutCubic(static_cast<float>(elapsedMs) / static_cast<float>(durationMs));
}

} // namespace ocho
