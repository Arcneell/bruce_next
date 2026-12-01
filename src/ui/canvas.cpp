#include "canvas.h"

#include <TFT_eSPI.h>
#include <algorithm>
#include <esp_heap_caps.h>
#include <globals.h>

namespace ui {

Canvas::Canvas(TFT_eSprite &spr, int originY)
    : Canvas(spr, originY, Rect{0, originY, kScreenW, spr.height()}) {}

// The Frame sprite is 16-bit and never rotated: row r starts at pixel r * width().
Canvas::Canvas(TFT_eSprite &spr, int originY, const Rect &clip)
    : spr_(spr), oy_(originY), h_(spr.height()), clip_(clip),
      img_(static_cast<uint16_t *>(spr.getPointer())), stride_(spr.width()) {}

TFT_eSprite &Canvas::spr() { return spr_; }

int Canvas::oy() const { return oy_; }

int Canvas::h() const { return h_; }

const Rect &Canvas::clip() const { return clip_; }

bool Canvas::hits(int y, int rows) const { return y < clip_.y + clip_.h && y + rows > clip_.y; }

Frame &Frame::get() {
    static Frame frame;
    return frame;
}

bool Frame::ensure(bool dialog) {
    if (parked_) {
        parked_ = false;
        if (dialog && millis() - parkedAt_ < kParkMs) return true; // the kept band (mode_ == 2)
        releaseBuffers();
    }
    if (mode_ != 0) return true;
    if (!spr_) {
        spr_ = new TFT_eSprite(tft.native());
        spr_->setColorDepth(16);
    }
    const size_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    // The full-screen sprite (64800 B) only when a 32 KB block would still be left for the rest of
    // the firmware; otherwise straight to bands. Inside a tool the last resort is a thin band (7 KB).
    constexpr size_t kFullBytes = size_t(kScreenW) * kScreenH * 2;
    constexpr size_t kFullMargin = 32768;
    if (largest >= kFullBytes + kFullMargin && spr_->createSprite(kScreenW, kScreenH)) {
        mode_ = 1;
        bandH_ = kScreenH;
    } else if (spr_->createSprite(kScreenW, kBandH)) {
        mode_ = 2;
        bandH_ = kBandH;
    } else if (spr_->createSprite(kScreenW, kThinBandH)) {
        mode_ = 2;
        bandH_ = kThinBandH;
    }

    const int logKey = mode_ == 0 ? 0 : bandH_;
    if (logKey != logged_) {
        logged_ = logKey;
        if (mode_ == 1) Serial.printf("[ui] Frame: plein écran 240x135 (bloc libre max %u o)\n", largest);
        else if (mode_ == 2)
            Serial.printf("[ui] Frame: bandes 240x%d (bloc libre max %u o)\n", bandH_, largest);
        else Serial.printf("[ui] Frame: allocation impossible (bloc libre max %u o)\n", largest);
    }
    if (mode_ == 0) return false;
    // Text must never wrap: in band mode a line drawn above the band would wrap back to row 0.
    spr_->setTextWrap(false, false);
    return true;
}

bool Frame::render(const std::function<void(Canvas &)> &scene, bool dialog) {
    return render(scene, Rect{0, 0, kScreenW, kScreenH}, dialog);
}

bool Frame::render(const std::function<void(Canvas &)> &scene, const Rect &area, bool dialog) {
    // Clip the area to the screen.
    const int x0 = std::max(area.x, 0), y0 = std::max(area.y, 0);
    const int x1 = std::min(area.x + area.w, kScreenW), y1 = std::min(area.y + area.h, kScreenH);
    if (x0 >= x1 || y0 >= y1) return true;
    if (!ensure(dialog)) return false;
    const bool full = x0 == 0 && x1 == kScreenW;
    // Full screen sprite: one pass. Bands: as many passes as needed, each band starting where the
    // previous one ended (a whole-screen render gives the 0 / 45 / 90 bands).
    const int bandH = bandH_;
    for (int by = y0; by < y1; by += bandH) {
        const int rows = std::min(bandH, y1 - by);
        const int origin = mode_ == 1 ? 0 : by;
        const int sy = by - origin; // first sprite row of this pass
        Canvas c(*spr_, origin, Rect{x0, by, x1 - x0, rows});
        // The viewport makes the sprite discard every pixel outside the area (coordinates unchanged).
        if (!full || rows != spr_->height()) spr_->setViewport(x0, sy, x1 - x0, rows, false);
        spr_->fillSprite(TFT_BLACK);
        scene(c);
        spr_->resetViewport();
        spr_->pushSprite(x0, by, x0, sy, x1 - x0, rows);
    }
    return true;
}

void Frame::releaseBuffers() {
    parked_ = false;
    if (!spr_) return;
    spr_->unloadFont();
    spr_->deleteSprite();
    mode_ = 0;
}

void Frame::park() {
    if (mode_ == 2 && heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL) >= kParkMinFree) {
        parked_ = true;
        parkedAt_ = millis();
        return;
    }
    releaseBuffers();
}

bool Frame::bandMode() const { return mode_ == 2; }

} // namespace ui
