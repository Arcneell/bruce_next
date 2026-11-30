#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ocho_core.h>
#include <unity.h>

using namespace ocho;

void setUp() {}
void tearDown() {}

static Pose makePose(float t, Anim a, Plug p = Plug::Available) {
    Pose s{};
    s.t = t;
    s.anim = a;
    for (auto &pl : s.plugs) pl = p;
    s.chargeLevel = 0;
    return s;
}

static int count(const uint8_t *b, uint8_t v) {
    int n = 0;
    for (int i = 0; i < kSprite * kSprite; i++) n += b[i] == v;
    return n;
}

// Debug helper: set OCHO_DUMP=1 in the environment to print the buffer as ASCII.
static void dump(const char *name, const uint8_t *b) {
    if (!getenv("OCHO_DUMP")) return;
    static const char *map = ".bsrdoeEzc^p0123456789abcdefghijklmnopqrstuvw";
    printf("\n--- %s ---\n", name);
    for (int y = 0; y < kSprite; y++) {
        for (int x = 0; x < kSprite; x++) putchar(map[b[y * kSprite + x] % 44]);
        putchar('\n');
    }
}

void test_deterministic() {
    uint8_t a[kSprite * kSprite], b[kSprite * kSprite];
    Pose p = makePose(1.7f, Anim::Hunting);
    p.plugs[0] = Plug::Active;
    renderOcho(p, a);
    renderOcho(p, b);
    TEST_ASSERT_EQUAL_MEMORY(a, b, sizeof(a));
}

void test_eyes_symmetric_idle() {
    uint8_t b[kSprite * kSprite];
    renderOcho(makePose(1.0f, Anim::Idle), b);
    dump("idle", b);
    TEST_ASSERT_TRUE(count(b, EYE) >= 4);
    for (int y = 0; y < kSprite; y++)
        for (int x = 0; x < kSprite; x++)
            if (b[y * kSprite + x] == EYE) TEST_ASSERT_EQUAL_UINT8(EYE, b[y * kSprite + (31 - x)]);
}

void test_sleeping_has_no_open_eyes() {
    uint8_t b[kSprite * kSprite];
    renderOcho(makePose(1.0f, Anim::Sleeping), b);
    dump("sleeping", b);
    TEST_ASSERT_EQUAL_INT(0, count(b, EYE));
    TEST_ASSERT_EQUAL_INT(0, count(b, EYE_HI));
    TEST_ASSERT_TRUE(count(b, EYE_SHUT) >= 4);
}

void test_absent_plug() {
    uint8_t b[kSprite * kSprite];
    Pose p = makePose(1.0f, Anim::Idle);
    p.plugs[2] = Plug::Absent;
    renderOcho(p, b);
    TEST_ASSERT_EQUAL_INT(0, count(b, PLUG0 + 2));
    TEST_ASSERT_EQUAL_INT(0, count(b, PULSE0 + 2));
    TEST_ASSERT_TRUE(count(b, PLUG_OFF) >= 4);
}

void test_active_plug_has_pulse() {
    uint8_t b[kSprite * kSprite];
    Pose p = makePose(1.0f, Anim::Idle);
    p.plugs[0] = Plug::Active;
    renderOcho(p, b);
    TEST_ASSERT_TRUE(count(b, PULSE0) >= 1);
}

void test_sulking_dims_rim() {
    uint8_t b[kSprite * kSprite];
    renderOcho(makePose(1.0f, Anim::Sulking), b);
    TEST_ASSERT_EQUAL_INT(0, count(b, RIM));
    TEST_ASSERT_TRUE(count(b, RIM_DIM) >= 1);
}

void test_charge_fills() {
    uint8_t b[kSprite * kSprite];
    Pose p = makePose(1.0f, Anim::Charging);
    p.chargeLevel = 6;
    renderOcho(p, b);
    TEST_ASSERT_TRUE(count(b, CHARGE) >= 6);
}

void test_sprite_diff_bounds() {
    uint8_t a[kSprite * kSprite], b[kSprite * kSprite];
    renderOcho(makePose(0.0f, Anim::Idle), a);
    memcpy(b, a, sizeof(a));
    int x0 = -7, y0 = -7, x1 = -7, y1 = -7;
    TEST_ASSERT_FALSE(spriteDiff(a, b, x0, y0, x1, y1));
    TEST_ASSERT_EQUAL_INT(-7, x0); // untouched when identical
    b[5 * kSprite + 9] ^= 1;
    b[20 * kSprite + 3] ^= 1;
    b[7 * kSprite + 30] ^= 1;
    TEST_ASSERT_TRUE(spriteDiff(a, b, x0, y0, x1, y1));
    TEST_ASSERT_EQUAL_INT(3, x0);
    TEST_ASSERT_EQUAL_INT(5, y0);
    TEST_ASSERT_EQUAL_INT(31, x1);
    TEST_ASSERT_EQUAL_INT(21, y1);
}

void test_sprite_diff_idle_motion_spares_the_head() {
    // Between two close animation times only the tentacles move: the head (rows < 15) is unchanged
    // unless the eyes blink, which is what makes partial redraws cheap.
    uint8_t a[kSprite * kSprite], b[kSprite * kSprite];
    renderOcho(makePose(1.0f, Anim::Idle), a);
    renderOcho(makePose(1.1f, Anim::Idle), b);
    int x0, y0, x1, y1;
    TEST_ASSERT_TRUE(spriteDiff(a, b, x0, y0, x1, y1));
    TEST_ASSERT_TRUE(y0 >= 15);
    TEST_ASSERT_TRUE(y1 <= 30);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_deterministic);
    RUN_TEST(test_eyes_symmetric_idle);
    RUN_TEST(test_sleeping_has_no_open_eyes);
    RUN_TEST(test_absent_plug);
    RUN_TEST(test_active_plug_has_pulse);
    RUN_TEST(test_sulking_dims_rim);
    RUN_TEST(test_charge_fills);
    RUN_TEST(test_sprite_diff_bounds);
    RUN_TEST(test_sprite_diff_idle_motion_spares_the_head);
    return UNITY_END();
}
