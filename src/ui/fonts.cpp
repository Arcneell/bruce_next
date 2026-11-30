#include "fonts.h"

#include <TFT_eSPI.h>
#include <map>

#include "fonts/font_l.h"
#include "fonts/font_m.h"
#include "fonts/font_s.h"
#include "fonts/font_xl.h"

namespace ui {

namespace {

const uint8_t *fontData(Font f) {
    switch (f) {
        case Font::S: return kFontS;
        case Font::M: return kFontM;
        case Font::L: return kFontL;
        case Font::XL: return kFontXL;
    }
    return kFontM;
}

uint32_t readBE32(const uint8_t *p) {
    return (uint32_t(pgm_read_byte(p)) << 24) | (uint32_t(pgm_read_byte(p + 1)) << 16) |
           (uint32_t(pgm_read_byte(p + 2)) << 8) | uint32_t(pgm_read_byte(p + 3));
}

struct Metrics {
    bool built = false;
    uint16_t count = 0;
    int px = 0;
    const uint8_t *table = nullptr; // glyph records, 28 bytes each, sorted by code point
};

Metrics gMetrics[4];

const Metrics &metrics(Font f) {
    Metrics &m = gMetrics[int(f)];
    if (!m.built) {
        const uint8_t *d = fontData(f);
        m.count = uint16_t(readBE32(d));
        m.px = int(readBE32(d + 8));
        m.table = d + 24;
        m.built = true;
    }
    return m;
}

// Binary search by code point; returns xAdvance or -1 when the glyph is missing.
int advanceOf(const Metrics &m, uint32_t cp) {
    int lo = 0, hi = int(m.count) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        const uint8_t *rec = m.table + mid * 28;
        uint32_t u = readBE32(rec);
        if (u == cp) return int(readBE32(rec + 12));
        if (u < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

} // namespace

void useFont(TFT_eSprite &spr, Font f) {
    static std::map<const TFT_eSprite *, Font> loaded;
    auto it = loaded.find(&spr);
    if (it != loaded.end() && it->second == f) return;
    spr.loadFont(fontData(f));
    loaded[&spr] = f;
}

int textWidth(Font f, const std::string &s) {
    const Metrics &m = metrics(f);
    int fallback = advanceOf(m, '?');
    if (fallback < 0) fallback = m.px / 2;
    int w = 0;
    size_t i = 0, n = s.size();
    while (i < n) {
        uint8_t c = uint8_t(s[i]);
        uint32_t cp = c;
        int len = 1;
        if (c >= 0xF0 && i + 3 < n) {
            cp = ((c & 0x07u) << 18) | ((uint8_t(s[i + 1]) & 0x3Fu) << 12) | ((uint8_t(s[i + 2]) & 0x3Fu) << 6) |
                 (uint8_t(s[i + 3]) & 0x3Fu);
            len = 4;
        } else if (c >= 0xE0 && c < 0xF0 && i + 2 < n) {
            cp = ((c & 0x0Fu) << 12) | ((uint8_t(s[i + 1]) & 0x3Fu) << 6) | (uint8_t(s[i + 2]) & 0x3Fu);
            len = 3;
        } else if (c >= 0xC0 && c < 0xE0 && i + 1 < n) {
            cp = ((c & 0x1Fu) << 6) | (uint8_t(s[i + 1]) & 0x3Fu);
            len = 2;
        }
        i += len;
        int a = advanceOf(m, cp);
        w += a >= 0 ? a : fallback;
    }
    return w;
}

} // namespace ui
