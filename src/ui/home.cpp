#include "shell.h"

#include <TFT_eSPI.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>
#include <globals.h>
#include <string>
#include <vector>

#include "canvas.h"
#include "core/display.h"
#include "core/mykeyboard.h"
#include "demo.h"
#include "hw/cap_detect.h"
#include "ocho/ocho_service.h"
#include "ocho_view.h"
#include "widgets.h"

namespace ui {

namespace {

using ocho::rgb565;

// Layout in real pixels (ocho-v1.html "Ombre", mockup at 2x).
constexpr int kOchoX = 4, kOchoY = 16, kOchoScale = 3; // 96 x 96
constexpr int kColX = 106;                             // right column
constexpr int kBubbleY = 18, kBubbleW = 130;
constexpr int kTitleBaseline = 61; // "OCHO · niv. N", font M
constexpr int kStateBaseline = 73; // state label, font S (the whole title does not fit in 134 px)
constexpr int kMeterW = 128, kMoodY = 78, kXpY = 96;

constexpr uint16_t kBubbleEnd = rgb565(0xffb86b);
constexpr uint16_t kBubbleInk = rgb565(0x2a1a00);
constexpr uint16_t kXpEnd = rgb565(0x58e08f);

constexpr uint32_t kFrameMs = 33;      // ~30 fps
constexpr uint32_t kRefreshMs = 10000; // whole screen refreshed this often (battery), one band per image
constexpr int kRefreshBands = (kScreenH + kBandH - 1) / kBandH;
constexpr int kPerfFrames = 360; // ~12 s: the timing log covers one band refresh

// Screen areas of the widgets fed by HomeView (font boxes included: accents above, descenders below).
constexpr int kColW = kScreenW - kColX;
constexpr Rect kStatusRect{0, 0, kScreenW, kStatusBarH};
constexpr Rect kTitleRect{kColX, kTitleBaseline - 16, kColW, 16 + 5}; // font M
constexpr Rect kStateRect{kColX, kStateBaseline - 13, kColW, 13 + 4}; // font S
constexpr Rect kMoodRect{kColX, kMoodY - 3, kMeterW, 19};             // see drawMeter
constexpr Rect kXpRect{kColX, kXpY - 3, kMeterW, 19};

const std::vector<Hint> kHomeHints = {
    {"OK",    "Outils",       col::kYellow}, // Ombre: OK in the eye yellow, Fn in the rim violet
    {"S N L", "… Raccourcis", col::kCyan  },
    {"Fn",    "Stats",        col::kViolet},
};

// Everything on the home screen except Ocho. A change redraws only the widgets it feeds (dirtyArea),
// and every image redraws the part of Ocho that moved.
struct HomeView {
    std::string bubble;
    std::string level; // " · niv. N"
    ocho::Anim anim = ocho::Anim::Idle;
    uint8_t mood = 0, xp = 0;
    ocho::CapType cap = ocho::CapType::None;
    long minute = -1; // status bar clock
};

Rect unite(const Rect &a, const Rect &b) {
    if (a.w <= 0 || a.h <= 0) return b;
    const int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
    const int x1 = std::max(a.x + a.w, b.x + b.w), y1 = std::max(a.y + a.h, b.y + b.h);
    return Rect{x0, y0, x1 - x0, y1 - y0};
}

// Right column area to redraw from `was` to `now` (w = 0: nothing); the status bar is reported apart.
Rect dirtyArea(const HomeView &was, const HomeView &now, bool &status) {
    status = was.cap != now.cap || was.minute != now.minute;
    Rect r{0, 0, 0, 0};
    if (was.bubble != now.bubble) {
        // The bubble may shrink from two lines to one: cover the taller of both.
        const int h = std::max(
            bubbleHeight(kBubbleW, was.bubble, Font::S), bubbleHeight(kBubbleW, now.bubble, Font::S)
        );
        r = unite(r, Rect{kColX, kBubbleY, kBubbleW, h});
    }
    if (was.level != now.level) r = unite(r, kTitleRect);
    if (was.anim != now.anim) r = unite(r, kStateRect);
    if (was.mood != now.mood) r = unite(r, kMoodRect);
    if (was.xp != now.xp) r = unite(r, kXpRect);
    return r;
}

HomeView currentView() {
    HomeView v;
    const ocho::State &st = ocho_svc::state();
    v.bubble = ocho_svc::bubbleLine();
    v.level = " · niv. " + std::to_string(ocho_svc::level());
    v.anim = ocho_svc::anim();
    v.mood = st.mood;
    v.xp = xpPercent(st.xp);
    v.cap = hw::currentCap().type;
    v.minute = static_cast<long>(time(nullptr) / 60);
    return v;
}

void ochoLayer(Canvas &c, const uint8_t *px) {
    drawBackground(c, col::kNightInner, col::kNightOuter);
    drawOchoPixels(c, px, kOchoX, kOchoY, kOchoScale, ochoPalette());
}

void homeScene(Canvas &c, const HomeView &v, const uint8_t *px) {
    ochoLayer(c, px);
    drawStatusBar(c, nullptr);
    drawBubble(c, kColX, kBubbleY, kBubbleW, v.bubble, col::kYellow, kBubbleEnd, kBubbleInk, Font::S);
    drawText(c, Font::S, kColX, kStateBaseline, ochoStateLabel(v.anim), col::kText);
    drawMeter(c, kColX, kMoodY, kMeterW, "Humeur", v.mood, col::kViolet, col::kPink);
    drawMeter(c, kColX, kXpY, kMeterW, "XP", v.xp, col::kCyan, kXpEnd);
    drawHintBar(c, kHomeHints);
    drawText(c, Font::M, kColX, kTitleBaseline, "OCHO", col::kYellow);
    drawText(c, Font::M, kColX + textWidth(Font::M, "OCHO"), kTitleBaseline, v.level, col::kTextDim);
}

// Key presses collected between frames: the input task keeps a press visible for one cycle only.
struct Keys {
    bool sel = false, fn = false;
    ToolId tool = ToolId::Count; // tool whose letter was typed; Count = none
};

void pollKeys(Keys &k) {
    if (check(FnTapPress)) k.fn = true;
    if (check(SelPress)) k.sel = true;
    // checkLetterShortcutPress() returns (char)-1 without a letter, and char is unsigned on this
    // toolchain: only real letters that are tool shortcuts count.
    const int letter = static_cast<unsigned char>(checkLetterShortcutPress());
    ToolId id;
    if (k.tool == ToolId::Count && isalpha(letter) && toolForLetter(static_cast<char>(letter), id))
        k.tool = id;
    check(EscPress); // nothing to leave from home
    check(AnyKeyPress);
}

} // namespace

ToolId homeScreen() {
    flushInput();
    // Remote control (serial `options`, WebUI): no list on the home screen.
    options.clear();
    menuOptionType = MENU_TYPE_MAIN;
    menuOptionLabel = "Accueil";

    uint8_t *const shown = ochoFrameBuffers().shown; // Ocho as currently on screen
    uint8_t *const px = ochoFrameBuffers().px;
    // One-time timing log (hardware check): images, their render time and the longest one.
    static bool perfLogged = false;
    uint32_t perfFrames = 0, perfFull = 0, fullUs = 0, partUs = 0, partMaxUs = 0, perfFirstUs = 0;
    uint32_t prevStart = 0, gapMaxMs = 0;

    HomeView last;
    bool full = true, wasOff = false;
    uint32_t lastRefresh = 0;
    int refreshBand = -1; // band of the periodic refresh drawn by the next image, -1: none under way
    Keys keys;

    while (true) {
        const uint32_t frameStart = millis();
        ocho_svc::update();

        if (takeDemoRequest()) { // `ui demo` (serial)
            runDemo();
            full = true;
        }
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
            if (requested != ToolId::Count) return requested;
            keys = Keys{};
            full = true;
            continue;
        }

        pollKeys(keys);
        if (keys.fn) {
            statsScreen();
            keys = Keys{};
            full = true;
            continue;
        }
        if (keys.sel) return ToolId::Count;
        if (keys.tool != ToolId::Count) return keys.tool;

        const uint32_t t0 = micros();
        if (!perfLogged && perfFrames == 0) perfFirstUs = t0;
        ocho::renderOcho(ochoPose(frameStart), px);
        const HomeView v = currentView();
        auto scene = [&](Canvas &c) { homeScene(c, v, px); };
        const bool redrawAll = full; // another screen was shown: everything goes
        if (redrawAll) {
            Frame::get().render(scene);
            full = false;
            lastRefresh = frameStart;
            refreshBand = -1;
        } else {
            // Only the widgets whose data changed, then at most one band of the periodic refresh (it
            // keeps the battery current and repairs anything drawn over the screen), then Ocho.
            bool status;
            const Rect dirty = dirtyArea(last, v, status);
            if (status) Frame::get().render(scene, kStatusRect);
            if (dirty.w > 0) Frame::get().render(scene, dirty);
            if (refreshBand < 0 && frameStart - lastRefresh >= kRefreshMs) {
                refreshBand = 0;
                lastRefresh = frameStart;
            }
            Rect band{0, 0, 0, 0};
            if (refreshBand >= 0) {
                const int y = refreshBand * kBandH;
                band = Rect{0, y, kScreenW, std::min(kBandH, kScreenH - y)};
                Frame::get().render(scene, band);
                if (++refreshBand == kRefreshBands) refreshBand = -1;
            }
            int x0, y0, x1, y1;
            if (ocho::spriteDiff(shown, px, x0, y0, x1, y1)) {
                const Rect r{
                    kOchoX + x0 * kOchoScale,
                    kOchoY + y0 * kOchoScale,
                    (x1 - x0) * kOchoScale,
                    (y1 - y0) * kOchoScale
                };
                // A refresh band holding these rows already drew the new Ocho.
                if (band.h == 0 || r.y < band.y || r.y + r.h > band.y + band.h)
                    Frame::get().render([&](Canvas &c) { ochoLayer(c, px); }, r);
            }
        }
        last = v;
        memcpy(shown, px, kOchoPixels);

        if (!perfLogged) {
            const uint32_t us = micros() - t0;
            if (redrawAll) {
                fullUs += us;
                perfFull++;
            } else {
                partUs += us;
                partMaxUs = std::max(partMaxUs, us);
            }
            if (perfFrames > 0) gapMaxMs = std::max(gapMaxMs, frameStart - prevStart);
            prevStart = frameStart;
            if (++perfFrames == kPerfFrames) {
                perfLogged = true;
                const uint32_t parts = kPerfFrames - perfFull;
                // Average interval between image starts: ~33 ms when the loop is paced at 30 fps.
                const uint32_t intervalUs = (t0 - perfFirstUs) / (kPerfFrames - 1);
                Serial.printf(
                    "[ui] home: %lu us/frame, 1 image / %lu.%lu ms, max %lu ms (complète %lu us x%lu, "
                    "partielle %lu us x%lu, max %lu us, %s)\n",
                    static_cast<unsigned long>((fullUs + partUs) / kPerfFrames),
                    static_cast<unsigned long>(intervalUs / 1000),
                    static_cast<unsigned long>(intervalUs % 1000 / 100),
                    static_cast<unsigned long>(gapMaxMs),
                    static_cast<unsigned long>(perfFull ? fullUs / perfFull : 0),
                    static_cast<unsigned long>(perfFull),
                    static_cast<unsigned long>(parts ? partUs / parts : 0),
                    static_cast<unsigned long>(parts),
                    static_cast<unsigned long>(partMaxUs),
                    Frame::get().bandMode() ? "bandes" : "plein écran"
                );
            }
        }

        // Pace the animation while still collecting key presses: the next image starts kFrameMs after
        // this one did, and the other tasks get at least one tick.
        for (bool slept = false;; slept = true) {
            pollKeys(keys);
            if (keys.sel || keys.fn || keys.tool != ToolId::Count) break;
            const uint32_t elapsed = millis() - frameStart;
            if (slept && elapsed >= kFrameMs) break;
            const uint32_t wait = elapsed >= kFrameMs ? 1 : std::min<uint32_t>(5, kFrameMs - elapsed);
            vTaskDelay(std::max<TickType_t>(1, pdMS_TO_TICKS(wait)));
        }
    }
}

