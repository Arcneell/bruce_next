#pragma once

// UI kit demo screen, requested by the serial command `ui demo`.
namespace ui {

void requestDemo();     // any task (serial command task)
bool takeDemoRequest(); // UI task: true once per request
void runDemo();         // UI task: animates the demo screen until a key is pressed

} // namespace ui
