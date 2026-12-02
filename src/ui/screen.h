#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "canvas.h"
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

// Screen of a live radio graph (spectrum, RSSI, logic trace...): the tool header, a small info line and
// a big value on the left with the mini-Ocho hunting on the right, a full-width plot zone drawn by a
// caller-supplied drawer, a footer line and the hint bar. The Frame sprite is given back after each
// render, so the radio code keeps its RAM. The header (clock, battery) refreshes itself every 10 s.
//
//   ui::PlotScreen s(ui::ToolId::SubGhz, "Spectre");
//   s.setValue("433,92 MHz"); s.setDrawer([&](ui::Canvas &c, const ui::Rect &r) { ... }); s.render();
//   while (...) { update data; s.renderPlot(); }
class PlotScreen {
public:
    using Drawer = std::function<void(Canvas &, const Rect &)>;
    static constexpr Rect kPlot{8, 54, 224, 52}; // rows 54..105; footer baseline 117

    PlotScreen(ToolId tool, const std::string &title);
    void setTitle(const std::string &title) { title_ = title; }
    void setInfo(const std::string &info) { info_ = info; }
    void setValue(const std::string &value) { value_ = value; }
    void setValueColor(uint16_t c) { valueColor_ = c; }
    void setFooter(const std::string &footer) { footer_ = footer; }
    void setHints(const std::vector<Hint> &hints) { hints_ = hints; }
    void setDrawer(Drawer d) { drawer_ = std::move(d); }

    void render();     // the whole screen
    void renderBody(); // everything but the header and the hint bar
    void renderPlot(); // the plot zone and the footer
    uint16_t color() const;

private:
    void scene(Canvas &c, uint32_t ms);
    void zone(const Rect &r);

    ToolId tool_;
    std::string title_, info_, value_, footer_;
    uint16_t valueColor_;
    std::vector<Hint> hints_;
    Drawer drawer_;
    uint32_t lastHeader_ = 0;
};

// Drawing helpers for PlotScreen drawers (screen coordinates; clipped to the band being rendered).
namespace plot {
void panel(Canvas &c, const Rect &r, uint16_t color);                 // faint rounded backdrop
void vline(Canvas &c, int x, int y, int h, uint16_t color);
void hline(Canvas &c, int x, int y, int w, uint16_t color);
void line(Canvas &c, int x0, int y0, int x1, int y1, uint16_t color); // 1 px
void fill(Canvas &c, int x, int y, int w, int h, uint16_t color);
} // namespace plot

// A Frame-rendered information screen (spec look): the tool header, `body` wrapped (paragraphs split on
// "\n\n"), an idle mini-Ocho and a hint bar. When `waitKey`, blocks until a key. Replaces the legacy
// drawMainBorder + padprintln paragraph screens so accents render and the screen can be captured.
void showInfo(ToolId tool, const std::string &title, const std::string &body, bool waitKey = true);

} // namespace ui
