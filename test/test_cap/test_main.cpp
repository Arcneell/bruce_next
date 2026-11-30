#include <ocho_core.h>
#include <string>
#include <unity.h>
#include <vector>

using namespace ocho;

void setUp() {}
void tearDown() {}

struct Fake {
    std::vector<std::string> calls;
    bool cc1101 = false, nrf = false, toggles = false, nmea = false, sx = false;
    CapProbes probes() {
        CapProbes p;
        p.setSharedPinsSafe = [this] { calls.push_back("safe"); };
        p.cc1101OnCs13 = [this] { calls.push_back("cc1101"); return cc1101; };
        p.nrf24OnCs6 = [this] { calls.push_back("nrf24"); return nrf; };
        p.gpio5Toggles = [this] { calls.push_back("toggles"); return toggles; };
        p.nmeaOnRx15 = [this] { calls.push_back("nmea"); return nmea; };
        p.sx1262OnCs5 = [this] { calls.push_back("sx1262"); return sx; };
        return p;
    }
    bool has(const char *n) const {
        for (auto &c : calls)
            if (c == n) return true;
        return false;
    }
};

void test_rf_cap() {
    Fake f;
    f.cc1101 = true;
    f.nrf = true;
    CapResult r = detectCap(f.probes());
    TEST_ASSERT_TRUE(r.type == CapType::RF);
    TEST_ASSERT_TRUE(r.cc1101);
    TEST_ASSERT_TRUE(r.nrf24);
    std::vector<std::string> exp = {"safe", "cc1101", "nrf24"};
    TEST_ASSERT_TRUE(f.calls == exp);
}

void test_lora_cap_gps_only() {
    Fake f;
    f.nmea = true;
    CapResult r = detectCap(f.probes());
    TEST_ASSERT_TRUE(r.type == CapType::LoRa);
    TEST_ASSERT_TRUE(r.gps);
    TEST_ASSERT_FALSE(r.sx1262);
}

void test_lora_cap_sx_only() {
    Fake f;
    f.sx = true;
    CapResult r = detectCap(f.probes());
    TEST_ASSERT_TRUE(r.type == CapType::LoRa);
    TEST_ASSERT_TRUE(r.sx1262);
    TEST_ASSERT_FALSE(r.gps);
}

void test_none() {
    Fake f;
    CapResult r = detectCap(f.probes());
    TEST_ASSERT_TRUE(r.type == CapType::None);
    TEST_ASSERT_FALSE(r.cc1101 || r.nrf24 || r.gps || r.sx1262);
}

void test_probe_order() {
    for (int mask = 0; mask < 32; mask++) {
        Fake f;
        f.cc1101 = mask & 1;
        f.nrf = mask & 2;
        f.toggles = mask & 4;
        f.nmea = mask & 8;
        f.sx = mask & 16;
        detectCap(f.probes());
        TEST_ASSERT_TRUE(f.calls.size() > 0 && f.calls[0] == "safe");
        if (!f.cc1101) TEST_ASSERT_FALSE(f.has("nrf24"));
    }
}

void test_never_drives_lora_pins_when_gdo0_toggles() {
    Fake f;
    f.toggles = true;
    CapResult r = detectCap(f.probes());
    TEST_ASSERT_TRUE(r.type == CapType::Unknown);
    TEST_ASSERT_FALSE(f.has("sx1262"));
    TEST_ASSERT_FALSE(f.has("nrf24"));
}

void test_empty_probes_are_noops() {
    CapProbes p;
    CapResult r = detectCap(p);
    TEST_ASSERT_TRUE(r.type == CapType::None);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_rf_cap);
    RUN_TEST(test_lora_cap_gps_only);
    RUN_TEST(test_lora_cap_sx_only);
    RUN_TEST(test_none);
    RUN_TEST(test_probe_order);
    RUN_TEST(test_never_drives_lora_pins_when_gdo0_toggles);
    RUN_TEST(test_empty_probes_are_noops);
    return UNITY_END();
}
