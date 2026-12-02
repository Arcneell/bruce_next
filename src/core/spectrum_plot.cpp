#include "spectrum_plot.h"

#include <globals.h>
#include <ocho_core.h>

#include "ui/canvas.h"
#include "ui/fonts.h"
#include "ui/mini_ocho.h"
#include "ui/shell.h"
#include "ui/theme.h"
#include "ui/widgets.h"

// Ocho layout (240x135): tool header 0..13, live trace 16..63 and waterfall 66..89 in a 190 px
// column on the left, the mini-Ocho hunting top-right, frequency ruler ~91..101, status line ~104..118,
// hint bar 121..134.
namespace {
constexpr int kPlotL = 8;
constexpr int kPlotW = 190;
constexpr int kTraceTop = 16;
constexpr int kTraceH = 48;
constexpr int kTraceBot = kTraceTop + kTraceH - 1;
constexpr int kWfTop = 66;
constexpr int kWfRows = 24;
constexpr int kRulerBase = 100;
constexpr int kStatusBase = 115;
constexpr int kOchoX = 202, kOchoY = 18;

constexpr int kZoneTraceY = 14, kZoneTraceH = 52;   // 14..65 (trace + mini-Ocho)
constexpr int kZoneWfY = 66, kZoneWfH = 24;         // 66..89
constexpr int kZoneRulerY = 90, kZoneRulerH = 13;   // 90..102
constexpr int kZoneStatusY = 103, kZoneStatusH = 18; // 103..120

const int kHeatN = 16;
uint16_t gHeat[kHeatN];

uint32_t gRnd = 0x2a3b4c5d;
inline uint32_t rnd() {
    gRnd ^= gRnd << 13;
    gRnd ^= gRnd >> 17;
    gRnd ^= gRnd << 5;
    return gRnd;
}

// Classic SDR colourmap (GQRX / SDR#): noise floor in the panel colour, then blue, cyan, green,
// yellow, red and white at the peak.
void buildSdrHeat() {
    static const uint8_t pos[] = {0, 30, 60, 105, 150, 195, 225, 255};
    static const uint8_t R[] = {0, 0, 0, 0, 40, 235, 235, 255};
    static const uint8_t G[] = {0, 0, 40, 180, 205, 235, 70, 255};
    static const uint8_t B[] = {0, 90, 175, 200, 60, 0, 0, 255};
    const int ns = sizeof(pos);
    gHeat[0] = ui::col::kNightOuter;
    for (int i = 1; i < kHeatN; i++) {
        const int t = i * 255 / (kHeatN - 1);
        int s = 0;
        while (s < ns - 2 && t > pos[s + 1]) s++;
        const int span = pos[s + 1] - pos[s];
        const int f = span ? (t - pos[s]) * 255 / span : 0;
        const int r = R[s] + (R[s + 1] - R[s]) * f / 255;
        const int g = G[s] + (G[s + 1] - G[s]) * f / 255;
        const int b = B[s] + (B[s + 1] - B[s]) * f / 255;
        gHeat[i] = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    }
}

// Tool ramp: night panel -> tool colour -> white.
void buildToolHeat(uint16_t color) {
    for (int i = 0; i < kHeatN; i++) {
        const int t = i * 255 / (kHeatN - 1);
        gHeat[i] = t < 160 ? ocho::lerp565(ui::col::kNightOuter, color, (uint8_t)(t * 255 / 160))
                           : ocho::lerp565(color, ui::col::kWhite, (uint8_t)((t - 160) * 255 / 95));
    }
}

inline void vline(ui::Canvas &c, int x, int y, int h, uint16_t col) {
    if (h > 0) c.spr().drawFastVLine(x, y - c.oy(), h, col);
}
inline void hline(ui::Canvas &c, int x, int y, int w, uint16_t col) {
    if (w > 0) c.spr().drawFastHLine(x, y - c.oy(), w, col);
}
inline void pixel(ui::Canvas &c, int x, int y, uint16_t col) { c.spr().drawPixel(x, y - c.oy(), col); }

ocho::Radio radioFor(ui::ToolId t) {
    switch (t) {
        case ui::ToolId::SubGhz: return ocho::Radio::SubGhz;
        case ui::ToolId::Nrf24: return ocho::Radio::Nrf24;
        case ui::ToolId::Wifi: return ocho::Radio::Wifi;
        case ui::ToolId::Ble: return ocho::Radio::Ble;
        case ui::ToolId::Lora: return ocho::Radio::Lora;
        default: return ocho::Radio::Count;
    }
}

ui::ToolId toolForPlot() {
    const ui::ToolId t = ui::currentTool();
    return t == ui::ToolId::Settings ? ui::ToolId::SubGhz : t;
}
} // namespace

