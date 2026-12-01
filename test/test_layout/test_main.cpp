#include <math.h>
#include <ocho_core.h>
#include <unity.h>

using namespace ocho;

void setUp() {}
void tearDown() {}

void test_pack_fits() {
    std::vector<int> xs = packRow({10, 20, 5}, 3, 2, 100);
    TEST_ASSERT_EQUAL_INT(3, xs[0]);
    TEST_ASSERT_EQUAL_INT(15, xs[1]);
    TEST_ASSERT_EQUAL_INT(37, xs[2]);
}

void test_pack_drops_tail() {
    // 0..10, 12..32 fits exactly at xMax 32; the third (and anything after) is dropped.
    std::vector<int> xs = packRow({10, 20, 5, 1}, 0, 2, 32);
    TEST_ASSERT_EQUAL_INT(0, xs[0]);
    TEST_ASSERT_EQUAL_INT(12, xs[1]);
    TEST_ASSERT_EQUAL_INT(-1, xs[2]);
    TEST_ASSERT_EQUAL_INT(-1, xs[3]);
    TEST_ASSERT_EQUAL_INT(-1, packRow({50}, 0, 2, 40)[0]);
    TEST_ASSERT_EQUAL_INT(0, (int)packRow({}, 0, 2, 40).size());
}

void test_spread_space_between() {
    // free = 100 - 30 = 70 over 2 gaps -> 35 each
    std::vector<int> xs = spreadRow({10, 10, 10}, 0, 100);
    TEST_ASSERT_EQUAL_INT(0, xs[0]);
    TEST_ASSERT_EQUAL_INT(45, xs[1]);
    TEST_ASSERT_EQUAL_INT(90, xs[2]);
    // remainder to the left gaps: free 71 -> 36, 35 ; last item ends at x1
    xs = spreadRow({10, 10, 10}, 4, 105);
    TEST_ASSERT_EQUAL_INT(4, xs[0]);
    TEST_ASSERT_EQUAL_INT(50, xs[1]);
    TEST_ASSERT_EQUAL_INT(95, xs[2]);
    TEST_ASSERT_EQUAL_INT(7, spreadRow({10}, 7, 100)[0]);
}

void test_spread_overflow_collapses_gaps() {
    std::vector<int> xs = spreadRow({30, 30}, 0, 40);
    TEST_ASSERT_EQUAL_INT(0, xs[0]);
    TEST_ASSERT_EQUAL_INT(30, xs[1]);
}

void test_radial_focal_and_far() {
    uint8_t row[240];
    radialRow(81, 240, 60, 81, 138, 32, row);
    TEST_ASSERT_EQUAL_UINT8(0, row[60]);
    TEST_ASSERT_EQUAL_UINT8(0, row[59]);
    TEST_ASSERT_EQUAL_UINT8(32, row[239]); // 179.5 px > radius
    // 69.5 px from the focal point: floor(69.5 * 32 / 138) = 16
    TEST_ASSERT_EQUAL_UINT8(16, row[129]);
}

void test_radial_monotonic_and_symmetric() {
    uint8_t row[240];
    radialRow(20, 240, 120, 67, 100, 32, row);
    for (int x = 121; x < 240; x++) TEST_ASSERT_TRUE(row[x] >= row[x - 1]);
    for (int x = 1; x < 120; x++) TEST_ASSERT_TRUE(row[x] <= row[x - 1]);
    for (int d = 0; d < 120; d++) TEST_ASSERT_EQUAL_UINT8(row[120 + d], row[119 - d]);
}

void test_radial_matches_float_reference() {
    uint8_t row[240];
    for (int y = 0; y < 135; y += 7) {
        radialRow(y, 240, 60, 81, 138, 32, row);
        for (int x = 0; x < 240; x++) {
            float dx = x + 0.5f - 60, dy = y + 0.5f - 81;
            float d = sqrtf(dx * dx + dy * dy);
            int ref = (int)(d * 32 / 138);
            if (ref > 32) ref = 32;
            // integer thresholds may round a pixel sitting exactly on a boundary
            TEST_ASSERT_INT_WITHIN(1, ref, row[x]);
        }
    }
}

void test_radial_steps_match_row_and_subrange() {
    // The precomputed-threshold overload must give the same steps as radialRow, also on a sub-range.
    const RadialSteps rs = radialSteps(138, 32);
    uint8_t ref[240], got[240];
    for (int y = 0; y < 135; y += 5) {
        radialRow(y, 240, 60, 81, 138, 32, ref);
        radialRow(rs, y, 0, 240, 60, 81, got);
        TEST_ASSERT_EQUAL_UINT8_ARRAY(ref, got, 240);
        radialRow(rs, y, 37, 133, 60, 81, got);
        TEST_ASSERT_EQUAL_UINT8_ARRAY(ref + 37, got, 133 - 37);
    }
    // Out-of-range arguments are clamped like radialRow does.
    TEST_ASSERT_EQUAL_INT(64, radialSteps(10, 200).steps);
    TEST_ASSERT_EQUAL_INT(1, radialSteps(10, 0).steps);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_pack_fits);
    RUN_TEST(test_pack_drops_tail);
    RUN_TEST(test_spread_space_between);
    RUN_TEST(test_spread_overflow_collapses_gaps);
    RUN_TEST(test_radial_focal_and_far);
    RUN_TEST(test_radial_monotonic_and_symmetric);
    RUN_TEST(test_radial_matches_float_reference);
    RUN_TEST(test_radial_steps_match_row_and_subrange);
    return UNITY_END();
}
