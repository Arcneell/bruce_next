#include "ocho_sprite.h"

#include <math.h>
#include <string.h>

namespace ocho {

namespace {

constexpr int W = kSprite;

inline int lroundf_(float v) { return (int)floorf(v + 0.5f); }

}  // namespace

void renderOcho(const Pose &pose, uint8_t out[kSprite * kSprite]) {
    const float t = pose.t;
    const Anim anim = pose.anim;
    const bool sulk = anim == Anim::Sulking;
    const int bodyDy = sulk ? 2 : 0;
    const float waveAmp = sulk ? 0.3f : 1.0f;
    const float spread = sulk ? 0.5f : 1.0f;

    // kind: 0 empty, 1 head, 2 + i tentacle i.
    uint8_t kind[W * W];
    memset(kind, 0, sizeof(kind));
    memset(out, T, W * W);

    for (int y = 0; y < W; y++)
        for (int x = 0; x < W; x++) {
            const float dx = (x + 0.5f - 16.0f) / 8.6f;
            const float dy = (y - bodyDy + 0.5f - 10.5f) / 9.0f;
            if (dx * dx + dy * dy <= 1.0f && y - bodyDy <= 16) {
                kind[y * W + x] = 1;
                out[y * W + x] = ((y - bodyDy) - 4) / 14.0f > 0.5f ? SHADE : BODY;
            }
        }

    int tip[6];
    for (int i = 0; i < 6; i++) {
        const float x0 = 15.5f + (i - 2.5f) * 3.4f;
        float xc = x0;
        for (int y = 15; y <= 26; y++) {
            const float k = (y - 15) / 11.0f;
            xc = x0 + (i - 2.5f) * 0.32f * spread * (y - 15) + 1.3f * waveAmp * sinf(y * 0.55f + t + i * 1.1f) * k;
            // The outer tentacles fan out past the 32px canvas; keep them (and their plugs) visible.
            if (xc < 2.0f) xc = 2.0f;
            if (xc > 29.0f) xc = 29.0f;
            const int w = y < 21 ? 2 : 1;
            const int xs = lroundf_(xc - w / 2.0f);
            for (int x = xs; x < xs + w; x++)
                if (x >= 0 && x < W) {
                    kind[y * W + x] = (uint8_t)(2 + i);
                    out[y * W + x] = CABLE;
                }
        }
        tip[i] = lroundf_(xc);
    }

    // Rim light (right/top edge) and outline (left/bottom edge).
    const uint8_t rimPx = (anim == Anim::Bored || sulk) ? RIM_DIM : RIM;
    auto empty = [&](int x, int y) { return x < 0 || y < 0 || x >= W || y >= W || kind[y * W + x] == 0; };
    for (int y = 0; y < W; y++)
        for (int x = 0; x < W; x++)
            if (kind[y * W + x]) {
                if (empty(x + 1, y) || empty(x, y - 1)) out[y * W + x] = rimPx;
                else if (empty(x - 1, y) || empty(x, y + 1)) out[y * W + x] = OUTLINE;
            }

    // Data pulses, drawn over the outline so they stay visible on 1px cables.
    for (int i = 0; i < 6; i++)
        if (pose.plugs[i] == Plug::Active) {
            const int py = 15 + (int)fmodf(t * 5.0f + i * 4.0f, 12.0f);
            if (py >= 15 && py <= 26)
                for (int x = 0; x < W; x++)
                    if (kind[py * W + x] == 2 + i) out[py * W + x] = (uint8_t)(PULSE0 + i);
        }

    // Charging: tentacle 0 fills bottom to top.
    if (anim == Anim::Charging) {
        const int lvl = pose.chargeLevel > 12 ? 12 : pose.chargeLevel;
        for (int y = 26; y > 26 - lvl; y--)
            for (int x = 0; x < W; x++)
                if (kind[y * W + x] == 2) out[y * W + x] = CHARGE;
    }

    // LevelUp glitch: rows 4-8 shift right by one on odd 1/8 s steps.
    if (anim == Anim::LevelUp && ((int)floorf(t * 8.0f) & 1))
        for (int y = 4; y <= 8; y++) {
            for (int x = W - 1; x > 0; x--) out[y * W + x] = out[y * W + x - 1];
            out[y * W] = T;
        }

    // Plugs: 3x2 at rows 27-28, prongs on row 29.
    for (int i = 0; i < 6; i++) {
        const uint8_t c = pose.plugs[i] == Plug::Absent ? (uint8_t)PLUG_OFF : (uint8_t)(PLUG0 + i);
        for (int dx = -1; dx <= 1; dx++)
            for (int y = 27; y <= 28; y++) {
                const int x = tip[i] + dx;
                if (x >= 0 && x < W) out[y * W + x] = c;
            }
        if (tip[i] - 1 >= 0) out[29 * W + tip[i] - 1] = PRONG;
        if (tip[i] + 1 < W) out[29 * W + tip[i] + 1] = PRONG;
        if (pose.plugs[i] == Plug::Active && tip[i] >= 0 && tip[i] < W) out[27 * W + tip[i]] = EYE_HI;
    }

    // Eyes.
    const bool blink = anim == Anim::Idle && ((int)floorf(t * 2.0f) % 14) == 0;
    const bool shut = blink || anim == Anim::Sleeping;
    static const int8_t ex[4] = {10, 11, 12, 13};
    static const int8_t ey[4] = {10, 10, 11, 11};
    auto put = [&](int x, int y, uint8_t v) {
        y += bodyDy;
        if (x >= 0 && x < W && y >= 0 && y < W) out[y * W + x] = v;
    };
    if (shut) {
        for (int k = 0; k < 4; k++) {
            put(10 + k, 11, EYE_SHUT);
            put(31 - (10 + k), 11, EYE_SHUT);
        }
    } else {
        for (int k = 0; k < 4; k++) {
            if (anim == Anim::Hunting && ey[k] != 11) continue;
            const uint8_t v = anim == Anim::Satisfied ? (uint8_t)EYE_HI : (uint8_t)EYE;
            put(ex[k], ey[k], v);
            put(31 - ex[k], ey[k], v);
        }
        put(13, 11, EYE_HI);
        put(18, 11, EYE_HI);
    }
}

bool spriteDiff(
    const uint8_t a[kSprite * kSprite], const uint8_t b[kSprite * kSprite], int &x0, int &y0, int &x1, int &y1
) {
    int minX = W, minY = W, maxX = -1, maxY = -1;
    for (int y = 0; y < W; y++)
        for (int x = 0; x < W; x++)
            if (a[y * W + x] != b[y * W + x]) {
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                maxY = y;
            }
    if (maxX < 0) return false;
    x0 = minX;
    y0 = minY;
    x1 = maxX + 1;
    y1 = maxY + 1;
    return true;
}

}  // namespace ocho
