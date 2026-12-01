#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "ocho_text.h"

// Pure helpers of the dialogs, progress bar and text input (src/ui/dialogs.cpp, text_input.cpp).
namespace ocho {

// French label of a legacy dialog button: "Yes" / "No" / "Ok" / "Cancel" (any case) become "Oui" / "Non"
// / "OK" / "Annuler"; any other label (or nullptr) is returned unchanged.
const char *frenchButtonLabel(const char *label);

// Progress in percent, 0..100. A negative `done` counts as 0, `done` beyond `total` as 100; total == 0
// means there is nothing left to do (100).
int progressPercent(long done, size_t total);

// Valid UTF-8 for drawing: well-formed UTF-8 sequences are kept, any other byte is read as Latin-1
// (the on-screen AZERTY / QWERTZ keys add single Latin-1 bytes such as 0xE9).
std::string displayUtf8(const std::string &s);

// Number of code points of a valid UTF-8 string.
size_t codePoints(const std::string &s);

// The end of `s` that fits in maxW, preceded by "…" when the start had to go (a text field shows the
// characters being typed).
std::string tailFit(const std::string &s, int maxW, const WidthFn &w);

// Lines of a dialog message: paragraphs split on '\n', each wrapped on spaces, maxLines in all. When
// text remains, the last line is ellipsized. Empty paragraphs keep their (empty) line.
std::vector<std::string> messageLines(const std::string &s, int maxW, int maxLines, const WidthFn &w);

} // namespace ocho
