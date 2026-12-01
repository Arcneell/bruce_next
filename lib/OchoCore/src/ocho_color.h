#pragma once
#include <cstdint>

namespace ocho {

constexpr uint16_t rgb565(uint32_t rgb888) {
    return static_cast<uint16_t>(((rgb888 >> 8) & 0xF800) | ((rgb888 >> 5) & 0x07E0) | ((rgb888 >> 3) & 0x001F));
}

// Per-channel linear interpolation in RGB565; t in 0..255 (0 -> a, 255 -> b). Inline: the UI blends
// pixels with it in its innermost loops.
inline uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t) {
    auto mix = [t](int x, int y) { return x + ((y - x) * t) / 255; };
    const int r = mix((a >> 11) & 0x1F, (b >> 11) & 0x1F);
    const int g = mix((a >> 5) & 0x3F, (b >> 5) & 0x3F);
    const int bl = mix(a & 0x1F, b & 0x1F);
    return static_cast<uint16_t>((r << 11) | (g << 5) | bl);
}

// x clamped to 0..1.
float easeOutCubic(float x);

// from -> to over durationMs with cubic ease-out; clamped once elapsed >= duration.
float tween(float from, float to, uint32_t elapsedMs, uint32_t durationMs);

} // namespace ocho
