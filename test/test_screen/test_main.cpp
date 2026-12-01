#include <ocho_core.h>
#include <unity.h>

using namespace ocho;

void setUp() {}
void tearDown() {}

// Sans graphe : au moins 4 lignes secondaires tiennent sous la donnée-clé.
void test_action_rows_fit_without_graph() { TEST_ASSERT_GREATER_OR_EQUAL(4, actionRows(6, false)); }

// Avec graphe : la zone est réduite, mais au moins 2 lignes restent.
void test_action_rows_fit_with_graph() { TEST_ASSERT_GREATER_OR_EQUAL(2, actionRows(6, true)); }

// Jamais plus de lignes que demandé, jamais négatif.
void test_action_rows_bounded() {
    TEST_ASSERT_EQUAL(1, actionRows(1, false));
    TEST_ASSERT_EQUAL(0, actionRows(0, true));
    TEST_ASSERT_EQUAL(0, actionRows(-3, false));
}

// Les lignes affichées restent au-dessus de la barre d'aide (y 121) et du graphe.
void test_action_rows_stay_in_zone() {
    const int n = actionRows(99, false);
    TEST_ASSERT_TRUE(kActionLineTop + n * kActionLinePitch <= kActionDataBottom);
    const int g = actionRows(99, true);
    TEST_ASSERT_TRUE(kActionLineTop + g * kActionLinePitch <= kActionGraphTop);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_action_rows_fit_without_graph);
    RUN_TEST(test_action_rows_fit_with_graph);
    RUN_TEST(test_action_rows_bounded);
    RUN_TEST(test_action_rows_stay_in_zone);
    return UNITY_END();
}
