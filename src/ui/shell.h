#pragma once

#include "theme.h"

// The Ocho shell: boot splash, home screen, stats screen and tool launching. UI (loop) task only.
namespace ui {

void runShell(); // home <-> tools ring <-> tool; never returns

// Animated Ocho home. Returns the tool picked with its letter, or ToolId::Count when OK asks for the
// tools ring. A lone Fn tap opens statsScreen() and comes back here.
ToolId homeScreen();
void statsScreen(); // level, XP, mood and per-radio activity; Esc to leave
void bootSplash();  // <= 1.5 s, any key skips it

// Checks that the tool's cap is present (French message otherwise), saves Ocho, frees the Frame
// buffers, sets the current tool and runs the tool's menu; returns when the user leaves it.
void launchTool(ToolId);
void setCurrentTool(ToolId);
ToolId currentTool(); // context of the running tool, Settings by default

// Drops every pending key press (navigation flags, FnTapPress, typed keystroke).
void flushInput();

} // namespace ui
