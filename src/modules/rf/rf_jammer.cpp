#include "core/utils.h"
#include "ui/canvas.h"
#include "ui/fonts.h"
#include "ui/screen.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include <ocho_core.h>
#include "rf_jammer.h"
#include "core/display.h"
#include "core/mykeyboard.h"
#include "rf_utils.h"
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <globals.h>

#define MAX_JAMMER_RUNTIME 30000 // 30 seconds max runtime for jammer (safety cutoff)

static const uint32_t MAX_SEQUENCE = 50;
static const uint32_t DURATION_CYCLES = 3;

static const char *JAM_MODE_NAMES[] = {"PLEINE PUISSANCE", "INTERMITTENT", "TEMPÊTE DE BRUIT", "BALAYAGE"};

RFJammer::RFJammer(bool full) {
    jamMode = full ? RF_JAM_FULL : RF_JAM_ITMT;
    setup();
}

RFJammer::~RFJammer() { deinitRfModule(); }

// ── Mode selection menu ─────────────────────────────────────────
RFJamMode RFJammer::showModeMenu(bool defaultFull) {
    isCC1101 = (bruceConfigPins.rfModule == CC1101_SPI_MODULE);

    int menuIdx = defaultFull ? 0 : 1;
    bool redraw = true;
    const int modeCount = isCC1101 ? RF_JAM_MODE_COUNT : 2; // only Full + Itmt for raw GPIO
    static const char *const descs[] = {
        "Émission continue, cycle max.", "Impulsions variées et rafales.",
        "Bruit aléatoire matériel (PN9).", "Balayage ±5 MHz autour de la cible."
    };
    const uint16_t accent = ui::col::kPink;

    while (true) {
        if (check(EscPress)) return (RFJamMode)255; // Cancel

        if (redraw) {
            redraw = false;
            ui::Frame::get().render([&](ui::Canvas &c) {
                using namespace ui;
                drawBackground(c, col::kNightInner, col::kNightOuter);
                drawToolHeader(c, ToolId::SubGhz, "Brouilleur · mode");
                const int rowH = 18, top = kStatusBarH + 8;
                for (int i = 0; i < modeCount; i++) {
                    const int y = top + i * rowH;
                    const bool sel = i == menuIdx;
                    if (sel) fillRoundRectEx(c, 6, y, kScreenW - 12, rowH - 2, Radii{5, 5, 5, 5}, accent, accent, 255);
                    drawText(c, Font::S, 12, y + 12, JAM_MODE_NAMES[i], sel ? col::kInk : col::kText);
                }
                auto widthS = [](const std::string &s) { return textWidth(Font::S, s); };
                drawText(c, Font::S, 12, top + modeCount * rowH + 12,
                         ocho::ellipsize(descs[menuIdx], kScreenW - 24, widthS), col::kTextDim);
                drawHintBar(c, {{"OK", "choisir", col::kYellow}, {"Esc", "retour", accent}});
            });
            ui::Frame::get().releaseBuffers();
        }

        if (check(NextPress)) {
            menuIdx = (menuIdx + 1) % modeCount;
            redraw = true;
        }
        if (check(PrevPress)) {
            menuIdx = (menuIdx + modeCount - 1) % modeCount;
            redraw = true;
        }
        if (check(SelPress)) return (RFJamMode)menuIdx;

        delay(50);
    }
}

