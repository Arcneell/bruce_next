#include "core/utils.h"
#include "rf_spectrum.h"
#include "core/display.h"
#include "protocols/rf_config.h"
#include "protocols/rf_decoder.h"
#include "rf_utils.h"
#include "structs.h"
#include "ui/fonts.h"
#include "ui/screen.h"
#include "ui/theme.h"
#include <cmath>
#include <ocho_core.h>
#include <vector>

#define TIME_DIVIDER (224 / 10) // us per pixel of the logic trace

// Live screens of this file, on the Ocho plot frame (ui/screen.h). The drawers below take their data
// explicitly, so the radio loops and the synthetic previews (`ui preview ...`) paint with the same code.
// Their data must not change during one render (a drawer runs once per Frame band).
namespace {

String freqLabel() { return frNum(bruceConfigPins.rfFreq, 2) + " MHz"; }

uint16_t gridOf(uint16_t col) { return ocho::lerp565(ui::col::kNightOuter, col, 70); }

// --- Pulse spectrum: pulse widths centred on the mid line --------------------------------------------
std::vector<int> gPulses; // magnitudes of the last capture

void drawPulses(ui::Canvas &c, const ui::Rect &r, uint16_t col) {
    const uint16_t grid = gridOf(col);
    const int mid = r.y + r.h / 2;
    ui::plot::hline(c, r.x, mid, r.w, grid);
    for (int i = 1; i < 4; i++) ui::plot::vline(c, r.x + i * r.w / 4, r.y, r.h, grid);
    const int n = (int)gPulses.size();
    for (int i = 0; i < n; i++) {
        const int x = r.x + (n > 1 ? i * (r.w - 1) / (n - 1) : 0);
        int h = gPulses[i] * r.h / SIGNAL_STRENGTH_THRESHOLD;
        if (h > r.h) h = r.h;
        if (h < 1) h = 1;
        ui::plot::vline(c, x, mid - h / 2, h, col);
    }
}

void setupPulseScreen(ui::PlotScreen &s) {
    s.setValue(freqLabel().c_str());
    s.setInfo("impulsions reçues");
    s.setHints({{"OK", "fréquence", ui::col::kYellow}, {"Esc", "retour", s.color()}});
    s.setDrawer([&s](ui::Canvas &c, const ui::Rect &r) { drawPulses(c, r, s.color()); });
}

// --- Logic trace (square wave) -----------------------------------------------------------------------
constexpr int kLogicGutter = 10; // "1" / "0" rail labels
constexpr int kLogicDiv = 10;

struct LogicState {
    const std::vector<int> *capture;
    int scrollPx, totalPx;
};

int logicDrawW() { return ui::PlotScreen::kPlot.w - kLogicGutter; }

int logicDurPx(int us) {
    if (us < 0) us = -us;
    if (us > 20000) us = 20000;
    return us / TIME_DIVIDER;
}

void drawLogic(ui::Canvas &c, const ui::Rect &r, const LogicState &st, uint16_t col) {
    const uint16_t grid = gridOf(col);
    const int drawLeft = r.x + kLogicGutter, drawRight = r.x + r.w, drawW = drawRight - drawLeft;
    const int sbY = r.y + 1, yHi = r.y + 7, yLo = r.y + r.h - 4;
    for (int k = 0; k <= kLogicDiv; k++) ui::plot::vline(c, drawLeft + k * drawW / kLogicDiv, yHi - 2, yLo - yHi + 4, grid);
    ui::plot::hline(c, drawLeft, yHi, drawW, grid);
    ui::plot::hline(c, drawLeft, yLo, drawW, grid);
    ui::drawText(c, ui::Font::S, r.x + 1, yHi + 4, "1", ui::col::kTextDim);
    ui::drawText(c, ui::Font::S, r.x + 1, yLo + 4, "0", ui::col::kTextDim);
    if (st.totalPx > drawW) { // scrollbar: where the window sits within the whole capture
        ui::plot::hline(c, drawLeft, sbY, drawW, grid);
        int thumbX = drawLeft + (int)((int64_t)st.scrollPx * drawW / st.totalPx);
        int thumbW = (int)((int64_t)drawW * drawW / st.totalPx);
        if (thumbW < 4) thumbW = 4;
        if (thumbX + thumbW > drawRight) thumbX = drawRight - thumbW;
        ui::plot::fill(c, thumbX, sbY, thumbW, 2, col);
    }
    const int visL = st.scrollPx, visR = st.scrollPx + drawW;
    auto sx = [&](int t) { return drawLeft + (t - st.scrollPx); };
    auto hrun = [&](int a, int b, int y) {
        if (b <= visL || a >= visR) return;
        const int ca = a < visL ? visL : a, cb = b > visR ? visR : b;
        if (cb > ca) ui::plot::hline(c, sx(ca), y, cb - ca, col);
    };
    auto vedge = [&](int t) {
        if (t >= visL && t <= visR) ui::plot::vline(c, sx(t), yHi, yLo - yHi + 1, col);
    };
    const std::vector<int> &cap = *st.capture;
    int px = 0;
    for (size_t i = 0; i + 1 < cap.size(); i += 2) {
        if (cap[i] == 0 || px > visR) break;
        const int hpx = logicDurPx(cap[i]), lpx = logicDurPx(cap[i + 1]);
        vedge(px);
        hrun(px, px + hpx, yHi);
        px += hpx;
        vedge(px);
        hrun(px, px + lpx, yLo);
        px += lpx;
    }
    // Time of the visible window, under the plot.
    const int startUs = st.scrollPx * TIME_DIVIDER, endUs = (st.scrollPx + drawW) * TIME_DIVIDER;
    char a[16], m[16], e[16];
    snprintf(a, sizeof(a), "%s", frNum(startUs / 1000.0f, 1).c_str());
    snprintf(m, sizeof(m), "%s", frNum(((startUs + endUs) / 2) / 1000.0f, 1).c_str());
    snprintf(e, sizeof(e), "%s ms", frNum(endUs / 1000.0f, 1).c_str());
    const int fy = 117;
    ui::drawText(c, ui::Font::S, drawLeft, fy, a, ui::col::kTextDim);
    ui::drawText(c, ui::Font::S, drawLeft + drawW / 2 - ui::textWidth(ui::Font::S, m) / 2, fy, m, ui::col::kTextDim);
    ui::drawText(c, ui::Font::S, drawRight - ui::textWidth(ui::Font::S, e), fy, e, ui::col::kTextDim);
}

int logicTotalPx(const std::vector<int> &cap) {
    int total = 0;
    for (size_t i = 0; i + 1 < cap.size(); i += 2) {
        if (cap[i] == 0) break;
        total += logicDurPx(cap[i]) + logicDurPx(cap[i + 1]);
    }
    return total;
}

// --- RSSI: over time (fixed frequency) or across a frequency range -----------------------------------
constexpr int kRssiGutter = 20; // "-95" scale labels

int rssiY(int rssi, const ui::Rect &r) { return (int)map(constrain(rssi, -95, -20), -95, -20, r.y + r.h - 1, r.y); }

int rssiGraphSize() { return ui::PlotScreen::kPlot.w - kRssiGutter - 1; }

void drawRssiLine(ui::Canvas &c, const ui::Rect &r, const std::vector<int> &signal, uint16_t col) {
    const uint16_t grid = gridOf(col);
    const int axisX = r.x + kRssiGutter;
    for (int dbm = -95; dbm <= -20; dbm += 25) {
        const int y = rssiY(dbm, r);
        ui::plot::hline(c, axisX, y, r.x + r.w - axisX, grid);
        ui::drawText(c, ui::Font::S, r.x, y + 4, String(dbm).c_str(), ui::col::kTextDim);
    }
    for (size_t i = 1; i < signal.size(); i++)
        ui::plot::line(c, axisX + i - 1, rssiY(signal[i - 1], r), axisX + i, rssiY(signal[i], r), col);
}

struct RssiBars {
    const std::vector<int> *bars; // heights in px (0..plot height)
    int range;                    // number of frequencies shown
    int maxIdx;                   // peak bar, -1 for none
    float fStart, fEnd;
};

void drawRssiBars(ui::Canvas &c, const ui::Rect &r, const RssiBars &b, uint16_t col) {
    const int n = b.range > 0 ? b.range : 1;
    const int space = r.w / n;
    for (int i = 0; i < b.range; i++) {
        const int h = (*b.bars)[i];
        ui::plot::fill(c, r.x + i * space, r.y + r.h - h, space > 2 ? space - 1 : 1, h,
                       i == b.maxIdx ? ui::col::kWhite : col);
    }
    char a[12], e[12];
    snprintf(a, sizeof(a), "%s", frNum(b.fStart, 3).c_str());
    snprintf(e, sizeof(e), "%s", frNum(b.fEnd, 3).c_str());
    ui::drawText(c, ui::Font::S, r.x, 117, a, ui::col::kTextDim);
    ui::drawText(c, ui::Font::S, r.x + r.w - ui::textWidth(ui::Font::S, e), 117, e, ui::col::kTextDim);
}

// Runs `step` every `periodMs` until a key; for the synthetic previews.
template <typename F> void previewLoop(uint32_t periodMs, F step) {
    check(AnyKeyPress);
    uint32_t last = 0;
    while (!check(AnyKeyPress)) {
        if (millis() - last >= periodMs) {
            last = millis();
            step((millis() & 0xFFFFF) / 1000.0f);
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

} // namespace

static bool spectrum_rmt_rx_done_callback(
    rmt_channel_t *channel, const rmt_rx_done_event_data_t *edata, void *user_data
) {
    BaseType_t high_task_wakeup = pdFALSE;
    QueueHandle_t receive_queue = (QueueHandle_t)user_data;
    // send the received RMT symbols to the parser task
    xQueueSendFromISR(receive_queue, edata, &high_task_wakeup);
    return high_task_wakeup == pdTRUE;
}

void rf_spectrum() {
    ui::PlotScreen screen(ui::ToolId::SubGhz, "Spectre");
    gPulses.clear();
    setupPulseScreen(screen);
    screen.render();
    if (bruceConfigPins.rfModule == M5_RF_MODULE) {
        RfRxSession rx;
        if (!rx.begin()) {
            deinitRfModule();
            return;
        }

        std::vector<int> durations;
        while (1) {
            if (rx.poll(durations)) {
                gPulses.clear();
                for (int d : durations) gPulses.push_back(abs(d));
                screen.renderBody();
                RF_DBG("m5 spectrum: durations=%u", (unsigned)durations.size());
            }

            if (check(EscPress)) { break; }
            if (setMHZMenu()) {
                rx.end();
                rx.begin();
                screen.setValue(freqLabel().c_str());
                screen.render();
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        rx.end();
        returnToMenu = true;
        deinitRfModule();
        return;
    }

    rmt_channel_handle_t rx_ch = NULL;
    rx_ch = setup_rf_rx();
    if (rx_ch == NULL) return;
    ESP_LOGI("RMT_SPECTRUM", "register RX done callback");
    QueueHandle_t receive_queue = xQueueCreate(1, sizeof(rmt_rx_done_event_data_t));
    assert(receive_queue);
    rmt_rx_event_callbacks_t cbs = {
        .on_recv_done = spectrum_rmt_rx_done_callback,
    };
    ESP_ERROR_CHECK(rmt_rx_register_event_callbacks(rx_ch, &cbs, receive_queue));
    ESP_ERROR_CHECK(rmt_enable(rx_ch));
    rmt_receive_config_t receive_config = {
        .signal_range_min_ns = 3000,     // 6us minimum signal duration
        .signal_range_max_ns = 12000000, // 24ms maximum signal duration
    };
    rmt_symbol_word_t item[64];
    rmt_rx_done_event_data_t rx_data;
    ESP_ERROR_CHECK(rmt_receive(rx_ch, item, sizeof(item), &receive_config));

    size_t rx_size = 0;
    while (1) {
        rmt_symbol_word_t *rx_items = NULL;
        if (xQueueReceive(receive_queue, &rx_data, 0) == pdPASS) {
            rx_size = rx_data.num_symbols;
            rx_items = rx_data.received_symbols;
        }
        if (rx_size != 0) {
            gPulses.clear();
            for (size_t i = 0; i < rx_size; i++) gPulses.push_back(rx_items[i].duration0 + rx_items[i].duration1);
            screen.renderBody();

            ESP_ERROR_CHECK(rmt_receive(rx_ch, item, sizeof(item), &receive_config));
            rx_size = 0;
        }
        // Checks to leave while
        if (check(EscPress)) { break; }
        if (setMHZMenu()) {
            screen.setValue(freqLabel().c_str());
            screen.render();
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    returnToMenu = true;
    rmt_disable(rx_ch);
    rmt_del_channel(rx_ch);
    vQueueDelete(receive_queue);
    deinitRfModule();
}

//@Pirata
void rf_SquareWave() {
    if (!initRfModule("rx", bruceConfigPins.rfFreq)) return;

    RfRxSession rx;
    if (!rx.begin()) {
        deinitRfModule();
        return;
    }

    const int drawW = logicDrawW();
    const int scrollStep = (drawW / 4 < 8) ? 8 : drawW / 4;
    // The full latest capture is kept so the whole signal can be panned through, not just the slice
    // that happened to fit on screen while it arrived.
    std::vector<int> capture;
    int scrollPx = 0, totalPx = 0, maxScroll = 0;

    ui::PlotScreen screen(ui::ToolId::SubGhz, "Onde carrée");
    screen.setInfo("signal logique");
    screen.setHints({{"←→", "défiler", ui::col::kCyan}, {"OK", "fréquence", ui::col::kYellow},
                     {"Esc", "retour", screen.color()}});
    screen.setDrawer([&](ui::Canvas &c, const ui::Rect &r) {
        drawLogic(c, r, LogicState{&capture, scrollPx, totalPx}, screen.color());
    });

PRINT:
    tft.drawPixel(0, 0, 0);
    capture.clear(); // drop any stale capture (e.g. after a frequency change)
    scrollPx = totalPx = maxScroll = 0;
    screen.setValue(freqLabel().c_str());
    screen.render();

    while (1) {
        // Each new capture replaces the buffer and shows its start; the arrows then pan across it.
        if (rx.poll(capture)) {
            totalPx = logicTotalPx(capture);
            maxScroll = totalPx > drawW ? totalPx - drawW : 0;
            scrollPx = 0;
            screen.renderBody();
        }
        // NextPress / PrevPress are the Cardputer arrows.
        if (check(NextPress)) {
            const int ns = scrollPx + scrollStep;
            scrollPx = ns > maxScroll ? maxScroll : ns;
            screen.renderPlot();
        } else if (check(PrevPress)) {
            const int ns = scrollPx - scrollStep;
            scrollPx = ns < 0 ? 0 : ns;
            screen.renderPlot();
        }
        if (check(EscPress)) { break; }
        if (setMHZMenu()) goto PRINT;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    rx.end();
    returnToMenu = true;
}

void rf_CC1101_rssi() {
    if (bruceConfigPins.rfModule != CC1101_SPI_MODULE) {
        displayError("réservé au module CC1101", true);
        return;
    }
    const ui::Rect P = ui::PlotScreen::kPlot;
    const int graph_size = rssiGraphSize();
    std::vector<int> signal(graph_size, -95);
    const size_t freq_count = sizeof(subghz_frequency_list) / sizeof(float);
    std::vector<int> bar_size(freq_count, 0);
    const int max_bar_size = P.h;
    bool redraw = true;
    const int min_value = map(-70, -95, -20, 0, max_bar_size);
    int range = 1, maxIdx = -1;
    auto rangeStart = [&]() { return subghz_frequency_list[range_limits[bruceConfigPins.rfScanRange][0]]; };
    auto rangeEnd = [&]() { return subghz_frequency_list[range_limits[bruceConfigPins.rfScanRange][1]]; };

    ui::PlotScreen screen(ui::ToolId::SubGhz, "RSSI");
    screen.setHints({{"OK", "plage", ui::col::kYellow}, {"Esc", "retour", screen.color()}});

    while (1) {
        if (redraw) {
            redraw = false;
            tft.drawPixel(0, 0, 0);
            // Fixed frequency: RSSI over time.
            if (bruceConfigPins.rfFxdFreq) {
                if (!initRfModule("rx", bruceConfigPins.rfFreq))
                    displayError("Erreur de réglage de fréquence", true);
                std::fill(signal.begin(), signal.end(), -95);
                screen.setInfo(std::string(freqLabel().c_str()) + " · dans le temps");
                screen.setValue("— dBm");
                screen.setDrawer([&](ui::Canvas &c, const ui::Rect &r) { drawRssiLine(c, r, signal, screen.color()); });
            }
            // Range scan: RSSI across the frequencies of the range.
            else {
                if (!initRfModule("rx", bruceConfigPins.rfFreq)) displayError("Erreur de démarrage du module", true);
                range = range_limits[bruceConfigPins.rfScanRange][1] - range_limits[bruceConfigPins.rfScanRange][0] + 1;
                std::fill(bar_size.begin(), bar_size.end(), 0);
                maxIdx = -1;
                screen.setInfo(std::string("plage ") + subghz_frequency_ranges[bruceConfigPins.rfScanRange]);
                screen.setValue("balayage…");
                screen.setDrawer([&](ui::Canvas &c, const ui::Rect &r) {
                    drawRssiBars(c, r, RssiBars{&bar_size, range, maxIdx, rangeStart(), rangeEnd()}, screen.color());
                });
            }
            screen.render();
        }

        if (bruceConfigPins.rfFxdFreq) {
            const int rssi = ELECHOUSE_cc1101.getRssi();
            tft.drawPixel(0, 0, 0); // To make sure CC1101 shared with TFT works properly
            for (int i = 1; i < graph_size; i++) signal[i - 1] = signal[i];
            signal[graph_size - 1] = rssi;
            screen.setValue((String(rssi) + " dBm").c_str());
            screen.renderBody();
            vTaskDelay(pdMS_TO_TICKS(75));
        } else {
            int max_idx = 0;
            for (int i = 0; i < range; i++) {
                if (EscPress || SelPress) break;
                setMHZ(subghz_frequency_list[range_limits[bruceConfigPins.rfScanRange][0] + i]);
                vTaskDelay(pdMS_TO_TICKS(5));
                const int rssi = ELECHOUSE_cc1101.getRssi();
                tft.drawPixel(0, 0, 0); // To make sure CC1101 shared with TFT works properly
                const int size = map(rssi, -95, -20, 0, max_bar_size);
                if (size > bar_size[i]) bar_size[i] = size;
                else bar_size[i] = bar_size[i] - (bar_size[i] - size) / 2; // slow down decrease
                if (bar_size[i] > bar_size[max_idx] && bar_size[i] > min_value) max_idx = i;
            }
            if (bar_size[max_idx] > min_value) {
                maxIdx = max_idx;
                const float f = subghz_frequency_list[range_limits[bruceConfigPins.rfScanRange][0] + max_idx];
                screen.setValue((String("pic ") + frNum(f, 2) + " MHz").c_str());
            } else {
                maxIdx = -1;
                screen.setValue("rien au-dessus du bruit");
            }
            screen.renderBody();
        }
        if (check(EscPress)) { break; }
        if (check(SelPress)) {
            deinitRfModule();
            rf_range_selection(bruceConfigPins.rfFreq);
            redraw = true;
        }
    }
    deinitRfModule();
}

// --- Synthetic previews (`ui preview ...`): the same screens and drawers, fed with fake data ---------

void rf_preview_spectrum() {
    ui::PlotScreen screen(ui::ToolId::SubGhz, "Spectre");
    setupPulseScreen(screen);
    screen.render();
    previewLoop(90, [&](float t) {
        gPulses.clear();
        for (int i = 0; i < 48; i++) {
            const float burst = (i % 12) < 5 ? 1.0f : 0.25f;
            gPulses.push_back((int)(SIGNAL_STRENGTH_THRESHOLD * burst * (0.5f + 0.45f * sinf(t * 4 + i * 0.6f))));
        }
        screen.renderBody();
    });
    gPulses.clear();
}

void rf_preview_squarewave() {
    std::vector<int> capture;
    for (int i = 0; i < 60; i++) capture.push_back((i % 3 == 0) ? 900 : 400 + (i % 5) * 150);
    const int totalPx = logicTotalPx(capture);
    int scrollPx = 0;
    ui::PlotScreen screen(ui::ToolId::SubGhz, "Onde carrée");
    screen.setInfo("signal logique");
    screen.setValue("433,92 MHz");
    screen.setHints({{"←→", "défiler", ui::col::kCyan}, {"OK", "fréquence", ui::col::kYellow},
                     {"Esc", "retour", screen.color()}});
    screen.setDrawer([&](ui::Canvas &c, const ui::Rect &r) {
        drawLogic(c, r, LogicState{&capture, scrollPx, totalPx}, screen.color());
    });
    screen.render();
    previewLoop(400, [&](float) {
        const int maxScroll = totalPx > logicDrawW() ? totalPx - logicDrawW() : 0;
        scrollPx = scrollPx + 40 > maxScroll ? 0 : scrollPx + 40;
        screen.renderPlot();
    });
}

void rf_preview_rssi() {
    const int n = rssiGraphSize();
    std::vector<int> signal(n, -95);
    ui::PlotScreen screen(ui::ToolId::SubGhz, "RSSI");
    screen.setHints({{"OK", "plage", ui::col::kYellow}, {"Esc", "retour", screen.color()}});
    screen.setInfo("433,92 MHz · dans le temps");
    screen.setDrawer([&](ui::Canvas &c, const ui::Rect &r) { drawRssiLine(c, r, signal, screen.color()); });
    screen.render();
    previewLoop(75, [&](float t) {
        const int v = -82 + (int)(10 * sinf(t * 1.3f)) + ((int)(t * 7) % 9 == 0 ? 35 : 0);
        for (int i = 1; i < n; i++) signal[i - 1] = signal[i];
        signal[n - 1] = v;
        screen.setValue((String(v) + " dBm").c_str());
        screen.renderBody();
    });
}

void rf_preview_rssi_range() {
    const int range = 24;
    std::vector<int> bars(range, 0);
    int maxIdx = -1;
    ui::PlotScreen screen(ui::ToolId::SubGhz, "RSSI");
    screen.setHints({{"OK", "plage", ui::col::kYellow}, {"Esc", "retour", screen.color()}});
    screen.setInfo("plage 433-434 MHz");
    screen.setDrawer([&](ui::Canvas &c, const ui::Rect &r) {
        drawRssiBars(c, r, RssiBars{&bars, range, maxIdx, 433.050f, 434.790f}, screen.color());
    });
    screen.render();
    previewLoop(200, [&](float t) {
        const int H = ui::PlotScreen::kPlot.h;
        maxIdx = 0;
        for (int i = 0; i < range; i++) {
            const float v = 0.15f + 0.1f * sinf(t * 2 + i) + 0.7f * expf(-powf((i - 9 - 3 * sinf(t)) / 1.5f, 2));
            bars[i] = (int)(H * (v > 1 ? 1 : v));
            if (bars[i] > bars[maxIdx]) maxIdx = i;
        }
        screen.setValue((String("pic ") + frNum(433.050f + maxIdx * 0.0756f, 2) + " MHz").c_str());
        screen.renderBody();
    });
}
