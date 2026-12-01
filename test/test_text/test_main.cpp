#include <ocho_core.h>
#include <string>
#include <unity.h>

void setUp() {}
void tearDown() {}

static int fakeW(const std::string &s) {
    int n = 0;
    uint32_t cp;
    for (size_t i = 0; i < s.size();) {
        i = ocho::utf8Next(s, i, &cp);
        n++;
    }
    return 6 * n;
}

static bool validUtf8(const std::string &s) {
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        if (n < 0 || i + n >= s.size()) return false;
        for (int k = 1; k <= n; k++)
            if (((unsigned char)s[i + k] & 0xC0) != 0x80) return false;
        i += n + 1;
    }
    return true;
}

static bool endsWithEllipsis(const std::string &s) {
    const std::string e = "\xE2\x80\xA6";
    return s.size() >= 3 && s.compare(s.size() - 3, 3, e) == 0;
}

void test_utf8_decodes_accents() {
    std::string s = "é";
    uint32_t cp = 0;
    size_t next = ocho::utf8Next(s, 0, &cp);
    TEST_ASSERT_EQUAL_HEX32(0xE9, cp);
    TEST_ASSERT_EQUAL_UINT(2, next);
}

void test_ellipsize_fits_unchanged() { TEST_ASSERT_EQUAL_STRING("Capturer", ocho::ellipsize("Capturer", 60, fakeW).c_str()); }

void test_ellipsize_never_splits_multibyte() {
    const std::string src = "Récupérer réseaux évités";
    for (int maxW = 6; maxW <= 120; maxW++) {
        std::string r = ocho::ellipsize(src, maxW, fakeW);
        TEST_ASSERT_TRUE(validUtf8(r));
        TEST_ASSERT_TRUE(fakeW(r) <= maxW);
        if (r != src) TEST_ASSERT_TRUE(endsWithEllipsis(r));
    }
}

void test_wrap_two_lines() {
    auto lines = ocho::wrap("Branche le Cap RF pour utiliser Sub-GHz", 120, 2, fakeW);
    TEST_ASSERT_EQUAL_UINT(2, lines.size());
    for (auto &l : lines) TEST_ASSERT_TRUE(fakeW(l) <= 120);
    TEST_ASSERT_TRUE(endsWithEllipsis(lines[1]));
}

void test_ellipsize_too_narrow() { TEST_ASSERT_EQUAL_STRING("", ocho::ellipsize("Capturer", 5, fakeW).c_str()); }

void test_latin1_to_utf8() {
    // Latin-1 0xE9 (e-acute) -> UTF-8 0xC3 0xA9; same 2-byte shape for every 0x80..0xFF byte.
    std::string e = ocho::latin1ToUtf8(0xE9);
    TEST_ASSERT_EQUAL_UINT32(2, e.size());
    TEST_ASSERT_EQUAL_HEX8(0xC3, (unsigned char)e[0]);
    TEST_ASSERT_EQUAL_HEX8(0xA9, (unsigned char)e[1]);
    std::string a = ocho::latin1ToUtf8(0xE0); // a-grave -> 0xC3 0xA0
    TEST_ASSERT_EQUAL_HEX8(0xC3, (unsigned char)a[0]);
    TEST_ASSERT_EQUAL_HEX8(0xA0, (unsigned char)a[1]);
    std::string ascii = ocho::latin1ToUtf8('A'); // ASCII unchanged
    TEST_ASSERT_EQUAL_UINT32(1, ascii.size());
    TEST_ASSERT_EQUAL_HEX8('A', (unsigned char)ascii[0]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_utf8_decodes_accents);
    RUN_TEST(test_ellipsize_fits_unchanged);
    RUN_TEST(test_ellipsize_never_splits_multibyte);
    RUN_TEST(test_wrap_two_lines);
    RUN_TEST(test_ellipsize_too_narrow);
    RUN_TEST(test_latin1_to_utf8);
    return UNITY_END();
}
