#include <ocho_core.h>
#include <unity.h>

using namespace ocho;

void setUp() {}
void tearDown() {}

void test_night_window() {
    TEST_ASSERT_TRUE(isNightEpoch(23 * 3600));
    TEST_ASSERT_TRUE(isNightEpoch(0));
    TEST_ASSERT_TRUE(isNightEpoch(7 * 3600 - 1));
    TEST_ASSERT_FALSE(isNightEpoch(7 * 3600));
    TEST_ASSERT_FALSE(isNightEpoch(22 * 3600 + 3599));
}

void test_counts_and_determinism() {
    for (int a = 0; a <= (int)Anim::LevelUp; a++) {
        Anim an = (Anim)a;
        TEST_ASSERT_TRUE(lineCount(an) >= 3);
        for (uint32_t s = 0; s < 20; s++) {
            std::string l = lineFor(an, s, 7);
            TEST_ASSERT_TRUE(l.size() > 0 && l.size() <= 48);
            TEST_ASSERT_TRUE(l == lineFor(an, s, 7));
            TEST_ASSERT_TRUE(l.find("{n}") == std::string::npos);
        }
    }
}

void test_imposed_lines() {
    TEST_ASSERT_EQUAL_STRING("Je vous vois. Tous les 12.", lineFor(Anim::Idle, 0, 1).c_str());
    TEST_ASSERT_EQUAL_STRING("Encore.", lineFor(Anim::Satisfied, 0, 1).c_str());
    TEST_ASSERT_EQUAL_STRING("Niveau 12. Ça ne suffira pas.", lineFor(Anim::LevelUp, 0, 12).c_str());
    TEST_ASSERT_EQUAL_STRING("Cap RF en place. Je capte.", capLine(CapType::RF));
    TEST_ASSERT_EQUAL_STRING("Cap LoRa en place. Je capte loin.", capLine(CapType::LoRa));
    TEST_ASSERT_EQUAL_STRING("Aucun cap. Je suis aveugle.", capLine(CapType::None));
}

void test_no_tutoiement() {
    // Ocho vouvoie (spec §4.1). No reply may address the user with "tu".
    for (int a = 0; a <= (int)Anim::LevelUp; a++) {
        Anim an = (Anim)a;
        for (int i = 0; i < lineCount(an); i++) {
            std::string l = lineFor(an, i, 7);
            TEST_ASSERT_TRUE(l.find("Tu ") == std::string::npos);
            TEST_ASSERT_TRUE(l.find("tu ") == std::string::npos);
            TEST_ASSERT_TRUE(l.find("-tu") == std::string::npos);
        }
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_night_window);
    RUN_TEST(test_counts_and_determinism);
    RUN_TEST(test_imposed_lines);
    RUN_TEST(test_no_tutoiement);
    return UNITY_END();
}
