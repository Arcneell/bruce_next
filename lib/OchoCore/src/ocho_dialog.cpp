#include "ocho_dialog.h"

namespace ocho {

namespace {

const char kEllipsis[] = "\xE2\x80\xA6";

bool equalsNoCase(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x = static_cast<char>(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = static_cast<char>(y - 'A' + 'a');
        if (x != y) return false;
    }
    return *a == *b;
}

void appendUtf8(std::string &out, uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

// `line` with "…" appended, shortened (whole code points) until it fits.
std::string withEllipsis(const std::string &line, int maxW, const WidthFn &w) {
    std::vector<size_t> bounds{0};
    for (size_t i = 0; i < line.size();) {
        i = utf8Next(line, i, nullptr);
        bounds.push_back(i);
    }
    for (size_t k = bounds.size(); k-- > 0;) {
        std::string cand = line.substr(0, bounds[k]);
        while (!cand.empty() && cand.back() == ' ') cand.pop_back();
        cand += kEllipsis;
        if (w(cand) <= maxW) return cand;
    }
    return "";
}

} // namespace

const char *frenchButtonLabel(const char *label) {
    if (!label) return label;
    if (equalsNoCase(label, "Yes")) return "Oui";
    if (equalsNoCase(label, "No")) return "Non";
    if (equalsNoCase(label, "Ok")) return "OK";
    if (equalsNoCase(label, "Cancel")) return "Annuler";
    return label;
}

int progressPercent(long done, size_t total) {
    if (total == 0) return 100;
    if (done <= 0) return 0;
    if (static_cast<unsigned long>(done) >= total) return 100;
    return static_cast<int>(static_cast<unsigned long long>(done) * 100ULL / total);
}

std::string displayUtf8(const std::string &s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        uint32_t cp;
        const size_t next = utf8Next(s, i, &cp);
        const bool malformed = cp == 0xFFFD && !(next - i == 3 && s.compare(i, 3, "\xEF\xBF\xBD") == 0);
        if (malformed) { // a lone byte: Latin-1
            appendUtf8(out, static_cast<unsigned char>(s[i]));
            i++;
        } else {
            out.append(s, i, next - i);
            i = next;
        }
    }
    return out;
}

size_t codePoints(const std::string &s) {
    size_t n = 0;
    for (size_t i = 0; i < s.size(); n++) i = utf8Next(s, i, nullptr);
    return n;
}

std::string tailFit(const std::string &s, int maxW, const WidthFn &w) {
    if (w(s) <= maxW) return s;
    std::vector<size_t> starts; // byte index of each code point
    for (size_t i = 0; i < s.size(); i = utf8Next(s, i, nullptr)) starts.push_back(i);
    // Drop code points from the front until "…" + the rest fits.
    for (size_t k = 1; k < starts.size(); k++) {
        const std::string cand = kEllipsis + s.substr(starts[k]);
        if (w(cand) <= maxW) return cand;
    }
    return w(kEllipsis) <= maxW ? kEllipsis : "";
}

std::vector<std::string> messageLines(const std::string &s, int maxW, int maxLines, const WidthFn &w) {
    std::vector<std::string> lines;
    if (maxLines <= 0) return lines;
    std::string text;
    for (char c : s)
        if (c != '\r') text += c;
    while (!text.empty() && (text.back() == '\n' || text.back() == ' ')) text.pop_back();
    size_t start = 0;
    while (true) {
        const size_t nl = text.find('\n', start);
        const std::string para = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        const int room = maxLines - static_cast<int>(lines.size());
        if (room <= 0) { // text remains: say so on the last line
            const std::string &last = lines.back();
            const bool cut = last.size() >= 3 && last.compare(last.size() - 3, 3, kEllipsis) == 0;
            if (!cut) lines.back() = withEllipsis(last, maxW, w);
            return lines;
        }
        std::vector<std::string> wrapped = wrap(para, maxW, room, w);
        if (wrapped.empty()) wrapped.push_back("");
        lines.insert(lines.end(), wrapped.begin(), wrapped.end());
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return lines;
}

} // namespace ocho
