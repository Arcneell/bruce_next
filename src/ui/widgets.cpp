// The firmware builds with -Os: per-pixel code then gets divide instructions for its constant
// divisions (lerp565's / 255) and no loop optimisation. These widgets draw most pixels of the shell.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

#include "widgets.h"

#include <TFT_eSPI.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <globals.h>
#include <ocho_core.h>
#include <strings.h>

#include "core/utils.h"
#include "hw/cap_detect.h"
#include "icons.h"

namespace ui {

namespace {

// Rows a line of text may touch around its baseline (accents above, descenders below).
struct FontBox {
    int above, below;
};
FontBox fontBox(Font f) {
    switch (f) {
        case Font::S: return {13, 4};
        case Font::M: return {16, 5};
        case Font::L: return {19, 6};
        case Font::XL: return {27, 9};
    }
    return {16, 5};
}

// Screen rows [y0, y1) of [y, y + h) inside the canvas clip.
bool clipRows(const Canvas &c, int y, int h, int &y0, int &y1) {
    y0 = std::max(y, c.clip().y);
    y1 = std::min(y + h, c.clip().y + c.clip().h);
    return y0 < y1;
}

// Screen columns [x0, x1) of [x, x + w) inside the canvas clip.
bool clipCols(const Canvas &c, int x, int w, int &x0, int &x1) {
    x0 = std::max(x, c.clip().x);
    x1 = std::min(x + w, c.clip().x + c.clip().w);
    return x0 < x1;
}

// Coverage (0..255) of pixel (i, j) of a w x h rounded rectangle; 255 outside the corner squares.
uint8_t cornerCoverage(int i, int j, int w, int h, const Radii &r) {
    int rad;
    float cx, cy;
    if (i < r.tl && j < r.tl) {
        rad = r.tl;
        cx = rad;
        cy = rad;
    } else if (i >= w - r.tr && j < r.tr) {
        rad = r.tr;
        cx = w - rad;
        cy = rad;
    } else if (i >= w - r.br && j >= h - r.br) {
        rad = r.br;
        cx = w - rad;
        cy = h - rad;
    } else if (i < r.bl && j >= h - r.bl) {
        rad = r.bl;
        cx = rad;
        cy = h - rad;
    } else {
        return 255;
    }
    // Coverage = rad + 0.5 - distance; the square root is only taken on the antialiased edge.
    const float dx = i + 0.5f - cx, dy = j + 0.5f - cy, d2 = dx * dx + dy * dy;
    const float outer = rad + 0.5f, inner = rad - 0.5f;
    if (d2 >= outer * outer) return 0;
    if (inner > 0.0f && d2 <= inner * inner) return 255;
    const float cov = outer - sqrtf(d2);
    if (cov <= 0.0f) return 0;
    if (cov >= 1.0f) return 255;
    return static_cast<uint8_t>(cov * 255.0f);
}

int widthS(const char *s) { return textWidth(Font::S, s); }

// Status bar chips, in display order.
struct Chip {
    ToolId id;
    const char *label;
};
constexpr Chip kChips[] = {
    {ToolId::SubGhz, "SubGHz"},
    {ToolId::Nrf24,  "NRF"   },
    {ToolId::Lora,   "LoRa"  },
    {ToolId::Gps,    "GPS"   },
};
constexpr int kChipPad = 2;
constexpr int kChipGap = 3;

int chipWidth(const char *label) { return widthS(label) + 2 * kChipPad; }

void drawChip(Canvas &c, int x, const char *label, uint16_t fg, uint16_t bg, uint8_t bgAlpha) {
    fillRoundRectEx(c, x, 1, chipWidth(label), 12, {3, 3, 3, 3}, bg, bg, bgAlpha);
    drawText(c, Font::S, x + kChipPad, 10, label, fg);
}

int battery() {
    // getBattery() may hit the fuel gauge over I2C: refresh at most every 10 s.
    static int cached = -1;
    static uint32_t at = 0;
    if (cached < 0 || millis() - at > 10000) {
        cached = getBattery();
        at = millis();
    }
    return cached;
}

void clockText(char *out, size_t n) {
    if (!clock_set) {
        snprintf(out, n, "--:--");
        return;
    }
#if defined(HAS_RTC)
    struct tm t = _rtc.getTimeStruct();
#else
    struct tm t = rtc.getTimeStruct();
#endif
    snprintf(out, n, "%02d:%02d", t.tm_hour, t.tm_min);
}

uint16_t tokenColor(const std::string &tok, uint16_t fallback) {
    if (tok.size() != 1) return fallback;
    const char ch = static_cast<char>(toupper(static_cast<unsigned char>(tok[0])));
    for (int i = 0; i < kToolCount; i++) {
        const ToolInfo &t = tool(static_cast<ToolId>(i));
        if (t.letter != '\0' && t.letter == ch) return t.color;
    }
    return fallback;
}

std::vector<std::string> splitKeys(const char *key) {
    std::vector<std::string> out;
    std::string cur;
    for (const char *p = key ? key : ""; *p; p++) {
        if (*p == ' ') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += *p;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

constexpr int kKeyGap = 2;   // between capsules of one hint
constexpr int kLabelGap = 3; // between the last capsule and the label

int hintWidth(const Hint &h, const std::vector<std::string> &keys) {
    int w = 0;
    for (size_t i = 0; i < keys.size(); i++) w += keyCapWidth(keys[i].c_str()) + (i ? kKeyGap : 0);
    if (h.label && *h.label) w += (keys.empty() ? 0 : kLabelGap) + widthS(h.label);
    return w;
}

constexpr int kBubblePadX = 6;
constexpr int kBubblePadY = 4;

// Line metrics of the bubble text: line to line, rows above / below the baseline.
struct BubbleMetrics {
    int pitch, ascent, descent;
};
BubbleMetrics bubbleMetrics(Font f) {
    return f == Font::S ? BubbleMetrics{12, 8, 3} : BubbleMetrics{15, 10, 3};
}

std::vector<std::string> bubbleLines(int w, const std::string &text, Font f) {
    return ocho::wrap(text, w - 2 * kBubblePadX, 2, [f](const std::string &s) { return textWidth(f, s); });
}

// TFT_eSPI::alphaBlend(), the blend of its smooth fonts, kept bit for bit so text looks the same.
inline uint16_t glyphBlend(uint8_t alpha, uint16_t fgc, uint16_t bgc) {
    uint32_t rxb = bgc & 0xF81F;
    rxb += ((fgc & 0xF81F) - rxb) * (alpha >> 2) >> 6;
    uint32_t xgx = bgc & 0x07E0;
    xgx += ((fgc & 0x07E0) - xgx) * alpha >> 8;
    return static_cast<uint16_t>((rxb & 0xF81F) | (xgx & 0x07E0));
}

// TFT_eSPI::decodeUTF8(): 1 to 3 byte sequences; any other byte stands for itself.
uint16_t nextCode(const std::string &s, size_t &i) {
    const size_t remaining = s.size() - i;
    const uint16_t c = static_cast<uint8_t>(s[i++]);
    if ((c & 0x80) == 0) return c;
    if ((c & 0xE0) == 0xC0 && remaining > 1) return ((c & 0x1F) << 6) | (static_cast<uint8_t>(s[i++]) & 0x3F);
    if ((c & 0xF0) == 0xE0 && remaining > 2) {
        const uint16_t hi = ((c & 0x0F) << 12) | ((static_cast<uint8_t>(s[i++]) & 0x3F) << 6);
        return hi | (static_cast<uint8_t>(s[i++]) & 0x3F);
    }
    return c;
}

// Clipped opaque horizontal line (screen coordinates).
void hLine(const Canvas &c, int x, int y, int w, uint16_t color) {
    int x0, x1, y0, y1;
    if (!clipRows(c, y, 1, y0, y1) || !clipCols(c, x, w, x0, x1)) return;
    uint16_t *p = c.row(y);
    const uint16_t v = swap565(color);
    for (int i = x0; i < x1; i++) p[i] = v;
}

} // namespace

void drawText(Canvas &c, Font f, int x, int baseline, const std::string &s, uint16_t color) {
    const FontBox b = fontBox(f);
    if (s.empty() || !c.hits(baseline - b.above, b.above + b.below)) return;
    // Text wholly left or right of the clip (partial render): skip it.
    const Rect &k = c.clip();
    if (x >= k.x + k.w || (x < k.x && x + textWidth(f, s) <= k.x)) return;
    // Straight from the embedded VLW data into the sprite pixels, with the placement and blending of
    // TFT_eSprite::drawString() (L_BASELINE, text colour == background colour): the same pixels, without
    // TFT_eSPI's font loading (it re-reads every glyph record on each font switch).
    const uint16_t fg = swap565(color);
    const int space = fontSpaceWidth(f);
    int cursor = x;
    size_t i = 0;
    while (i < s.size()) {
        const uint16_t code = nextCode(s, i);
        if (code == 0x20) {
            cursor += space;
            continue;
        }
        if (code == '\n') continue; // single lines only
        Glyph g;
        if (!findGlyph(f, code, g)) { // TFT_eSPI outlines a box and moves on
            const int h = fontAscent(f), top = baseline - h;
            hLine(c, cursor, top, space, color);
            hLine(c, cursor, top + h - 1, space, color);
            for (int y = top + 1; y < top + h - 1; y++) {
                hLine(c, cursor, y, 1, color);
                hLine(c, cursor + space - 1, y, 1, color);
            }
            cursor += space + 1;
            continue;
        }
        if (cursor == 0) cursor -= g.dx; // as TFT_eSPI: a glyph at x = 0 is kept inside the screen
        const int gx = cursor + g.dx, gy = baseline - g.dy;
        int x0, x1, y0, y1;
        if (clipRows(c, gy, g.h, y0, y1) && clipCols(c, gx, g.w, x0, x1)) {
            for (int y = y0; y < y1; y++) {
                const uint8_t *src = g.bits + (y - gy) * g.w - gx;
                uint16_t *dst = c.row(y);
                for (int px = x0; px < x1; px++) {
                    const uint8_t a = pgm_read_byte(src + px);
                    if (a == 0) continue;
                    dst[px] = a == 0xFF ? fg : swap565(glyphBlend(a, color, swap565(dst[px])));
                }
            }
        }
        cursor += g.advance;
    }
}

int keyCapWidth(const char *key) { return widthS(key) + 4; }

int drawKeyCap(Canvas &c, int x, int y, const char *key, uint16_t color) {
    const int w = keyCapWidth(key);
    fillRoundRectEx(c, x, y, w, 12, {3, 3, 3, 3}, color, color);
    drawText(c, Font::S, x + 2, y + 9, key, col::kInk);
    return w;
}

void fillRoundRectEx(
    Canvas &c, int x, int y, int w, int h, Radii r, uint16_t c0, uint16_t c1, uint8_t alpha
) {
    if (w <= 0 || h <= 0 || alpha == 0) return;
    int y0, y1, xa, xb;
    if (!clipRows(c, y, h, y0, y1) || !clipCols(c, x, w, xa, xb)) return;
    const uint8_t maxR = static_cast<uint8_t>(std::min(w, h) / 2);
    r.tl = std::min(r.tl, maxR);
    r.tr = std::min(r.tr, maxR);
    r.br = std::min(r.br, maxR);
    r.bl = std::min(r.bl, maxR);
    const bool grad = c0 != c1;
    // The gradient only depends on the column: one colour per clipped column, shared by every row.
    uint16_t cols[kScreenW];
    if (grad)
        for (int px = xa; px < xb; px++)
            cols[px - xa] = ocho::lerp565(c0, c1, w > 1 ? (px - x) * 255 / (w - 1) : 0);
    const uint16_t solid = swap565(c0);
    for (int sy = y0; sy < y1; sy++) {
        const int j = sy - y;
        const int leftR = j < r.tl ? r.tl : (j >= h - r.bl ? r.bl : 0);
        const int rightR = j < r.tr ? r.tr : (j >= h - r.br ? r.br : 0);
        int px = xa;
        if (!grad && alpha == 255) {
            // Opaque solid row: per-pixel only inside the corners, a plain fill in between.
            const int ma = std::max(xa, x + leftR), mb = std::min(xb, x + w - rightR);
            for (; px < ma; px++) blendAt(c, px, sy, c0, cornerCoverage(px - x, j, w, h, r));
            uint16_t *row = c.row(sy);
            for (int i = ma; i < mb; i++) row[i] = solid;
            px = std::max(px, mb);
        }
        for (; px < xb; px++) {
            const int i = px - x;
            const uint8_t cov = (i < leftR || i >= w - rightR) ? cornerCoverage(i, j, w, h, r) : 255;
            if (cov == 0) continue;
            const uint16_t color = grad ? cols[px - xa] : c0;
            const uint8_t a = cov == 255 ? alpha : static_cast<uint8_t>(cov * alpha / 255);
            blendAt(c, px, sy, color, a);
        }
    }
}

void drawBackground(Canvas &c, uint16_t inner, uint16_t outer) {
    constexpr int kSteps = 32;
    // CSS radial-gradient(circle at 25% 60%, inner, outer 70%): the ray runs to the farthest corner.
    constexpr int fx = kScreenW / 4, fy = kScreenH * 6 / 10;
    // The thresholds only depend on the geometry: built once (64-bit divisions), not per row.
    static const ocho::RadialSteps steps = ocho::radialSteps(
        static_cast<int>(hypotf(kScreenW - fx, fy) * 0.7f), kSteps // farthest corner: (kScreenW, 0)
    );
    int y0, y1, x0, x1;
    if (!clipRows(c, 0, kScreenH, y0, y1) || !clipCols(c, 0, kScreenW, x0, x1)) return;
    uint16_t pal[kSteps + 1]; // in the sprite byte order
    for (int k = 0; k <= kSteps; k++) pal[k] = swap565(ocho::lerp565(inner, outer, k * 255 / kSteps));
    uint8_t lv[kScreenW];
    const int n = x1 - x0;
    for (int y = y0; y < y1; y++) {
        ocho::radialRow(steps, y, x0, x1, fx, fy, lv);
        uint16_t *p = c.row(y) + x0;
        for (int i = 0; i < n; i++) p[i] = pal[lv[i]];
    }
}

namespace {

constexpr int kBarMargin = 3;
constexpr int kBarBaseline = 10;

// Status bar right side: time, then battery. Returns the x where the time starts.
int drawClockAndBattery(Canvas &c) {
    char clock[8];
    clockText(clock, sizeof(clock));
    const int bat = battery();
    char batText[8] = "";
    if (bat > 0) snprintf(batText, sizeof(batText), "%d%%", bat);
    const int batW = batText[0] ? widthS(batText) : 0;
    const int clockX = kScreenW - kBarMargin - batW - (batW ? 5 : 0) - widthS(clock);
    drawText(c, Font::S, clockX, kBarBaseline, clock, col::kText);
    if (batW) drawText(c, Font::S, kScreenW - kBarMargin - batW, kBarBaseline, batText, col::kTextDim);
    return clockX;
}

} // namespace

void drawStatusBar(Canvas &c, const char *context) {
    if (!c.hits(0, kStatusBarH)) return;
    constexpr int kMargin = kBarMargin;
    constexpr int kBaseline = kBarBaseline;

    const int xMax = drawClockAndBattery(c) - 4;

    // Left: detected cap.
    const ocho::CapType cap = hw::currentCap().type;
    const char *capLabel = cap == ocho::CapType::RF     ? "Cap RF"
                           : cap == ocho::CapType::LoRa ? "Cap LoRa"
                           : cap == ocho::CapType::None ? "Sans cap"
                                                        : "Cap ?";
    drawText(c, Font::S, kMargin, kBaseline, capLabel, col::kViolet);
    int x = kMargin + widthS(capLabel) + 4;

    // Available radios first, then the context, then greyed chips while they fit.
    std::vector<int> widths;
    std::vector<const Chip *> on, off;
    for (const Chip &ch : kChips) (toolAvailable(ch.id) ? on : off).push_back(&ch);
    for (const Chip *ch : on) widths.push_back(chipWidth(ch->label));
    std::vector<int> xs = ocho::packRow(widths, x, kChipGap, xMax);
    for (size_t i = 0; i < on.size(); i++) {
        if (xs[i] < 0) break;
        const uint16_t color = tool(on[i]->id).color;
        drawChip(c, xs[i], on[i]->label, color, color, 0x33);
        x = xs[i] + widths[i] + kChipGap;
    }
    if (context && *context && xMax - x > 12) {
        const std::string ctx =
            ocho::ellipsize(context, xMax - x, [](const std::string &s) { return textWidth(Font::S, s); });
        drawText(c, Font::S, x, kBaseline, ctx, col::kTextDim);
        x += textWidth(Font::S, ctx) + kChipGap + 2;
    }
    widths.clear();
    for (const Chip *ch : off) widths.push_back(chipWidth(ch->label));
    xs = ocho::packRow(widths, x, kChipGap, xMax);
    for (size_t i = 0; i < off.size(); i++) {
        if (xs[i] < 0) break;
        drawChip(c, xs[i], off[i]->label, col::kMuted, col::kWhite, 0x14);
    }
}

void drawHintBar(Canvas &c, const std::vector<Hint> &hints) {
    if (hints.empty() || !c.hits(kHintBarY, kHintBarH)) return;
    std::vector<std::vector<std::string>> keys;
    std::vector<int> widths;
    for (const Hint &h : hints) {
        keys.push_back(splitKeys(h.key));
        widths.push_back(hintWidth(h, keys.back()));
    }
    const std::vector<int> xs = ocho::spreadRow(widths, 4, kScreenW - 4);
    const int capY = kHintBarY + 1;
    for (size_t i = 0; i < hints.size(); i++) {
        int x = xs[i];
        for (size_t k = 0; k < keys[i].size(); k++) {
            if (k) x += kKeyGap;
            x += drawKeyCap(c, x, capY, keys[i][k].c_str(), tokenColor(keys[i][k], hints[i].color));
        }
        if (hints[i].label && *hints[i].label) {
            if (!keys[i].empty()) x += kLabelGap;
            drawText(c, Font::S, x, capY + 9, hints[i].label, col::kTextDim);
        }
    }
}

void drawMeter(Canvas &c, int x, int y, int w, const char *label, uint8_t pct, uint16_t c0, uint16_t c1) {
    if (w <= 0 || !c.hits(y - 3, 19)) return; // the label's accents may rise above y
    if (label && *label) drawText(c, Font::S, x, y + 8, label, col::kTextDim);
    fillRoundRectEx(c, x, y + 11, w, 4, {2, 2, 2, 2}, col::kWhite, col::kWhite, 0x18);
    const int fw = w * std::min<int>(pct, 100) / 100;
    if (fw > 0) fillRoundRectEx(c, x, y + 11, fw, 4, {2, 2, 2, 2}, c0, c1);
}

int bubbleHeight(int w, const std::string &text, Font f) {
    const BubbleMetrics m = bubbleMetrics(f);
    const int n = std::max<int>(1, bubbleLines(w, text, f).size());
    return 2 * kBubblePadY + m.ascent + m.descent + (n - 1) * m.pitch;
}

void drawBubble(
    Canvas &c, int x, int y, int w, const std::string &text, uint16_t c0, uint16_t c1, uint16_t txt, Font f
) {
    const BubbleMetrics m = bubbleMetrics(f);
    const std::vector<std::string> lines = bubbleLines(w, text, f);
    const int n = std::max<int>(1, lines.size());
    const int h = 2 * kBubblePadY + m.ascent + m.descent + (n - 1) * m.pitch;
    if (!c.hits(y, h)) return;
    // Mockup: border-radius 12px 12px 12px 2px at 2x scale.
    fillRoundRectEx(c, x, y, w, h, {6, 6, 6, 1}, c0, c1);
    int baseline = y + kBubblePadY + m.ascent;
    for (const std::string &line : lines) {
        drawText(c, f, x + kBubblePadX, baseline, line, txt);
        baseline += m.pitch;
    }
}

void drawToolIcon(Canvas &c, ToolId id, int cx, int cy, int size, bool filled, bool dimmed, uint8_t alpha) {
    if (size < 4 || static_cast<int>(id) >= kToolCount || alpha == 0) return;
    const int x = cx - size / 2, y = cy - size / 2;
    int xa, xb;
    if (!c.hits(y, size) || !clipCols(c, x, size, xa, xb)) return;
    uint16_t color = tool(id).color;
    if (dimmed) color = ocho::lerp565(color, col::kMuted, 190);
    const uint8_t rad = static_cast<uint8_t>(size / 2);
    // Mockup: selected = solid disc with a dark glyph, others = tool colour at 0x44 with a coloured glyph.
    const uint8_t discAlpha = filled ? alpha : static_cast<uint8_t>(0x44 * alpha / 255);
    fillRoundRectEx(c, x, y, size, size, {rad, rad, rad, rad}, color, color, discAlpha);
    const uint16_t glyph = filled ? col::kInk : color;

    // Glyph box: 2/3 of the disc, kept at an integer scale of the 16 px art when large enough.
    int g = size * 2 / 3;
    if (g >= 32) g = 16 * (g / 16);
    else if (g >= 14) g = 16;
    const int gx = cx - g / 2, gy = cy - g / 2;
    int y0, y1, x0, x1;
    if (!clipRows(c, gy, g, y0, y1) || !clipCols(c, gx, g, x0, x1)) return;
    for (int sy = y0; sy < y1; sy++) {
        const int srcY = (sy - gy) * 16 / g;
        for (int px = x0; px < x1; px++)
            if (iconBit(id, (px - gx) * 16 / g, srcY)) blendAt(c, px, sy, glyph, alpha);
    }
}

void drawToolHeader(Canvas &c, ToolId id, const std::string &title) {
    if (!c.hits(0, kStatusBarH)) return;
    constexpr int kIcon = 12;
    const ToolInfo &t = tool(id);
    const int xMax = drawClockAndBattery(c) - 6;
    drawToolIcon(c, t.id, kBarMargin + kIcon / 2, kStatusBarH / 2, kIcon, true, false);
    int x = kBarMargin + kIcon + 4;
    const std::string name =
        ocho::ellipsize(t.name, xMax - x, [](const std::string &s) { return textWidth(Font::S, s); });
    drawText(c, Font::S, x, kBarBaseline, name, t.color);
    x += textWidth(Font::S, name) + 4;
    // A title that only repeats the tool name ("WiFi › WiFi") is left out.
    if (title.empty() || strcasecmp(title.c_str(), t.name) == 0 || xMax - x < 12) return;
    const std::string rest =
        ocho::ellipsize("› " + title, xMax - x, [](const std::string &s) { return textWidth(Font::S, s); });
    drawText(c, Font::S, x, kBarBaseline, rest, col::kTextDim);
}

void strokeRoundRectEx(Canvas &c, int x, int y, int w, int h, uint8_t r, uint16_t color, uint8_t alpha) {
    if (w <= 2 || h <= 2 || alpha == 0) return;
    int y0, y1, xa, xb;
    if (!clipRows(c, y, h, y0, y1) || !clipCols(c, x, w, xa, xb)) return;
    r = std::min<uint8_t>(r, static_cast<uint8_t>(std::min(w, h) / 2));
    const uint8_t ri = r > 0 ? r - 1 : 0;
    const Radii outer{r, r, r, r}, inner{ri, ri, ri, ri};
    // Ring = outer shape minus the shape inset by one pixel. Inside the straight stretch of a row
    // only the first and last columns belong to the ring.
    for (int sy = y0; sy < y1; sy++) {
        const int j = sy - y;
        const bool edgeRow = j <= r || j >= h - 1 - r;
        for (int px = xa; px < xb; px++) {
            const int i = px - x;
            if (!edgeRow && i > r && i < w - 1 - r) {
                px = std::max(px, x + w - 2 - r); // jump to the right side
                continue;
            }
            const int out = cornerCoverage(i, j, w, h, outer);
            const bool in = i >= 1 && j >= 1 && i < w - 1 && j < h - 1;
            const int inn = in ? cornerCoverage(i - 1, j - 1, w - 2, h - 2, inner) : 0;
            const int a = out - inn;
            if (a > 0) blendAt(c, px, sy, color, static_cast<uint8_t>(a * alpha / 255));
        }
    }
}

// Walks the major axis, a few pixels per step, and only inside the canvas clip.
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

} // namespace ui
