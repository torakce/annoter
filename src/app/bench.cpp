#include "app/bench.h"

#include "app/app.h"
#include "app/platform.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>

namespace annoter {

void Bench::frame_time(double ms, double ui_ms, double draw_ms, double present_ms)
{
    if (measuring_ && ms > freeze_) {
        freeze_ = ms;
        ui_ = ui_ms;
        draw_ = draw_ms;
        present_ = present_ms;
    }
}

void Bench::poll_time(double ms)
{
    if (measuring_) poll_ = std::max(poll_, ms);
}

void Bench::start(const char *name)
{
    action_ = name;
    t0_ = now_ms();
    freeze_ = 0;
    poll_ = 0;
    ui_ = draw_ = present_ = 0;
    measuring_ = true;
    settled_frames_ = 0;
    deadline_ = t0_ + 120000.0;
}

void Bench::finish()
{
    rows_.push_back({action_, now_ms() - t0_, freeze_, poll_, ui_, draw_, present_});
    measuring_ = false;
    ++state_;
}

bool Bench::step(App &app)
{
    if (state_ == kDone) return false;
    Document *d = app.active_doc();
    const Viewport &vp = app.canvas();
    if (measuring_) {
        // sharp: the engine reports the visible area complete and handed over
        if (d && d->settled()) {
            if (++settled_frames_ >= 1) finish();
        } else if (now_ms() > deadline_) {
            std::fprintf(stderr, "bench: '%s' did not settle\n", action_.c_str());
            failed_ = true;
            finish();
        }
        return true;
    }
    // a detail: 40 % across, 40 % down the drawing area
    const ImVec2 at(vp.x + vp.w * 0.4f, vp.y + vp.h * 0.4f);
    switch (state_) {
    case 0:
        start("Open -> sharp page (fit)");
        app.open_paths({pdf_});
        if (!app.active_doc()) {
            failed_ = true;
            state_ = kDone;
            report();
            return false;
        }
        break;
    case 1:
        start("Zoom to detail (fit -> 300 %)");
        d->zoom_to(3.0, vp, at, false);
        break;
    case 2:
        start("1 wheel notch");
        d->zoom_step(+1, vp, at);
        break;
    case 3:
        start("Pan 800 x 400 px");
        d->pan(ImVec2(-800 * vp.ui_scale, -400 * vp.ui_scale), vp);
        break;
    case 4:
        start("Next page (shown at fit)");
        d->go_to_page(std::min(d->page() + 1, d->pages() - 1), vp);
        break;
    case 5:
        // not timed: back at 300 % on this page, to time the way back
        d->zoom_to(3.0, vp, at, false);
        measuring_ = false;
        action_.clear();
        start("(setup: 300 % on page 2)");
        break;
    case 6:
        rows_.pop_back();
        start("Back to whole page");
        d->fit(vp);
        break;
    default:
        state_ = kDone;
        report();
        return false;
    }
    return true;
}

void Bench::report()
{
    char line[256];
    std::string s = "| Action | Time to sharp | Longest frame | of which UI / draw / present | Longest tile integration |\n"
                    "|---|---:|---:|---:|---:|\n";
    for (const Row &r : rows_) {
        snprintf(line, sizeof line, "| %s | %.2f s | %.0f ms | %.0f / %.0f / %.0f ms | %.0f ms |\n", r.action.c_str(),
                 r.sharp_ms / 1000.0, r.freeze_ms, r.ui_ms, r.draw_ms, r.present_ms, r.poll_ms);
        s += line;
    }
    snprintf(line, sizeof line, "| Peak memory of the process | %.0f MB | | | |\n", peak_memory_bytes() / 1048576.0);
    s += line;
    std::fputs(s.c_str(), stdout);
    std::fflush(stdout);
    if (!out_.empty()) write_file_atomic(out_, s.data(), s.size());
}

}  // namespace annoter
