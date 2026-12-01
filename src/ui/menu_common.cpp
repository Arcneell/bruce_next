#include "menu_common.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>
#include <functional>
#include <globals.h>

#include "core/mykeyboard.h"
#include "shell.h"

namespace ui {
namespace menu {

namespace {

constexpr uint16_t kBgOuter = ocho::rgb565(0x0a0f14);
constexpr uint8_t kBgTint = 46; // tool colour in the inner background (mockup: #163a2a for #58e08f)

bool isBackLabel(const String &label) {
    return label.equalsIgnoreCase("Back") || label.equalsIgnoreCase("Retour");
}

// addOptionToMainMenu() (core/utils.cpp): Esc already leaves, and running it on Esc would leave the
// whole tool, so it is hidden without becoming the Esc option.
bool isMainMenuLabel(const String &label) { return label.equalsIgnoreCase("Main Menu"); }

} // namespace

Entries buildEntries(const std::vector<Option> &opts) {
    Entries e;
    for (size_t i = 0; i < opts.size(); i++) {
        if (isBackLabel(opts[i].label)) {
            if (e.back < 0) e.back = static_cast<int>(i);
            continue;
        }
        if (isMainMenuLabel(opts[i].label)) continue;
        e.items.push_back(static_cast<int>(i));
    }
    if (e.items.empty()) { // only Back / Main Menu options: show them, Esc returns -1
        for (size_t i = 0; i < opts.size(); i++) e.items.push_back(static_cast<int>(i));
        e.back = -1;
    }
    return e;
}

int initialEntry(const Entries &e, const std::vector<Option> &opts, int index) {
    for (size_t k = 0; k < e.items.size(); k++)
        if (e.items[k] == index && opts[index].enabled) return static_cast<int>(k);
    for (size_t k = 0; k < e.items.size(); k++)
        if (opts[e.items[k]].enabled) return static_cast<int>(k);
    return -1;
}

Palette palette() {
    Palette p;
    p.tool = currentTool();
    p.accent = tool(p.tool).color; // tool() maps an unknown id to Réglages
    p.bgOuter = kBgOuter;
    p.bgInner = ocho::lerp565(kBgOuter, p.accent, kBgTint);
    return p;
}

Canvas clipped(Canvas &c, const Rect &r) {
    const Rect &k = c.clip();
    const int x0 = std::max(k.x, r.x), y0 = std::max(k.y, r.y);
    const int x1 = std::min(k.x + k.w, r.x + r.w), y1 = std::min(k.y + k.h, r.y + r.h);
    return Canvas(c.spr(), c.oy(), Rect{x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)});
}

bool clipEmpty(const Canvas &c) { return c.clip().w <= 0 || c.clip().h <= 0; }

Rect unite(const Rect &a, const Rect &b) {
    if (a.w <= 0 || a.h <= 0) return b;
    const int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
    const int x1 = std::max(a.x + a.w, b.x + b.w), y1 = std::max(a.y + a.h, b.y + b.h);
    return Rect{x0, y0, x1 - x0, y1 - y0};
}

void pollKeys(Keys &k, bool letters, bool pages) {
    // The input task writes every flag of one scan under this (recursive) lock.
    inputLock();
    const bool up = check(UpPress), down = check(DownPress);
    const bool prev = check(PrevPress), next = check(NextPress);
    const bool nextPage = check(NextPagePress), prevPage = check(PrevPagePress);
    inputUnlock();
    if (check(EscPress)) k.esc = true;
    if (check(SelPress)) k.sel = true;
    check(FnTapPress); // no stats screen from a menu
    if (pages && (nextPage || prevPage)) {
        k.page += (nextPage ? 1 : 0) - (prevPage ? 1 : 0);
    } else {
        if (up) k.dy--;
        else if (prev) k.dx--;
        if (down) k.dy++;
        else if (next) k.dx++;
    }
    if (letters) {
        // (char)-1 without a letter, and char is unsigned on this toolchain.
        const int letter = static_cast<unsigned char>(checkLetterShortcutPress());
        if (k.letter == 0 && isalpha(letter)) k.letter = static_cast<char>(tolower(letter));
    }
    check(AnyKeyPress);
}

void pace(uint32_t frameStart, uint32_t targetMs, Keys &k, bool letters, bool pages) {
    for (bool slept = false;; slept = true) {
        pollKeys(k, letters, pages);
        if (k.any()) break;
        const uint32_t elapsed = millis() - frameStart;
        if (slept && elapsed >= targetMs) break;
        const uint32_t wait = elapsed >= targetMs ? 1 : std::min<uint32_t>(5, targetMs - elapsed);
        vTaskDelay(std::max<TickType_t>(1, pdMS_TO_TICKS(wait)));
    }
}

void publish(uint8_t menuType, const char *title) {
    menuOptionType = menuType;
    menuOptionLabel = title ? title : "";
}

void setHovered(std::vector<Option> &opts, int optionIndex) {
    for (size_t i = 0; i < opts.size(); i++) opts[i].hovered = static_cast<int>(i) == optionIndex;
}

bool callHover(std::vector<Option> &opts, int optionIndex) {
    if (optionIndex < 0 || optionIndex >= static_cast<int>(opts.size())) return false;
    Option &o = opts[optionIndex];
    return o.hover && o.hover(o.hoverPointer, true);
}

int run(std::vector<Option> &opts, int i, bool forced) {
    Frame::get().releaseBuffers(); // the operation gets the RAM of the frame sprite
    Serial.println(String(forced ? "Forcely Selected: " : "Selected: ") + opts[i].label);
    const std::function<void()> op = opts[i].operation; // opts may be rebuilt by the operation
    if (op) op();
    return i;
}

int leave(int result) {
    Frame::get().releaseBuffers();
    return result;
}

int escape(std::vector<Option> &opts, const Entries &e) {
    if (e.back >= 0 && opts[e.back].enabled) return run(opts, e.back, false);
    return leave(-1);
}

int takeForced(const std::vector<Option> &opts) {
    const int forced = forceMenuOption;
    if (forced < 0) return -1;
    forceMenuOption = -1;
    if (forced >= static_cast<int>(opts.size()) || !opts[forced].enabled) return -1;
    return forced;
}

bool onUiTask() {
    const char *name = pcTaskGetName(nullptr);
    return name && strcmp(name, "loopTask") == 0;
}

long clockMinute() { return static_cast<long>(time(nullptr) / 60); }

} // namespace menu
} // namespace ui
