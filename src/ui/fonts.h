#pragma once
#include <cstdint>
#include <string>

namespace ui {

// Antialiased JetBrains Mono (Latin-1 + a few symbols), VLW smooth fonts embedded in flash.
enum class Font { S, M, L, XL };

// One glyph of a VLW font, read straight from the embedded array (no TFT_eSPI font loading).
struct Glyph {
    int w, h;            // bitmap size
    int advance;         // cursor advance
    int dy, dx;          // bitmap top above the baseline, bitmap left from the cursor
    const uint8_t *bits; // w * h alpha bytes, row by row (flash)
};
// False when the font has no glyph for `cp`.
bool findGlyph(Font f, uint32_t cp, Glyph &g);
int fontAscent(Font f);     // TFT_eSPI gFont.ascent (= maxAscent)
int fontSpaceWidth(Font f); // TFT_eSPI gFont.spaceWidth

// Pixel width of a UTF-8 string, computed from the embedded font metrics (no sprite required).
int textWidth(Font f, const std::string &s);

} // namespace ui
