#pragma once

#include <WString.h>
#include <cstddef>
#include <cstdint>
#include <vector>

struct Option;

// Ocho renderings of loopOptions() (core/display.cpp). UI (loop) task only.
//
// Both keep loopOptions()'s contract: they return the index of the chosen option after running its
// operation(), or -1 on Esc. Disabled options cannot be chosen, Option::hasColor/color tints an option,
// Option::selected marks it with a dot (current value of a setting).
//
// Options labelled "Back" or "Retour" are not shown: Esc plays their role. Esc on such a menu runs that
// option, as choosing it did, and returns its index; without one Esc returns -1. "Main Menu" options
// (addOptionToMainMenu) are hidden too, but Esc never runs them.
//
// Remote control: menuOptionType / menuOptionLabel describe the menu and Option::hovered follows the
// selection (serial `options`, WebUI); `options N` (forceMenuOption) runs option N, hidden ones included.
//
// Option::hover(ptr, true) is called whenever the option becomes the selected one. When it returns true
// it has drawn the screen itself: the menu leaves the screen alone until another option is selected,
// and then redraws it whole.
//
// The Frame sprite is released before operation() runs and when the menu returns, so the caller gets
// that RAM back; the next menu or shell screen allocates it again.
//
// interpreter: the menu belongs to the JS interpreter; any other menu returns the selected index, without
// running anything, as soon as the interpreter asks to start (interpreter_state > 0).
namespace ui {

// Submenu (MENU_TYPE_SUBMENU): a grid of coloured tiles, 3 columns, 2 rows visible.
int runTileMenu(std::vector<Option> &opts, const char *title, int index, bool interpreter = false);

// Any other list: 5 rows, a pill that glides to the selection, the selected label scrolls when too long.
// letterShortcuts: a typed letter selects the next option starting with it. pageJump > 0: the page keys
// move by that many options.
int runPillList(
    std::vector<Option> &opts, const char *title, int index, bool letterShortcuts, uint16_t pageJump,
    bool interpreter = false
);

// --- Dialogs (dialogs.cpp): the legacy displayX / displayMessage / progressHandler helpers ---
//
// Each one renders a whole Frame (night background, status bar, a rounded card) on the UI (loop) task and
// releases the Frame sprite before returning, so a tool calling it keeps its RAM (a toast also releases it
// before waiting for its key; choice() and the text input keep it while they run). Called from
// another task (serial commands, WebUI), they draw nothing: the legacy wrappers have logged the text.
// When not even a 240x15 band can be allocated, the text goes to the serial log and the dialog keeps its
// key semantics (blind wait / choice).

enum class Tone : uint8_t { Success, Error, Warning, Info, Neutral };
// Success #58e08f, Error #ff5ca8, Warning #ffd34d, Info #5ef2ff; Neutral: the current tool's colour.
uint16_t toneColor(Tone);
// Tone of a legacy stripe colour (TFT_RED: Error, TFT_YELLOW: Warning, TFT_GREEN / TFT_DARKGREEN:
// Success, TFT_BLUE / TFT_CYAN: Info, anything else: Neutral).
Tone toneForLegacyColor(uint16_t bg);

// Centred 200x60 card (radius 10) with a tone border and icon, the text in font M on 3 lines at most
// (ellipsized). It rises 8 px over 120 ms, stays at least 200 ms, then, when waitKey, waits for any key
// (keys pressed meanwhile and the dismissing key are dropped).
void toast(Tone, const String &txt, bool waitKey);
// The same card drawn at once, without pause: a status line a tool refreshes in its loop.
void notice(Tone, const String &txt);

// Message (a newline starts a paragraph, 4 lines at most) and up to three capsule buttons; nullptr
// buttons are left out. Returns the index of the chosen button among the present ones (0 = first
// non-null), as displayMessage() always did, or -1 on Esc (new: displayMessage() had no cancel).
// <- / -> move, OK validates (ignored for 600 ms after opening). "Yes" / "No" / "Ok" / "Cancel" read
// "Oui" / "Non" / "OK" / "Annuler". Legacy accents (TFT_RED...) take the semantic colours.
int8_t choice(const char *msg, const char *l, const char *c, const char *r, uint16_t accent);

// Message (2 lines), a gradient bar in the current tool's colour and the percentage (font S). The whole
// screen is drawn on the first call of a run (done <= 0, another message or total, after another dialog),
// then only the bar, and only when the percentage changes.
void progress(int done, size_t total, const String &msg);
// The next progress() redraws the whole screen.
void forgetProgress();

// --- Text input (text_input.cpp) ---

// What generalKeyboard() (core/mykeyboard.cpp) shows; it keeps all the key logic.
struct TextInputView {
    const char *title;  // what to type
    const String *text; // typed bytes (UTF-8 or Latin-1 bytes from the on-screen keys)
    int maxSize;        // counter: text bytes / maxSize
    bool masked;        // bullets instead of the characters
    const char *keys;   // [rows][cols][2] characters (lower, upper); '\0' = no key
    int rows, cols;
    bool caps;         // upper row of keys
    int selX, selY;    // selection; selY == -1: the action row (OK, caps, delete, space, cancel...)
    int actions;       // action buttons shown (5, + direction, + show/hide)
    bool hasDirection; // one-button boards: direction toggle (index 5)
    bool direction;
    bool passwordToggle; // show/hide button (last index)
    bool showPassword;
};
// Draws the view: the whole screen on the first call, then only what changed. Logs once when no
// sprite can be allocated.
void drawTextInput(const TextInputView &);
// Leaves the text input: drops pending key presses (the closing Esc / Enter does not reach the caller),
// blanks the screen (as the legacy keyboard did) and releases the Frame sprite.
void closeTextInput();

enum class KeySet : uint8_t { Text, Hex, Number };
// keyboard() / hex_keyboard() / num_keyboard() (core/mykeyboard.h): the typed text, or "\x1B" on cancel.
String
textInput(const String &text, int maxSize, const String &title, bool mask = false, KeySet = KeySet::Text);

} // namespace ui
