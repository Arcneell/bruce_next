// The firmware builds with -Os: per-pixel code then gets divide instructions for its constant
// divisions (lerp565's / 255) and no loop optimisation.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

#include "menus.h"

#include <algorithm>
#include <globals.h>
#include <ocho_core.h>
#include <string>

#include "core/mykeyboard.h"
#include "menu_common.h"
#include "shell.h"
#include "widgets.h"

namespace ui {

namespace {

// Layout in real pixels.
constexpr int kTitleBaseline = 10; // title (left) and counter (right), font S
constexpr int kFieldX = 4, kFieldY = 15, kFieldW = kScreenW - 2 * kFieldX, kFieldH = 22;
constexpr uint8_t kFieldR = 8;
constexpr int kFieldPad = 8;
constexpr int kFieldBaseline = kFieldY + 15;
constexpr int kActionY = 40, kActionH = 14, kActionGap = 4;
constexpr uint8_t kActionR = 7;
constexpr int kGridX = 4, kGridY = 57, kGridW = kScreenW - 2 * kGridX, kGridH = kHintBarY - 2 - kGridY;

constexpr Rect kTopArea{0, 0, kScreenW, kFieldY + kFieldH + 1};
constexpr Rect kActionArea{0, kActionY - 1, kScreenW, kActionH + 2};
constexpr Rect kGridArea{0, kGridY, kScreenW, kGridH};

constexpr uint16_t kFieldBg = ocho::rgb565(0x0e121c);

int widthS(const std::string &s) { return textWidth(Font::S, s); }
int widthM(const std::string &s) { return textWidth(Font::M, s); }

// What is on screen, to redraw only what changes.
struct Shown {
    bool valid = false;
    std::string title, text;
    int maxSize = 0;
    bool masked = false, caps = false, direction = false, showPassword = false;
    int selX = 0, selY = 0, actions = 0;
    const char *keys = nullptr;
};
Shown gShown;
bool gLoggedNoScreen = false;

std::string actionLabel(const TextInputView &v, int i) {
    switch (i) {
        case 0: return "OK";
        case 1: return v.caps ? "abc" : "ABC";
        case 2: return "← Suppr";
        case 3: return "Espace";
        case 4: return "Annuler";
        default: break;
    }
    if (v.hasDirection && i == 5) return v.direction ? "→↓" : "←↑";
    return v.showPassword ? "Masquer" : "Afficher";
}

// Key character: a byte of the keyset, Latin-1 above 0x7F.
std::string keyLabel(char ch) { return ocho::displayUtf8(std::string(1, ch)); }

Rect cellRect(const TextInputView &v, int col, int row) {
    const int cw = kGridW / v.cols, ch = kGridH / v.rows;
    const int x0 = kGridX + (kGridW - cw * v.cols) / 2;
    return Rect{x0 + col * cw, kGridY + row * ch, cw, ch};
}

void scene(Canvas &c, const TextInputView &v) {
    const menu::Palette pal = menu::palette();
    drawBackground(c, pal.bgInner, pal.bgOuter);
    drawHintBar(
        c,
        {
            {"Entrée", "valider", pal.accent},
            {"Esc",    "annuler", pal.accent}
    }
    );

    // Title and counter.
    if (c.hits(0, kTopArea.h)) {
        const std::string counter = std::to_string(v.text->length()) + "/" + std::to_string(v.maxSize);
        const int cw = widthS(counter);
        const bool full = static_cast<int>(v.text->length()) >= v.maxSize;
        drawText(c, Font::S, kScreenW - 6 - cw, kTitleBaseline, counter, full ? col::kYellow : col::kTextDim);
        const std::string title =
            ocho::ellipsize(ocho::displayUtf8(v.title ? v.title : ""), kScreenW - 6 - cw - 8 - 6, widthS);
        drawText(c, Font::S, 6, kTitleBaseline, title, col::kText);

        // Rounded field, the end of the text and a caret.
        fillRoundRectEx(
            c,
            kFieldX,
            kFieldY,
            kFieldW,
            kFieldH,
            {kFieldR, kFieldR, kFieldR, kFieldR},
            kFieldBg,
            kFieldBg,
            230
        );
        strokeRoundRectEx(c, kFieldX, kFieldY, kFieldW, kFieldH, kFieldR, pal.accent);
        const std::string shown = ocho::displayUtf8(v.text->c_str());
        std::string visible;
        if (v.masked)
            for (size_t i = ocho::codePoints(shown); i > 0; i--) visible += "\xE2\x80\xA2"; // •
        else visible = shown;
        visible = ocho::tailFit(visible, kFieldW - 2 * kFieldPad - 3, widthM);
        const int tx = kFieldX + kFieldPad;
        drawText(c, Font::M, tx, kFieldBaseline, visible, col::kWhite);
        const int caretX = tx + widthM(visible) + 1;
        fillRoundRectEx(c, caretX, kFieldY + 5, 1, kFieldH - 10, {0, 0, 0, 0}, pal.accent, pal.accent);
    }

    // Action row (selY == -1).
    if (c.hits(kActionArea.y, kActionArea.h)) {
        std::vector<std::string> labels;
        std::vector<int> widths;
        int total = 0;
        for (int i = 0; i < v.actions; i++) {
            labels.push_back(actionLabel(v, i));
            widths.push_back(widthS(labels.back()) + 12);
            total += widths.back() + (i ? kActionGap : 0);
        }
        int x = (kScreenW - total) / 2;
        for (int i = 0; i < v.actions; i++) {
            const bool on = v.selY == -1 && v.selX == i;
            const bool lit = (i == 1 && v.caps) || (v.hasDirection && i == 5 && !v.direction);
            const Radii r{kActionR, kActionR, kActionR, kActionR};
            if (on) {
                fillRoundRectEx(c, x, kActionY, widths[i], kActionH, r, pal.accent, pal.accent);
            } else {
                fillRoundRectEx(
                    c, x, kActionY, widths[i], kActionH, r, col::kWhite, col::kWhite, lit ? 0x30 : 0x14
                );
                strokeRoundRectEx(c, x, kActionY, widths[i], kActionH, kActionR, pal.accent, 0x70);
            }
            drawText(c, Font::S, x + 6, kActionY + 10, labels[i], on ? col::kInk : col::kText);
            x += widths[i] + kActionGap;
        }
    }

    // On-screen keys (remote control and button-only boards).
    if (c.hits(kGridArea.y, kGridArea.h) && v.keys && v.rows > 0 && v.cols > 0) {
        for (int row = 0; row < v.rows; row++) {
            for (int col = 0; col < v.cols; col++) {
                const Rect r = cellRect(v, col, row);
                if (!c.hits(r.y, r.h)) continue;
                const char ch = v.keys[(row * v.cols + col) * 2 + (v.caps ? 1 : 0)];
                if (ch == '\0') continue;
                const bool on = v.selY == row && v.selX == col;
                if (on)
                    fillRoundRectEx(
                        c, r.x + 1, r.y + 1, r.w - 2, r.h - 2, {3, 3, 3, 3}, pal.accent, pal.accent
                    );
                else
                    fillRoundRectEx(
                        c, r.x + 1, r.y + 1, r.w - 2, r.h - 2, {3, 3, 3, 3}, col::kWhite, col::kWhite, 0x10
                    );
                const Font f = r.w >= 30 ? Font::M : Font::S;
                const std::string l = keyLabel(ch);
                const int lw = textWidth(f, l);
                const int baseline = f == Font::M ? r.y + (r.h - 13) / 2 + 10 : r.y + (r.h - 11) / 2 + 8;
                drawText(c, f, r.x + (r.w - lw) / 2, baseline, l, on ? col::kInk : col::kTextDim);
            }
        }
    }
}

} // namespace

void drawTextInput(const TextInputView &v) {
    if (!menu::onUiTask()) return;
    const std::string text = v.text ? v.text->c_str() : "";
    const std::string title = v.title ? v.title : "";
    std::vector<Rect> areas;
    const Shown &s = gShown;
    const bool full =
        !s.valid || s.title != title || s.keys != v.keys || s.actions != v.actions || s.maxSize != v.maxSize;
    if (!full) {
        if (s.text != text || s.masked != v.masked) areas.push_back(kTopArea);
        const bool actionSel = (s.selY == -1 || v.selY == -1) && (s.selX != v.selX || s.selY != v.selY);
        if (actionSel || s.caps != v.caps || s.direction != v.direction || s.showPassword != v.showPassword)
            areas.push_back(kActionArea);
        if (s.caps != v.caps) {
            areas.push_back(kGridArea);
        } else if (s.selX != v.selX || s.selY != v.selY) {
            if (s.selY >= 0) areas.push_back(cellRect(v, s.selX, s.selY));
            if (v.selY >= 0) areas.push_back(cellRect(v, v.selX, v.selY));
        }
        if (areas.empty()) return;
    }

    auto draw = [&](Canvas &c) { scene(c, v); };
    static bool loggedFull = false, loggedPartial = false; // one-time timing log (hardware check)
    const uint32_t us = micros();
    bool ok = true;
    if (full) ok = Frame::get().render(draw);
    else
        for (const Rect &r : areas) ok = Frame::get().render(draw, r) && ok;
    bool &logged = full ? loggedFull : loggedPartial;
    if (ok && !logged) {
        logged = true;
        Serial.printf(
            "[ui] saisie: %s %lu us\n",
            full ? "plein écran" : "mise à jour",
            static_cast<unsigned long>(micros() - us)
        );
    }
    if (!ok) {
        if (!gLoggedNoScreen)
            Serial.printf("[ui] saisie sans écran (mémoire insuffisante): %s\n", title.c_str());
        gLoggedNoScreen = true;
        gShown.valid = false; // try the whole screen again next time
        return;
    }
    gShown.valid = true;
    gShown.title = title;
    gShown.text = text;
    gShown.maxSize = v.maxSize;
    gShown.masked = v.masked;
    gShown.caps = v.caps;
    gShown.direction = v.direction;
    gShown.showPassword = v.showPassword;
    gShown.selX = v.selX;
    gShown.selY = v.selY;
    gShown.actions = v.actions;
    gShown.keys = v.keys;
}

void closeTextInput() {
    // The key that closed the input (Esc, Enter, OK) must not reach the caller: a menu would act on it.
    flushInput();
    gShown = Shown{};
    gLoggedNoScreen = false;
    if (!menu::onUiTask()) return;
    const uint16_t bg = bruceConfig.bgColor;
    Frame::get().render([bg](Canvas &c) {
        fillRoundRectEx(c, 0, 0, kScreenW, kScreenH, {0, 0, 0, 0}, bg, bg);
    });
    Frame::get().releaseBuffers();
    forgetProgress();
}

String textInput(const String &text, int maxSize, const String &title, bool mask, KeySet set) {
    switch (set) {
        case KeySet::Hex: return hex_keyboard(text, maxSize, title, mask);
        case KeySet::Number: return num_keyboard(text, maxSize, title, mask);
        case KeySet::Text: break;
    }
    return keyboard(text, maxSize, title, mask);
}

} // namespace ui
