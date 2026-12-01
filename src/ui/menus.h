#pragma once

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

} // namespace ui
