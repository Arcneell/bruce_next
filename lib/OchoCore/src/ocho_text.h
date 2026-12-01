#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ocho {

using WidthFn = std::function<int(const std::string &)>;

// Decodes the code point at byte index i into *cp (U+FFFD if malformed) and returns the next index.
size_t utf8Next(const std::string &s, size_t i, uint32_t *cp);

// Truncates on code point boundaries and appends U+2026; returns "" if even "…" does not fit.
std::string ellipsize(const std::string &s, int maxW, const WidthFn &w);

// Greedy word wrap on spaces; the last allowed line is ellipsized if text remains.
std::vector<std::string> wrap(const std::string &s, int maxW, int maxLines, const WidthFn &w);

// UTF-8 for a Latin-1 byte: ASCII (<0x80) unchanged, 0x80..0xFF as the 2-byte sequence. The Cardputer
// keyset stores accented keys as single Latin-1 bytes; the smooth fonts render UTF-8, so typed bytes
// are converted through this.
std::string latin1ToUtf8(unsigned char b);

} // namespace ocho
