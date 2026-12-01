#include "shell.h"

#include <cstdio>
#include <globals.h>
#include <string>
#include <vector>

#include "canvas.h"
#include "ocho/ocho_service.h"
#include "ocho_view.h"
#include "widgets.h"

namespace ui {

namespace {

using ocho::rgb565;

// Left column: level, XP and mood. Right column: activity per radio.
constexpr int kLeftX = 8, kLeftW = 108;
constexpr int kNameBaseline = 31;  // "OCHO", font M
constexpr int kLevelBaseline = 52; // "Niveau N", font L
constexpr int kXpY = 60, kMoodY = 84;
constexpr int kListX = 126, kListR = 234;
constexpr int kListHeadBaseline = 26, kListBaseline = 38, kListPitch = 11;
constexpr uint32_t kRefreshMs = 10000; // clock / battery in the status bar

const std::vector<Hint> kStatsHints = {
    {"Esc", "Retour", col::kViolet},
};

struct StatsView {
    ocho::State st;
    int level;
    ocho::Anim anim;
};

int widthS(const std::string &s) { return textWidth(Font::S, s); }

void drawRight(Canvas &c, int right, int baseline, const std::string &s, uint16_t color) {
    drawText(c, Font::S, right - widthS(s), baseline, s, color);
}

void statsScene(Canvas &c, const StatsView &v) {
    drawBackground(c, col::kNightInner, col::kNightOuter);
    // Font S everything first, then M, then L: one font switch per band at most.
    drawStatusBar(c, "Stats");

    char buf[32];
    const uint32_t xp = v.st.xp;
    const bool top = v.level >= ocho::kMaxLevel;
    drawMeter(c, kLeftX, kXpY, kLeftW, "XP", xpPercent(xp), col::kCyan, rgb565(0x58e08f));
    if (top) snprintf(buf, sizeof(buf), "%lu (max)", static_cast<unsigned long>(xp));
    else
        snprintf(
            buf,
            sizeof(buf),
            "%lu / %lu",
            static_cast<unsigned long>(xp),
            static_cast<unsigned long>(ocho::xpForLevel(v.level + 1))
        );
    drawRight(c, kLeftX + kLeftW, kXpY + 8, buf, col::kTextDim);
    drawMeter(c, kLeftX, kMoodY, kLeftW, "Humeur", v.st.mood, col::kViolet, col::kPink);
    snprintf(buf, sizeof(buf), "%u %%", static_cast<unsigned>(v.st.mood));
    drawRight(c, kLeftX + kLeftW, kMoodY + 8, buf, col::kTextDim);
    drawText(c, Font::S, kLeftX, kMoodY + 30, ochoStateLabel(v.anim), col::kText);

    drawText(c, Font::S, kListX, kListHeadBaseline, "Activité par radio", col::kTextDim);
    for (int i = 0; i < static_cast<int>(ocho::Radio::Count); i++) {
        // ocho::Radio and ToolId share their first eight entries.
        const ToolInfo &t = tool(static_cast<ToolId>(i));
        const int baseline = kListBaseline + i * kListPitch;
        fillRoundRectEx(c, kListX, baseline - 6, 6, 6, {3, 3, 3, 3}, t.color, t.color);
        drawText(c, Font::S, kListX + 10, baseline, t.name, col::kText);
        snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(v.st.count[i]));
        drawRight(c, kListR, baseline, buf, v.st.count[i] ? t.color : col::kMuted);
    }
    drawHintBar(c, kStatsHints);

    drawText(c, Font::M, kLeftX, kNameBaseline, "OCHO", col::kYellow);
    drawText(c, Font::L, kLeftX, kLevelBaseline, "Niveau " + std::to_string(v.level), col::kText);
}

} // namespace

void statsScreen() {
    flushInput();
    uint32_t drawnAt = 0;
    bool draw = true;
    while (true) {
        ocho_svc::update();
        if (isScreenOff || isSleeping) {
            draw = true;
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        if (draw || millis() - drawnAt >= kRefreshMs) {
            const StatsView v{ocho_svc::state(), ocho_svc::level(), ocho_svc::anim()};
            Frame::get().render([&](Canvas &c) { statsScene(c, v); });
            drawnAt = millis();
            draw = false;
        }
        if (check(EscPress) || check(SelPress) || check(FnTapPress)) break;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    vTaskDelay(pdMS_TO_TICKS(100));
    flushInput();
}

} // namespace ui
