#include "demo.h"

#include <atomic>
#include <cmath>
#include <globals.h>

#include "widgets.h"

namespace ui {

namespace {

std::atomic<bool> gDemoRequested{false};

struct DemoState {
    uint8_t mood, xp;
    int selected;
};

const std::vector<Hint> kDemoHints = {
    {"OK",    "Outils",     col::kYellow}, // Ocho "Ombre" mockup: OK in the eye yellow, Fn in the rim violet
    {"S L N", "Raccourcis", col::kCyan  },
    {"Fn",    "Stats",      col::kViolet},
};

void demoScene(Canvas &c, const DemoState &st) {
    drawBackground(c, col::kNightInner, col::kNightOuter);
    drawStatusBar(c, nullptr);

    const std::string say = "Je vous vois. Tous les 12.";
    drawBubble(c, 8, 18, 140, say, col::kYellow, ocho::rgb565(0xffb86b), ocho::rgb565(0x2a1a00));
    drawMeter(c, 158, 18, 74, "Humeur", st.mood, col::kPink, col::kYellow);
    drawMeter(c, 158, 39, 74, "XP", st.xp, col::kCyan, ocho::rgb565(0x7aa8ff));
    drawText(c, Font::S, 8, 70, "OCHO · niv. 7 · méfiant…", col::kViolet);

    // Row of the 9 tools: the selected one is filled, unavailable ones are greyed.
    for (int i = 0; i < kToolCount; i++) {
        const ToolId id = static_cast<ToolId>(i);
        const int cx = 13 + i * 214 / (kToolCount - 1);
        drawToolIcon(c, id, cx, 94, i == st.selected ? 24 : 20, i == st.selected, !toolAvailable(id));
    }
    const ToolInfo &t = tool(static_cast<ToolId>(st.selected));
    const std::string line = std::string(t.name) + " · " + t.desc;
    drawText(
        c,
        Font::S,
        4,
        117,
        ocho::ellipsize(line, kScreenW - 8, [](const std::string &s) { return textWidth(Font::S, s); }),
        t.color
    );

    drawHintBar(c, kDemoHints);
}

void flushKeys() {
    check(SelPress);
    check(EscPress);
    check(NextPress);
    check(PrevPress);
    check(UpPress);
    check(DownPress);
    check(NextPagePress);
    check(PrevPagePress);
    check(AnyKeyPress);
    KeyStroke.Clear();
}

} // namespace

void requestDemo() { gDemoRequested.store(true); }

bool takeDemoRequest() { return gDemoRequested.exchange(false); }

void runDemo() {
    flushKeys();
    const uint32_t start = millis();
    uint32_t frames = 0, busyUs = 0;
    while (true) {
        const uint32_t frameStart = millis();
        // Animation state is computed once per frame: band mode replays the scene for each band.
        const float t = (frameStart - start) / 1000.0f;
        DemoState st;
        st.mood = static_cast<uint8_t>(60 + 30 * sinf(t * 1.3f));
        st.xp = static_cast<uint8_t>(((frameStart - start) / 40) % 101);
        st.selected = static_cast<int>(((frameStart - start) / 700) % kToolCount);

        const uint32_t us = micros();
        Frame::get().render([&](Canvas &c) { demoScene(c, st); });
        busyUs += micros() - us;
        if (++frames == 40) {
            Serial.printf(
                "[ui] demo: %lu us par image (%s)\n",
                static_cast<unsigned long>(busyUs / frames),
                Frame::get().bandMode() ? "bandes" : "plein écran"
            );
        }

        bool key = false;
        do {
            if (check(AnyKeyPress)) key = true;
            else vTaskDelay(pdMS_TO_TICKS(5));
        } while (!key && millis() - frameStart < 50);
        if (key) break;
    }
    // Let the key go so the menu underneath does not act on it.
    vTaskDelay(pdMS_TO_TICKS(200));
    flushKeys();
    Frame::get().releaseBuffers();
}

} // namespace ui
