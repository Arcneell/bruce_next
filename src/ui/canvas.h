#pragma once

#include <functional>

class TFT_eSprite;

namespace ui {

constexpr int kScreenW = 240;
constexpr int kScreenH = 135;
constexpr int kBandH = 45;

// Off-screen drawing target. The sprite may hold only a horizontal band of the screen starting at
// screen row oy(): widgets take screen coordinates and draw at (x, y - oy()); the sprite clips the rest.
class Canvas {
public:
    Canvas(TFT_eSprite &spr, int originY);
    TFT_eSprite &spr();
    int oy() const;
    int h() const; // rows held by the sprite
    // True when screen rows [y, y + rows) overlap this canvas; lets widgets skip work in other bands.
    bool hits(int y, int rows) const;

private:
    TFT_eSprite &spr_;
    int oy_;
    int h_;
};

// The single off-screen frame. render() tries a 240x135x16 sprite first and falls back to one reusable
// 240x45 band, replaying the scene once per band. A scene must therefore draw the same picture each
// time it is called within one render(): compute animation state before render(), not inside the scene.
// Call only from the UI (loop) task.
class Frame {
public:
    static Frame &get();
    void render(const std::function<void(Canvas &)> &scene); // draws + pushes, no flicker
    void releaseBuffers();                                   // frees the sprite before a tool runs
    bool bandMode() const;

private:
    Frame() = default;
    bool ensure();

    TFT_eSprite *spr_ = nullptr;
    int mode_ = 0;    // 0 none, 1 full screen, 2 bands
    int logged_ = -1; // last mode written to the log (logged once per change)
};

} // namespace ui
