#include "screen.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <ocho_core.h>

#include <globals.h>

#include "canvas.h"
#include "fonts.h"
#include "mini_ocho.h"
#include "shell.h"

namespace ui {

namespace {

constexpr int kPad = 8;
constexpr int kRight = kScreenW - kPad;          // right edge of the lines and the graph
constexpr int kOchoX = kScreenW - 6 - kMiniOchoSize; // mini-Ocho, top-right of the data zone
constexpr int kOchoY = kStatusBarH + 3;
constexpr int kTopTextW = kOchoX - kPad - 4; // context and key value stop before the mini-Ocho
constexpr int kContextBaseline = 28;
constexpr int kValueBaseline = 54;
constexpr int kAnimMs = 100;

constexpr Rect kDataArea{0, kStatusBarH, kScreenW, kHintBarY - kStatusBarH};
constexpr Rect kOchoArea{kOchoX - 2, kOchoY - 2, kMiniOchoSize + 4, kMiniOchoSize + 4};

int widthS(const std::string &s) { return textWidth(Font::S, s); }
int widthXL(const std::string &s) { return textWidth(Font::XL, s); }

ocho::Radio radioOf(ToolId t) {
    switch (t) {
        case ToolId::SubGhz: return ocho::Radio::SubGhz;
        case ToolId::Nrf24: return ocho::Radio::Nrf24;
        case ToolId::Lora: return ocho::Radio::Lora;
        case ToolId::Gps: return ocho::Radio::Gps;
        case ToolId::Wifi: return ocho::Radio::Wifi;
        case ToolId::Ble: return ocho::Radio::Ble;
        case ToolId::Ir: return ocho::Radio::Ir;
        case ToolId::BadUsb: return ocho::Radio::BadUsb;
        default: return ocho::Radio::Count; // Réglages: no plug lights up
    }
}

void drawGraph(Canvas &c, const std::vector<uint8_t> &bars, uint16_t color) {
    const int x0 = kPad, y0 = ocho::kActionGraphTop, w = kRight - kPad, h = ocho::kActionDataBottom - y0;
    if (!c.hits(y0, h)) return;
    fillRoundRectEx(c, x0, y0, w, h, Radii{4, 4, 4, 4}, color, color, 28);
    const int n = static_cast<int>(bars.size());
    if (n <= 0) return;
    const int inner = w - 4;
    const int barW = inner / n > 1 ? inner / n : 1;
    const int used = barW * (n < inner ? n : inner);
    int x = x0 + 2 + (inner - used) / 2;
    TFT_eSprite &s = c.spr();
    for (int i = 0; i < n && x < x0 + w - 2; i++, x += barW) {
        const int v = bars[i] > 100 ? 100 : bars[i];
        const int bh = (h - 4) * v / 100;
        if (bh <= 0) continue;
        const int by = y0 + h - 2 - bh;
        const uint16_t c1 = ocho::lerp565(color, col::kWhite, static_cast<uint8_t>(v));
        s.fillRect(x, by - c.oy(), barW > 2 ? barW - 1 : barW, bh, c1);
    }
}

} // namespace

ActionScreen::ActionScreen(ToolId tool, const std::string &title)
    : tool_(tool), title_(title), keyColor_(ui::tool(tool).color),
      hints_{{"Esc", "retour", ui::tool(tool).color}} {}

void ActionScreen::setTitle(const std::string &title) { title_ = title; }
void ActionScreen::setContext(const std::string &context) { context_ = context; }
void ActionScreen::setKeyValue(const std::string &value) { value_ = value; }
void ActionScreen::setKeyColor(uint16_t color) { keyColor_ = color; }
void ActionScreen::clearLines() { lines_.clear(); }
void ActionScreen::addLine(const std::string &label, const std::string &value) {
    lines_.push_back({label, value});
}
void ActionScreen::setLine(int index, const std::string &label, const std::string &value) {
    if (index < 0) return;
    if (index >= static_cast<int>(lines_.size())) lines_.resize(index + 1);
    lines_[index] = {label, value};
}
void ActionScreen::setGraph(const std::vector<uint8_t> &bars) { graph_ = bars; }
void ActionScreen::setHunting(bool on) { hunting_ = on; }
void ActionScreen::setHints(const std::vector<Hint> &hints) { hints_ = hints; }

void ActionScreen::scene(Canvas &c, uint32_t ms) const {
    const uint16_t color = ui::tool(tool_).color;
    drawBackground(c, col::kNightInner, col::kNightOuter);
    drawToolHeader(c, tool_, title_);

    if (!context_.empty() && c.hits(kContextBaseline - 11, 14))
        drawText(c, Font::S, kPad, kContextBaseline, ocho::ellipsize(context_, kTopTextW, widthS), col::kTextDim);
    if (!value_.empty() && c.hits(kValueBaseline - 22, 28))
        drawText(c, Font::XL, kPad, kValueBaseline, ocho::ellipsize(value_, kTopTextW, widthXL), keyColor_);

    const bool graph = !graph_.empty();
    const int rows = ocho::actionRows(static_cast<int>(lines_.size()), graph);
    for (int i = 0; i < rows; i++) {
        const int top = ocho::kActionLineTop + i * ocho::kActionLinePitch;
        if (!c.hits(top, ocho::kActionLinePitch)) continue;
        const int baseline = top + 10;
        const std::string value = ocho::ellipsize(lines_[i].value, (kRight - kPad) / 2, widthS);
        const int vw = widthS(value);
        drawText(c, Font::S, kRight - vw, baseline, value, col::kText);
        const int labelW = kRight - vw - 6 - kPad;
        if (labelW > 12)
            drawText(c, Font::S, kPad, baseline, ocho::ellipsize(lines_[i].label, labelW, widthS), col::kTextDim);
    }
    if (graph) drawGraph(c, graph_, color);

    drawMiniOcho(c, kOchoX, kOchoY, hunting_, radioOf(tool_), ms);
    drawHintBar(c, hints_);
}

void ActionScreen::render() {
    const uint32_t ms = millis();
    lastAnim_ = ms;
    Frame::get().render([&](Canvas &c) { scene(c, ms); });
    Frame::get().releaseBuffers();
}

void ActionScreen::renderValue() {
    const uint32_t ms = millis();
    lastAnim_ = ms;
    Frame::get().render([&](Canvas &c) { scene(c, ms); }, kDataArea);
    Frame::get().releaseBuffers();
}

void ActionScreen::animate() {
    const uint32_t ms = millis();
    if (ms - lastAnim_ < kAnimMs) return;
    lastAnim_ = ms;
    Frame::get().render([&](Canvas &c) { scene(c, ms); }, kOchoArea);
    Frame::get().releaseBuffers();
}

// --- PlotScreen ------------------------------------------------------------------------------------

namespace plot {
void panel(Canvas &c, const Rect &r, uint16_t color) {
    if (c.hits(r.y, r.h)) fillRoundRectEx(c, r.x - 2, r.y - 1, r.w + 4, r.h + 2, Radii{4, 4, 4, 4}, color, color, 16);
}
void vline(Canvas &c, int x, int y, int h, uint16_t color) {
    if (h > 0 && c.hits(y, h)) c.spr().drawFastVLine(x, y - c.oy(), h, color);
}
void hline(Canvas &c, int x, int y, int w, uint16_t color) {
    if (w > 0 && c.hits(y, 1)) c.spr().drawFastHLine(x, y - c.oy(), w, color);
}
void line(Canvas &c, int x0, int y0, int x1, int y1, uint16_t color) {
    const int top = y0 < y1 ? y0 : y1, h = (y0 < y1 ? y1 - y0 : y0 - y1) + 1;
    if (c.hits(top, h)) c.spr().drawLine(x0, y0 - c.oy(), x1, y1 - c.oy(), color);
}
void fill(Canvas &c, int x, int y, int w, int h, uint16_t color) {
    if (w > 0 && h > 0 && c.hits(y, h)) c.spr().fillRect(x, y - c.oy(), w, h, color);
}
} // namespace plot

namespace {
constexpr int kPlotInfoBaseline = 27;
constexpr int kPlotValueBaseline = 46;
constexpr int kPlotFooterBaseline = 117;
constexpr uint32_t kHeaderRefreshMs = 10000;
} // namespace

PlotScreen::PlotScreen(ToolId tool, const std::string &title)
    : tool_(tool), title_(title), valueColor_(ui::tool(tool).color),
      hints_{{"Esc", "retour", ui::tool(tool).color}} {}

uint16_t PlotScreen::color() const { return ui::tool(tool_).color; }

void PlotScreen::scene(Canvas &c, uint32_t ms) {
    const uint16_t col = color();
    auto widthS = [](const std::string &s) { return textWidth(Font::S, s); };
    auto widthL = [](const std::string &s) { return textWidth(Font::L, s); };
    drawBackground(c, col::kNightInner, col::kNightOuter);
    drawToolHeader(c, tool_, title_);
    if (!info_.empty() && c.hits(kPlotInfoBaseline - 10, 13))
        drawText(c, Font::S, kPad, kPlotInfoBaseline, ocho::ellipsize(info_, kTopTextW, widthS), col::kTextDim);
    if (!value_.empty() && c.hits(kPlotValueBaseline - 14, 18))
        drawText(c, Font::L, kPad, kPlotValueBaseline, ocho::ellipsize(value_, kTopTextW, widthL), valueColor_);
    plot::panel(c, kPlot, col);
    if (drawer_) drawer_(c, kPlot);
    if (!footer_.empty() && c.hits(kPlotFooterBaseline - 10, 13))
        drawText(c, Font::S, kPad, kPlotFooterBaseline, ocho::ellipsize(footer_, kScreenW - 2 * kPad, widthS),
                 col::kTextDim);
    drawMiniOcho(c, kOchoX, kOchoY, true, radioOf(tool_), ms);
    drawHintBar(c, hints_);
}

void PlotScreen::zone(const Rect &r) {
    const uint32_t ms = millis();
    // Keep the header clock/battery current on long sessions.
    if (ms - lastHeader_ >= kHeaderRefreshMs && r.y > 0) {
        lastHeader_ = ms;
        Frame::get().render([&](Canvas &c) { scene(c, ms); }, Rect{0, 0, kScreenW, kStatusBarH});
    }
    Frame::get().render([&](Canvas &c) { scene(c, ms); }, r);
    Frame::get().releaseBuffers();
}

void PlotScreen::render() {
    lastHeader_ = millis();
    zone(Rect{0, 0, kScreenW, kScreenH});
}

void PlotScreen::renderBody() { zone(Rect{0, kStatusBarH, kScreenW, kHintBarY - kStatusBarH}); }

void PlotScreen::renderPlot() {
    zone(Rect{0, kPlot.y - 2, kScreenW, kHintBarY - (kPlot.y - 2)});
}

void showInfo(ToolId toolId, const std::string &title, const std::string &body, bool waitKey) {
    const uint16_t color = ui::tool(toolId).color;
    auto widthS = [](const std::string &s) { return textWidth(Font::S, s); };
    // Wrap each paragraph to the text column (clear of the mini-Ocho's top-right corner).
    std::vector<std::string> lines;
    size_t p = 0;
    while (p <= body.size()) {
        const size_t nl = body.find("\n\n", p);
        const std::string para = body.substr(p, nl == std::string::npos ? std::string::npos : nl - p);
        for (const std::string &l : ocho::wrap(para, kScreenW - 2 * kPad, 40, widthS)) lines.push_back(l);
        if (nl == std::string::npos) break;
        lines.push_back(""); // blank line between paragraphs
        p = nl + 2;
    }
    constexpr int kInfoLineH = 13;
    auto draw = [&](Canvas &c) {
        drawBackground(c, col::kNightInner, col::kNightOuter);
        drawToolHeader(c, toolId, title);
        drawMiniOcho(c, kOchoX, kOchoY, false, radioOf(toolId), millis());
        int y = kStatusBarH + 6 + ui::fontAscent(Font::S);
        for (const std::string &l : lines) {
            if (c.hits(y - ui::fontAscent(Font::S), kInfoLineH)) drawText(c, Font::S, kPad, y, l, col::kText);
            y += kInfoLineH;
        }
        drawHintBar(c, {{"Esc", "fermer", color}});
    };
    Frame::get().render(draw);
    Frame::get().releaseBuffers();
    if (!waitKey) return;
    flushInput();
    while (!check(AnyKeyPress)) vTaskDelay(pdMS_TO_TICKS(5));
    flushInput();
}

} // namespace ui
