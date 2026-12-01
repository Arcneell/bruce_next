#pragma once

#include <cstdint>
#include <functional>
#include <ocho_color.h>

class TFT_eSprite;

namespace ui {

constexpr int kScreenW = 240;
constexpr int kScreenH = 135;
constexpr int kBandH = 45;
constexpr int kThinBandH = 15; // band fallback when even 240x45 cannot be allocated

// Screen rectangle.
struct Rect {
    int x, y, w, h;
};

// Off-screen drawing target. The sprite may hold only a horizontal band of the screen starting at
// screen row oy(): widgets take screen coordinates and draw at (x, y - oy()); the sprite clips the rest.
// clip() is the screen area actually redrawn (the whole band, or part of it for a partial render):
// pixels outside it are discarded, so widgets may use it to skip work.
class Canvas {
public:
    Canvas(TFT_eSprite &spr, int originY);
    Canvas(TFT_eSprite &spr, int originY, const Rect &clip);
    TFT_eSprite &spr();
    int oy() const;
    int h() const; // rows held by the sprite
    const Rect &clip() const;
    // True when screen rows [y, y + rows) overlap the clip; lets widgets skip work in other bands.
    bool hits(int y, int rows) const;
    // Direct access to the sprite pixels of screen row y: RGB565 with its two bytes swapped, as
    // TFT_eSprite stores them (see swap565). Nothing is clipped: callers stay inside clip().
    uint16_t *row(int y) const { return img_ + (y - oy_) * stride_; }

private:
    TFT_eSprite &spr_;
    int oy_;
    int h_;
    Rect clip_;
    uint16_t *img_;
    int stride_;
};

// RGB565 <-> the byte order of the sprite buffer.
inline uint16_t swap565(uint16_t c) { return static_cast<uint16_t>(c >> 8 | c << 8); }

// Screen pixel (x, y), which must lie inside the canvas clip: set to `color` (a == 255) or blended
// over what is already drawn (ocho::lerp565); a == 0 leaves it untouched.
inline void blendAt(const Canvas &c, int x, int y, uint16_t color, uint8_t a) {
    if (a == 0) return;
    uint16_t &p = c.row(y)[x];
    p = swap565(a == 255 ? color : ocho::lerp565(swap565(p), color, a));
}

// The single off-screen frame. render() tries a 240x135x16 sprite first (only when the largest free
// block leaves a 32 KB margin after it) and falls back to one reusable 240x45 band (240x15 when the
// heap is short), replaying the scene once per band. A scene must therefore draw the same picture each
// time it is called within one render(): compute animation state before render(), not inside the scene.
// Call only from the UI (loop) task.
class Frame {
public:
    static Frame &get();
    // Draws + pushes, no flicker. False when no sprite could be allocated (nothing drawn: the heap is
    // too short even for a 240x15 band).
    bool render(const std::function<void(Canvas &)> &scene);
    // Partial render: only `area` is redrawn and pushed, the rest of the screen keeps its pixels. The
    // scene may draw anything; drawing outside `area` is clipped away.
    bool render(const std::function<void(Canvas &)> &scene, const Rect &area);
    void releaseBuffers(); // frees the sprite before a tool runs
    // Screen capture over serial (see canvas.cpp)
    bool bandMode() const;

private:
    Frame() = default;
    bool ensure();

    TFT_eSprite *spr_ = nullptr;
    int mode_ = 0;         // 0 none, 1 full screen, 2 bands
    int bandH_ = kScreenH; // rows per render pass
    int logged_ = -1;      // last band height written to the log (0 = none; logged once per change)
};

// Turns serial screen capture on/off (PC verification; see canvas.cpp). While on, every Frame band is
// streamed as base64 RGB565 with its screen offset.
void frameSetCapture(bool on);

} // namespace ui
