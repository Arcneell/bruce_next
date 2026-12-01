#pragma once

#include <cstdint>
#include <vector>

namespace ocho {

enum class Dir { Up, Down, Left, Right };

// Tile-grid move. Left/Right step circularly over `count`; Up/Down jump by `cols`, wrapping within the
// column. A target past the end of a short last row lands on the last element.
int tileMove(int idx, Dir d, int count, int cols);

// Minimal first visible row keeping `sel` on screen.
int scrollFirstRow(int sel, int firstRow, int visibleRows, int cols);
// Minimal first visible item keeping `sel` on screen.
int listFirst(int sel, int first, int visible, int count);

struct ArcSlot {
    float x, y, size;
    uint8_t alpha;
};
// Slot on the tools ring; `offset` is relative to the selection (fractional while animating).
ArcSlot arcSlot(float offset);

struct Band {
    int y, h;
};
// Splits [0, screenH) into horizontal bands of at most bandH rows.
std::vector<Band> frameBands(int screenH, int bandH);

} // namespace ocho
