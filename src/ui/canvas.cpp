#include "canvas.h"

#include <TFT_eSPI.h>
#include <esp_heap_caps.h>
#include <globals.h>
#include <ocho_core.h>

namespace ui {

Canvas::Canvas(TFT_eSprite &spr, int originY) : spr_(spr), oy_(originY), h_(spr.height()) {}

TFT_eSprite &Canvas::spr() { return spr_; }

int Canvas::oy() const { return oy_; }

int Canvas::h() const { return h_; }

bool Canvas::hits(int y, int rows) const { return y < oy_ + h_ && y + rows > oy_; }

Frame &Frame::get() {
    static Frame frame;
    return frame;
}

bool Frame::ensure() {
    if (mode_ != 0) return true;
    if (!spr_) {
        spr_ = new TFT_eSprite(tft.native());
        spr_->setColorDepth(16);
    }
    const size_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    if (spr_->createSprite(kScreenW, kScreenH)) mode_ = 1;
    else if (spr_->createSprite(kScreenW, kBandH)) mode_ = 2;

    if (mode_ != logged_) {
        logged_ = mode_;
        if (mode_ == 1) Serial.printf("[ui] Frame: plein écran 240x135 (bloc libre max %u o)\n", largest);
        else if (mode_ == 2)
            Serial.printf("[ui] Frame: bandes 240x%d (bloc libre max %u o)\n", kBandH, largest);
        else Serial.printf("[ui] Frame: allocation impossible (bloc libre max %u o)\n", largest);
    }
    if (mode_ == 0) return false;
    // Text must never wrap: in band mode a line drawn above the band would wrap back to row 0.
    spr_->setTextWrap(false, false);
    return true;
}

void Frame::render(const std::function<void(Canvas &)> &scene) {
    if (!ensure()) return;
    if (mode_ == 1) {
        Canvas c(*spr_, 0);
        spr_->fillSprite(TFT_BLACK);
        scene(c);
        spr_->pushSprite(0, 0);
        return;
    }
    for (const ocho::Band &b : ocho::frameBands(kScreenH, kBandH)) {
        Canvas c(*spr_, b.y);
        spr_->fillSprite(TFT_BLACK);
        scene(c);
        spr_->pushSprite(0, b.y, 0, 0, kScreenW, b.h);
    }
}

void Frame::releaseBuffers() {
    if (!spr_) return;
    spr_->unloadFont();
    spr_->deleteSprite();
    mode_ = 0;
}

bool Frame::bandMode() const { return mode_ == 2; }

} // namespace ui