uint16_t SpectrumPlot::alertColor() { return ocho::rgb565(0xff6b6b); }

void SpectrumPlot::buildPalette() {
    _color = ui::tool(toolForPlot()).color;
    _body = ocho::lerp565(ui::col::kNightOuter, _color, 110);
    _bodyHl = ocho::lerp565(ui::col::kNightOuter, _color, 190);
    _peakCol = ocho::lerp565(_color, ui::col::kWhite, 150);
    _grid = ocho::lerp565(ui::col::kNightOuter, _color, 55);
    if (_sdr) buildSdrHeat();
    else buildToolHeat(_color);
}

bool SpectrumPlot::begin(const String &title, bool sdrWaterfall) {
    _sdr = sdrWaterfall;
    _title = title;
    _plotL = kPlotL;
    _plotW = kPlotW;
    buildPalette();

    _wfRows = kWfRows;
    _wf = (uint8_t *)calloc((size_t)_wfRows * _plotW, 1);
    if (!_wf) _wfRows = 0; // degrade to a plot without history rather than fail
    _env = (uint8_t *)calloc(_plotW, 1);
    _peak = (uint8_t *)calloc(_plotW, 1);
    _grass = (uint8_t *)calloc(_plotW, 1);
    if (!_env || !_peak || !_grass) {
        end();
        return false;
    }
    _wfHead = 0;
    _hlL = 1;
    _hlR = 0;
    _alert = false;
    _rulerN = 0;
    _rulerHl = -1;
    _statusText = "";
    _statusAlert = false;
    _ok = true;
    _lastHeader = millis();
    renderZone(0, ui::kScreenH); // whole screen: header, empty plot, hints
    return true;
}

void SpectrumPlot::end() {
    free(_wf);
    free(_env);
    free(_peak);
    free(_grass);
    _wf = _env = _peak = _grass = nullptr;
    _wfRows = 0;
    _ok = false;
    ui::Frame::get().releaseBuffers();
}

void SpectrumPlot::trace(const uint8_t *env, const uint8_t *envPeak, int hlL, int hlR, bool alert) {
    if (!_ok || !env) return;
    memcpy(_env, env, _plotW);
    if (envPeak) memcpy(_peak, envPeak, _plotW);
    else memset(_peak, 0, _plotW);
    for (int i = 0; i < _plotW; i++) _grass[i] = (uint8_t)(rnd() % 3); // animated noise floor
    _hlL = hlL;
    _hlR = hlR;
    _alert = alert;
    if (millis() - _lastHeader >= 10000) { // keep the clock/battery of the header current
        _lastHeader = millis();
        renderZone(0, kZoneTraceY);
    }
    renderZone(kZoneTraceY, kZoneTraceH);
}

void SpectrumPlot::pushRow(const uint8_t *env) {
    if (!_ok || !_wfRows || !_wf || !env) return;
    _wfHead = (_wfHead + 1) % _wfRows;
    memcpy(_wf + (size_t)_wfHead * _plotW, env, _plotW);
    renderZone(kZoneWfY, kZoneWfH);
}

void SpectrumPlot::ruler(const int *cols, const String *labels, int count, int highlight) {
    if (!_ok || !cols || !labels) return;
    _rulerN = count > 8 ? 8 : count;
    for (int i = 0; i < _rulerN; i++) {
        _rulerCols[i] = cols[i];
        _rulerLabels[i] = labels[i];
    }
    _rulerHl = highlight;
    renderZone(kZoneRulerY, kZoneRulerH);
}

void SpectrumPlot::status(const String &text, bool alert) {
    if (!_ok) return;
    _statusText = text;
    _statusAlert = alert;
    renderZone(kZoneStatusY, kZoneStatusH);
}

