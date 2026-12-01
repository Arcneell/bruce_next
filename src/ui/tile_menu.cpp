// The firmware builds with -Os: per-pixel code then gets divide instructions for its constant
// divisions (lerp565's / 255) and no loop optimisation.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

#include "menus.h"

#include <TFT_eSPI.h>
#include <algorithm>
#include <cmath>
#include <globals.h>
#include <string>

#include "core/display.h"
#include "demo.h"
#include "menu_common.h"
#include "widgets.h"

namespace ui {

namespace {

// Layout in real pixels (submenu.html option B, mockup at 2x).
constexpr int kCols = 3, kVisibleRows = 2;
constexpr int kTileW = 74, kTileH = 48, kGap = 4;
constexpr int kPitch = kTileH + kGap;
constexpr int kGridX = (kScreenW - (kCols * kTileW + (kCols - 1) * kGap)) / 2; // 5
constexpr int kGridY = 18;                                                     // tiles: rows 18..117
constexpr int kGridH = kVisibleRows * kPitch - kGap;
constexpr int kHalo = 3;
constexpr Radii kTileRadii{6, 6, 6, 6}, kRimRadii{7, 7, 7, 7}, kHaloRadii{9, 9, 9, 9};
constexpr uint8_t kTint = 0x1a;                         // other tiles: tool colour at 10 %
constexpr uint8_t kHaloOuter = 0x30, kHaloInner = 0x50; // selected tile glow
constexpr int kLabelPad = 4;                            // label width = tile - 2 x pad
constexpr int kLinePitch = 11;                          // font S
constexpr int kBarX = 238, kBarW = 2;                   // scroll bar, right edge

// What a scroll redraws: the tiles with their halo, down to the hint bar. Tiles sliding in or out
// are drawn in that whole area, so they appear from under the header and the hint bar.
constexpr Rect kGridArea{0, kStatusBarH, kScreenW, kHintBarY - kStatusBarH};
constexpr Rect kHeaderArea{0, 0, kScreenW, kStatusBarH};

constexpr uint32_t kScrollMs = 140;

int widthS(const std::string &s) { return textWidth(Font::S, s); }

struct TileState {
    int sel = 0;
    float scroll = 0.0f; // pixels from the first row to the top of the grid
};

struct TileScene {
    const std::vector<Option> *opts;
    const menu::Entries *entries;
    const std::vector<std::vector<std::string>> *lines;
    menu::Palette pal;
    std::string title;
    std::vector<Hint> hints;
    int rows;
    TileState st;
};

Rect tileRect(int k, float scroll) {
    const int y = kGridY + (k / kCols) * kPitch - static_cast<int>(lroundf(scroll));
    return Rect{kGridX + (k % kCols) * (kTileW + kGap), y, kTileW, kTileH};
}

Rect haloRect(int k, float scroll) {
    const Rect r = tileRect(k, scroll);
    return Rect{r.x - kHalo, r.y - kHalo, r.w + 2 * kHalo, r.h + 2 * kHalo};
}

uint16_t tileColor(const Option &o, uint16_t accent) {
    const uint16_t c = o.hasColor ? o.color : accent;
    return o.enabled ? c : ocho::lerp565(c, col::kMuted, 190);
}

void drawTile(Canvas &c, const TileScene &s, int k, bool on) {
    const Rect r = tileRect(k, s.st.scroll);
    if (!c.hits(r.y - kHalo, r.h + 2 * kHalo)) return;
    const Option &o = (*s.opts)[s.entries->items[k]];
    const uint16_t color = tileColor(o, s.pal.accent);
    if (on) {
        fillRoundRectEx(
            c,
            r.x - kHalo,
            r.y - kHalo,
            r.w + 2 * kHalo,
            r.h + 2 * kHalo,
            kHaloRadii,
            color,
            color,
            kHaloOuter
        );
        fillRoundRectEx(c, r.x - 1, r.y - 1, r.w + 2, r.h + 2, kRimRadii, color, color, kHaloInner);
        fillRoundRectEx(c, r.x, r.y, r.w, r.h, kTileRadii, color, color);
    } else {
        fillRoundRectEx(c, r.x, r.y, r.w, r.h, kTileRadii, color, color, kTint);
    }
    const uint16_t ink = on ? col::kInk : (o.enabled ? color : col::kMuted);
    if (o.selected) fillRoundRectEx(c, r.x + r.w - 9, r.y + 5, 4, 4, {2, 2, 2, 2}, ink, ink);

    const std::vector<std::string> &ls = (*s.lines)[k];
    const int n = static_cast<int>(ls.size());
    // Block of n lines centred in the tile: cap height ~7 px above each baseline.
    int baseline = r.y + (r.h - (n - 1) * kLinePitch) / 2 + 4;
    for (const std::string &line : ls) {
        drawText(c, Font::S, r.x + (r.w - widthS(line)) / 2, baseline, line, ink);
        baseline += kLinePitch;
    }
}

void tileScene(Canvas &c, const TileScene &s) {
    drawBackground(c, s.pal.bgInner, s.pal.bgOuter);
    drawToolHeader(c, s.pal.tool, s.title);
    Canvas g = menu::clipped(c, kGridArea);
    if (!menu::clipEmpty(g)) {
        const int count = static_cast<int>(s.entries->items.size());
        // Rows that may show: the two at rest, plus the one sliding in.
        const int firstRow = std::max(0, static_cast<int>(floorf(s.st.scroll / kPitch)));
        const int k0 = firstRow * kCols, k1 = std::min(count, (firstRow + kVisibleRows + 1) * kCols);
        for (int k = k0; k < k1; k++)
            if (k != s.st.sel) drawTile(g, s, k, false);
        if (s.st.sel >= k0 && s.st.sel < k1) drawTile(g, s, s.st.sel, true);
        if (s.rows > kVisibleRows) {
            fillRoundRectEx(g, kBarX, kGridY, kBarW, kGridH, {1, 1, 1, 1}, col::kWhite, col::kWhite, 0x20);
            const int thumbH = std::max(8, kGridH * kVisibleRows / s.rows);
            const float maxScroll = static_cast<float>((s.rows - kVisibleRows) * kPitch);
            const int thumbY =
                kGridY + static_cast<int>(lroundf((kGridH - thumbH) * s.st.scroll / maxScroll));
            fillRoundRectEx(g, kBarX, thumbY, kBarW, thumbH, {1, 1, 1, 1}, s.pal.accent, s.pal.accent);
        }
    }
    drawHintBar(c, s.hints);
}

// One tile move, skipping disabled options (gives up after a full cycle).
int moveEnabled(const std::vector<Option> &opts, const menu::Entries &e, int sel, ocho::Dir d) {
    const int count = static_cast<int>(e.items.size());
    int k = sel;
    for (int n = 0; n < count; n++) {
        k = ocho::tileMove(k, d, count, kCols);
        if (k == sel) break;
        if (opts[e.items[k]].enabled) return k;
    }
    return sel;
}

// One-time timing log (hardware check).
struct Perf {
    bool logged = false;
    uint32_t fullUs = 0, selectUs = 0;
    uint32_t scrollImages = 0, scrollUs = 0, scrollMaxUs = 0;
    bool scrollClean = false;
};

} // namespace

int runTileMenu(std::vector<Option> &opts, const char *title, int index, bool interpreter) {
    if (opts.empty()) return -1;
    const menu::Entries entries = menu::buildEntries(opts);
    const int count = static_cast<int>(entries.items.size());
    int sel = menu::initialEntry(entries, opts, index);
    if (sel < 0) return -1;

    std::vector<std::vector<std::string>> lines(count);
    for (int k = 0; k < count; k++) {
        lines[k] = ocho::wrap(opts[entries.items[k]].label.c_str(), kTileW - 2 * kLabelPad, 2, widthS);
        if (lines[k].empty()) lines[k].push_back("");
    }

    TileScene scene;
    scene.opts = &opts;
    scene.entries = &entries;
    scene.lines = &lines;
    scene.pal = menu::palette();
    scene.title = title ? title : "";
    scene.hints = {
        {"↑↓←→", "choisir", scene.pal.accent},
        {"OK",   "lancer",  scene.pal.accent},
        {"Esc",  "retour",  scene.pal.accent},
    };
    scene.rows = (count + kCols - 1) / kCols;
    const int firstRow = ocho::scrollFirstRow(sel, 0, kVisibleRows, kCols);
    scene.st.sel = sel;
    scene.st.scroll = static_cast<float>(firstRow * kPitch);

    menu::publish(MENU_TYPE_SUBMENU, title);
    menu::setHovered(opts, entries.items[sel]);
    bool lambdaDrew = menu::callHover(opts, entries.items[sel]);

    static Perf perf;
    int targetRow = firstRow;
    bool full = true, wasOff = false, scrolling = false;
    float scrollFrom = 0.0f;
    uint32_t scrollStart = 0, lastHeader = millis();
    long lastMinute = menu::clockMinute();
    const uint32_t openedAt = millis();
    menu::Keys keys;
    auto draw = [&](Canvas &c) { tileScene(c, scene); };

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
        if (interpreter_state > 0 && !interpreter) return menu::leave(entries.items[scene.st.sel]);

        menu::pollKeys(keys, false, false);
        if (keys.esc) return menu::escape(opts, entries);
        if (keys.sel) {
            if (frameStart - openedAt >= menu::kSelectGuardMs)
                return menu::run(opts, entries.items[scene.st.sel], false);
            keys.sel = false;
        }

        // Selection moves; a row change scrolls the grid over kScrollMs.
        float scroll = scrolling
                           ? ocho::tween(scrollFrom, targetRow * kPitch, frameStart - scrollStart, kScrollMs)
                           : static_cast<float>(targetRow * kPitch);
        const int was = scene.st.sel;
        int now = was;
        for (; keys.dx > 0; keys.dx--) now = moveEnabled(opts, entries, now, ocho::Dir::Right);
        for (; keys.dx < 0; keys.dx++) now = moveEnabled(opts, entries, now, ocho::Dir::Left);
        for (; keys.dy > 0; keys.dy--) now = moveEnabled(opts, entries, now, ocho::Dir::Down);
        for (; keys.dy < 0; keys.dy++) now = moveEnabled(opts, entries, now, ocho::Dir::Up);
        Rect dirtyOld{0, 0, 0, 0}, dirtyNew{0, 0, 0, 0};
        if (now != was) {
            menu::setHovered(opts, entries.items[now]);
            const bool drew = menu::callHover(opts, entries.items[now]);
            if (lambdaDrew && !drew) full = true; // the callback had the screen: take it back
            lambdaDrew = drew;
            const int row = ocho::scrollFirstRow(now, targetRow, kVisibleRows, kCols);
            if (row != targetRow) {
                scrollFrom = scroll;
                targetRow = row;
                scrollStart = frameStart;
                perf.scrollClean = !scrolling;
                perf.scrollImages = perf.scrollUs = perf.scrollMaxUs = 0;
                scrolling = true;
            } else if (!scrolling) {
                dirtyOld = haloRect(was, scroll);
                dirtyNew = haloRect(now, scroll);
            }
            scene.st.sel = now;
        }
        const bool lastScrollImage = scrolling && frameStart - scrollStart >= kScrollMs;
        if (lastScrollImage) scroll = static_cast<float>(targetRow * kPitch);
        scene.st.scroll = scroll;

        const long minute = menu::clockMinute();
        const bool headerDue = minute != lastMinute || frameStart - lastHeader >= menu::kHeaderMs;

        if (isScreenOff || isSleeping) { // nothing visible: keys and remote only
            wasOff = true;
            scrolling = false;
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        if (wasOff) {
            wasOff = false;
            full = true;
        }

        const uint32_t t0 = micros();
        bool drawn = false;
        if (!lambdaDrew) {
            if (full) {
                Frame::get().render(draw);
                drawn = true;
            } else if (scrolling) {
                Frame::get().render(draw, kGridArea);
                drawn = true;
            } else if (dirtyOld.w > 0) {
                Frame::get().render(draw, dirtyOld);
                Frame::get().render(draw, dirtyNew);
                drawn = true;
            }
            if (!full && headerDue) Frame::get().render(draw, kHeaderArea);
        }
        if (full || headerDue) {
            lastMinute = minute;
            lastHeader = frameStart;
        }
        const uint32_t us = micros() - t0;
        if (drawn && !perf.logged) {
            if (full && perf.fullUs == 0) perf.fullUs = us;
            else if (!full && !scrolling && perf.selectUs == 0) perf.selectUs = us;
        }
        full = false;

        if (scrolling && drawn) {
            perf.scrollImages++;
            perf.scrollUs += us;
            perf.scrollMaxUs = std::max(perf.scrollMaxUs, us);
        }
        if (lastScrollImage) {
            scrolling = false;
            if (perf.scrollClean && !perf.logged && perf.scrollImages > 0) {
                perf.logged = true;
                Serial.printf(
                    "[ui] tiles: plein écran %lu us, sélection %lu us, défilement de %lu ms en %lu images "
                    "(%lu us/image, max %lu us, %s)\n",
                    static_cast<unsigned long>(perf.fullUs),
                    static_cast<unsigned long>(perf.selectUs),
                    static_cast<unsigned long>(kScrollMs),
                    static_cast<unsigned long>(perf.scrollImages),
                    static_cast<unsigned long>(perf.scrollUs / perf.scrollImages),
                    static_cast<unsigned long>(perf.scrollMaxUs),
                    Frame::get().bandMode() ? "bandes" : "plein écran"
                );
            }
        }

        // ~30 fps while the grid scrolls; at rest nothing is drawn, keys are polled every 10 ms.
        menu::pace(frameStart, scrolling ? menu::kFrameMs : menu::kIdleMs, keys, false, false);
    }
}

} // namespace ui
