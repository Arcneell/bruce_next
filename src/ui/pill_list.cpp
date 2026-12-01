// The firmware builds with -Os: per-pixel code then gets divide instructions for its constant
// divisions (lerp565's / 255) and no loop optimisation.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

#include "menus.h"

#include <TFT_eSPI.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <globals.h>
#include <string>

#include "core/display.h"
#include "demo.h"
#include "menu_common.h"
#include "widgets.h"

namespace ui {

namespace {

// Layout in real pixels (submenu.html option A, mockup at 2x).
constexpr int kRowH = 18, kRows = 5;
constexpr int kListY = 22; // rows 22..111
constexpr int kListH = kRows * kRowH;
constexpr int kPillX = 4, kPillW = 230, kPillH = 16;
constexpr uint8_t kPillR = 8;
constexpr Radii kPillRadii{kPillR, kPillR, kPillR, kPillR};
constexpr uint8_t kPillAlpha = 0x55; // mockup: gradient #C55 -> #C11, 1 px border
constexpr uint8_t kPillFade = 51;    // right end of the gradient: 0x11 / 0x55 of the tool colour
constexpr int kTextX = kPillX + 10;
constexpr int kDotW = 10; // room for the "selected" dot at the right end of the pill
constexpr int kTextMaxW = kPillX + kPillW - 8 - kDotW - kTextX;
constexpr int kBaselineDy = 13; // font M baseline inside a row
constexpr int kBarX = 237, kBarW = 2;

constexpr Rect kListArea{0, kListY, kScreenW, kListH};
constexpr Rect kHeaderArea{0, 0, kScreenW, kStatusBarH};

constexpr uint32_t kSlideMs = 120;
constexpr uint32_t kMarqueePauseMs = 900; // the long label rests at its start, then scrolls
constexpr int kMarqueeSpeed = 30;         // px/s
constexpr int kMarqueeGap = 32;           // between the end of the label and its next copy
constexpr int kPerfMarquee = 30;          // marquee images in the timing log

int widthM(const std::string &s) { return textWidth(Font::M, s); }

struct ListScene {
    const std::vector<Option> *opts;
    const menu::Entries *entries;
    std::vector<std::string> *shortLabels; // ellipsized labels, filled on demand ("" = not yet)
    std::vector<bool> *shortDone;
    menu::Palette pal;
    std::string title;
    std::vector<Hint> hints;
    int sel = 0;
    float view = 0.0f; // list pixels above the first visible row
    float pill = 0.0f; // pill position, in list pixels
    int marquee = -1;  // selected label offset when it scrolls, -1: it fits or rests (ellipsized)
    std::string selLabel;
    int selLabelW = 0;
};

const std::string &shortLabel(const ListScene &s, int k) {
    if (!(*s.shortDone)[k]) {
        (*s.shortDone)[k] = true;
        (*s.shortLabels)[k] =
            ocho::ellipsize((*s.opts)[s.entries->items[k]].label.c_str(), kTextMaxW, widthM);
    }
    return (*s.shortLabels)[k];
}

uint16_t pillColor(const Option &o, uint16_t accent) { return o.hasColor ? o.color : accent; }

uint16_t labelColor(const Option &o, bool on) {
    if (!o.enabled) return col::kMuted;
    if (on) return col::kWhite;
    return o.hasColor ? o.color : col::kTextDim;
}

void listScene(Canvas &c, const ListScene &s) {
    drawBackground(c, s.pal.bgInner, s.pal.bgOuter);
    drawToolHeader(c, s.pal.tool, s.title);
    drawHintBar(c, s.hints);
    Canvas l = menu::clipped(c, kListArea);
    if (menu::clipEmpty(l)) return;

    const int count = static_cast<int>(s.entries->items.size());
    const int view = static_cast<int>(lroundf(s.view));
    const Option &selOpt = (*s.opts)[s.entries->items[s.sel]];
    const uint16_t pc = pillColor(selOpt, s.pal.accent);
    const int py = kListY + static_cast<int>(lroundf(s.pill)) - view + (kRowH - kPillH) / 2;
    if (l.hits(py, kPillH)) {
        fillRoundRectEx(
            l,
            kPillX,
            py,
            kPillW,
            kPillH,
            kPillRadii,
            pc,
            ocho::lerp565(s.pal.bgOuter, pc, kPillFade),
            kPillAlpha
        );
        strokeRoundRectEx(l, kPillX, py, kPillW, kPillH, kPillR, pc);
    }

    const int k0 = std::max(0, view / kRowH), k1 = std::min(count, (view + kListH) / kRowH + 1);
    for (int k = k0; k < k1; k++) {
        const int y = kListY + k * kRowH - view;
        if (!l.hits(y, kRowH)) continue;
        const Option &o = (*s.opts)[s.entries->items[k]];
        const bool on = k == s.sel;
        const uint16_t ink = labelColor(o, on);
        const int baseline = y + kBaselineDy;
        if (on && s.marquee >= 0) {
            // The full label, clipped to the text column, running from right to left in a loop.
            Canvas t = menu::clipped(l, Rect{kTextX, y, kTextMaxW, kRowH});
            if (!menu::clipEmpty(t)) {
                drawText(t, Font::M, kTextX - s.marquee, baseline, s.selLabel, ink);
                drawText(
                    t, Font::M, kTextX - s.marquee + s.selLabelW + kMarqueeGap, baseline, s.selLabel, ink
                );
            }
        } else {
            drawText(l, Font::M, kTextX, baseline, shortLabel(s, k), ink);
        }
        if (o.selected) {
            const uint16_t dot = on ? col::kWhite : s.pal.accent;
            fillRoundRectEx(l, kPillX + kPillW - 8 - 5, y + kRowH / 2 - 2, 5, 5, {2, 2, 2, 2}, dot, dot);
        }
    }

    const int total = count * kRowH;
    if (total > kListH) {
        fillRoundRectEx(l, kBarX, kListY, kBarW, kListH, {1, 1, 1, 1}, col::kWhite, col::kWhite, 0x20);
        const int thumbH = std::max(8, kListH * kListH / total);
        const int thumbY = kListY + (kListH - thumbH) * view / (total - kListH);
        fillRoundRectEx(l, kBarX, thumbY, kBarW, thumbH, {1, 1, 1, 1}, s.pal.accent, s.pal.accent);
    }
}

// Next enabled entry `step` away (+1 / -1), wrapping around; `from` when none.
int stepEnabled(const std::vector<Option> &opts, const menu::Entries &e, int from, int step) {
    const int count = static_cast<int>(e.items.size());
    int k = from;
    for (int n = 0; n < count; n++) {
        k = (k + step + count) % count;
        if (opts[e.items[k]].enabled) return k;
    }
    return from;
}

// Nearest enabled entry from `k`, looking forward then backward.
int nearestEnabled(const std::vector<Option> &opts, const menu::Entries &e, int k) {
    const int count = static_cast<int>(e.items.size());
    k = std::min(std::max(k, 0), count - 1);
    for (int i = k; i < count; i++)
        if (opts[e.items[i]].enabled) return i;
    for (int i = k - 1; i >= 0; i--)
        if (opts[e.items[i]].enabled) return i;
    return k;
}

// Letter shortcut: the next enabled entry whose label starts with `letter`, after the current one when
// it starts with that letter too (repeated presses cycle through them).
int letterEntry(const std::vector<Option> &opts, const menu::Entries &e, int sel, char letter) {
    const int count = static_cast<int>(e.items.size());
    auto first = [&](int k) { return static_cast<char>(tolower(opts[e.items[k]].label.c_str()[0])); };
    const int start = first(sel) == letter ? sel + 1 : 0;
    for (int i = 0; i < count; i++) {
        const int k = (start + i) % count;
        if (opts[e.items[k]].enabled && first(k) == letter) return k;
    }
    return sel;
}

// One-time timing log (hardware check).
struct Perf {
    bool logged = false, marqueeLogged = false;
    uint32_t fullUs = 0;
    uint32_t slideImages = 0, slideUs = 0, slideMaxUs = 0;
    bool slideClean = false;
    uint32_t marqueeImages = 0, marqueeUs = 0;
};

} // namespace

int runPillList(
    std::vector<Option> &opts, const char *title, int index, bool letterShortcuts, uint16_t pageJump,
    bool interpreter
) {
    if (opts.empty()) return -1;
    const menu::Entries entries = menu::buildEntries(opts);
    const int count = static_cast<int>(entries.items.size());
    const int start = menu::initialEntry(entries, opts, index);
    if (start < 0) return -1;
    const bool pages = pageJump > 0;

    std::vector<std::string> shortLabels(count);
    std::vector<bool> shortDone(count, false);
    ListScene scene;
    scene.opts = &opts;
    scene.entries = &entries;
    scene.shortLabels = &shortLabels;
    scene.shortDone = &shortDone;
    scene.pal = menu::palette();
    scene.title = title ? title : "";
    scene.hints = {
        {"↑↓",  "choisir", scene.pal.accent},
        {"OK",  "lancer",  scene.pal.accent},
        {"Esc", "retour",  scene.pal.accent},
    };

    int first = ocho::listFirst(start, 0, kRows, count);
    scene.sel = start;
    scene.view = static_cast<float>(first * kRowH);
    scene.pill = static_cast<float>(start * kRowH);

    menu::publish(MENU_TYPE_REGULAR, title);
    menu::setHovered(opts, entries.items[start]);
    bool lambdaDrew = menu::callHover(opts, entries.items[start]);

    static Perf perf;
    bool full = true, wasOff = false, sliding = false;
    float viewFrom = 0.0f, pillFrom = 0.0f;
    uint32_t slideStart = 0, selectedAt = millis(), lastHeader = millis();
    long lastMinute = menu::clockMinute();
    int shownMarquee = -1;
    auto selectLabel = [&]() {
        scene.selLabel = opts[entries.items[scene.sel]].label.c_str();
        scene.selLabelW = widthM(scene.selLabel);
    };
    selectLabel();
    const uint32_t openedAt = millis();
    menu::Keys keys;
    auto draw = [&](Canvas &c) { listScene(c, scene); };

    while (true) {
        const uint32_t frameStart = millis();

        // `ui demo` (serial): drawn here, on the UI task, then the menu repaints itself.
        if (takeDemoRequest()) {
            runDemo();
            full = true;
            keys = menu::Keys{};
        }
        const int forced = menu::takeForced(opts);
        if (forced >= 0) return menu::run(opts, forced, true);
        if (interpreter_state > 0 && !interpreter) return menu::leave(entries.items[scene.sel]);

        menu::pollKeys(keys, letterShortcuts, pages);
        if (keys.esc) return menu::escape(opts, entries);
        if (keys.sel) {
            if (frameStart - openedAt >= menu::kSelectGuardMs)
                return menu::run(opts, entries.items[scene.sel], false);
            keys.sel = false;
        }

        // Selection moves: the pill glides there and the list scrolls over kSlideMs.
        const uint32_t t = frameStart - slideStart;
        float view = sliding ? ocho::tween(viewFrom, first * kRowH, t, kSlideMs) : first * kRowH;
        float pill = sliding ? ocho::tween(pillFrom, scene.sel * kRowH, t, kSlideMs) : scene.sel * kRowH;
        const int was = scene.sel;
        int now = was;
        const int steps = keys.dx + keys.dy;
        for (int i = 0; i < steps; i++) now = stepEnabled(opts, entries, now, +1);
        for (int i = 0; i > steps; i--) now = stepEnabled(opts, entries, now, -1);
        if (keys.page != 0) now = nearestEnabled(opts, entries, now + keys.page * static_cast<int>(pageJump));
        if (keys.letter) now = letterEntry(opts, entries, now, keys.letter);
        keys.dx = keys.dy = keys.page = 0;
        keys.letter = 0;
        if (now != was) {
            menu::setHovered(opts, entries.items[now]);
            const bool drew = menu::callHover(opts, entries.items[now]);
            if (lambdaDrew && !drew) full = true; // the callback had the screen: take it back
            lambdaDrew = drew;
            const int newFirst = ocho::listFirst(now, first, kRows, count);
            if (std::abs(newFirst - first) > kRows) { // long jump: no glide through the whole list
                sliding = false;
                view = static_cast<float>(newFirst * kRowH);
                pill = static_cast<float>(now * kRowH);
                full = full || !lambdaDrew;
            } else {
                viewFrom = view;
                pillFrom = pill;
                slideStart = frameStart;
                perf.slideClean = !sliding;
                perf.slideImages = perf.slideUs = perf.slideMaxUs = 0;
                sliding = true;
            }
            first = newFirst;
            scene.sel = now;
            selectedAt = frameStart;
            selectLabel();
        }
        const bool lastSlideImage = sliding && frameStart - slideStart >= kSlideMs;
        if (lastSlideImage) {
            view = static_cast<float>(first * kRowH);
            pill = static_cast<float>(scene.sel * kRowH);
        }
        scene.view = view;
        scene.pill = pill;

        // Long selected label: rests ellipsized, then runs in a loop (pause, one lap, pause...).
        int marquee = -1;
        if (!sliding && scene.selLabelW > kTextMaxW) {
            const uint32_t lapMs = kMarqueePauseMs + (scene.selLabelW + kMarqueeGap) * 1000u / kMarqueeSpeed;
            const uint32_t at = (frameStart - selectedAt) % lapMs;
            if (frameStart - selectedAt >= kSlideMs && at >= kMarqueePauseMs)
                marquee = static_cast<int>((at - kMarqueePauseMs) * kMarqueeSpeed / 1000u);
        }
        scene.marquee = marquee;

        const long minute = menu::clockMinute();
        const bool headerDue = minute != lastMinute || frameStart - lastHeader >= menu::kHeaderMs;

        if (isScreenOff || isSleeping) { // nothing visible: keys and remote only
            wasOff = true;
            sliding = false;
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        if (wasOff) {
            wasOff = false;
            full = true;
        }

        const uint32_t t0 = micros();
        bool drawn = false, marqueeImage = false;
        if (!lambdaDrew) {
            if (full) {
                Frame::get().render(draw);
                drawn = true;
            } else if (sliding) {
                Frame::get().render(draw, kListArea);
                drawn = true;
            } else if (marquee != shownMarquee) {
                const int y = kListY + scene.sel * kRowH - static_cast<int>(lroundf(view));
                Frame::get().render(draw, Rect{kTextX, y, kTextMaxW, kRowH});
                drawn = marqueeImage = true;
            }
            if (!full && headerDue) Frame::get().render(draw, kHeaderArea);
        }
        shownMarquee = marquee;
        if (full || headerDue) {
            lastMinute = minute;
            lastHeader = frameStart;
        }
        const uint32_t us = micros() - t0;
        if (drawn && full && perf.fullUs == 0) perf.fullUs = us;
        full = false;

        if (sliding && drawn) {
            perf.slideImages++;
            perf.slideUs += us;
            perf.slideMaxUs = std::max(perf.slideMaxUs, us);
        }
        if (lastSlideImage) {
            sliding = false;
            if (perf.slideClean && !perf.logged && perf.slideImages > 0) {
                perf.logged = true;
                Serial.printf(
                    "[ui] list: plein écran %lu us, glissement de %lu ms en %lu images (%lu us/image, max "
                    "%lu "
                    "us, %s)\n",
                    static_cast<unsigned long>(perf.fullUs),
                    static_cast<unsigned long>(kSlideMs),
                    static_cast<unsigned long>(perf.slideImages),
                    static_cast<unsigned long>(perf.slideUs / perf.slideImages),
                    static_cast<unsigned long>(perf.slideMaxUs),
                    Frame::get().bandMode() ? "bandes" : "plein écran"
                );
            }
        }
        if (marqueeImage && !perf.marqueeLogged) {
            perf.marqueeUs += us;
            if (++perf.marqueeImages == kPerfMarquee) {
                perf.marqueeLogged = true;
                Serial.printf(
                    "[ui] list: défilement du libellé %lu us/image\n",
                    static_cast<unsigned long>(perf.marqueeUs / kPerfMarquee)
                );
            }
        }

        // ~30 fps while the pill glides or a long label runs; otherwise keys are polled every 10 ms.
        const bool moving = sliding || marquee >= 0 || (scene.selLabelW > kTextMaxW && !lambdaDrew);
        menu::pace(frameStart, moving ? menu::kFrameMs : menu::kIdleMs, keys, letterShortcuts, pages);
    }
}

} // namespace ui