void SpectrumPlot::renderZone(int zy, int zh) {
    using namespace ui;
    const ToolId tool = toolForPlot();
    const uint32_t ms = millis();
    auto scene = [&](Canvas &c) {
        drawBackground(c, col::kNightInner, col::kNightOuter);
        drawToolHeader(c, tool, _title.c_str());

        // Live trace on a faint panel, dashed reference grid through the empty sky.
        if (c.hits(kTraceTop - 1, kTraceH + 2)) {
            fillRoundRectEx(c, kPlotL - 2, kTraceTop - 1, kPlotW + 4, kTraceH + 2, Radii{4, 4, 4, 4}, _color,
                            _color, 16);
            const uint16_t trace = _alert ? alertColor() : _color;
            const uint16_t bodyHl = _alert ? ocho::lerp565(col::kNightOuter, trace, 190) : _bodyHl;
            const int gy[3] = {kTraceBot - kTraceH / 4, kTraceBot - kTraceH / 2, kTraceBot - (kTraceH * 3) / 4};
            for (int i = 0; i < _plotW; i++) {
                const int x = kPlotL + i;
                int hLive = (int)_env[i] * (kTraceH - 1) / 100;
                if (hLive < _grass[i]) hLive = _grass[i];
                int hPeak = (int)_peak[i] * (kTraceH - 1) / 100;
                if (hPeak < hLive) hPeak = hLive;
                const int yLive = kTraceBot - hLive, yPeak = kTraceBot - hPeak;
                if ((i & 3) == 0)
                    for (int k = 0; k < 3; k++)
                        if (gy[k] < yLive - 1) pixel(c, x, gy[k], _grid);
                if (hPeak > hLive) pixel(c, x, yPeak, _peakCol);
                vline(c, x, yLive + 1, hLive, (i >= _hlL && i <= _hlR) ? bodyHl : _body);
                pixel(c, x, yLive, trace);
            }
        }

        // Waterfall: newest row right under the trace, older rows fall away.
        if (_wfRows && _wf && c.hits(kWfTop, _wfRows)) {
            for (int r = 0; r < _wfRows; r++) {
                const int y = kWfTop + r;
                if (!c.hits(y, 1)) continue;
                const uint8_t *row = _wf + (size_t)((_wfHead - r + 2 * _wfRows) % _wfRows) * _plotW;
                int runStart = 0;
                uint16_t runCol = gHeat[row[0] * (kHeatN - 1) / 100];
                for (int i = 1; i <= _plotW; i++) {
                    const bool last = i == _plotW;
                    const uint16_t cc = last ? runCol : gHeat[row[i] * (kHeatN - 1) / 100];
                    if (last || cc != runCol) {
                        hline(c, kPlotL + runStart, y, i - runStart, runCol);
                        runStart = i;
                        runCol = cc;
                    }
                }
            }
        }

        // Frequency ruler (labels centred on their column, kept inside the plot).
        if (_rulerN && c.hits(kRulerBase - 9, 12)) {
            for (int i = 0; i < _rulerN; i++) {
                const std::string lbl = _rulerLabels[i].c_str();
                const int w = textWidth(Font::S, lbl);
                int tx = kPlotL + _rulerCols[i] - w / 2;
                if (tx < kPlotL) tx = kPlotL;
                if (tx + w > kPlotL + kPlotW) tx = kPlotL + kPlotW - w;
                if (i == _rulerHl) {
                    fillRoundRectEx(c, tx - 3, kRulerBase - 9, w + 6, 12, Radii{3, 3, 3, 3}, _color, _color, 255);
                    drawText(c, Font::S, tx, kRulerBase, lbl, col::kInk);
                } else {
                    drawText(c, Font::S, tx, kRulerBase, lbl, col::kTextDim);
                }
            }
        }

        // Status line, ellipsized to the screen.
        if (_statusText.length() && c.hits(kStatusBase - 10, 14)) {
            auto widthS = [](const std::string &s) { return textWidth(Font::S, s); };
            drawText(c, Font::S, kPlotL, kStatusBase,
                     ocho::ellipsize(_statusText.c_str(), kScreenW - 2 * kPlotL, widthS),
                     _statusAlert ? alertColor() : col::kText);
        }

        drawMiniOcho(c, kOchoX, kOchoY, true, radioFor(tool), ms);
        drawHintBar(c, {{"Esc", "retour", _color}});
    };
    Frame::get().render(scene, Rect{0, zy, kScreenW, zh});
    Frame::get().releaseBuffers();
}
