#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ocho {

// Lays items out left to right from x0 with `gap` pixels between them. The first item whose right edge
// would pass xMax, and every item after it, gets x = -1 (dropped).
std::vector<int> packRow(const std::vector<int> &widths, int x0, int gap, int xMax);

// Spreads items over [x0, x1) like CSS `justify-content: space-between`: first item at x0, last item
// ending at x1, equal gaps (the remainder goes to the leftmost gaps). A single item sits at x0. When
// the items do not fit, gaps collapse to 0.
std::vector<int> spreadRow(const std::vector<int> &widths, int x0, int x1);

// Radial gradient step for each pixel of row y (pixels 0..w-1), measured from the pixel centre to the
// focal point (fx, fy): out[x] = floor(distance * steps / radius), capped at steps. steps <= 64.
void radialRow(int y, int w, int fx, int fy, int radius, int steps, uint8_t *out);

// Step thresholds of one (radius, steps) pair. Building them costs 64-bit divisions: build once per
// gradient, then call the radialRow overload below for every row.
struct RadialSteps {
    int steps;        // clamped to 1..64
    uint32_t thr[65]; // squared doubled distance where step k begins
};
RadialSteps radialSteps(int radius, int steps);
// Same result as radialRow for pixels x0..x1-1 of row y only: out[0] is pixel x0.
void radialRow(const RadialSteps &, int y, int x0, int x1, int fx, int fy, uint8_t *out);

// Data zone of an action screen (ui::ActionScreen), between the tool header (rows 0..13) and the hint
// bar (rows 121..134): secondary lines start at kActionLineTop, one every kActionLinePitch rows; an
// optional live graph takes rows kActionGraphTop..kActionDataBottom.
constexpr int kActionLineTop = 62;
constexpr int kActionLinePitch = 12;
constexpr int kActionGraphTop = 95;
constexpr int kActionDataBottom = 119;

// Secondary lines that fit, capped at lineCount (never negative).
int actionRows(int lineCount, bool hasGraph);

} // namespace ocho
