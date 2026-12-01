#include <ocho_core.h>
#include <string>
#include <unity.h>

using namespace ocho;

void setUp() {}
void tearDown() {}

// 6 px per code point.
static int fakeW(const std::string &s) { return 6 * static_cast<int>(codePoints(s)); }

void test_french_labels() {
    TEST_ASSERT_EQUAL_STRING("Oui", frenchButtonLabel("Yes"));
    TEST_ASSERT_EQUAL_STRING("Oui", frenchButtonLabel("YES"));
    TEST_ASSERT_EQUAL_STRING("Non", frenchButtonLabel("no"));
    TEST_ASSERT_EQUAL_STRING("OK", frenchButtonLabel("Ok"));
    TEST_ASSERT_EQUAL_STRING("OK", frenchButtonLabel("ok"));
    TEST_ASSERT_EQUAL_STRING("Annuler", frenchButtonLabel("CANCEL"));
    TEST_ASSERT_EQUAL_STRING("Retry", frenchButtonLabel("Retry"));
    TEST_ASSERT_EQUAL_STRING("Yess", frenchButtonLabel("Yess"));
    TEST_ASSERT_EQUAL_STRING("", frenchButtonLabel(""));
    TEST_ASSERT_NULL(frenchButtonLabel(nullptr));
}

void test_progress_percent() {
    TEST_ASSERT_EQUAL_INT(0, progressPercent(0, 10));
    TEST_ASSERT_EQUAL_INT(0, progressPercent(-5, 10));
    TEST_ASSERT_EQUAL_INT(50, progressPercent(5, 10));
    TEST_ASSERT_EQUAL_INT(33, progressPercent(1, 3));
    TEST_ASSERT_EQUAL_INT(100, progressPercent(10, 10));
    TEST_ASSERT_EQUAL_INT(100, progressPercent(11, 10));
    TEST_ASSERT_EQUAL_INT(100, progressPercent(0, 0));
    TEST_ASSERT_EQUAL_INT(99, progressPercent(3999999999L, 4000000000UL));
}

void test_display_utf8() {
    TEST_ASSERT_EQUAL_STRING("abc", displayUtf8("abc").c_str());
    TEST_ASSERT_EQUAL_STRING("\xC3\xA9t\xC3\xA9", displayUtf8("\xC3\xA9t\xC3\xA9").c_str()); // UTF-8 kept
    TEST_ASSERT_EQUAL_STRING("\xC3\xA8", displayUtf8("\xE8").c_str());                       // Latin-1 è
    TEST_ASSERT_EQUAL_STRING("a\xC3\xA7z", displayUtf8("a\xE7z").c_str());                   // Latin-1 ç
    TEST_ASSERT_EQUAL_STRING("\xC2\xB0", displayUtf8("\xB0").c_str());             // lone continuation
    TEST_ASSERT_EQUAL_STRING("\xE2\x80\xA6", displayUtf8("\xE2\x80\xA6").c_str()); // 3-byte kept
    TEST_ASSERT_EQUAL_STRING("\xEF\xBF\xBD", displayUtf8("\xEF\xBF\xBD").c_str()); // real U+FFFD
    TEST_ASSERT_EQUAL_UINT32(3, codePoints(displayUtf8("\xE9t\xE9")));
}

void test_tail_fit() {
    TEST_ASSERT_EQUAL_STRING("hello", tailFit("hello", 30, fakeW).c_str());
    // 10 chars, 5 fit: "…" + last 4
    TEST_ASSERT_EQUAL_STRING(
        "\xE2\x80\xA6"
        "6789",
        tailFit("0123456789", 30, fakeW).c_str()
    );
    TEST_ASSERT_EQUAL_STRING(
        "\xE2\x80\xA6"
        "\xC3\xA9",
        tailFit("\xC3\xA9\xC3\xA9\xC3\xA9", 12, fakeW).c_str()
    );
    TEST_ASSERT_EQUAL_STRING("", tailFit("abc", 5, fakeW).c_str());
}

void test_message_lines() {
    // paragraphs on '\n'
    auto l = messageLines("Are you sure\nto reset?", 120, 4, fakeW);
    TEST_ASSERT_EQUAL_INT(2, l.size());
    TEST_ASSERT_EQUAL_STRING("Are you sure", l[0].c_str());
    TEST_ASSERT_EQUAL_STRING("to reset?", l[1].c_str());
    // wrapping inside a paragraph
    l = messageLines("aaa bbb ccc", 42, 3, fakeW); // 7 chars per line
    TEST_ASSERT_EQUAL_INT(2, l.size());
    TEST_ASSERT_EQUAL_STRING("aaa bbb", l[0].c_str());
    TEST_ASSERT_EQUAL_STRING("ccc", l[1].c_str());
    // too many paragraphs: the last line says text remains
    l = messageLines("one\ntwo\nthree", 60, 2, fakeW);
    TEST_ASSERT_EQUAL_INT(2, l.size());
    TEST_ASSERT_EQUAL_STRING("one", l[0].c_str());
    TEST_ASSERT_EQUAL_STRING("two\xE2\x80\xA6", l[1].c_str());
    // too long within the last allowed line: one ellipsis only
    l = messageLines("aaa bbb ccc ddd\nzzz", 42, 1, fakeW);
    TEST_ASSERT_EQUAL_INT(1, l.size());
    TEST_ASSERT_EQUAL_STRING("aaa bb\xE2\x80\xA6", l[0].c_str());
    // trailing newlines and \r dropped, empty paragraphs kept
    l = messageLines("a\r\n\nb\n\n", 60, 4, fakeW);
    TEST_ASSERT_EQUAL_INT(3, l.size());
    TEST_ASSERT_EQUAL_STRING("", l[1].c_str());
    TEST_ASSERT_EQUAL_STRING("b", l[2].c_str());
    // empty message: one empty line; no room: nothing
    TEST_ASSERT_EQUAL_INT(1, messageLines("", 60, 3, fakeW).size());
    TEST_ASSERT_EQUAL_INT(0, messageLines("x", 60, 0, fakeW).size());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_french_labels);
    RUN_TEST(test_progress_percent);
    RUN_TEST(test_display_utf8);
    RUN_TEST(test_tail_fit);
    RUN_TEST(test_message_lines);
    return UNITY_END();
}
