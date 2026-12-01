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

static int indexOf(const std::vector<std::string> &v, const char *n) {
    for (size_t i = 0; i < v.size(); i++)
        if (v[i] == n) return (int)i;
    return -1;
}

void test_rf_cap() {
    Fake f;
    f.cc1101 = true;
    f.toggles = true;
    f.nrf = true;
    CapResult r = detectCap(f.probes());
    TEST_ASSERT_TRUE(r.type == CapType::RF);
    TEST_ASSERT_TRUE(r.cc1101);
    TEST_ASSERT_TRUE(r.nrf24);
    // No NMEA wait on the RF cap.
    std::vector<std::string> exp = {"safe", "cc1101", "toggles", "nrf24"};
    TEST_ASSERT_TRUE(f.calls == exp);
}

// A VERSION read without the GDO0 clock is not proof enough to drive GPIO6 (SX1262 BUSY on the
// LoRa cap): the NRF24 must not be probed, the LoRa path runs.
void test_cc1101_without_clock_does_not_probe_nrf24() {
    Fake f;
    f.cc1101 = true;
    f.nrf = true;
    f.sx = true;
    CapResult r = detectCap(f.probes());
    TEST_ASSERT_FALSE(f.has("nrf24"));
    TEST_ASSERT_TRUE(r.type == CapType::LoRa);
    TEST_ASSERT_FALSE(r.cc1101);
    std::vector<std::string> exp = {"safe", "cc1101", "toggles", "nmea", "sx1262"};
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
        bool togglesSeen = f.has("toggles") && f.toggles;
        if (togglesSeen) TEST_ASSERT_FALSE(f.has("sx1262"));
        if (togglesSeen) TEST_ASSERT_FALSE(f.has("nmea"));
        // GPIO6 is driven only after GPIO5 toggled, whatever the CC1101 read said.
        if (!togglesSeen) TEST_ASSERT_FALSE(f.has("nrf24"));
        else TEST_ASSERT_TRUE(indexOf(f.calls, "nrf24") > indexOf(f.calls, "toggles"));
    }
}

void test_gdo0_clock_means_rf_cap() {
    Fake f;
    f.toggles = true;
    f.nrf = true;
    CapResult r = detectCap(f.probes());
    TEST_ASSERT_TRUE(r.type == CapType::RF);
    TEST_ASSERT_FALSE(r.cc1101);
    TEST_ASSERT_TRUE(r.nrf24);
    TEST_ASSERT_FALSE(r.sx1262);
    TEST_ASSERT_FALSE(f.has("sx1262"));
    TEST_ASSERT_TRUE(f.has("nrf24"));
    TEST_ASSERT_TRUE(indexOf(f.calls, "nrf24") > indexOf(f.calls, "toggles"));
}

void test_empty_probes_are_noops() {
    CapProbes p;
    CapResult r = detectCap(p);
    TEST_ASSERT_TRUE(r.type == CapType::None);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_rf_cap);
    RUN_TEST(test_cc1101_without_clock_does_not_probe_nrf24);
    RUN_TEST(test_lora_cap_gps_only);
    RUN_TEST(test_lora_cap_sx_only);
    RUN_TEST(test_none);
    RUN_TEST(test_probe_order);
    RUN_TEST(test_gdo0_clock_means_rf_cap);
    RUN_TEST(test_empty_probes_are_noops);
    return UNITY_END();
}
