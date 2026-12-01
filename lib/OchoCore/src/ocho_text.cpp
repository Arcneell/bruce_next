#include "ocho_text.h"

namespace ocho {

static const char kEllipsis[] = "\xE2\x80\xA6";

size_t utf8Next(const std::string &s, size_t i, uint32_t *cp) {
    const size_t n = s.size();
    if (i >= n) {
        if (cp) *cp = 0;
        return n;
    }
    unsigned char c = static_cast<unsigned char>(s[i]);
    int extra;
    uint32_t v;
    if (c < 0x80) {
        extra = 0;
        v = c;
    } else if ((c >> 5) == 0x6) {
        extra = 1;
        v = c & 0x1F;
    } else if ((c >> 4) == 0xE) {
        extra = 2;
        v = c & 0x0F;
    } else if ((c >> 3) == 0x1E) {
        extra = 3;
        v = c & 0x07;
    } else {
        if (cp) *cp = 0xFFFD;
        return i + 1;
    }
    size_t j = i + 1;
    for (int k = 0; k < extra; k++, j++) {
        if (j >= n || (static_cast<unsigned char>(s[j]) & 0xC0) != 0x80) {
            if (cp) *cp = 0xFFFD;
            return j;
        }
        v = (v << 6) | (static_cast<unsigned char>(s[j]) & 0x3F);
    }
    if (cp) *cp = v;
    return j;
}

std::string ellipsize(const std::string &s, int maxW, const WidthFn &w) {
    if (w(s) <= maxW) return s;
    const std::string ell(kEllipsis);
    if (w(ell) > maxW) return "";
    std::vector<size_t> bounds; // byte index of the end of each code point
    for (size_t i = 0; i < s.size();) {
        i = utf8Next(s, i, nullptr);
        bounds.push_back(i);
    }
    for (size_t k = bounds.size(); k-- > 0;) {
        // keep the first k code points
        std::string cand = (k == 0 ? std::string() : s.substr(0, bounds[k - 1])) + ell;
        if (w(cand) <= maxW) return cand;
    }
    return ell;
}

std::vector<std::string> wrap(const std::string &s, int maxW, int maxLines, const WidthFn &w) {
    std::vector<std::string> lines;
    if (maxLines <= 0) return lines;
    // split into words
    std::vector<std::string> words;
    {
        size_t i = 0;
        while (i < s.size()) {
            while (i < s.size() && s[i] == ' ') i++;
            size_t st = i;
            while (i < s.size() && s[i] != ' ') i++;
            if (i > st) words.push_back(s.substr(st, i - st));
        }
    }
    size_t wi = 0;
    while (wi < words.size()) {
        if (static_cast<int>(lines.size()) == maxLines - 1) {
            std::string rest;
            for (size_t k = wi; k < words.size(); k++) rest += (k > wi ? " " : "") + words[k];
            lines.push_back(ellipsize(rest, maxW, w));
            return lines;
        }
        std::string line = words[wi++];
        if (w(line) > maxW) { // single over-long word: cut it, remainder goes to next line
            std::string head, tail;
            size_t i = 0, last = 0;
            while (i < line.size()) {
                size_t nx = utf8Next(line, i, nullptr);
                if (w(line.substr(0, nx)) > maxW) break;
                last = nx;
                i = nx;
            }
            if (last == 0) last = utf8Next(line, 0, nullptr); // guarantee progress
            tail = line.substr(last);
            line = line.substr(0, last);
            if (!tail.empty()) words.insert(words.begin() + wi, tail);
        } else {
            while (wi < words.size() && w(line + " " + words[wi]) <= maxW) line += " " + words[wi++];
        }
        lines.push_back(line);
    }
    return lines;
}

std::string latin1ToUtf8(unsigned char b) {
    if (b < 0x80) return std::string(1, (char)b);
    std::string out;
    out += (char)(0xC0 | (b >> 6));
    out += (char)(0x80 | (b & 0x3F));
    return out;
}

} // namespace ocho
