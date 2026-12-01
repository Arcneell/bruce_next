#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "canvas.h"
#include "theme.h"

struct Option;

// Shared plumbing of the tile menu and the pill list (menus.h): visible options, colours of the current
// tool, key collection, remote control and running the chosen option. UI (loop) task only.
namespace ui {
namespace menu {

// The options a menu shows. "Back" / "Retour" are hidden (Esc runs them) and so is "Main Menu" (Esc
// returns -1 when there is no Back), unless nothing else is left.
struct Entries {
    std::vector<int> items; // option indices, in display order
    int back = -1;          // hidden Back option run by Esc, -1 when Esc returns -1
};
Entries buildEntries(const std::vector<Option> &opts);
// Entry to select first: the one showing opts[index] when it is enabled, else the first enabled one;
// -1 when nothing is enabled.
int initialEntry(const Entries &, const std::vector<Option> &opts, int index);

// Colours of the tool the menu belongs to (ui::currentTool(), Réglages grey by default).
struct Palette {
    ToolId tool;
    uint16_t accent;
    uint16_t bgInner, bgOuter;
};
Palette palette();

// Copy of `c` whose clip is also limited to `r`; check that the result is not empty (clipEmpty).
Canvas clipped(Canvas &c, const Rect &r);
bool clipEmpty(const Canvas &c);
Rect unite(const Rect &a, const Rect &b); // a.w == 0: b

// Key presses collected between frames: the input task keeps a press visible for one cycle only.
struct Keys {
    bool sel = false, esc = false;
    int dx = 0, dy = 0; // arrows: -> +1, <- -1, down +1, up -1
    int page = 0;       // page keys (pages == true): next +1, previous -1
    char letter = 0;    // typed letter, lower case (letters == true)
    bool any() const { return sel || esc || dx || dy || page || letter; }
};
// Up / down raise PrevPress / NextPress along with UpPress / DownPress: the flags are read together
// under the input lock so an arrow is counted once, in the right axis. pages: a page key swallows the
// next / previous press raised with it; otherwise page keys are dropped.
void pollKeys(Keys &, bool letters, bool pages);
// Sleeps (one tick at least) until `targetMs` after `frameStart` while collecting keys; returns early on
// a key press.
void pace(uint32_t frameStart, uint32_t targetMs, Keys &, bool letters, bool pages);

// Remote control: menu type and title, and the hovered flag of the selected option.
void publish(uint8_t menuType, const char *title);
void setHovered(std::vector<Option> &, int optionIndex);
// Calls the option's hover(ptr, true); true when that callback has drawn the screen itself.
bool callHover(std::vector<Option> &, int optionIndex);

// Releases the Frame sprite and runs opts[i].operation() (from a copy: the operation may rebuild the
// vector). Returns i.
int run(std::vector<Option> &, int optionIndex, bool forced);
// Releases the Frame sprite and returns `result`.
int leave(int result);
// Esc: the hidden Back option when there is one (and it is enabled), else -1.
int escape(std::vector<Option> &, const Entries &);

// Serial `options N`: the forced option index, -1 when none (or not runnable). Consumes the request.
int takeForced(const std::vector<Option> &);

// SEL ignored right after the menu opens, when the key that opened it may still be down.
constexpr uint32_t kSelectGuardMs = 600;
constexpr uint32_t kHeaderMs = 10000; // header refresh (battery)
constexpr uint32_t kFrameMs = 33;     // ~30 fps while something moves
constexpr uint32_t kIdleMs = 10;      // key polling at rest, nothing is drawn

// True on the UI (loop) task, the only one allowed to use the Frame: dialogs raised from another task
// (serial commands, WebUI) draw nothing.
bool onUiTask();

// Clock minute, to refresh the header when it changes.
long clockMinute();

} // namespace menu
} // namespace ui
