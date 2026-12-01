#include <ocho_core.h>
#include <unity.h>

using namespace ocho;

void setUp() {}
void tearDown() {}

static const uint32_t T0 = 1'700'000'000;
static const uint32_t DAY = 86400;

void test_levels() {
    TEST_ASSERT_EQUAL_UINT32(0, xpForLevel(1));
    TEST_ASSERT_EQUAL_UINT32(50, xpForLevel(2));
    TEST_ASSERT_EQUAL_UINT32(150, xpForLevel(3));
    TEST_ASSERT_EQUAL_INT(1, levelOf(0));
    TEST_ASSERT_EQUAL_INT(2, levelOf(149));
    TEST_ASSERT_EQUAL_INT(3, levelOf(150));
    TEST_ASSERT_EQUAL_INT(50, levelOf(10'000'000));
}

void test_event_table() {
    const int xp[] = {2, 10, 3, 2, 8, 5, 3, 1, 15, 1, 2, 8, 5};
    for (int i = 0; i < (int)Event::Count; i++) TEST_ASSERT_EQUAL_INT(xp[i], xpFor((Event)i));
    TEST_ASSERT_TRUE(isCapture(Event::SubGhzCapture));
    TEST_ASSERT_TRUE(isCapture(Event::LoraPacket));
    TEST_ASSERT_FALSE(isCapture(Event::WifiScan));
    TEST_ASSERT_TRUE(radioOf(Event::WifiHandshake) == Radio::Wifi);
    TEST_ASSERT_TRUE(radioOf(Event::IrCapture) == Radio::Ir);
}

void test_apply_awards_xp_and_mood() {
    State s;
    apply(s, Event::SubGhzCapture, T0, true);
    TEST_ASSERT_EQUAL_UINT32(10, s.xp);
    TEST_ASSERT_EQUAL_UINT8(68, s.mood);
    TEST_ASSERT_EQUAL_UINT8(68, s.moodAtLast);
    TEST_ASSERT_EQUAL_UINT32(T0, s.lastActive);
    TEST_ASSERT_EQUAL_UINT32(T0, s.lastUsed[(int)Radio::SubGhz]);
    apply(s, Event::SubGhzCapture, T0 + 3600, true);
    TEST_ASSERT_EQUAL_UINT8(72, s.mood);
    // untrusted: no lastUsed update, +4 once the radio has been used
    State u;
    apply(u, Event::IrSend, 0, false);
    TEST_ASSERT_EQUAL_UINT8(68, u.mood);
    TEST_ASSERT_EQUAL_UINT32(0, u.lastUsed[(int)Radio::Ir]);
    apply(u, Event::IrSend, 0, false);
    TEST_ASSERT_EQUAL_UINT8(72, u.mood);
    // unused > 24 h -> +8 again
    apply(s, Event::SubGhzScan, T0 + 3600 + DAY + 1, true);
    TEST_ASSERT_EQUAL_UINT8(80, s.mood);
    // cap at 100
    s.mood = 98;
    apply(s, Event::SubGhzScan, T0 + 3600 + DAY + 2, true);
    TEST_ASSERT_EQUAL_UINT8(100, s.mood);
}

void test_level_up_flag() {
    State s;
    s.xp = 45;
    TEST_ASSERT_TRUE(apply(s, Event::SubGhzCapture, T0, true));
    TEST_ASSERT_FALSE(apply(s, Event::SubGhzScan, T0 + 1, true));
}

static State activeState(uint8_t mood) {
    State s;
    s.mood = s.moodAtLast = mood;
    s.lastActive = T0;
    s.lastTrusted = true;
    return s;
}

void test_mood_decays_but_never_below_10() {
    State s = activeState(60);
    tick(s, T0 + DAY + 100, true, 0);
    TEST_ASSERT_EQUAL_UINT8(60, s.mood);
    tick(s, T0 + 3 * DAY, true, 0);
    TEST_ASSERT_EQUAL_UINT8(40, s.mood);
    tick(s, T0 + 30 * DAY, true, 0);
    TEST_ASSERT_EQUAL_UINT8(10, s.mood);
}

void test_mood_untrusted_uses_uptime() {
    State s = activeState(60);
    s.lastTrusted = false;
    tick(s, 0, false, 12 * 3600);
    TEST_ASSERT_EQUAL_UINT8(50, s.mood);
    TEST_ASSERT_EQUAL_UINT32(12 * 3600, s.idleUptimeS);
}

void test_mood_clock_jump_backwards_and_huge_gap() {
    State s = activeState(60);
    tick(s, T0 - 5 * DAY, true, 0);
    TEST_ASSERT_EQUAL_UINT8(60, s.mood);
    TEST_ASSERT_EQUAL_UINT32(T0 - 5 * DAY, s.lastActive);
    State g = activeState(60);
    tick(g, T0 + 400 * DAY, true, 0);
    TEST_ASSERT_EQUAL_UINT8(60, g.mood);
    TEST_ASSERT_EQUAL_UINT32(T0 + 400 * DAY, g.lastActive);
}

