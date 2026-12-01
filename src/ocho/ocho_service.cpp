#include "ocho_service.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <globals.h>
#include <interface.h>
#include <time.h>

#include "hw/cap_detect.h"
#include "ui/theme.h"

namespace ocho_svc {

namespace {
constexpr const char *kPath = "/ocho.txt";
constexpr const char *kTmp = "/ocho.tmp";
constexpr uint32_t kSaveIntervalMs = 60000;
constexpr uint32_t kLevelUpMs = 2500;
constexpr uint32_t kSatisfiedMs = 3000;
constexpr uint32_t kCapLineMs = 6000;
constexpr uint32_t kLineRotateMs = 8000;

ocho::State g_state;
bool g_dirty = false;
bool g_ntpTime = false;
bool g_gpsTime = false;
bool g_manualTime = false;
bool g_trusted = false;
bool g_begun = false;
uint32_t g_lastSaveMs = 0;
uint32_t g_lastMs = 0;
uint32_t g_msRemainder = 0;
uint32_t g_levelUpUntil = 0;   // millis deadline, valid only while g_levelUpActive
uint32_t g_satisfiedUntil = 0;
bool g_levelUpActive = false;
bool g_satisfiedActive = false;
ocho::Anim g_anim = ocho::Anim::Idle;
uint32_t g_capShownAt = 0;
bool g_capShown = false;

uint32_t nowEpoch() { return (uint32_t)time(nullptr); }

bool writeState() {
    std::string s = ocho::serialize(g_state);
    File f = LittleFS.open(kTmp, FILE_WRITE);
    if (!f) return false;
    size_t w = f.write((const uint8_t *)s.data(), s.size());
    f.close();
    if (w != s.size()) {
        LittleFS.remove(kTmp);
        return false;
    }
    if (!LittleFS.rename(kTmp, kPath)) {
        LittleFS.remove(kPath);
        if (!LittleFS.rename(kTmp, kPath)) return false;
    }
    return true;
}

// The throttle timestamp is taken before the attempt: a failing LittleFS is retried once per
// interval (with one log line), never on every update().
bool save() {
    g_lastSaveMs = millis();
    if (!writeState()) {
        Serial.println("[ocho] save failed");
        return false;
    }
    g_dirty = false;
    return true;
}

void resetState() {
    g_state = ocho::State{};
    Serial.println("[ocho] reset");
}
} // namespace

void begin() {
    g_begun = true;
    bool ok = false;
    if (LittleFS.exists(kPath)) {
        File f = LittleFS.open(kPath, FILE_READ);
        if (f) {
            std::string s;
            while (f.available() && s.size() < 1024) s.push_back((char)f.read());
            f.close();
            ok = ocho::deserialize(s, g_state);
        }
    }
    if (!ok) {
        resetState();
        g_dirty = true;
    }
    g_lastMs = millis();
    g_lastSaveMs = g_lastMs;
    g_msRemainder = 0;
    g_anim = ocho::Anim::Idle;
}

void award(ocho::Event e) { ocho::post(e); }

void update() {
    if (!g_begun) return;
    uint32_t ms = millis();
    uint32_t dms = ms - g_lastMs; // wrap-safe
    g_lastMs = ms;
    dms += g_msRemainder;
    uint32_t dS = dms / 1000;
    g_msRemainder = dms % 1000;

    uint32_t epoch = nowEpoch();
    for (int i = 0; i < (int)ocho::Event::Count; i++) {
        ocho::Event e = (ocho::Event)i;
        uint32_t n = ocho::drain(e);
        if (n > 1000) n = 1000; // sanity bound on a single drain
        for (uint32_t k = 0; k < n; k++) {
            if (ocho::apply(g_state, e, epoch, g_trusted)) {
                g_levelUpActive = true;
                g_levelUpUntil = ms + kLevelUpMs;
            }
        }
        if (n) {
            g_dirty = true;
            if (ocho::isCapture(e)) {
                g_satisfiedActive = true;
                g_satisfiedUntil = ms + kSatisfiedMs;
            }
        }
    }
    if (g_levelUpActive && (int32_t)(ms - g_levelUpUntil) >= 0) g_levelUpActive = false;
    if (g_satisfiedActive && (int32_t)(ms - g_satisfiedUntil) >= 0) g_satisfiedActive = false;

    ocho::State before = g_state;
    ocho::tick(g_state, epoch, g_trusted, dS);
    // idleUptimeS grows every second: only an hour boundary is worth a write (a lost partial hour
    // on a reset is harmless), otherwise /ocho.txt would be rewritten every save interval.
    if (g_state.mood != before.mood || g_state.moodAtLast != before.moodAtLast ||
        g_state.lastActive != before.lastActive || g_state.lastTrusted != before.lastTrusted ||
        before.idleUptimeS / 3600 != g_state.idleUptimeS / 3600)
        g_dirty = true;

    ocho::Plug pl[6];
    plugs(pl);
    bool busy = false;
    for (auto p : pl) busy |= (p == ocho::Plug::Active);

    ocho::AnimInputs in{};
    in.levelUpActive = g_levelUpActive;
    in.satisfiedActive = g_satisfiedActive;
    in.charging = isCharging();
    in.nightAndTrusted = g_trusted && ocho::isNightEpoch(epoch);
    in.batteryLow = getBattery() < 10;
    in.anyRadioBusy = busy;
    g_anim = ocho::chooseAnim(g_state, in);

    if (g_dirty && (ms - g_lastSaveMs) >= kSaveIntervalMs) save();
}

void flush() {
    if (g_begun && g_dirty) save();
}

const ocho::State &state() { return g_state; }
int level() { return ocho::levelOf(g_state.xp); }
ocho::Anim anim() { return g_anim; }

void plugs(ocho::Plug out[6]) {
    using P = ocho::Plug;
    const ui::ToolId ids[6] = {
        ui::ToolId::SubGhz, ui::ToolId::Nrf24, ui::ToolId::Lora, ui::ToolId::Wifi, ui::ToolId::Ble,
        ui::ToolId::Ir
    };
    for (int i = 0; i < 6; i++) out[i] = ui::toolAvailable(ids[i]) ? P::Available : P::Absent;
    if (out[3] != P::Absent && wifiConnected) out[3] = P::Active;
    if (out[4] != P::Absent && BLEConnected) out[4] = P::Active;
}

// NTP > GPS > manual > none (spec §9). "trusted" (night sleep, real-date mood decay) = any source.
static void refreshTrust() {
    g_trusted = ocho::bestTrust(g_ntpTime, g_gpsTime, g_manualTime) != ocho::ClockTrust::None;
}
void setTimeTrusted() {
    g_manualTime = true; // legacy entry point: manual/NTP callers both land here
    refreshTrust();
}
void setClockSource(ocho::ClockTrust src) {
    if (src == ocho::ClockTrust::Ntp) g_ntpTime = true;
    else if (src == ocho::ClockTrust::Gps) g_gpsTime = true;
    else if (src == ocho::ClockTrust::Manual) g_manualTime = true;
    refreshTrust();
}
ocho::ClockTrust clockTrust() { return ocho::bestTrust(g_ntpTime, g_gpsTime, g_manualTime); }
bool timeTrusted() { return g_trusted; }

std::string bubbleLine() {
    uint32_t ms = millis();
    if (!g_capShown) {
        g_capShown = true;
        g_capShownAt = ms;
    }
    if (ms - g_capShownAt < kCapLineMs) return ocho::capLine(hw::currentCap().type);
    return ocho::lineFor(g_anim, ms / kLineRotateMs, level());
}

} // namespace ocho_svc
