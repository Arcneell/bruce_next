#include "canvas.h"

#include <TFT_eSPI.h>
#include <algorithm>
#include <esp_heap_caps.h>
#include <globals.h>

namespace ui {

// --- Screen capture over serial (PC verification) ----------------------------------------------------
// The ST7789 is wired write-only (TFT_MISO = -1), so the panel can't be read back. Instead, while
// capture is on, every band Frame pushes is also streamed as base64 RGB565 with its screen offset; a PC
// script (tools/serial_screenshot.py) reassembles the 240x135 image. Only Frame-rendered pixels are
// captured (that is exactly the Ocho UI: home, menus, dialogs, ActionScreen).
namespace {
bool gCapture = false;
const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

void streamBand(const uint16_t *buf, int firstRow, int x0, int w, int rows, int screenY) {
    Serial.printf("#SHOT %d %d %d %d\n", x0, screenY, w, rows);
    uint8_t trio[3];
    int n = 0;
    char out[4];
    auto flush3 = [&](int count) {
        out[0] = kB64[trio[0] >> 2];
        out[1] = kB64[((trio[0] & 3) << 4) | (count > 1 ? trio[1] >> 4 : 0)];
        out[2] = count > 1 ? kB64[((trio[1] & 15) << 2) | (count > 2 ? trio[2] >> 6 : 0)] : '=';
        out[3] = count > 2 ? kB64[trio[2] & 63] : '=';
        Serial.write((const uint8_t *)out, 4);
    };
    for (int r = 0; r < rows; r++) {
        const uint16_t *row = buf + (firstRow + r) * kScreenW + x0;
        for (int c = 0; c < w; c++) {
            const uint16_t px = row[c];
            const uint8_t bytes[2] = {(uint8_t)(px >> 8), (uint8_t)(px & 0xFF)};
            for (int k = 0; k < 2; k++) {
                trio[n++] = bytes[k];
                if (n == 3) {
                    flush3(3);
                    n = 0;
                }
            }
        }
    }
    if (n > 0) flush3(n);
    Serial.print("\n#END\n");
}
} // namespace

void frameSetCapture(bool on) { gCapture = on; }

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

bool Frame::ensure() {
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

bool Frame::render(const std::function<void(Canvas &)> &scene) {
    return render(scene, Rect{0, 0, kScreenW, kScreenH});
}

bool Frame::render(const std::function<void(Canvas &)> &scene, const Rect &area) {
    // Clip the area to the screen.
    const int x0 = std::max(area.x, 0), y0 = std::max(area.y, 0);
    const int x1 = std::min(area.x + area.w, kScreenW), y1 = std::min(area.y + area.h, kScreenH);
    if (x0 >= x1 || y0 >= y1) return true;
    if (!ensure()) return false;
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
        if (gCapture)
            streamBand(static_cast<uint16_t *>(spr_->getPointer()), sy, x0, x1 - x0, rows, by);
    }
    return true;
}

void Frame::releaseBuffers() {
    if (!spr_) return;
    spr_->unloadFont();
    spr_->deleteSprite();
    mode_ = 0;
}


bool Frame::bandMode() const { return mode_ == 2; }

} // namespace ui
