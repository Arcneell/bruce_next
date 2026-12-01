// The firmware builds with -Os: per-pixel code then gets divide instructions for its constant
// divisions (lerp565's / 255) and no loop optimisation. The tentacles blend pixels by the thousand.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

#include "shell.h"

#include <TFT_eSPI.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <ctime>
#include <globals.h>
#include <string>

#include "canvas.h"
#include "core/display.h"
#include "core/mykeyboard.h"
#include "hw/cap_detect.h"
#include "ocho/ocho_service.h"
#include "ocho_view.h"
#include "widgets.h"

namespace ui {

namespace {

// Layout in real pixels (tools-menu.html option C, mockup at 2x). The tool slots come from
// ocho::arcSlot (centre (120, 172), radius 118).
constexpr int kOchoX = 104, kOchoY = 104; // Ocho x1, centred at the bottom, cropped by the screen edge
constexpr float kRootX = 120.0f, kRootY = 118.0f; // tentacle roots in Ocho's body: x = 120 + 3 * offset
constexpr float kRootSpread = 3.0f;
// The name (font L) and description (font S) lines start at y = 70 and y = 86: the baselines sit one
// cap height lower, so the name clears the selected icon's halo (rows 36..72).
constexpr int kNameBaseline = 70 + 13, kDescBaseline = 86 + 9;
constexpr int kTextMaxW = kScreenW - 8;
constexpr const char *kCapAbsent = " (cap absent)";

constexpr int kHaloGrow = 3;           // halo radius = icon radius + 3
constexpr uint8_t kHaloAlpha = 102;    // tool colour x 0.4
constexpr uint8_t kTentacleAlpha = 89; // #b26bff at ~35 %
constexpr float kThinW = 1.0f, kLitW = 2.0f;
constexpr float kVisible = 3.5f;  // arcSlot alpha is 0 past this offset
constexpr float kLineFade = 0.5f; // tentacles fade out between offsets 3 and 3.5
constexpr float kMaxPhase = 3.0f; // key repeat cannot pile up more than 3 slots of travel
constexpr int kMaxSlots = 8;      // integer offsets within +-3.5 of the phase

constexpr uint32_t kTurnMs = 200;     // one rotation step
constexpr uint32_t kFrameMs = 33;     // idle pace, ~30 fps (Ocho's animation only)
constexpr uint32_t kTurnFrameMs = 16; // while turning: one image as soon as the previous one is out
constexpr uint32_t kStatusMs = 10000; // status bar refresh (battery)
constexpr int kPerfFrames = 40;

// Rows that change while the ring turns: from the selected halo (row 36) down to the screen bottom.
// The status bar and the background above stay on screen.
constexpr Rect kRingArea{0, 34, kScreenW, kScreenH - 34};
constexpr Rect kStatusArea{0, 0, kScreenW, kStatusBarH};

ToolId toolAt(int i) { return static_cast<ToolId>(((i % kToolCount) + kToolCount) % kToolCount); }

uint16_t toolColor(ToolId id, bool available) {
    const uint16_t c = tool(id).color;
    return available ? c : ocho::lerp565(c, col::kMuted, 190); // same grey as drawToolIcon(dimmed)
}

int widthS(const std::string &s) { return textWidth(Font::S, s); }

// One tool on the arc, everything precomputed: band mode replays the scene once per band.
struct Slot {
    ToolId id;
    float x, y;        // icon centre
    int size;          // icon diameter
    uint8_t alpha;     // icon opacity (arcSlot)
    float rootX;       // tentacle root, at y = kRootY
    uint8_t lineFade;  // tentacle opacity multiplier
    bool available;
};

struct RingView {
    Slot slots[kMaxSlots];
    int count = 0;
    int lit = -1;      // slot nearest to the centre: filled, halo, coloured tentacle
    ToolId tool = ToolId::Count;
    bool available = true;
    int nameX = 0, absentX = 0, descX = 0;
    std::string desc;
};

// Slot k (tool sel + k) sits at arc offset k - phase. The phase goes back to 0 after each key press.
RingView buildView(int sel, float phase) {
    RingView v;
    const int centre = static_cast<int>(lroundf(phase));
    const int kMin = static_cast<int>(ceilf(phase - kVisible));
    const int kMax = static_cast<int>(floorf(phase + kVisible));
    for (int k = kMin; k <= kMax && v.count < kMaxSlots; k++) {
        const float pos = static_cast<float>(k) - phase;
        const ocho::ArcSlot a = ocho::arcSlot(pos);
        if (a.alpha == 0) continue;
        Slot &s = v.slots[v.count];
        s.id = toolAt(sel + k);
        s.x = a.x;
        s.y = a.y;
        s.size = static_cast<int>(lroundf(a.size));
        s.alpha = a.alpha;
        s.rootX = kRootX + kRootSpread * pos;
        const float fade = std::min(1.0f, (kVisible - fabsf(pos)) / kLineFade);
        s.lineFade = fade <= 0.0f ? 0 : static_cast<uint8_t>(fade * 255.0f + 0.5f);
        s.available = toolAvailable(s.id);
        if (k == centre) v.lit = v.count;
        v.count++;
    }

    v.tool = toolAt(sel + centre);
    v.available = toolAvailable(v.tool);
    const int nameW = textWidth(Font::L, tool(v.tool).name);
    const int totalW = nameW + (v.available ? 0 : widthS(kCapAbsent));
    v.nameX = (kScreenW - totalW) / 2;
    v.absentX = v.nameX + nameW;
    v.desc = ocho::ellipsize(tool(v.tool).desc, kTextMaxW, widthS);
    v.descX = (kScreenW - widthS(v.desc)) / 2;
    return v;
}

// Antialiased segment with round ends, `width` px wide, blended at opacity `alpha` over what is already
// drawn. Walks the major axis, a few pixels per step, and only inside the canvas clip.
void drawLineEx(
    Canvas &c, float ax, float ay, float bx, float by, float width, uint16_t color, uint8_t alpha
) {
    const float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    if (alpha == 0 || len2 < 0.25f) return;
    const float hw = width * 0.5f, reach = hw + 1.0f;
    const Rect &k = c.clip();
    const int x0 = std::max(k.x, static_cast<int>(floorf(std::min(ax, bx) - reach)));
    const int x1 = std::min(k.x + k.w, static_cast<int>(ceilf(std::max(ax, bx) + reach)) + 1);
    const int y0 = std::max(k.y, static_cast<int>(floorf(std::min(ay, by) - reach)));
    const int y1 = std::min(k.y + k.h, static_cast<int>(ceilf(std::max(ay, by) + reach)) + 1);
    if (x0 >= x1 || y0 >= y1) return;
    const float len = sqrtf(len2);
    // Coverage = outer - distance: none at or past `outer`, full within `inner`. The squared distance
    // settles both cases; the square root is only taken on the antialiased fringe.
    const float outer = hw + 0.5f, inner = hw - 0.5f;
    const float outer2 = outer * outer, inner2 = inner > 0.0f ? inner * inner : -1.0f;
    auto plot = [&](int x, int y) {
        const float px = x + 0.5f, py = y + 0.5f;
        float t = ((px - ax) * dx + (py - ay) * dy) / len2;
        t = std::min(1.0f, std::max(0.0f, t));
        const float ex = ax + t * dx - px, ey = ay + t * dy - py;
        const float d2 = ex * ex + ey * ey;
        if (d2 >= outer2) return;
        uint8_t a = alpha;
        if (d2 > inner2) {
            const float cover = outer - sqrtf(d2);
            if (cover <= 0.0f) return;
            if (cover < 1.0f) a = static_cast<uint8_t>(static_cast<float>(alpha) * cover + 0.5f);
        }
        blendAt(c, x, y, color, a);
    };
    if (fabsf(dy) >= fabsf(dx)) { // steep: a short run of columns per row
        const float half = reach * len / fabsf(dy);
        for (int y = y0; y < y1; y++) {
            const float xc = ax + dx * (y + 0.5f - ay) / dy;
            const int xa = std::max(x0, static_cast<int>(floorf(xc - half)));
            const int xb = std::min(x1, static_cast<int>(ceilf(xc + half)) + 1);
            for (int x = xa; x < xb; x++) plot(x, y);
        }
    } else { // shallow: a short run of rows per column
        const float half = reach * len / fabsf(dx);
        for (int x = x0; x < x1; x++) {
            const float yc = ay + dy * (x + 0.5f - ax) / dx;
            const int ya = std::max(y0, static_cast<int>(floorf(yc - half)));
            const int yb = std::min(y1, static_cast<int>(ceilf(yc + half)) + 1);
            for (int y = ya; y < yb; y++) plot(x, y);
        }
    }
}

// From the root in Ocho's body to the edge of the icon.
void drawTentacle(Canvas &c, const Slot &s, bool lit) {
    const float dx = s.x - s.rootX, dy = s.y - kRootY;
    const float d = sqrtf(dx * dx + dy * dy), r = s.size * 0.5f;
    if (d <= r + 1.0f) return;
    const float k = (d - r) / d;
    const uint16_t color = lit ? toolColor(s.id, s.available) : col::kViolet;
    const uint8_t alpha = lit ? 255 : static_cast<uint8_t>(kTentacleAlpha * s.lineFade / 255);
    drawLineEx(c, s.rootX, kRootY, s.rootX + dx * k, kRootY + dy * k, lit ? kLitW : kThinW, color, alpha);
}

void ringScene(Canvas &c, const RingView &v, const uint8_t *px) {
    drawBackground(c, col::kNightInner, col::kNightOuter);
    drawStatusBar(c, "Outils");
    for (int i = 0; i < v.count; i++)
        if (i != v.lit) drawTentacle(c, v.slots[i], false);
    if (v.lit >= 0) drawTentacle(c, v.slots[v.lit], true);
    for (int i = 0; i < v.count; i++) {
        const Slot &s = v.slots[i];
        if (i == v.lit) continue;
        drawToolIcon(c, s.id, lroundf(s.x), lroundf(s.y), s.size, false, !s.available, s.alpha);
    }
    if (v.lit >= 0) {
        const Slot &s = v.slots[v.lit];
        const int cx = lroundf(s.x), cy = lroundf(s.y), r = s.size / 2 + kHaloGrow;
        const uint16_t color = toolColor(s.id, s.available);
        const uint8_t rad = static_cast<uint8_t>(r);
        fillRoundRectEx(c, cx - r, cy - r, 2 * r, 2 * r, {rad, rad, rad, rad}, color, color, kHaloAlpha);
        drawToolIcon(c, s.id, cx, cy, s.size, true, !s.available);
    }
    drawOchoPixels(c, px, kOchoX, kOchoY, 1, ochoPalette());
    drawText(c, Font::L, v.nameX, kNameBaseline, tool(v.tool).name, toolColor(v.tool, v.available));
    if (!v.available) drawText(c, Font::S, v.absentX, kNameBaseline, kCapAbsent, col::kTextDim);
    drawText(c, Font::S, v.descX, kDescBaseline, v.desc, col::kTextDim);
}

// Key presses collected between frames: the input task keeps a press visible for one cycle only.
struct Keys {
    bool sel = false, esc = false;
    int steps = 0;               // -> / down: +1, <- / up: -1
    ToolId tool = ToolId::Count; // tool whose letter was typed; Count = none
    bool any() const { return sel || esc || steps != 0 || tool != ToolId::Count; }
};

void pollKeys(Keys &k) {
    if (check(EscPress)) k.esc = true;
    if (check(SelPress)) k.sel = true;
    // <- and up raise PrevPress, -> and down raise NextPress (Up/DownPress come along).
    if (check(NextPress)) k.steps++;
    if (check(PrevPress)) k.steps--;
    check(UpPress);
    check(DownPress);
    check(NextPagePress);
    check(PrevPagePress);
    check(FnTapPress); // no stats from the ring
    // checkLetterShortcutPress() returns (char)-1 without a letter, and char is unsigned on this
    // toolchain: only real letters that are tool shortcuts count.
    const int letter = static_cast<unsigned char>(checkLetterShortcutPress());
    ToolId id;
    if (k.tool == ToolId::Count && isalpha(letter) && toolForLetter(static_cast<char>(letter), id))
        k.tool = id;
    check(AnyKeyPress);
}

void markHovered(int sel) {
    for (size_t i = 0; i < options.size(); i++) options[i].hovered = static_cast<int>(i) == sel;
}

// One-time timing log (hardware check): average over the first frames, then the first clean turn.
struct Perf {
    bool logged = false, turnLogged = false;
    uint32_t frames = 0, firstUs = 0;
    uint32_t turnFrames = 0, turnUs = 0, idleFrames = 0, idleUs = 0;
    // Current turn: images and time from the key press to the image at rest, longest image.
    uint32_t stepImages = 0, stepUs = 0, stepMaxUs = 0;
    bool stepClean = false;
};

} // namespace

ToolId ringScreen(ToolId initial) {
    flushInput();
    int sel = static_cast<int>(initial) < kToolCount ? static_cast<int>(initial) : 0;

    // Remote control (serial `options`, WebUI): the tools, `options N` picks one.
    options.clear();
    for (int i = 0; i < kToolCount; i++) options.push_back({tool(static_cast<ToolId>(i)).name, []() {}});
    menuOptionType = MENU_TYPE_SUBMENU;
    menuOptionLabel = "Outils";
    markHovered(sel);
    auto leave = [](ToolId id) {
        options.clear();
        flushInput();
        return id;
    };

    uint8_t *const shown = ochoFrameBuffers().shown; // Ocho as currently on screen
    uint8_t *const px = ochoFrameBuffers().px;
    static Perf perf;

    bool full = true, wasOff = false, turning = false;
    float turnFrom = 0.0f; // phase at turnStart, eased back to 0 over kTurnMs
    uint32_t turnStart = 0, lastStatus = 0;
    long lastMinute = -1;
    ocho::CapType lastCap = hw::currentCap().type;
    Keys keys;

    while (true) {
        const uint32_t frameStart = millis();
        ocho_svc::update();

        if (isScreenOff || isSleeping) { // nothing visible: only Ocho's model keeps running
            wasOff = true;
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        if (wasOff) {
            wasOff = false;
            full = true;
        }

        ToolId requested;
        if (takeLoaderRequest(requested)) { // serial `loader open`, run here on the UI task
            if (requested != ToolId::Count) return leave(requested);
            keys = Keys{};
            full = true;
            continue;
        }
        const int forced = forceMenuOption;
        if (forced >= 0) {
            forceMenuOption = -1;
            if (forced < kToolCount) return leave(static_cast<ToolId>(forced));
        }

        pollKeys(keys);
        if (keys.esc) return leave(ToolId::Count);
        if (keys.sel) return leave(toolAt(sel)); // the destination of a turn still under way
        if (keys.tool != ToolId::Count) return leave(keys.tool);

        float phase = turning ? ocho::tween(turnFrom, 0.0f, frameStart - turnStart, kTurnMs) : 0.0f;
        if (keys.steps != 0) {
            // The slots keep their place on screen: the phase absorbs the step, then eases back to 0.
            sel = static_cast<int>(toolAt(sel + keys.steps));
            turnFrom = std::min(kMaxPhase, std::max(-kMaxPhase, phase - static_cast<float>(keys.steps)));
            phase = turnFrom;
            turnStart = frameStart;
            perf.stepClean = !turning;
            perf.stepImages = 0;
            perf.stepUs = 0;
            perf.stepMaxUs = 0;
            turning = true;
            keys.steps = 0;
            markHovered(sel);
        }
        const bool lastTurnImage = turning && frameStart - turnStart >= kTurnMs;
        if (lastTurnImage) phase = 0.0f;

        const ocho::CapType cap = hw::currentCap().type;
        if (cap != lastCap) { // tool availability changed
            lastCap = cap;
            full = true;
        }
        const long minute = static_cast<long>(time(nullptr) / 60);
        const bool statusDue = minute != lastMinute || frameStart - lastStatus >= kStatusMs;

        const uint32_t t0 = micros();
        if (!perf.logged && perf.frames == 0) perf.firstUs = t0;
        ocho::renderOcho(ochoPose(frameStart), px);
        const RingView view = buildView(sel, phase);
        auto scene = [&](Canvas &c) { ringScene(c, view, px); };
        const bool ringImage = full || turning;
        if (full) {
            Frame::get().render(scene);
        } else if (turning) {
            Frame::get().render(scene, kRingArea);
        } else {
            int x0, y0, x1, y1;
            if (ocho::spriteDiff(shown, px, x0, y0, x1, y1))
                Frame::get().render(scene, Rect{kOchoX + x0, kOchoY + y0, x1 - x0, y1 - y0});
        }
        // The status bar waits for the end of a turn: one render pass per image while turning.
        const bool statusNow = statusDue && !turning;
        if (!full && statusNow) Frame::get().render(scene, kStatusArea);
        if (full || statusNow) {
            lastMinute = minute;
            lastStatus = frameStart;
        }
        full = false;
        memcpy(shown, px, kOchoPixels);
        const uint32_t us = micros() - t0;

        if (turning) {
            perf.stepImages++;
            perf.stepUs += us;
            perf.stepMaxUs = std::max(perf.stepMaxUs, us);
        }
        if (lastTurnImage) {
            turning = false;
            if (perf.stepClean && !perf.turnLogged) {
                perf.turnLogged = true;
                Serial.printf(
                    "[ui] ring: rotation de %lu ms en %lu images (%lu us/image, max %lu us)\n",
                    static_cast<unsigned long>(kTurnMs), static_cast<unsigned long>(perf.stepImages),
                    static_cast<unsigned long>(perf.stepUs / perf.stepImages),
                    static_cast<unsigned long>(perf.stepMaxUs)
                );
            }
        }
        if (!perf.logged) {
            if (ringImage) {
                perf.turnUs += us;
                perf.turnFrames++;
            } else {
                perf.idleUs += us;
                perf.idleFrames++;
            }
            if (++perf.frames == kPerfFrames) {
                perf.logged = true;
                // Average interval between frame starts: ~33 ms at rest, the image time while turning.
                const uint32_t intervalUs = (t0 - perf.firstUs) / (kPerfFrames - 1);
                Serial.printf(
                    "[ui] ring: %lu us/frame, 1 image / %lu.%lu ms (arc %lu us x%lu, repos %lu us x%lu, "
                    "%s)\n",
                    static_cast<unsigned long>((perf.turnUs + perf.idleUs) / kPerfFrames),
                    static_cast<unsigned long>(intervalUs / 1000),
                    static_cast<unsigned long>(intervalUs % 1000 / 100),
                    static_cast<unsigned long>(perf.turnFrames ? perf.turnUs / perf.turnFrames : 0),
                    static_cast<unsigned long>(perf.turnFrames),
                    static_cast<unsigned long>(perf.idleFrames ? perf.idleUs / perf.idleFrames : 0),
                    static_cast<unsigned long>(perf.idleFrames),
                    Frame::get().bandMode() ? "bandes" : "plein écran"
                );
            }
        }

        // Pace: ~30 fps at rest, back-to-back images while turning; key presses are still collected.
        const uint32_t target = turning ? kTurnFrameMs : kFrameMs;
        // At least one tick of sleep per image, so the other tasks run between back-to-back images.
        for (bool slept = false;; slept = true) {
            pollKeys(keys);
            if (keys.any()) break;
            const uint32_t elapsed = millis() - frameStart;
            if (slept && elapsed >= target) break;
            const uint32_t wait = elapsed >= target ? 1 : std::min<uint32_t>(5, target - elapsed);
            vTaskDelay(std::max<TickType_t>(1, pdMS_TO_TICKS(wait)));
        }
    }
}

} // namespace ui
