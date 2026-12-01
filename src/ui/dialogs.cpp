// The firmware builds with -Os: per-pixel code then gets divide instructions for its constant
// divisions (lerp565's / 255) and no loop optimisation.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

#include "menus.h"

#include <TFT_eSPI.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <globals.h>
#include <ocho_core.h>
#include <string>

#include "menu_common.h"
#include "shell.h"
#include "widgets.h"

namespace ui {

namespace {

// Toast card (centred, between the status bar and the hint bar).
constexpr int kToastW = 200, kToastH = 60;
constexpr uint8_t kToastR = 10;
constexpr int kToastX = (kScreenW - kToastW) / 2;
constexpr int kToastY = (kScreenH - kToastH) / 2;
constexpr int kToastLines = 3;
constexpr int kIconCx = kToastX + 18; // tone icon, a disc of radius kIconR
constexpr int kIconR = 9;
constexpr int kTextX = kToastX + 34; // text column next to the icon
constexpr int kTextW = kToastX + kToastW - 10 - kTextX;
constexpr int kPlainX = kToastX + 12; // Neutral: no icon, centred lines
constexpr int kPlainW = kToastW - 24;

// Choice card.
constexpr int kChoiceW = 220;
constexpr int kChoiceX = (kScreenW - kChoiceW) / 2;
constexpr int kChoiceLines = 4;
constexpr int kChoicePadY = 9;
constexpr int kButtonH = 18, kButtonGap = 10, kButtonMinW = 56;
constexpr uint8_t kButtonR = 9;

// Font M line metrics: line to line, rows above / below the baseline.
constexpr int kPitch = 15, kAscent = 10, kDescent = 3;

// Progress screen.
constexpr int kBarX = 20, kBarY = 84, kBarW = kScreenW - 2 * kBarX, kBarH = 8;
constexpr int kPctBaseline = kBarY + kBarH + 14;
constexpr int kProgressLines = 2;
constexpr Rect kProgressArea{0, kBarY - 2, kScreenW, kPctBaseline + 6 - (kBarY - 2)};

constexpr int kSlide = 8;            // entry: the card rises by 8 px...
constexpr uint32_t kEnterMs = 120;   // ...over 120 ms
constexpr uint32_t kMinShowMs = 200; // a toast that does not wait stays at least this long (legacy delay)

constexpr uint16_t kCardBg = ocho::rgb565(0x141826);
constexpr uint8_t kCardTint = 40;   // tone colour mixed into the left of the card
constexpr uint8_t kCardAlpha = 235; // over the background

constexpr uint16_t kSuccess = ocho::rgb565(0x58e08f);
constexpr uint16_t kError = ocho::rgb565(0xff5ca8);
constexpr uint16_t kWarning = ocho::rgb565(0xffd34d);
constexpr uint16_t kInfo = ocho::rgb565(0x5ef2ff);

int widthM(const std::string &s) { return textWidth(Font::M, s); }

// The last progress image is on screen (progress() then only redraws the bar).
bool gProgressShown = false;

void drawToneIcon(Canvas &c, Tone tone, int cx, int cy, uint16_t color) {
    if (tone == Tone::Neutral || !c.hits(cy - kIconR, 2 * kIconR + 1)) return;
    fillRoundRectEx(
        c,
        cx - kIconR,
        cy - kIconR,
        2 * kIconR + 1,
        2 * kIconR + 1,
        {kIconR, kIconR, kIconR, kIconR},
        color,
        color
    );
    const float x = cx + 0.5f, y = cy + 0.5f;
    const uint16_t ink = col::kInk;
    switch (tone) {
        case Tone::Success:
            drawLineEx(c, x - 4.0f, y + 0.5f, x - 1.0f, y + 3.5f, 2.2f, ink);
            drawLineEx(c, x - 1.0f, y + 3.5f, x + 4.5f, y - 3.5f, 2.2f, ink);
            break;
        case Tone::Error:
            drawLineEx(c, x - 3.5f, y - 3.5f, x + 3.5f, y + 3.5f, 2.2f, ink);
            drawLineEx(c, x - 3.5f, y + 3.5f, x + 3.5f, y - 3.5f, 2.2f, ink);
            break;
        case Tone::Warning:
            drawLineEx(c, x, y - 5.0f, x, y + 0.5f, 2.2f, ink);
            fillRoundRectEx(c, cx - 1, cy + 3, 3, 3, {1, 1, 1, 1}, ink, ink);
            break;
        case Tone::Info:
            fillRoundRectEx(c, cx - 1, cy - 6, 3, 3, {1, 1, 1, 1}, ink, ink);
            drawLineEx(c, x, y - 1.5f, x, y + 5.0f, 2.2f, ink);
            break;
        case Tone::Neutral: break;
    }
}

// Rounded card: tone-tinted gradient, 1 px border in the tone colour.
void drawCard(Canvas &c, int x, int y, int w, int h, uint8_t r, uint16_t accent) {
    if (!c.hits(y, h)) return;
    fillRoundRectEx(
        c, x, y, w, h, {r, r, r, r}, ocho::lerp565(kCardBg, accent, kCardTint), kCardBg, kCardAlpha
    );
    strokeRoundRectEx(c, x, y, w, h, r, accent);
}

// Lines of text, each centred on cx (or left-aligned at x when cx < 0), first baseline `baseline`.
void drawLines(
    Canvas &c, const std::vector<std::string> &lines, int x, int cx, int baseline, uint16_t color
) {
    for (const std::string &l : lines) {
        drawText(c, Font::M, cx >= 0 ? cx - widthM(l) / 2 : x, baseline, l, color);
        baseline += kPitch;
    }
}

// Rows of a block of n lines of font M.
int blockHeight(int n) { return kAscent + kDescent + (std::max(n, 1) - 1) * kPitch; }

// --- Toast ---

struct ToastScene {
    menu::Palette pal;
    Tone tone;
    uint16_t accent;
    std::vector<std::string> lines;
    bool hint; // waits for a key: "OK continuer"
    int dy = 0;
};

void toastScene(Canvas &c, const ToastScene &s) {
    drawBackground(c, s.pal.bgInner, s.pal.bgOuter);
    drawStatusBar(c, nullptr);
    if (s.hint) {
        const std::vector<Hint> hints{
            Hint{"OK", "continuer", s.accent}
        };
        drawHintBar(c, hints);
    }
    const int y = kToastY + s.dy;
    drawCard(c, kToastX, y, kToastW, kToastH, kToastR, s.accent);
    drawToneIcon(c, s.tone, kIconCx, y + kToastH / 2, s.accent);
    const int top = y + (kToastH - blockHeight(s.lines.size())) / 2;
    if (s.tone == Tone::Neutral) drawLines(c, s.lines, 0, kScreenW / 2, top + kAscent, col::kText);
    else drawLines(c, s.lines, kTextX, -1, top + kAscent, col::kText);
}

ToastScene makeToast(Tone tone, const String &txt, bool hint) {
    ToastScene s;
    s.pal = menu::palette();
    s.tone = tone;
    s.accent = toneColor(tone);
    const int w = tone == Tone::Neutral ? kPlainW : kTextW;
    s.lines = ocho::messageLines(ocho::displayUtf8(txt.c_str()), w, kToastLines, widthM);
    s.hint = hint;
    return s;
}

// Shows a scene whose card occupies `card` (final position) and slides up from card.y + kSlide over
// kEnterMs, ~30 fps: one full image, then only the card rows. False when nothing could be drawn.
template <typename Scene>
bool present(Scene &s, const Rect &card, bool animate, void (*sceneFn)(Canvas &, const Scene &)) {
    auto draw = [&](Canvas &c) { sceneFn(c, s); };
    if (!animate) { // notice(): may reuse the band parked by the previous dialog call
        s.dy = 0;
        return Frame::get().render(draw, true);
    }
    static bool logged = false; // one-time timing log (hardware check)
    const uint32_t t0 = millis();
    uint32_t us = micros();
    s.dy = kSlide;
    if (!Frame::get().render(draw)) return false;
    const uint32_t fullUs = micros() - us;
    uint32_t images = 0, slideUs = 0;
    const Rect area{card.x, card.y, card.w, card.h + kSlide};
    while (true) {
        const uint32_t frameStart = millis();
        const uint32_t t = frameStart - t0;
        const bool last = t >= kEnterMs;
        s.dy = last ? 0 : static_cast<int>(lroundf(ocho::tween(kSlide, 0.0f, t, kEnterMs)));
        us = micros();
        Frame::get().render(draw, area);
        slideUs += micros() - us;
        images++;
        if (last) {
            if (!logged) {
                logged = true;
                Serial.printf(
                    "[ui] dialogue: plein écran %lu us, entrée de %lu ms en %lu images (%lu us/image, %s)\n",
                    static_cast<unsigned long>(fullUs),
                    static_cast<unsigned long>(millis() - t0),
                    static_cast<unsigned long>(images),
                    static_cast<unsigned long>(slideUs / images),
                    Frame::get().bandMode() ? "bandes" : "plein écran"
                );
            }
            return true;
        }
        const uint32_t spent = millis() - frameStart;
        vTaskDelay(pdMS_TO_TICKS(spent < menu::kFrameMs ? menu::kFrameMs - spent : 1));
    }
}

void waitMs(uint32_t since, uint32_t ms) {
    const uint32_t spent = millis() - since;
    if (spent < ms) vTaskDelay(pdMS_TO_TICKS(ms - spent));
}

// --- Choice ---

struct ChoiceScene {
    menu::Palette pal;
    uint16_t accent;
    std::vector<std::string> lines;
    std::vector<std::string> labels;
    std::vector<int> widths;
    int sel = 0;
    int cardY = 0, cardH = 0;
    int dy = 0;
};

int buttonsLeft(const ChoiceScene &s) {
    int total = 0;
    for (size_t i = 0; i < s.widths.size(); i++) total += s.widths[i] + (i ? kButtonGap : 0);
    return (kScreenW - total) / 2;
}

int buttonsY(const ChoiceScene &s, int dy) { return s.cardY + dy + s.cardH - kChoicePadY - kButtonH; }

void choiceScene(Canvas &c, const ChoiceScene &s) {
    drawBackground(c, s.pal.bgInner, s.pal.bgOuter);
    drawStatusBar(c, nullptr);
    drawHintBar(
        c,
        {
            {"← →", "choisir", s.accent},
            {"OK",  "valider", s.accent},
            {"Esc", "annuler", s.accent},
    }
    );
    const int y = s.cardY + s.dy;
    drawCard(c, kChoiceX, y, kChoiceW, s.cardH, kToastR, s.accent);
    drawLines(c, s.lines, 0, kScreenW / 2, y + kChoicePadY + kAscent, col::kText);
    const int by = buttonsY(s, s.dy);
    int x = buttonsLeft(s);
    for (size_t i = 0; i < s.labels.size(); i++) {
        const int w = s.widths[i];
        const bool on = static_cast<int>(i) == s.sel;
        if (on) {
            fillRoundRectEx(
                c,
                x,
                by,
                w,
                kButtonH,
                {kButtonR, kButtonR, kButtonR, kButtonR},
                ocho::lerp565(s.accent, col::kWhite, 50),
                s.accent
            );
        } else {
            fillRoundRectEx(
                c,
                x,
                by,
                w,
                kButtonH,
                {kButtonR, kButtonR, kButtonR, kButtonR},
                col::kWhite,
                col::kWhite,
                0x14
            );
            strokeRoundRectEx(c, x, by, w, kButtonH, kButtonR, s.accent, 0x90);
        }
        const std::string &l = s.labels[i];
        drawText(c, Font::M, x + (w - widthM(l)) / 2, by + 13, l, on ? col::kInk : col::kText);
        x += w + kButtonGap;
    }
}

// Legacy dialog colours (TFT_RED for a destructive action...) mapped to the semantic palette.
uint16_t semanticColor(uint16_t c) {
    switch (c) {
        case TFT_RED: return kError;
        case TFT_YELLOW: return kWarning;
        case TFT_GREEN:
        case TFT_DARKGREEN: return kSuccess;
        case TFT_BLUE:
        case TFT_CYAN: return kInfo;
        default: return c;
    }
}

// --- Progress ---

struct ProgressScene {
    menu::Palette pal;
    std::vector<std::string> lines;
    int pct = 0;
};

void progressScene(Canvas &c, const ProgressScene &s) {
    drawBackground(c, s.pal.bgInner, s.pal.bgOuter);
    drawStatusBar(c, nullptr);
    const int top = 24 + (kBarY - 8 - 24 - blockHeight(s.lines.size())) / 2;
    drawLines(c, s.lines, 0, kScreenW / 2, top + kAscent, col::kText);
    if (!c.hits(kProgressArea.y, kProgressArea.h)) return;
    constexpr Radii r{kBarH / 2, kBarH / 2, kBarH / 2, kBarH / 2};
    fillRoundRectEx(c, kBarX, kBarY, kBarW, kBarH, r, col::kWhite, col::kWhite, 0x18);
    const int fw = kBarW * s.pct / 100;
    if (fw > 0) {
        fillRoundRectEx(
            c,
            kBarX,
            kBarY,
            std::max(fw, kBarH),
            kBarH,
            r,
            ocho::lerp565(s.pal.bgOuter, s.pal.accent, 120),
            s.pal.accent
        );
    }
    const std::string pct = std::to_string(s.pct) + " %";
    drawText(c, Font::S, (kScreenW - textWidth(Font::S, pct)) / 2, kPctBaseline, pct, col::kTextDim);
}

} // namespace

uint16_t toneColor(Tone tone) {
    switch (tone) {
        case Tone::Success: return kSuccess;
        case Tone::Error: return kError;
        case Tone::Warning: return kWarning;
        case Tone::Info: return kInfo;
        case Tone::Neutral: break;
    }
    return menu::palette().accent;
}

Tone toneForLegacyColor(uint16_t bg) {
    switch (bg) {
        case TFT_RED: return Tone::Error;
        case TFT_YELLOW: return Tone::Warning;
        case TFT_GREEN:
        case TFT_DARKGREEN: return Tone::Success;
        case TFT_BLUE:
        case TFT_CYAN: return Tone::Info;
        default: return Tone::Neutral;
    }
}

void toast(Tone tone, const String &txt, bool waitKey) {
    if (!menu::onUiTask()) return; // the caller has logged the message
    const uint32_t t0 = millis();
    gProgressShown = false;
    ToastScene s = makeToast(tone, txt, waitKey);
    const bool shown = present(s, Rect{kToastX, kToastY, kToastW, kToastH}, true, toastScene);
    Frame::get().releaseBuffers(); // the caller (often a tool) gets the RAM back while we wait
    if (!shown) Serial.println("[ui] message sans écran (mémoire insuffisante): " + txt);
    waitMs(t0, kMinShowMs);
    if (!waitKey) return;
    flushInput(); // a key pressed during the entry does not dismiss it
    while (!check(AnyKeyPress)) vTaskDelay(pdMS_TO_TICKS(10));
    flushInput(); // the dismissing key does not reach the caller
}

void notice(Tone tone, const String &txt) {
    if (!menu::onUiTask()) return;
    gProgressShown = false;
    ToastScene s = makeToast(tone, txt, false);
    if (!present(s, Rect{kToastX, kToastY, kToastW, kToastH}, false, toastScene))
        Serial.println("[ui] message sans écran (mémoire insuffisante): " + txt);
    Frame::get().park(); // tools refresh notices in loops: keep the band for the next call
}

int8_t choice(const char *msg, const char *l, const char *c, const char *r, uint16_t accent) {
    ChoiceScene s;
    s.pal = menu::palette();
    s.accent = semanticColor(accent);
    for (const char *b : {l, c, r})
        if (b) s.labels.push_back(ocho::displayUtf8(ocho::frenchButtonLabel(b)));
    const bool none = s.labels.empty();
    if (none) s.labels.push_back("OK"); // legacy: no button at all still returned 0 on OK
    for (const std::string &b : s.labels) s.widths.push_back(std::max(kButtonMinW, widthM(b) + 20));
    s.lines = ocho::messageLines(ocho::displayUtf8(msg ? msg : ""), kChoiceW - 24, kChoiceLines, widthM);
    s.cardH = kChoicePadY + blockHeight(s.lines.size()) + 8 + kButtonH + kChoicePadY;
    s.cardY = kStatusBarH + (kHintBarY - kStatusBarH - s.cardH) / 2;
    const int count = static_cast<int>(s.labels.size());

    Serial.printf("[ui] choix: %s\n", msg ? msg : "");
    const bool ui = menu::onUiTask();
    gProgressShown = false;
    bool shown = ui && present(s, Rect{kChoiceX, s.cardY, kChoiceW, s.cardH}, true, choiceScene);
    if (ui && !shown) Serial.println("[ui] choix sans écran (mémoire insuffisante)");
    const Rect buttons{0, buttonsY(s, 0) - 1, kScreenW, kButtonH + 2};
    auto draw = [&](Canvas &cv) { choiceScene(cv, s); };

    const uint32_t openedAt = millis();
    menu::Keys keys;
    int8_t result = -1;
    while (true) {
        menu::pollKeys(keys, false, false);
        if (keys.esc) break;
        if (keys.sel) {
            if (millis() - openedAt >= menu::kSelectGuardMs) {
                result = static_cast<int8_t>(s.sel);
                break;
            }
            keys.sel = false;
        }
        const int step = keys.dx + keys.dy;
        keys = menu::Keys{};
        if (step != 0) {
            s.sel = ((s.sel + step) % count + count) % count;
            if (shown) Frame::get().render(draw, buttons);
            else Serial.printf("[ui] choix: %s\n", s.labels[s.sel].c_str());
        }
        vTaskDelay(pdMS_TO_TICKS(menu::kIdleMs));
    }
    if (ui) Frame::get().releaseBuffers();
    flushInput();
    Serial.printf("[ui] choix -> %d\n", result);
    return result;
}

void progress(int done, size_t total, const String &msg) {
    if (!menu::onUiTask()) return;
    static std::string lastMsg;
    static size_t lastTotal = 0;
    static int lastDone = 0, lastPct = -1;
    const int pct = ocho::progressPercent(done, total);
    const std::string text = msg.c_str();
    const bool full =
        !gProgressShown || text != lastMsg || total != lastTotal || done < lastDone || done <= 0;
    if (!full && pct == lastPct) {
        lastDone = done;
        return; // nothing visible changes
    }
    ProgressScene s;
    s.pal = menu::palette();
    s.lines = ocho::messageLines(ocho::displayUtf8(text), kScreenW - 24, kProgressLines, widthM);
    s.pct = pct;
    auto draw = [&](Canvas &c) { progressScene(c, s); };
    const bool ok = full ? Frame::get().render(draw, true) : Frame::get().render(draw, kProgressArea, true);
    // Keep the band for the next step of the bar; 100 % ends the sequence.
    if (pct >= 100) Frame::get().releaseBuffers();
    else Frame::get().park();
    if (!ok && (full || pct == 100))
        Serial.printf("[ui] progression sans écran: %s %d %%\n", text.c_str(), pct);
    gProgressShown = ok;
    lastMsg = text;
    lastTotal = total;
    lastDone = done;
    lastPct = pct;
}

void forgetProgress() { gProgressShown = false; }

} // namespace ui