void RFJammer::previewStatus() {
    RFJammer j{NoSetup{}};
    j.sendRF = false; // never transmits in preview
    j.jamMode = RF_JAM_NOISE;
    j.isCC1101 = true;
    j._curFreq = 433.92f;
    const uint32_t start = millis();
    check(AnyKeyPress);
    while (!check(AnyKeyPress)) {
        j._elapsedMs = millis() - start;
        j.pulseCount = j._elapsedMs * 37;
        static const char *mods[] = {"PN9 ASK/OOK", "PN9 2-FSK", "PN9 MSK"};
        j._extra = mods[(j._elapsedMs / 3000) % 3];
        j.draw_screen(true);
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

// Preview of the jammer status screen (`ui preview jammer`), no radio.
void rf_preview_jammer() { RFJammer::previewStatus(); }

void RFJammer::setup() {
    // Show mode selection first
    RFJamMode selected = showModeMenu(jamMode == RF_JAM_FULL);
    if ((uint8_t)selected == 255) {
        sendRF = false;
        return;
    }
    jamMode = selected;

    nTransmitterPin = bruceConfigPins.rfTx;
    if (!initRfModule("tx")) {
        sendRF = false;
        return;
    }

    isCC1101 = (bruceConfigPins.rfModule == CC1101_SPI_MODULE);
    if (isCC1101) { nTransmitterPin = bruceConfigPins.CC1101_bus.io0; }

    sendRF = true;
    pulseCount = 0;
    sweepCount = 0;
    display_banner();

    switch (jamMode) {
        case RF_JAM_FULL: run_full_jammer(); break;
        case RF_JAM_ITMT: run_itmt_jammer(); break;
        case RF_JAM_NOISE: run_noise_jammer(); break;
        case RF_JAM_SWEEP: run_sweep_jammer(); break;
        default: break;
    }
}

void RFJammer::draw_screen(bool full) {
    const unsigned long secs = _elapsedMs / 1000;
    char timer[16];
    snprintf(timer, sizeof(timer), "%02lu:%02lu", secs / 60, secs % 60);

    ui::ActionScreen s(ui::ToolId::SubGhz, "Brouilleur");
    s.setHunting(true);
    s.setContext(std::string("› ") + JAM_MODE_NAMES[jamMode]);
    s.setKeyValue(frNum(_curFreq ? _curFreq : bruceConfigPins.rfFreq, 2).c_str() + std::string(" MHz"));
    s.setKeyColor(ui::col::kPink); // jamming is a loud action
    s.addLine("Module", isCC1101 ? "CC1101" : "RAW TX");
    s.addLine("Durée", timer);
    if (jamMode == RF_JAM_SWEEP) s.addLine("Balayages", String((unsigned long)sweepCount).c_str());
    else s.addLine("Impulsions", String((unsigned long)pulseCount).c_str());
    s.addLine("État", _extra[0] ? _extra : "brouillage actif");
    s.setHints({{"Esc", "arrêter", ui::col::kPink}});
    if (full) s.render();
    else s.renderValue();
}

void RFJammer::display_banner() {
    _curFreq = bruceConfigPins.rfFreq;
    _elapsedMs = 0;
    _extra = "";
    draw_screen(true);
}

void RFJammer::update_display(uint32_t elapsedMs) {
    _elapsedMs = elapsedMs;
    draw_screen(false);
}

// ── FULL POWER: Maximum duty cycle continuous TX ────────────────
// Aggressive multi-pattern approach: alternates between sustained carrier,
// rapid micro-glitches, and burst disruption patterns for maximum spectral
// pollution across the widest bandwidth possible.
void RFJammer::run_full_jammer() {
    digitalWrite(nTransmitterPin, HIGH);
    uint32_t startTime = millis();
    uint32_t lastCheckTime = startTime;
    uint32_t lastDisplayTime = startTime;
    uint8_t phase = 0; // Cycle through 3 attack phases

    while (sendRF) {
        uint32_t currentTime = millis();
        uint32_t elapsed = currentTime - startTime;

        // Phase rotation every 100ms for maximum spectral diversity
        phase = (elapsed / 100) % 3;

        switch (phase) {
            case 0:
                // Phase A: Ultra-rapid micro-glitches (1µs LOW every 4µs)
                for (int i = 0; i < 100 && sendRF; i++) {
                    digitalWrite(nTransmitterPin, HIGH);
                    delayMicroseconds(3);
                    digitalWrite(nTransmitterPin, LOW);
                    delayMicroseconds(1);
                    pulseCount++;
                }
                break;
            case 1:
                // Phase B: Variable-width burst disruption (2-20µs pulses)
                for (int i = 0; i < 50 && sendRF; i++) {
                    uint32_t w = 2 + (micros() % 18);
                    digitalWrite(nTransmitterPin, HIGH);
                    delayMicroseconds(w);
                    digitalWrite(nTransmitterPin, LOW);
                    delayMicroseconds(1);
                    pulseCount++;
                }
                break;
            case 2:
                // Phase C: Sustained carrier with periodic hard cuts
                digitalWrite(nTransmitterPin, HIGH);
                delayMicroseconds(80);
                digitalWrite(nTransmitterPin, LOW);
                delayMicroseconds(2);
                digitalWrite(nTransmitterPin, HIGH);
                delayMicroseconds(80);
                pulseCount += 2;
                break;
        }

        if (currentTime - lastCheckTime > 100) {
            lastCheckTime = currentTime;
            if (check(EscPress)) {
                sendRF = false;
                returnToMenu = true;
                break;
            }
        }

        if (currentTime - lastDisplayTime >= 1000) {
            lastDisplayTime = currentTime;
            update_display(currentTime - startTime);
        }

        if (currentTime - startTime > MAX_JAMMER_RUNTIME) break;
    }
    digitalWrite(nTransmitterPin, LOW);
}

// ── INTERMITTENT: Varied pulse patterns + bursts ────────────────
void RFJammer::run_itmt_jammer() {
    uint32_t startTime = millis();
    uint32_t lastCheckTime = startTime;
    uint32_t lastDisplayTime = startTime;

    uint32_t sequenceValues[MAX_SEQUENCE];
    for (uint32_t i = 0; i < MAX_SEQUENCE; i++) { sequenceValues[i] = 10 * (i + 1); }

    while (sendRF) {
        // Forward sweep: 10µs → 500µs
        for (uint32_t sequence = 0; sequence < MAX_SEQUENCE && sendRF; sequence++) {
            uint32_t pulseWidth = sequenceValues[sequence];

            for (uint32_t duration = 0; duration < DURATION_CYCLES && sendRF; duration++) {
                send_optimized_pulse(pulseWidth);
                pulseCount++;

                uint32_t currentTime = millis();
                if (currentTime - lastCheckTime > 50) {
                    lastCheckTime = currentTime;
                    if (check(EscPress)) {
                        sendRF = false;
                        returnToMenu = true;
                        break;
                    }
                }

                if (currentTime - lastDisplayTime >= 1000) {
                    lastDisplayTime = currentTime;
                    update_display(currentTime - startTime);
                }
            }
        }

        // Reverse sweep: 500µs → 10µs for chirp effect
        for (int sequence = MAX_SEQUENCE - 1; sequence >= 0 && sendRF; sequence--) {
            send_optimized_pulse(sequenceValues[sequence]);
            pulseCount++;

            uint32_t currentTime = millis();
            if (currentTime - lastCheckTime > 50) {
                lastCheckTime = currentTime;
                if (check(EscPress)) {
                    sendRF = false;
                    returnToMenu = true;
                    break;
                }
            }
            if (currentTime - lastDisplayTime >= 1000) {
                lastDisplayTime = currentTime;
                update_display(currentTime - startTime);
            }
        }

        // Random noise burst
        if (sendRF) {
            send_random_pattern(200);
            pulseCount += 200;
        }

        if (millis() - startTime > MAX_JAMMER_RUNTIME) break;
    }
    digitalWrite(nTransmitterPin, LOW);
}

// ── NOISE STORM: CC1101 PN9 hardware random TX ─────────────────
// Uses CC1101's internal PN9 pseudo-random generator to transmit
// continuous modulated noise at maximum bandwidth. Cycles between
// modulation schemes (ASK→2FSK→MSK) for wideband spectral coverage.
void RFJammer::run_noise_jammer() {
    if (!isCC1101) return;

    // Switch CC1101 to PN9 random TX mode — maximum aggression
    ELECHOUSE_cc1101.setSidle();
    ELECHOUSE_cc1101.setPktFormat(2);    // PN9 random TX mode
    ELECHOUSE_cc1101.setDRate(800);      // Push data rate higher for wider occupied BW
    ELECHOUSE_cc1101.setModulation(2);   // Start with ASK/OOK
    ELECHOUSE_cc1101.setDeviation(47.6); // Max deviation for FSK modes
    ELECHOUSE_cc1101.setRxBW(812);       // Widest RX BW setting (not critical for TX but sets filter)
    ELECHOUSE_cc1101.setPA(12);          // Maximum TX power
    ELECHOUSE_cc1101.SetTx();

    uint32_t startTime = millis();
    uint32_t lastDisplayTime = startTime;

    _extra = "bruit PN9 matériel";
    draw_screen(false);

    uint8_t modCycle = 0;
    static const uint8_t modSchemes[] = {2, 0, 1}; // ASK, 2FSK, MSK
    static const char *modNames[] = {"ASK/OOK", "2-FSK", "MSK"};

    while (sendRF) {
        uint32_t currentTime = millis();

        // Cycle modulation scheme every 3 seconds for spectral diversity
        uint8_t newMod = ((currentTime - startTime) / 3000) % 3;
        if (newMod != modCycle) {
            modCycle = newMod;
            ELECHOUSE_cc1101.setSidle();
            ELECHOUSE_cc1101.setModulation(modSchemes[modCycle]);
            ELECHOUSE_cc1101.SetTx();

            // Show current modulation in the status line.
            static char modBuf[24];
            snprintf(modBuf, sizeof(modBuf), "PN9 %s", modNames[modCycle]);
            _extra = modBuf;
            draw_screen(false);
        }

        if (currentTime - lastDisplayTime >= 1000) {
            lastDisplayTime = currentTime;
            pulseCount = (currentTime - startTime) / 1000;
            update_display(currentTime - startTime);
        }

        if (check(EscPress)) {
            sendRF = false;
            returnToMenu = true;
            break;
        }

        if (currentTime - startTime > MAX_JAMMER_RUNTIME) break;

        delay(50); // Low CPU usage since hardware handles TX
    }

    // Restore CC1101 to idle
    ELECHOUSE_cc1101.setSidle();
    ELECHOUSE_cc1101.setPktFormat(3); // Restore async serial mode
}

// ── FREQ SWEEP: Hop around target frequency ─────────────────────
// Sweeps ±5MHz around the configured frequency in 50kHz steps.
// Alternates sweep direction each pass for maximum coverage.
// TX burst at each step creates wideband interference.
void RFJammer::run_sweep_jammer() {
    if (!isCC1101) return;

    float baseFreq = bruceConfigPins.rfFreq;
    float sweepMin = baseFreq - 5.0f;
    float sweepMax = baseFreq + 5.0f;
    float sweepStep = 0.05f; // 50kHz steps for finer coverage
    float currentFreq = sweepMin;
    bool sweepForward = true;

    // Maximum CC1101 TX power
    ELECHOUSE_cc1101.setPA(12);

    uint32_t startTime = millis();
    uint32_t lastCheckTime = startTime;
    uint32_t lastDisplayTime = startTime;

    // Start TX on first frequency
    ELECHOUSE_cc1101.setMHZ(currentFreq);
    digitalWrite(nTransmitterPin, HIGH);

    while (sendRF) {
        // Sweep frequency
        ELECHOUSE_cc1101.setMHZ(currentFreq);

        // TX burst at each frequency — 40 pulses with tight timing
        for (int burst = 0; burst < 40 && sendRF; burst++) {
            digitalWrite(nTransmitterPin, HIGH);
            delayMicroseconds(30);
            digitalWrite(nTransmitterPin, LOW);
            delayMicroseconds(5);
            pulseCount++;
        }

        // Bidirectional sweep
        if (sweepForward) {
            currentFreq += sweepStep;
            if (currentFreq > sweepMax) {
                currentFreq = sweepMax;
                sweepForward = false;
                sweepCount++;
            }
        } else {
            currentFreq -= sweepStep;
            if (currentFreq < sweepMin) {
                currentFreq = sweepMin;
                sweepForward = true;
                sweepCount++;
            }
        }

        uint32_t currentTime = millis();
        if (currentTime - lastCheckTime > 100) {
            lastCheckTime = currentTime;
            if (check(EscPress)) {
                sendRF = false;
                returnToMenu = true;
                break;
            }
        }

        if (currentTime - lastDisplayTime >= 500) {
            lastDisplayTime = currentTime;

            _curFreq = currentFreq; // the sweep value shows in the key line
            update_display(currentTime - startTime);
        }

        if (currentTime - startTime > MAX_JAMMER_RUNTIME) break;
    }

    digitalWrite(nTransmitterPin, LOW);
    // Restore original frequency
    ELECHOUSE_cc1101.setMHZ(baseFreq);
}

void RFJammer::send_optimized_pulse(int width) {
    // Aggressive HIGH phase: rapid micro-interruptions every 6µs
    // creates wideband harmonic content around center frequency
    for (uint32_t i = 0; i < (uint32_t)width; i += 6) {
        digitalWrite(nTransmitterPin, HIGH);
        delayMicroseconds(5);
        // Sub-microsecond glitch every cycle for spectral spread
        digitalWrite(nTransmitterPin, LOW);
        delayMicroseconds(1);
    }
    digitalWrite(nTransmitterPin, HIGH);
    delayMicroseconds(width / 3); // Extra sustained tail
    digitalWrite(nTransmitterPin, LOW);

    // Minimal dead time — maximize duty cycle
    uint32_t lowPeriod = width / 4;
    if (lowPeriod > 0) delayMicroseconds(lowPeriod);
}

void RFJammer::send_random_pattern(int numPulses) {
    uint32_t startTime = millis();

    for (int i = 0; i < numPulses && sendRF; i++) {
        // Wider range of pulse widths for maximum spectral diversity
        uint32_t pulseWidth = 1 + (micros() % 60);

        digitalWrite(nTransmitterPin, HIGH);
        delayMicroseconds(pulseWidth);

        digitalWrite(nTransmitterPin, LOW);

        // Minimal dead time: 1-8µs for near-max duty cycle
        uint32_t spaceWidth = 1 + (micros() % 8);
        delayMicroseconds(spaceWidth);

        if (millis() - startTime > 250) {
            break; // Longer burst window
        }
    }
}