void bootSplash() {
    constexpr uint32_t kTotalMs = 1500, kFadeMs = 900, kEyesMs = 600, kStepMs = 40;
    constexpr int kX = 14, kY = 20, kScale = 3; // Ocho 96 x 96 on the left
    constexpr int kTextCx = 176, kTitleBaseline = 74, kSubBaseline = 94;
    const Rect ochoRect{kX, kY, 32 * kScale, 32 * kScale};
    const Rect textRect{116, 44, kScreenW - 116, 56};
    const char *title = "OCHO";
    const char *sub = "Cardputer ADV";
    const int titleX = kTextCx - textWidth(Font::XL, title) / 2;
    const int subX = kTextCx - textWidth(Font::S, sub) / 2;

    flushInput();
    const OchoPalette &base = ochoPalette();
    uint8_t px[kOchoPixels];
    const uint32_t start = millis();
    bool first = true;
    while (true) {
        const uint32_t now = millis(), el = now - start;
        if (el >= kTotalMs) break;
        // Ocho appears: the rim goes from RIM_DIM to RIM, the eyes open, the name fades in.
        const uint8_t k = el >= kFadeMs ? 255 : static_cast<uint8_t>(el * 255 / kFadeMs);
        OchoPalette pal = base;
        pal.c[ocho::RIM] = ocho::lerp565(base.c[ocho::RIM_DIM], base.c[ocho::RIM], k);
        ocho::Pose pose = ochoPose(now);
        pose.anim = el < kEyesMs ? ocho::Anim::Sleeping : ocho::Anim::Idle;
        ocho::renderOcho(pose, px);
        const uint16_t titleColor = ocho::lerp565(col::kNightInner, col::kYellow, k);
        const uint16_t subColor = ocho::lerp565(col::kNightInner, col::kTextDim, k);
        auto scene = [&](Canvas &c) {
            drawBackground(c, col::kNightInner, col::kNightOuter);
            drawOchoPixels(c, px, kX, kY, kScale, pal);
            drawText(c, Font::S, subX, kSubBaseline, sub, subColor);
            drawText(c, Font::XL, titleX, kTitleBaseline, title, titleColor);
        };
        if (first) {
            Frame::get().render(scene);
            first = false;
        } else { // the background never changes: only Ocho and the text are redrawn
            Frame::get().render(scene, ochoRect);
            Frame::get().render(scene, textRect);
        }

        bool key = false;
        while (!key && millis() - now < kStepMs) {
            if (check(AnyKeyPress)) key = true;
            else vTaskDelay(pdMS_TO_TICKS(5));
        }
        if (key) {
            // Let the skipping key go so the home screen does not act on it.
            vTaskDelay(pdMS_TO_TICKS(150));
            break;
        }
    }
    flushInput();
    // setup() may hand over to a startup app next: it must not start with the frame sprite held.
    Frame::get().releaseBuffers();
}

} // namespace ui
