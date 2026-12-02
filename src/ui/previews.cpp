// Synthetic-data previews of the tool screens (`ui preview <name>`), for PC capture without radios.
#include <atomic>
#include <cmath>
#include <cstring>
#include <globals.h>
#include <strings.h>

#include "core/spectrum_plot.h"
#include "screen.h"
#include "modules/rf/rf_jammer.h"
#include "modules/rf/rf_spectrum.h"
#include "demo.h"
#include "shell.h"
#include "theme.h"

namespace ui {

namespace {

void flushKeys() {
    check(SelPress);
    check(EscPress);
    check(NextPress);
    check(PrevPress);
    check(AnyKeyPress);
}

// Moving gaussian peaks over a noise floor, 0..100.
void synthEnv(uint8_t *env, uint8_t *peak, int w, float t) {
    const float c1 = 0.25f + 0.15f * sinf(t * 0.7f), c2 = 0.68f + 0.05f * sinf(t * 1.9f);
    for (int i = 0; i < w; i++) {
        const float x = (float)i / (w - 1);
        float v = 6 + 4 * sinf(i * 0.9f + t * 3);
        v += 70 * expf(-powf((x - c1) / 0.04f, 2));
        v += 45 * expf(-powf((x - c2) / 0.02f, 2)) * (0.6f + 0.4f * sinf(t * 2.3f));
        const int e = v > 100 ? 100 : (v < 0 ? 0 : (int)v);
        env[i] = (uint8_t)e;
        if (peak[i] < e) peak[i] = (uint8_t)e;
        else if (peak[i] > 0 && ((i + (int)(t * 10)) % 7) == 0) peak[i]--;
    }
}

void previewSpectrum(ToolId tool, const char *title, bool sdr, const char *const *labels, int nLabels,
                     const char *statusFmt) {
    const ToolId was = currentTool();
    setCurrentTool(tool);
    SpectrumPlot plot;
    if (!plot.begin(title, sdr)) {
        setCurrentTool(was);
        return;
    }
    const int w = plot.width();
    uint8_t *env = (uint8_t *)calloc(w, 1), *peak = (uint8_t *)calloc(w, 1);
    int cols[8];
    String lbls[8];
    for (int i = 0; i < nLabels; i++) {
        cols[i] = i * (w - 1) / (nLabels - 1);
        lbls[i] = labels[i];
    }
    plot.ruler(cols, lbls, nLabels, 1);
    const uint32_t start = millis();
    uint32_t lastRow = 0, lastStatus = 0;
    flushKeys();
    while (!check(AnyKeyPress)) {
        const uint32_t now = millis();
        const float t = (now - start) / 1000.0f;
        synthEnv(env, peak, w, t);
        int maxI = 0;
        for (int i = 1; i < w; i++)
            if (env[i] > env[maxI]) maxI = i;
        plot.trace(env, peak, maxI - 3, maxI + 3);
        if (now - lastRow > 150) {
            lastRow = now;
            plot.pushRow(env);
        }
        if (now - lastStatus > 500) {
            lastStatus = now;
            char buf[64];
            snprintf(buf, sizeof(buf), statusFmt, maxI * 125 / (w - 1), env[maxI]);
            plot.status(buf);
        }
        vTaskDelay(pdMS_TO_TICKS(40));
    }
    free(env);
    free(peak);
    plot.end();
    setCurrentTool(was);
}

void pvNrfSpectrum() {
    static const char *const l[] = {"2400", "2425", "2450", "2475", "2525"};
    previewSpectrum(ToolId::Nrf24, "Spectre 2,4 GHz", false, l, 5, "pic canal %d · niveau %d");
}
void pvRfWaterfall() {
    static const char *const l[] = {"433,0", "433,5", "434,0", "434,5", "435,0"};
    previewSpectrum(ToolId::SubGhz, "Spectrogramme", true, l, 5, "pic bin %d · niveau %d");
}

void pvWifiHandshake() {
    const uint32_t start = millis();
    check(AnyKeyPress);
    while (!check(AnyKeyPress)) {
        const uint32_t e = (millis() - start) / 1000;
        const int got = e > 8 ? 4 : e / 2; // messages trickle in
        ActionScreen s(ToolId::Wifi, "Handshake");
        s.setHunting(got < 4);
        s.setContext(got < 4 ? "âº surveillanceâ¦" : "âº capturÃ© !");
        s.setKeyValue("Livebox-8F2A");
        s.setKeyColor(got < 4 ? tool(ToolId::Wifi).color : col::kGreen);
        s.addLine("BSSID", "A4:2B:8C:1D:7E:F0");
        s.addLine("SÃ©curitÃ©", "WPA2");
        char eap[16];
        snprintf(eap, sizeof(eap), "%d/4  %s%s%s%s", got, got>0?"1":"Â·", got>1?"2":"Â·", got>2?"3":"Â·", got>3?"4":"Â·");
        s.addLine("EAPOL", eap);
        s.addLine(got<4?"Deauth":"SauvÃ©", got<4 ? (String((int)e*3) + " Â· dans 2s").c_str() : "oui");
        s.setHints(got<4 ? std::vector<Hint>{{"OK","deauth",col::kYellow},{"Esc","quitter",tool(ToolId::Wifi).color}}
                         : std::vector<Hint>{{"Esc","quitter",col::kGreen}});
        s.render();
        vTaskDelay(pdMS_TO_TICKS(400));
    }
}

void pvWifiDeauth() {
    const uint32_t start = millis();
    check(AnyKeyPress);
    while (!check(AnyKeyPress)) {
        const float t = (millis() - start) / 1000.0f;
        ActionScreen s(ToolId::Wifi, "DÃ©luge de deauth");
        s.setHunting(true);
        s.setContext("âº Ã©mission continue");
        s.setKeyValue((String((int)(1400 + 300 * sinf(t))) + " trames/s").c_str());
        s.addLine("Canal", String(1 + ((int)t % 11)).c_str());
        s.addLine("Cibles", "6");
        s.setHints({{"Esc", "arrÃªter", tool(ToolId::Wifi).color}});
        s.render();
        vTaskDelay(pdMS_TO_TICKS(300));
    }
}

void pvWifiBeacon() {
    check(AnyKeyPress);
    while (!check(AnyKeyPress)) {
        ActionScreen s(ToolId::Wifi, "Beacon SPAM");
        s.setHunting(true);
        s.setContext("âº Ã©mission de balises");
        s.setKeyValue("SSID rigolos");
        s.addLine("Canal", String(1 + ((millis() / 500) % 11)).c_str());
        s.setHints({{"Esc", "arrÃªter", tool(ToolId::Wifi).color}});
        s.render();
        vTaskDelay(pdMS_TO_TICKS(300));
    }
}

struct Preview {
    const char *name;
    void (*run)();
};
const Preview kPreviews[] = {
    {"nrfspectrum", pvNrfSpectrum},
    {"waterfall",   pvRfWaterfall},
    {"spectrum",    rf_preview_spectrum},
    {"squarewave",  rf_preview_squarewave},
    {"rssi",        rf_preview_rssi},
    {"rssirange",   rf_preview_rssi_range},
    {"jammer",      rf_preview_jammer},
    {"handshake",   pvWifiHandshake},
    {"deauth",      pvWifiDeauth},
    {"beacon",      pvWifiBeacon},
};
constexpr int kPreviewCount = sizeof(kPreviews) / sizeof(kPreviews[0]);
std::atomic<int> gPreview{-1};

} // namespace

bool requestPreview(const char *name) {
    for (int i = 0; i < kPreviewCount; i++) {
        if (strcasecmp(name, kPreviews[i].name) == 0) {
            gPreview.store(i);
            requestDemo(); // reuses the demo hooks of home / tiles / lists (UI task)
            return true;
        }
    }
    return false;
}

const char *previewNames() {
    static String names;
    if (names.isEmpty())
        for (int i = 0; i < kPreviewCount; i++) names += String(i ? ", " : "") + kPreviews[i].name;
    return names.c_str();
}

// Called by runDemo(): runs the pending preview, true if there was one.
bool runPendingPreview() {
    const int i = gPreview.exchange(-1);
    if (i < 0 || i >= kPreviewCount) return false;
    kPreviews[i].run();
    flushKeys();
    return true;
}

} // namespace ui
