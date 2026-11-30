#include "shell.h"

#include <TFT_eSPI.h>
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

constexpr uint32_t kFrameMs = 50;      // ~20 fps
constexpr uint32_t kRefreshMs = 10000; // full redraw at least this often (battery, status chips)
constexpr int kPerfFrames = 60;

const std::vector<Hint> kHomeHints = {
    {"OK",    "Outils",       col::kYellow}, // Ombre: OK in the eye yellow, Fn in the rim violet
    {"S N L", "… Raccourcis", col::kCyan  },
    {"Fn",    "Stats",        col::kViolet},
};

// Everything on the home screen except Ocho: a change triggers a full redraw, otherwise only the
// part of Ocho that moved is redrawn.
struct HomeView {
    std::string bubble;
    std::string level; // " · niv. N"
    ocho::Anim anim = ocho::Anim::Idle;
    uint8_t mood = 0, xp = 0;
    ocho::CapType cap = ocho::CapType::None;
    long minute = -1; // status bar clock

    bool operator==(const HomeView &o) const {
        return bubble == o.bubble && level == o.level && anim == o.anim && mood == o.mood && xp == o.xp &&
               cap == o.cap && minute == o.minute;
    }
};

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
    // Every font S text first, font M last: at most one font switch per band (a switch reloads the
    // glyph metrics).
    drawStatusBar(c, nullptr);
    drawBubble(c, kColX, kBubbleY, kBubbleW, v.bubble, col::kYellow, kBubbleEnd, kBubbleInk, Font::S);
    drawText(c, Font::S, kColX, kStateBaseline, ochoStateLabel(v.anim), col::kText);
    drawMeter(c, kColX, kMoodY, kMeterW, "Humeur", v.mood, col::kViolet, col::kPink);
    drawMeter(c, kColX, kXpY, kMeterW, "XP", v.xp, col::kCyan, kXpEnd);
    drawHintBar(c, kHomeHints);
    drawText(c, Font::M, kColX, kTitleBaseline, "OCHO", col::kYellow);
    drawText(c, Font::M, kColX + textWidth(Font::M, "OCHO"), kTitleBaseline, v.level, col::kTextDim);
}

bool toolForLetter(char letter, ToolId &out) {
    const char up = static_cast<char>(toupper(static_cast<unsigned char>(letter)));
    for (int i = 0; i < kToolCount; i++) {
        const ToolInfo &t = tool(static_cast<ToolId>(i));
        if (t.letter != '\0' && t.letter == up) {
            out = t.id;
            return true;
        }
    }
    return false;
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

    static uint8_t shown[kOchoPixels]; // Ocho as currently on screen
    static uint8_t px[kOchoPixels];
    static bool perfLogged = false;
    uint32_t perfFrames = 0, perfFull = 0, fullUs = 0, partUs = 0, perfFirstUs = 0;

    HomeView last;
    bool full = true, wasOff = false;
    uint32_t lastFull = 0;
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
        const bool redrawAll = full || !(v == last) || frameStart - lastFull >= kRefreshMs;
        if (redrawAll) {
            Frame::get().render([&](Canvas &c) { homeScene(c, v, px); });
            last = v;
            lastFull = frameStart;
            full = false;
        } else {
            int x0, y0, x1, y1;
            if (ocho::spriteDiff(shown, px, x0, y0, x1, y1)) {
                const Rect r{
                    kOchoX + x0 * kOchoScale,
                    kOchoY + y0 * kOchoScale,
                    (x1 - x0) * kOchoScale,
                    (y1 - y0) * kOchoScale
                };
                Frame::get().render([&](Canvas &c) { ochoLayer(c, px); }, r);
            }
        }
        memcpy(shown, px, sizeof(shown));

        if (!perfLogged) {
            const uint32_t us = micros() - t0;
            if (redrawAll) {
                fullUs += us;
                perfFull++;
            } else {
                partUs += us;
            }
            if (++perfFrames == kPerfFrames) {
                perfLogged = true;
                const uint32_t parts = kPerfFrames - perfFull;
                // Average interval between frame starts: ~50 ms when the loop is paced at 20 fps.
                const uint32_t intervalUs = (t0 - perfFirstUs) / (kPerfFrames - 1);
                Serial.printf(
                    "[ui] home: %lu us/frame, 1 image / %lu.%lu ms (complète %lu us x%lu, partielle %lu us "
                    "x%lu, %s)\n",
                    static_cast<unsigned long>((fullUs + partUs) / kPerfFrames),
                    static_cast<unsigned long>(intervalUs / 1000),
                    static_cast<unsigned long>(intervalUs % 1000 / 100),
                    static_cast<unsigned long>(perfFull ? fullUs / perfFull : 0),
                    static_cast<unsigned long>(perfFull),
                    static_cast<unsigned long>(parts ? partUs / parts : 0),
                    static_cast<unsigned long>(parts),
                    Frame::get().bandMode() ? "bandes" : "plein écran"
                );
            }
        }

        // Pace the animation while still collecting key presses.
        do {
            pollKeys(keys);
            if (keys.sel || keys.fn || keys.tool != ToolId::Count) break;
            vTaskDelay(pdMS_TO_TICKS(5));
        } while (millis() - frameStart < kFrameMs);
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
}

} // namespace ui
