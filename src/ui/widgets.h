#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "canvas.h"
#include "fonts.h"
#include "theme.h"

// Shared widgets. Every function takes screen coordinates and draws through the Canvas (y - oy()), so
// it renders identically in full-frame and band mode.
namespace ui {

constexpr int kStatusBarH = 14; // rows 0..13
constexpr int kHintBarY = 121;  // rows 121..134
constexpr int kHintBarH = 14;

void drawBackground(Canvas &, uint16_t inner, uint16_t outer);    // approximated radial gradient
void drawStatusBar(Canvas &, const char *context /* nullable */); // cap, radio chips, time, battery

// A hint whose key holds several space-separated tokens ("S L N") draws one capsule per token; a
// one-letter token that is a tool shortcut takes that tool's colour, any other token takes `color`.
struct Hint {
    const char *key;
    const char *label;
    uint16_t color;
};
void drawHintBar(Canvas &, const std::vector<Hint> &);

// Label (font S) above a 4 px gradient bar; 16 px tall in total.
void drawMeter(Canvas &, int x, int y, int w, const char *label, uint8_t pct, uint16_t c0, uint16_t c1);
// Rounded gradient bubble (2 lines max, ellipsized); see bubbleHeight() for its height.
void drawBubble(
    Canvas &, int x, int y, int w, const std::string &text, uint16_t c0, uint16_t c1, uint16_t txt,
    Font f = Font::M
);
int bubbleHeight(int w, const std::string &text, Font f = Font::M);
// Round icon of `size` px centred on (cx, cy). filled: solid disc + dark glyph; otherwise translucent
// disc + coloured glyph. dimmed: greyed (tool unavailable). alpha fades the whole icon (tools ring).
void drawToolIcon(Canvas &, ToolId, int cx, int cy, int size, bool filled, bool dimmed, uint8_t alpha = 255);

// Header of a tool screen, in place of the status bar (rows 0..13): the tool's icon and name in its
// colour, "› title" (omitted when empty), then the time and battery on the right.
void drawToolHeader(Canvas &, ToolId, const std::string &title);

// --- Building blocks ---

// UTF-8 text with its baseline at `baseline`; antialiased against what is already drawn.
void drawText(Canvas &, Font, int x, int baseline, const std::string &, uint16_t color);
// Key capsule (font S) whose top-left is (x, y), 12 px tall; returns its width.
int drawKeyCap(Canvas &, int x, int y, const char *key, uint16_t color);
int keyCapWidth(const char *key);

struct Radii {
    uint8_t tl, tr, br, bl;
};
// Antialiased rounded rectangle filled with a horizontal gradient c0 -> c1 (c0 == c1: solid) at
// opacity `alpha` over what is already drawn.
void fillRoundRectEx(
    Canvas &, int x, int y, int w, int h, Radii r, uint16_t c0, uint16_t c1, uint8_t alpha = 255
);
// 1 px antialiased outline of the same rounded rectangle (radius r on every corner).
void strokeRoundRectEx(Canvas &, int x, int y, int w, int h, uint8_t r, uint16_t color, uint8_t alpha = 255);
// Antialiased segment with round ends, `width` px wide, blended at opacity `alpha` over what is already
// drawn (screen coordinates, clipped to the canvas clip).
void drawLineEx(
    Canvas &, float ax, float ay, float bx, float by, float width, uint16_t color, uint8_t alpha = 255
);

} // namespace ui
