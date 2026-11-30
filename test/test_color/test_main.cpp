#include <ocho_core.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

void test_rgb565() { TEST_ASSERT_EQUAL_HEX16(0xFAF5, ocho::rgb565(0xff5ca8)); }

void test_lerp_endpoints() {
    TEST_ASSERT_EQUAL_HEX16(0x0000, ocho::lerp565(0x0000, 0xFFFF, 0));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, ocho::lerp565(0x0000, 0xFFFF, 255));
}

void test_lerp_mid() {
    uint16_t c = ocho::lerp565(0xF800, 0x001F, 128);
    int r = (c >> 11) & 0x1F;
    int b = c & 0x1F;
    TEST_ASSERT_TRUE(r >= 14 && r <= 17);
    TEST_ASSERT_TRUE(b >= 14 && b <= 17);
}

void test_ease() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, ocho::easeOutCubic(0.0f));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, ocho::easeOutCubic(1.0f));
    TEST_ASSERT_TRUE(ocho::easeOutCubic(0.5f) > 0.5f);
}

void test_tween() {
    TEST_ASSERT_EQUAL_FLOAT(100.0f, ocho::tween(0, 100, 300, 150));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, ocho::tween(0, 100, 0, 150));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_rgb565);
    RUN_TEST(test_lerp_endpoints);
    RUN_TEST(test_lerp_mid);
    RUN_TEST(test_ease);
    RUN_TEST(test_tween);
    return UNITY_END();
}
