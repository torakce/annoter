// Display benchmark (PLAN.md, section 4): `annoter --bench plan.pdf`
// opens the plan and runs the reference actions one after the other,
// waiting after each until the visible area is sharp, then prints the
// time to sharp and the longest frame (UI freeze) of each action, and
// the peak memory of the process. Synthetic plans only (tools/genplans.py).
#pragma once

#include <string>
#include <vector>

namespace annoter {

class App;

class Bench {
public:
    Bench(std::string pdf, std::string out) : pdf_(std::move(pdf)), out_(std::move(out)) {}
    // Called once per frame; returns true while running.
    bool step(App &app);
    // Whole frame, and its parts: UI and tile integration, drawing
    // commands, present (the GPU catching up shows here).
    void frame_time(double ms, double ui_ms, double draw_ms, double present_ms);
    // Time spent integrating tiles in the frame (for the report).
    void poll_time(double ms);
    bool done() const { return state_ == kDone; }
    bool failed() const { return failed_; }

private:
    struct Row {
        std::string action;
        double sharp_ms = 0, freeze_ms = 0, poll_ms = 0;
        double ui_ms = 0, draw_ms = 0, present_ms = 0;   // of the longest frame
    };
    void start(const char *name);
    void finish();
    void report();

    enum State { kStart = 0, kDone = 100 };
    std::string pdf_, out_;
    int state_ = kStart;
    bool measuring_ = false;
    std::string action_;
    double t0_ = 0, freeze_ = 0, poll_ = 0, deadline_ = 0;
    double ui_ = 0, draw_ = 0, present_ = 0;
    int settled_frames_ = 0;
    bool failed_ = false;
    std::vector<Row> rows_;
};

}  // namespace annoter
