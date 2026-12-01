// The firmware builds with -Os; radialRow() runs for every background pixel the shell draws, so this
// file is built for speed.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

#include "ocho_layout.h"

namespace ocho {

std::vector<int> packRow(const std::vector<int> &widths, int x0, int gap, int xMax) {
    std::vector<int> xs(widths.size(), -1);
    int x = x0;
    for (size_t i = 0; i < widths.size(); i++) {
        if (x + widths[i] > xMax) break;
        xs[i] = x;
        x += widths[i] + gap;
    }
    return xs;
}

std::vector<int> spreadRow(const std::vector<int> &widths, int x0, int x1) {
    std::vector<int> xs(widths.size(), x0);
    const int n = static_cast<int>(widths.size());
    if (n < 2) return xs;
    int sum = 0;
    for (int w : widths) sum += w;
    int free = x1 - x0 - sum;
    if (free < 0) free = 0;
    const int gap = free / (n - 1);
    int extra = free % (n - 1);
    int x = x0;
    for (int i = 0; i < n; i++) {
        xs[i] = x;
        x += widths[i] + gap;
        if (extra > 0) {
            x++;
            extra--;
        }
    }
    return xs;
}

RadialSteps radialSteps(int radius, int steps) {
    RadialSteps rs{};
    if (steps < 1) steps = 1;
    if (steps > 64) steps = 64;
    if (radius < 1) radius = 1;
    rs.steps = steps;
    // Doubled coordinates: pixel centres are odd integers, so every distance stays integral.
    // thr[k] = (2 * radius * k / steps)^2 is the squared doubled distance where step k begins.
    for (int k = 0; k <= steps; k++) {
        uint64_t d = static_cast<uint64_t>(2 * radius) * static_cast<uint64_t>(k);
        rs.thr[k] = static_cast<uint32_t>(
            (d * d + static_cast<uint64_t>(steps) * steps - 1) / (static_cast<uint64_t>(steps) * steps)
        );
    }
    return rs;
}

void radialRow(const RadialSteps &rs, int y, int x0, int x1, int fx, int fy, uint8_t *out) {
    const int steps = rs.steps;
    const uint32_t *thr = rs.thr;
    const int dy = 2 * y + 1 - 2 * fy;
    const uint32_t dy2 = static_cast<uint32_t>(dy * dy);
    int level = 0;
    for (int x = x0; x < x1; x++) {
        const int dx = 2 * x + 1 - 2 * fx;
        const uint32_t d2 = static_cast<uint32_t>(dx * dx) + dy2;
        // Neighbouring pixels differ by at most a step or two: walk from the previous level.
        while (level < steps && d2 >= thr[level + 1]) level++;
        while (level > 0 && d2 < thr[level]) level--;
        out[x - x0] = static_cast<uint8_t>(level);
    }
}

void radialRow(int y, int w, int fx, int fy, int radius, int steps, uint8_t *out) {
    const RadialSteps rs = radialSteps(radius, steps);
    radialRow(rs, y, 0, w, fx, fy, out);
}

int actionRows(int lineCount, bool hasGraph) {
    if (lineCount <= 0) return 0;
    const int bottom = hasGraph ? kActionGraphTop : kActionDataBottom;
    const int fit = (bottom - kActionLineTop) / kActionLinePitch;
    return lineCount < fit ? lineCount : fit;
}

} // namespace ocho
