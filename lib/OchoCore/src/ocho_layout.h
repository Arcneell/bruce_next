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

} // namespace ocho
