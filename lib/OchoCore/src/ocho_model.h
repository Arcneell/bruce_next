#pragma once

#include <cstdint>
#include <string>

// Ocho's pure model: XP/levels, mood, animation choice, text persistence format and lock-free event
// counters. No Arduino dependency; host-testable.
namespace ocho {

enum class Radio : uint8_t { SubGhz, Nrf24, Lora, Gps, Wifi, Ble, Ir, BadUsb, Count };
enum class Event : uint8_t {
    SubGhzScan,
    SubGhzCapture,
    SubGhzReplay,
    Nrf24Scan,
    Nrf24Find,
    LoraPacket,
    GpsFix,
    WifiScan,
    WifiHandshake,
    BleScan,
    IrSend,
    IrCapture,
    BadUsbRun,
    Count
};

int xpFor(Event);
Radio radioOf(Event);
bool isCapture(Event);

enum class Anim : uint8_t { Idle, Hunting, Satisfied, Bored, Sulking, Sleeping, Charging, LevelUp };

// Source of the trusted clock, best first (spec §9): NTP > GPS > manual > none.
enum class ClockTrust : uint8_t { None, Manual, Gps, Ntp };
// The best available source. The clock is "trusted" (Ocho may sleep at night, mood decays on the real
// date) only when the result is not None.
ClockTrust bestTrust(bool ntp, bool gps, bool manual);

constexpr uint8_t kMoodMin = 10;
constexpr uint8_t kMoodMax = 100;
constexpr uint32_t kXpMax = 100'000'000;
constexpr int kMaxLevel = 50;

struct State {
    uint32_t xp = 0;
    uint8_t mood = 60;
    uint8_t moodAtLast = 60;
    uint32_t lastActive = 0;
    bool lastTrusted = false;
    uint32_t idleUptimeS = 0;
    uint32_t count[(int)Radio::Count] = {};
    uint32_t lastUsed[(int)Radio::Count] = {};
};

uint32_t xpForLevel(int level);  // 25 * n * (n - 1); level 1 = 0 XP
int levelOf(uint32_t xp);        // capped at kMaxLevel

// Applies an event; returns true if the level went up. `trusted` = wall clock is reliable.
bool apply(State&, Event, uint32_t nowEpoch, bool trusted);
// Lazy decay; idleUptimeDeltaS = seconds powered on since the previous tick.
void tick(State&, uint32_t nowEpoch, bool trusted, uint32_t idleUptimeDeltaS);

struct AnimInputs {
    bool levelUpActive, satisfiedActive, charging, nightAndTrusted, batteryLow, anyRadioBusy;
};
Anim chooseAnim(const State&, const AnimInputs&);

std::string serialize(const State&);
// false -> out = State{}. Accepts only plain unsigned decimals for known keys, ignores unknown keys, clamps
// mood to 10..100 and xp to kXpMax. A missing "v" is accepted if at least one known key parsed; a "v" other
// than 1 is rejected.
bool deserialize(const std::string&, State& out);

// Lock-free counters for producers outside the UI task (e.g. WiFi promiscuous callback).
void post(Event);
uint32_t drain(Event);

}  // namespace ocho
