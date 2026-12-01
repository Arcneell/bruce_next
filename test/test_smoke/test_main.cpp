#include <ocho_core.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

void test_version() { TEST_ASSERT_EQUAL_INT(1, ocho::kCoreVersion); }

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_version);
    return UNITY_END();
}
