#pragma once

#include <cstddef>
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
//
// Dialog sequences inside a tool (a progress bar or a status notice refreshed in a loop) would
// allocate and free the band on every call. Such a dialog renders with `dialog` = true and then calls
// park() instead of releaseBuffers(): a band sprite is kept (a full-screen sprite never is) while the
// heap stays comfortable, and is reused by the next dialog render made within kParkMs. Any other
// render(), a dialog render after kParkMs, or releaseBuffers() frees it first, so menus and screens
// always start from a fresh allocation (full screen again once the tool has returned its RAM).
class Frame {
public:
    static constexpr uint32_t kParkMs = 2000;         // a parked band older than this is not reused
    static constexpr size_t kParkMinFree = 48 * 1024; // free internal heap required to keep a band

    static Frame &get();
    // Draws + pushes, no flicker. False when no sprite could be allocated (nothing drawn: the heap is
    // too short even for a 240x15 band).
    bool render(const std::function<void(Canvas &)> &scene, bool dialog = false);
    // Partial render: only `area` is redrawn and pushed, the rest of the screen keeps its pixels. The
    // scene may draw anything; drawing outside `area` is clipped away.
    bool render(const std::function<void(Canvas &)> &scene, const Rect &area, bool dialog = false);
    void releaseBuffers(); // frees the sprite before a tool runs
    void park();           // end of one dialog call: keeps a band for the next one (see above)
    bool bandMode() const;

private:
    Frame() = default;
    bool ensure(bool dialog);

    TFT_eSprite *spr_ = nullptr;
    int mode_ = 0;         // 0 none, 1 full screen, 2 bands
    int bandH_ = kScreenH; // rows per render pass
    int logged_ = -1;      // last band height written to the log (0 = none; logged once per change)
    bool parked_ = false;  // a band kept by park(), not in use
    uint32_t parkedAt_ = 0;
};

} // namespace ui
