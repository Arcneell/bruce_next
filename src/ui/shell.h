#pragma once

#include "theme.h"

// The Ocho shell: boot splash, home screen, stats screen and tool launching. UI (loop) task only.
namespace ui {

void runShell(); // home <-> tools ring <-> tool; never returns

// Animated Ocho home. Returns the tool picked with its letter, or ToolId::Count when OK asks for the
// tools ring. A lone Fn tap opens statsScreen() and comes back here.
ToolId homeScreen();
void statsScreen(); // level, XP, mood and per-radio activity; Esc to leave
// Tools ring (Ocho's tentacles reach the tools on an arc), opened on `initial`. Returns the tool picked
// with OK or its letter (unavailable tools too: launchTool() explains), ToolId::Count on Esc.
ToolId ringScreen(ToolId initial);
void bootSplash();  // <= 1.5 s, any key skips it

// Checks that the tool's cap is present (French message otherwise), saves Ocho, frees the Frame
// buffers, sets the current tool and runs the tool's menu; returns when the user leaves it.
void launchTool(ToolId);
void setCurrentTool(ToolId);
ToolId currentTool(); // context of the running tool, Settings by default

// Drops every pending key press (navigation flags, FnTapPress, typed keystroke).
void flushInput();

// Serial `loader open <app>`: any task may queue the request, the UI task runs it (homeScreen()), so
// the app never draws from the serial task while the home screen animates. Accepts the tool names
// (rf/subghz, nrf24, lora, gps, wifi, ble, ir, badusb, config/settings) plus webui and littlefs.
// Returns false for an unknown name.
bool requestLoaderApp(const char *name);
// UI task: consumes a pending request. A tool is returned in `id` (to go through launchTool());
// WebUI / LittleFS run right here and leave `id` = ToolId::Count. False when nothing was pending.
bool takeLoaderRequest(ToolId &id);

} // namespace ui
