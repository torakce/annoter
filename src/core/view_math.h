// View geometry of one page: zoom grid, fit, zoom about a point, pan limits.
//
// Units: page coordinates are PDF points in the engine's page frame
// (top-left origin, y down). Screen coordinates are logical pixels (the
// UI's units); the device pixel ratio converts them to device pixels.
// zoom = logical pixels per point, so zoom 1.0 is 100 % (real size).
//
// Zoom grid (PLAN.md, D4): every zoom is a power of 2^(1/768), the
// engine's level grid; wheel notches land on powers of 2^(1/3) so tiles
// are reused. Fit and 100 % are "exact": the engine renders them as is.
#pragma once

namespace annoter {

constexpr int kLevelsPerOctave = 768;
constexpr int kNotchesPerOctave = 3;
constexpr double kZoomMax = 16.0;
constexpr double kZoomMinDefault = 0.1;
constexpr double kFitMargin = 24.0;   // logical px around the page at fit

struct Vec2d {
    double x = 0, y = 0;
};

struct RectD {
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    double w() const { return x1 - x0; }
    double h() const { return y1 - y0; }
};

// Nearest power of 2^(1/768).
double quantize_zoom(double zoom);

// Zoom that shows the whole page in the viewport, with kFitMargin around.
double fit_zoom(const RectD &page, double vp_w, double vp_h);

// Smallest allowed zoom: below fit only down to kZoomMinDefault.
double min_zoom(double fit);

// One notch in (+1) or out (-1) from `zoom`, onto the 2^(1/3) grid; when
// the step crosses `anchor` (the last exact zoom, <= 0 for none) it stops
// there, so in-then-out returns to fit.
double next_notch(double zoom, int direction, double anchor);

struct PageView {
    double zoom = 1.0;   // logical px per point
    Vec2d center;        // page point at the centre of the viewport
    double anchor = 0;   // last exact zoom (fit, 100 %), 0 = none
    bool fit = true;     // follows the viewport size (fit mode)

    // The engine renders this zoom as is (not on the notch grid).
    bool exact() const { return anchor > 0 && zoom == anchor; }
};

// Screen <-> page for a viewport of size vp whose top-left is at `origin`.
Vec2d page_to_screen(const PageView &v, Vec2d origin, double vp_w, double vp_h, Vec2d p);
Vec2d screen_to_page(const PageView &v, Vec2d origin, double vp_w, double vp_h, Vec2d s);

// Part of the page frame visible in the viewport (points, not clipped).
RectD visible_rect(const PageView &v, double vp_w, double vp_h);

// Fit the page: exact zoom, page centred.
void view_fit(PageView &v, const RectD &page, double vp_w, double vp_h);

// Set the zoom keeping the page point under screen offset `at` (relative to
// the viewport's top-left) fixed. `exact` marks fit / 100 %.
void view_zoom_at(PageView &v, const RectD &page, double vp_w, double vp_h, double zoom, Vec2d at,
                  bool exact);

// Pan by a screen delta (logical px).
void view_pan(PageView &v, const RectD &page, double vp_w, double vp_h, Vec2d delta);

// Keeps the page reachable: the centre stays on the page.
void view_clamp(PageView &v, const RectD &page, double vp_w, double vp_h);

// Label of the zoom for the bottom pill: "62 %".
int zoom_percent(double zoom);

}  // namespace annoter
