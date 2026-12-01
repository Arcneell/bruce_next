#include <ocho_core.h>
#include <unity.h>

using namespace ocho;

void setUp() {}
void tearDown() {}

void test_tile_lr() {
    TEST_ASSERT_EQUAL_INT(1, tileMove(0, Dir::Right, 6, 3));
    TEST_ASSERT_EQUAL_INT(0, tileMove(5, Dir::Right, 6, 3));
    TEST_ASSERT_EQUAL_INT(5, tileMove(0, Dir::Left, 6, 3));
}

void test_tile_ud() {
    TEST_ASSERT_EQUAL_INT(4, tileMove(1, Dir::Down, 6, 3));
    TEST_ASSERT_EQUAL_INT(1, tileMove(4, Dir::Down, 6, 3));
    TEST_ASSERT_EQUAL_INT(4, tileMove(2, Dir::Down, 5, 3));
    TEST_ASSERT_EQUAL_INT(4, tileMove(1, Dir::Up, 6, 3));
    TEST_ASSERT_EQUAL_INT(4, tileMove(2, Dir::Up, 5, 3));
    TEST_ASSERT_EQUAL_INT(0, tileMove(0, Dir::Down, 1, 3));
}

void test_scroll() {
    TEST_ASSERT_EQUAL_INT(1, scrollFirstRow(7, 0, 2, 3));
    TEST_ASSERT_EQUAL_INT(0, scrollFirstRow(0, 1, 2, 3));
    TEST_ASSERT_EQUAL_INT(1, scrollFirstRow(4, 1, 2, 3));
    TEST_ASSERT_EQUAL_INT(5, listFirst(9, 0, 5, 12));
    TEST_ASSERT_EQUAL_INT(2, listFirst(2, 4, 5, 12));
    TEST_ASSERT_EQUAL_INT(0, listFirst(1, 0, 5, 3));
}

void test_arc() {
    ArcSlot c = arcSlot(0);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 120.0f, c.x);
    TEST_ASSERT_EQUAL_FLOAT(30.0f, c.size);
    for (int o = -3; o <= 3; o++)
        if (o != 0) TEST_ASSERT_TRUE(c.y < arcSlot((float)o).y);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 240.0f, arcSlot(-1).x + arcSlot(1).x);
    TEST_ASSERT_EQUAL_UINT8(255, c.alpha);
    TEST_ASSERT_EQUAL_UINT8(70, arcSlot(3).alpha);
    TEST_ASSERT_EQUAL_UINT8(70, arcSlot(-3.4f).alpha);
    TEST_ASSERT_EQUAL_UINT8(0, arcSlot(4).alpha);
    TEST_ASSERT_EQUAL_FLOAT(18.0f, arcSlot(2).size);
    TEST_ASSERT_EQUAL_FLOAT(18.0f, arcSlot(5).size);
}

void test_bands() {
    auto b = frameBands(135, 45);
    TEST_ASSERT_EQUAL_UINT(3, b.size());
    TEST_ASSERT_EQUAL_INT(90, b[2].y);
    TEST_ASSERT_EQUAL_INT(45, b[2].h);
    auto d = frameBands(135, 40);
    TEST_ASSERT_EQUAL_UINT(4, d.size());
    int y = 0;
    for (auto &x : d) {
        TEST_ASSERT_EQUAL_INT(y, x.y);
        y += x.h;
    }
    TEST_ASSERT_EQUAL_INT(135, y);
    TEST_ASSERT_EQUAL_INT(15, d[3].h);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_tile_lr);
    RUN_TEST(test_tile_ud);
    RUN_TEST(test_scroll);
    RUN_TEST(test_arc);
    RUN_TEST(test_bands);
    return UNITY_END();
}
