#include "ocho_nav.h"

#include <algorithm>
#include <cmath>

namespace ocho {

int tileMove(int idx, Dir d, int count, int cols) {
    if (count <= 0) return 0;
    if (cols < 1) cols = 1;
    switch (d) {
        case Dir::Left: return (idx - 1 + count) % count;
        case Dir::Right: return (idx + 1) % count;
        case Dir::Down: {
            int t = idx + cols;
            if (t < count) return t;
            int lastRow = (count - 1) / cols;
            if (idx / cols == lastRow) return idx % cols; // wrap to top of column
            return count - 1;                             // short last row
        }
        case Dir::Up: {
            int t = idx - cols;
            if (t >= 0) return t;
            int rows = (count + cols - 1) / cols;
            t = idx % cols + (rows - 1) * cols; // bottom of column
            return t < count ? t : count - 1;
        }
    }
    return idx;
}

int scrollFirstRow(int sel, int firstRow, int visibleRows, int cols) {
    if (cols < 1) cols = 1;
    int row = sel / cols;
    if (row < firstRow) return row;
    if (row >= firstRow + visibleRows) return row - visibleRows + 1;
    return firstRow;
}

int listFirst(int sel, int first, int visible, int count) {
    if (sel < first) first = sel;
    else if (sel >= first + visible) first = sel - visible + 1;
    int maxFirst = std::max(0, count - visible);
    return std::min(std::max(first, 0), maxFirst);
}

ArcSlot arcSlot(float offset) {
    const float cx = 120.0f, cy = 172.0f, r = 118.0f, step = 0.38f;
    float a = std::fabs(offset);
    float ang = offset * step;
    ArcSlot s;
    s.x = cx + r * std::sin(ang);
    s.y = cy - r * std::cos(ang);
    s.size = a <= 2.0f ? 30.0f - 6.0f * a : 18.0f;
    float al;
    if (a <= 3.0f) al = 255.0f + (70.0f - 255.0f) * (a / 3.0f);
    else if (a <= 3.5f) al = 70.0f;
    else al = 0.0f;
    s.alpha = (uint8_t)(al + 0.5f);
    return s;
}

std::vector<Band> frameBands(int screenH, int bandH) {
    std::vector<Band> v;
    if (bandH < 1) bandH = 1;
    for (int y = 0; y < screenH; y += bandH) v.push_back({y, std::min(bandH, screenH - y)});
    return v;
}

} // namespace ocho