void test_anim_priority() {
    State s;
    AnimInputs in{};
    in.levelUpActive = true;
    in.charging = true;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::LevelUp);
    in = AnimInputs{};
    in.satisfiedActive = true;
    in.charging = true;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::Satisfied);
    in = AnimInputs{};
    in.charging = true;
    in.batteryLow = true;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::Charging);
    in = AnimInputs{};
    in.nightAndTrusted = true;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::Sleeping);
    in = AnimInputs{};
    in.batteryLow = true;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::Sleeping);
    in = AnimInputs{};
    in.anyRadioBusy = true;
    s.mood = 20;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::Sulking);
    s.mood = 40;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::Bored);
    s.mood = 60;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::Hunting);
    in.anyRadioBusy = false;
    TEST_ASSERT_TRUE(chooseAnim(s, in) == Anim::Idle);
}

void test_roundtrip() {
    State s;
    s.xp = 1234;
    s.mood = 77;
    s.moodAtLast = 70;
    s.lastActive = T0;
    s.lastTrusted = true;
    s.idleUptimeS = 999;
    for (int i = 0; i < (int)Radio::Count; i++) {
        s.count[i] = 100 + i;
        s.lastUsed[i] = T0 + i;
    }
    State o;
    TEST_ASSERT_TRUE(deserialize(serialize(s), o));
    TEST_ASSERT_EQUAL_UINT32(s.xp, o.xp);
    TEST_ASSERT_EQUAL_UINT8(s.mood, o.mood);
    TEST_ASSERT_EQUAL_UINT8(s.moodAtLast, o.moodAtLast);
    TEST_ASSERT_EQUAL_UINT32(s.lastActive, o.lastActive);
    TEST_ASSERT_EQUAL(s.lastTrusted, o.lastTrusted);
    TEST_ASSERT_EQUAL_UINT32(s.idleUptimeS, o.idleUptimeS);
    TEST_ASSERT_EQUAL_UINT32_ARRAY(s.count, o.count, (int)Radio::Count);
    TEST_ASSERT_EQUAL_UINT32_ARRAY(s.lastUsed, o.lastUsed, (int)Radio::Count);
}

void test_deserialize_rejects_garbage_and_clamps() {
    State o;
    o.xp = 99;
    TEST_ASSERT_FALSE(deserialize("xp=abc", o));
    TEST_ASSERT_EQUAL_UINT32(0, o.xp);
    TEST_ASSERT_EQUAL_UINT8(60, o.mood);
    TEST_ASSERT_FALSE(deserialize("", o));
    TEST_ASSERT_FALSE(deserialize("v=1;xp=-5", o));
    TEST_ASSERT_FALSE(deserialize("v=1;xp=5x", o));
    TEST_ASSERT_FALSE(deserialize("v=1;xp=", o));
    TEST_ASSERT_FALSE(deserialize("v=1;xp=99999999999", o));
    TEST_ASSERT_FALSE(deserialize("v=1;lt=2", o));
    TEST_ASSERT_FALSE(deserialize("v=2;xp=5", o));
    TEST_ASSERT_FALSE(deserialize("garbage", o));
    TEST_ASSERT_FALSE(deserialize("foo=1", o));  // no known key, no version
    TEST_ASSERT_TRUE(deserialize("v=1;mood=250;xp=5", o));
    TEST_ASSERT_EQUAL_UINT8(100, o.mood);
    TEST_ASSERT_EQUAL_UINT32(5, o.xp);
    TEST_ASSERT_TRUE(deserialize("v=1;mood=2;xp=5;zzz=whatever", o));
    TEST_ASSERT_EQUAL_UINT8(10, o.mood);
    TEST_ASSERT_TRUE(deserialize("mood=50", o));  // v missing but a known key parsed
    TEST_ASSERT_EQUAL_UINT8(50, o.mood);
    TEST_ASSERT_TRUE(deserialize("v=1;xp=4000000000", o));
    TEST_ASSERT_EQUAL_UINT32(100'000'000, o.xp);
}

void test_event_counters_drain_and_accumulate() {
    drain(Event::IrSend);
    post(Event::IrSend);
    post(Event::IrSend);
    post(Event::IrSend);
    post(Event::WifiScan);
    TEST_ASSERT_EQUAL_UINT32(3, drain(Event::IrSend));
    TEST_ASSERT_EQUAL_UINT32(0, drain(Event::IrSend));
    TEST_ASSERT_EQUAL_UINT32(1, drain(Event::WifiScan));
}

void test_best_trust_priority() {
    TEST_ASSERT_EQUAL((int)ClockTrust::Ntp, (int)bestTrust(true, true, true));
    TEST_ASSERT_EQUAL((int)ClockTrust::Gps, (int)bestTrust(false, true, true));
    TEST_ASSERT_EQUAL((int)ClockTrust::Manual, (int)bestTrust(false, false, true));
    TEST_ASSERT_EQUAL((int)ClockTrust::None, (int)bestTrust(false, false, false));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_levels);
    RUN_TEST(test_event_table);
    RUN_TEST(test_apply_awards_xp_and_mood);
    RUN_TEST(test_level_up_flag);
    RUN_TEST(test_mood_decays_but_never_below_10);
    RUN_TEST(test_mood_untrusted_uses_uptime);
    RUN_TEST(test_mood_clock_jump_backwards_and_huge_gap);
    RUN_TEST(test_anim_priority);
    RUN_TEST(test_roundtrip);
    RUN_TEST(test_deserialize_rejects_garbage_and_clamps);
    RUN_TEST(test_event_counters_drain_and_accumulate);
    RUN_TEST(test_best_trust_priority);
    return UNITY_END();
}
