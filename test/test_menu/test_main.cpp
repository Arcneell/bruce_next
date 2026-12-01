#include <ocho_core.h>
#include <unity.h>

using namespace ocho;

void setUp() {}
void tearDown() {}

// Esc au niveau 1 remonte au niveau 0, reste dans l'outil.
void test_esc_level1_goes_up() {
    MenuNav n{1, 2, 3};
    MenuStep s = toolMenuStep(n, 4, 5, false, true, false);
    TEST_ASSERT_EQUAL(static_cast<int>(MenuResult::None), static_cast<int>(s.result));
    TEST_ASSERT_EQUAL(0, n.level);
    TEST_ASSERT_EQUAL(2, n.cat); // catégorie conservée
}

// Esc au niveau 0 quitte l'outil.
void test_esc_level0_exits() {
    MenuNav n{0, 1, 0};
    MenuStep s = toolMenuStep(n, 4, 5, false, true, false);
    TEST_ASSERT_EQUAL(static_cast<int>(MenuResult::ExitTool), static_cast<int>(s.result));
}

// OK au niveau 0 sur une catégorie à plusieurs actions descend au niveau 1, première action.
void test_sel_level0_descends() {
    MenuNav n{0, 2, 4};
    MenuStep s = toolMenuStep(n, 4, 5, true, false, false);
    TEST_ASSERT_EQUAL(static_cast<int>(MenuResult::None), static_cast<int>(s.result));
    TEST_ASSERT_EQUAL(1, n.level);
    TEST_ASSERT_EQUAL(2, n.cat);
    TEST_ASSERT_EQUAL(0, n.act);
}

// OK au niveau 1 lance l'action avec cat/act.
void test_sel_level1_runs_action() {
    MenuNav n{1, 2, 3};
    MenuStep s = toolMenuStep(n, 4, 5, true, false, false);
    TEST_ASSERT_EQUAL(static_cast<int>(MenuResult::RunAction), static_cast<int>(s.result));
    TEST_ASSERT_EQUAL(2, s.catOut);
    TEST_ASSERT_EQUAL(3, s.actOut);
    TEST_ASSERT_EQUAL(1, n.level); // on reste sur les tuiles d'actions
}

// Après une action qui pose returnToMenu, on revient aux tuiles d'actions, pas à l'accueil.
void test_action_exit_returns_to_actions() {
    MenuNav n{1, 2, 3};
    MenuStep s = toolMenuStep(n, 4, 5, false, false, true);
    TEST_ASSERT_EQUAL(static_cast<int>(MenuResult::None), static_cast<int>(s.result));
    TEST_ASSERT_EQUAL(1, n.level);
    TEST_ASSERT_EQUAL(3, n.act);
}

// Catégorie à une seule action : OK au niveau 0 lance l'action directement.
void test_single_action_category_runs_directly() {
    MenuNav n{0, 2, 0};
    MenuStep s = toolMenuStep(n, 4, 1, true, false, false);
    TEST_ASSERT_EQUAL(static_cast<int>(MenuResult::RunAction), static_cast<int>(s.result));
    TEST_ASSERT_EQUAL(2, s.catOut);
    TEST_ASSERT_EQUAL(0, s.actOut);
    TEST_ASSERT_EQUAL(0, n.level);
}

// Les index sont bornés quand les données changent.
void test_clamp_nav() {
    MenuNav n{1, 9, 9};
    clampNav(n, 3, 2);
    TEST_ASSERT_EQUAL(2, n.cat);
    TEST_ASSERT_EQUAL(1, n.act);
    MenuNav e{1, 2, 2};
    clampNav(e, 0, 0);
    TEST_ASSERT_EQUAL(0, e.cat);
    TEST_ASSERT_EQUAL(0, e.act);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_esc_level1_goes_up);
    RUN_TEST(test_esc_level0_exits);
    RUN_TEST(test_sel_level0_descends);
    RUN_TEST(test_sel_level1_runs_action);
    RUN_TEST(test_action_exit_returns_to_actions);
    RUN_TEST(test_single_action_category_runs_directly);
    RUN_TEST(test_clamp_nav);
    return UNITY_END();
}
