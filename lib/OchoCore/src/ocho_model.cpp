#include "ocho_model.h"

#include <algorithm>
#include <atomic>

namespace ocho {

namespace {

constexpr int kEvents = (int)Event::Count;
constexpr int kRadios = (int)Radio::Count;

constexpr int kXp[kEvents] = {2, 10, 3, 2, 8, 5, 3, 1, 15, 1, 2, 8, 5};
constexpr Radio kRadioOf[kEvents] = {Radio::SubGhz, Radio::SubGhz, Radio::SubGhz, Radio::Nrf24, Radio::Nrf24,
                                     Radio::Lora,   Radio::Gps,    Radio::Wifi,   Radio::Wifi,  Radio::Ble,
                                     Radio::Ir,     Radio::Ir,     Radio::BadUsb};

constexpr uint32_t kDay = 86400;
constexpr uint32_t kMaxIdle = 365 * kDay;
constexpr uint32_t kUptimePerDay = 6 * 3600;

std::atomic<uint32_t> gCounters[kEvents];

uint8_t clampMood(int64_t m) {
    return (uint8_t)std::min<int64_t>(kMoodMax, std::max<int64_t>(kMoodMin, m));
}

}  // namespace

int xpFor(Event e) { return (int)e < kEvents ? kXp[(int)e] : 0; }

Radio radioOf(Event e) { return (int)e < kEvents ? kRadioOf[(int)e] : Radio::SubGhz; }

bool isCapture(Event e) {
    switch (e) {
        case Event::SubGhzCapture:
        case Event::Nrf24Find:
        case Event::WifiHandshake:
        case Event::IrCapture:
        case Event::LoraPacket: return true;
        default: return false;
    }
}

uint32_t xpForLevel(int level) {
    if (level < 1) level = 1;
    return 25u * (uint32_t)level * (uint32_t)(level - 1);
}

int levelOf(uint32_t xp) {
    int lvl = 1;
    while (lvl < kMaxLevel && xp >= xpForLevel(lvl + 1)) lvl++;
    return lvl;
}

bool apply(State& s, Event e, uint32_t now, bool trusted) {
    if ((int)e >= kEvents) return false;
    const int r = (int)radioOf(e);
    const int before = levelOf(s.xp);

    bool bonus;
    if (trusted) {
        // never used with a trusted clock, or unused for more than 24 h
        bonus = s.lastUsed[r] == 0 || (now > s.lastUsed[r] && now - s.lastUsed[r] > kDay);
    } else {
        // clock unusable: only "never used at all" qualifies
        bonus = s.lastUsed[r] == 0 && s.count[r] == 0;
    }

    s.xp = std::min<uint32_t>(kXpMax, s.xp + (uint32_t)xpFor(e));
    s.mood = clampMood((int64_t)s.mood + (bonus ? 8 : 4));
    s.moodAtLast = s.mood;
    s.lastActive = now;
    s.lastTrusted = trusted;
    s.idleUptimeS = 0;
    if (s.count[r] != UINT32_MAX) s.count[r]++;
    if (trusted) s.lastUsed[r] = now;
    return levelOf(s.xp) > before;
}

void tick(State& s, uint32_t now, bool trusted, uint32_t idleUptimeDeltaS) {
    uint32_t days;
    if (trusted && s.lastTrusted) {
        if (now < s.lastActive || now - s.lastActive > kMaxIdle) {
            s.lastActive = now;  // clock jump or absurd gap: no penalty, re-anchor
            return;
        }
        days = (now - s.lastActive) / kDay;
    } else {
        s.idleUptimeS =
            idleUptimeDeltaS > UINT32_MAX - s.idleUptimeS ? UINT32_MAX : s.idleUptimeS + idleUptimeDeltaS;
        days = s.idleUptimeS / kUptimePerDay;
    }
    if (days >= 2) {
        const uint8_t decayed = clampMood((int64_t)s.moodAtLast - 10 * ((int64_t)days - 1));
        s.mood = std::min(s.mood, decayed);  // decay never raises the mood
    }
}

Anim chooseAnim(const State& s, const AnimInputs& in) {
    if (in.levelUpActive) return Anim::LevelUp;
    if (in.satisfiedActive) return Anim::Satisfied;
    if (in.charging) return Anim::Charging;
    if (in.nightAndTrusted || in.batteryLow) return Anim::Sleeping;  // charging already handled above
    if (s.mood < 25) return Anim::Sulking;
    if (s.mood < 45) return Anim::Bored;
    if (in.anyRadioBusy) return Anim::Hunting;
    return Anim::Idle;
}

std::string serialize(const State& s) {
    std::string o = "v=1;xp=" + std::to_string(s.xp) + ";mood=" + std::to_string(s.mood) +
                    ";mal=" + std::to_string(s.moodAtLast) + ";la=" + std::to_string(s.lastActive) +
                    ";lt=" + (s.lastTrusted ? "1" : "0") + ";iu=" + std::to_string(s.idleUptimeS);
    for (int i = 0; i < kRadios; i++) o += ";c" + std::to_string(i) + "=" + std::to_string(s.count[i]);
    for (int i = 0; i < kRadios; i++) o += ";u" + std::to_string(i) + "=" + std::to_string(s.lastUsed[i]);
    return o;
}

namespace {

// Plain unsigned decimal that fits in uint32_t; no sign, spaces or suffix.
bool parseU32(const std::string& v, uint32_t& out) {
    if (v.empty() || v.size() > 10) return false;
    uint64_t n = 0;
    for (char c : v) {
        if (c < '0' || c > '9') return false;
        n = n * 10 + (uint64_t)(c - '0');
    }
    if (n > UINT32_MAX) return false;
    out = (uint32_t)n;
    return true;
}

}  // namespace

bool deserialize(const std::string& str, State& out) {
    State s;
    bool known = false, versionSeen = false;
    size_t pos = 0;
    while (pos <= str.size()) {
        size_t end = str.find(';', pos);
        if (end == std::string::npos) end = str.size();
        const std::string tok = str.substr(pos, end - pos);
        pos = end + 1;
        if (tok.empty()) continue;  // tolerate stray/trailing ';'
        const size_t eq = tok.find('=');
        if (eq == std::string::npos || eq == 0) {
            out = State{};
            return false;
        }
        const std::string key = tok.substr(0, eq), val = tok.substr(eq + 1);

        uint32_t* dst = nullptr;
        bool isMood = false, isMal = false, isXp = false, isLt = false, isVer = false;
        uint32_t tmp = 0;
        if (key == "v") isVer = true;
        else if (key == "xp") isXp = true;
        else if (key == "mood") isMood = true;
        else if (key == "mal") isMal = true;
        else if (key == "la") dst = &s.lastActive;
        else if (key == "lt") isLt = true;
        else if (key == "iu") dst = &s.idleUptimeS;
        else if (key.size() == 2 && (key[0] == 'c' || key[0] == 'u') && key[1] >= '0' &&
                 key[1] < '0' + kRadios)
            dst = (key[0] == 'c' ? s.count : s.lastUsed) + (key[1] - '0');
        else continue;  // unknown key: ignored

        if (!parseU32(val, tmp)) {
            out = State{};
            return false;
        }
        if (isVer) {
            if (tmp != 1) {
                out = State{};
                return false;
            }
            versionSeen = true;
            continue;
        }
        known = true;
        if (isXp) s.xp = std::min<uint32_t>(tmp, kXpMax);
        else if (isMood) s.mood = clampMood(tmp);
        else if (isMal) s.moodAtLast = clampMood(tmp);
        else if (isLt) {
            if (tmp > 1) {
                out = State{};
                return false;
            }
            s.lastTrusted = tmp == 1;
        } else *dst = tmp;
    }
    if (!known && !versionSeen) {
        out = State{};
        return false;
    }
    out = s;
    return true;
}

void post(Event e) {
    if ((int)e < kEvents) gCounters[(int)e].fetch_add(1, std::memory_order_relaxed);
}

uint32_t drain(Event e) {
    return (int)e < kEvents ? gCounters[(int)e].exchange(0, std::memory_order_relaxed) : 0;
}

ClockTrust bestTrust(bool ntp, bool gps, bool manual) {
    if (ntp) return ClockTrust::Ntp;
    if (gps) return ClockTrust::Gps;
    if (manual) return ClockTrust::Manual;
    return ClockTrust::None;
}

}  // namespace ocho
