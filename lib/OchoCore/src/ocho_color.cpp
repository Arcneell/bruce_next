#include "ocho_color.h"

namespace ocho {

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
