#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "theme.h"
#include "widgets.h"

namespace ui {

// Screen of a running tool action (spec §5.4): the tool header, a context line, the key value in big
// type, secondary label/value lines, an optional live bar graph, a mini-Ocho hunting in the top-right
// corner and the hint bar. Everything goes through the Frame, whose sprite is given back after each
// render: the radio code running between two renders keeps its RAM.
//
//   ui::ActionScreen s(ui::ToolId::SubGhz, "Capture");
//   s.setContext("› 433,92 MHz"); s.setKeyValue("En écoute…"); s.setHunting(true); s.render();
//   while (...) { s.setLine(0, "RSSI", "-62 dBm"); s.renderValue(); s.animate(); }
class ActionScreen {
public:
    ActionScreen(ToolId tool, const std::string &title);

    void setTitle(const std::string &title);
    void setContext(const std::string &context);
    void setKeyValue(const std::string &value);
    void setKeyColor(uint16_t color); // default: the tool colour
    // Secondary lines, top to bottom; the ones that do not fit (ocho::actionRows) are not drawn.
    void clearLines();
    void addLine(const std::string &label, const std::string &value);
    void setLine(int index, const std::string &label, const std::string &value); // grows the list
    // Live bar graph, values 0..100 left to right; empty = no graph.
    void setGraph(const std::vector<uint8_t> &bars);
    void setHunting(bool on);
    void setHints(const std::vector<Hint> &hints); // default: Esc retour

    void render();      // the whole screen
    void renderValue(); // the data zone only (context, key value, lines, graph, mini-Ocho)
    void animate();     // the mini-Ocho only, at most every 100 ms (cheap to call in a loop)

    ToolId tool() const { return tool_; }

private:
    struct Line {
        std::string label, value;
    };
    void scene(Canvas &c, uint32_t ms) const;

    ToolId tool_;
    std::string title_, context_, value_;
    uint16_t keyColor_;
    std::vector<Line> lines_;
    std::vector<uint8_t> graph_;
    std::vector<Hint> hints_;
    bool hunting_ = false;
    uint32_t lastAnim_ = 0;
};

// A Frame-rendered information screen (spec look): the tool header, `body` wrapped (paragraphs split on
// "\n\n"), an idle mini-Ocho and a hint bar. When `waitKey`, blocks until a key. Replaces the legacy
// drawMainBorder + padprintln paragraph screens so accents render and the screen can be captured.
void showInfo(ToolId tool, const std::string &title, const std::string &body, bool waitKey = true);

} // namespace ui
