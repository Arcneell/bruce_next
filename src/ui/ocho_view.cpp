#include "ocho_view.h"

#include <TFT_eSPI.h>
#include <algorithm>

#include "ocho/ocho_service.h"
#include "theme.h"

namespace ui {

namespace {

using ocho::rgb565;

// Plug i of the sprite (left to right) belongs to this tool; see ocho::Pose.
constexpr ToolId kPlugTools[6] = {
    ToolId::SubGhz, ToolId::Nrf24, ToolId::Lora, ToolId::Wifi, ToolId::Ble, ToolId::Ir
};

OchoPalette buildPalette() {
    OchoPalette p{};
    p.c[ocho::T] = 0;
    p.c[ocho::BODY] = rgb565(0x120e20);
    p.c[ocho::SHADE] = rgb565(0x0a0814);
    p.c[ocho::RIM] = col::kViolet; // #b26bff
    p.c[ocho::RIM_DIM] = rgb565(0x5a3f7a);
    p.c[ocho::OUTLINE] = rgb565(0x05040a);
    p.c[ocho::EYE] = col::kYellow; // #ffd34d
    p.c[ocho::EYE_HI] = col::kWhite;
    p.c[ocho::EYE_SHUT] = rgb565(0x5a4a1f);
    p.c[ocho::CABLE] = rgb565(0x1a1430);
    p.c[ocho::PRONG] = rgb565(0x8a93a6);
    p.c[ocho::PLUG_OFF] = rgb565(0x2a2a33);
    for (int i = 0; i < 6; i++) {
        const uint16_t c = tool(kPlugTools[i]).color;
        p.c[ocho::PLUG0 + i] = c;
        p.c[ocho::PULSE0 + i] = ocho::lerp565(c, col::kWhite, 160);
    }
    p.c[ocho::CHARGE] = rgb565(0x58e08f);
    return p;
}

bool samePose(const ocho::Pose &a, const ocho::Pose &b) {
    if (a.t != b.t || a.anim != b.anim || a.chargeLevel != b.chargeLevel) return false;
    for (int i = 0; i < 6; i++)
        if (a.plugs[i] != b.plugs[i]) return false;
    return true;
}

} // namespace

const OchoPalette &ochoPalette() {
    static const OchoPalette palette = buildPalette();
    return palette;
}

void drawOchoPixels(
    Canvas &c, const uint8_t px[kOchoPixels], int x, int y, int scale, const OchoPalette &pal
) {
    if (scale < 1) return;
    constexpr int W = ocho::kSprite;
    const Rect &k = c.clip();
    // Sprite rows and columns that overlap the clip.
    const int r0 = std::max(0, (k.y - y) / scale), r1 = std::min(W, (k.y + k.h - y + scale - 1) / scale);
    const int c0 = std::max(0, (k.x - x) / scale), c1 = std::min(W, (k.x + k.w - x + scale - 1) / scale);
    if (k.y + k.h <= y || k.x + k.w <= x || r0 >= r1 || c0 >= c1) return;
    TFT_eSprite &s = c.spr();
    for (int r = r0; r < r1; r++) {
        const uint8_t *row = px + r * W;
        const int sy = y + r * scale - c.oy();
        // One rectangle per run of identical pixels.
        int start = c0;
        for (int i = c0 + 1; i <= c1; i++) {
            if (i < c1 && row[i] == row[start]) continue;
            const uint8_t v = row[start];
            if (v != ocho::T && v <= ocho::CHARGE)
                s.fillRect(x + start * scale, sy, (i - start) * scale, scale, pal.c[v]);
            start = i;
        }
    }
}

OchoFrameBuffers &ochoFrameBuffers() {
    static OchoFrameBuffers buffers;
    return buffers;
}

void drawOcho(Canvas &c, const ocho::Pose &pose, int x, int y, int scale) {
    static ocho::Pose last{};
    static bool valid = false;
    static uint8_t px[kOchoPixels];
    if (!valid || !samePose(pose, last)) {
        ocho::renderOcho(pose, px);
        last = pose;
        valid = true;
    }
    drawOchoPixels(c, px, x, y, scale, ochoPalette());
}

ocho::Pose ochoPose(uint32_t ms) {
    ocho::Pose p{};
    // Mockup speed: t grows by 2 per second. Wrapped every ~70 min so the float keeps its precision
    // (one imperceptible jump per wrap).
    p.t = static_cast<float>(ms % 4194304u) / 500.0f;
    p.anim = ocho_svc::anim();
    ocho_svc::plugs(p.plugs);
    p.chargeLevel = static_cast<uint8_t>((ms / 120) % 13); // energy climbing the first tentacle
    return p;
}

const char *ochoStateLabel(ocho::Anim a) {
    switch (a) {
        case ocho::Anim::Idle: return "aux aguets";
        case ocho::Anim::Hunting: return "en chasse";
        case ocho::Anim::Satisfied: return "repu";
        case ocho::Anim::Bored: return "s'ennuie";
        case ocho::Anim::Sulking: return "boude";
        case ocho::Anim::Sleeping: return "dort";
        case ocho::Anim::Charging: return "se recharge";
        case ocho::Anim::LevelUp: return "évolue";
    }
    return "";
}

uint8_t xpPercent(uint32_t xp) {
    const int level = ocho::levelOf(xp);
    if (level >= ocho::kMaxLevel) return 100;
    const uint32_t lo = ocho::xpForLevel(level), hi = ocho::xpForLevel(level + 1);
    if (hi <= lo || xp <= lo) return 0;
    return static_cast<uint8_t>(std::min<uint64_t>(100, uint64_t(xp - lo) * 100 / (hi - lo)));
}

} // namespace ui
