#pragma once

// UI kit demo screen, requested by the serial command `ui demo`.
namespace ui {

void requestDemo();     // any task (serial command task)
bool takeDemoRequest(); // UI task: true once per request
void runDemo();         // UI task: animates the demo screen until a key is pressed

// `ui preview <name>`: draws one tool screen with synthetic data (no radio needed) until a key, so it
// can be captured on PC with `ui shot`. False for an unknown name. previewNames() lists them.
bool requestPreview(const char *name);
const char *previewNames();

} // namespace ui
