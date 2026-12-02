#include "core/view_math.h"

#include <algorithm>
#include <cmath>

namespace annoter {

double quantize_zoom(double zoom)
{
    if (!(zoom > 0)) return 1.0;
    const double q = kLevelsPerOctave;
    return std::exp2(std::round(std::log2(zoom) * q) / q);
}

double fit_zoom(const RectD &page, double vp_w, double vp_h)
{
    const double w = std::max(1.0, vp_w - 2 * kFitMargin);
    const double h = std::max(1.0, vp_h - 2 * kFitMargin);
    if (page.w() <= 0 || page.h() <= 0) return 1.0;
    return std::min(w / page.w(), h / page.h());
}

double min_zoom(double fit)
{
    return std::min(kZoomMinDefault, fit > 0 ? fit : kZoomMinDefault);
}

double next_notch(double zoom, int direction, double anchor)
{
    const double n = kNotchesPerOctave;
    double k = std::log2(zoom) * n;
    k = direction > 0 ? std::floor(k + 1e-6) + 1 : std::ceil(k - 1e-6) - 1;
    const double target = std::exp2(k / n);
    if (anchor > 0 && std::min(zoom, target) < anchor && anchor < std::max(zoom, target) &&
        std::fabs(anchor - zoom) > 1e-9 * zoom)
        return anchor;
    return target;
}

Vec2d page_to_screen(const PageView &v, Vec2d origin, double vp_w, double vp_h, Vec2d p)
{
    return {origin.x + vp_w / 2 + (p.x - v.center.x) * v.zoom,
            origin.y + vp_h / 2 + (p.y - v.center.y) * v.zoom};
}

Vec2d screen_to_page(const PageView &v, Vec2d origin, double vp_w, double vp_h, Vec2d s)
{
    return {v.center.x + (s.x - origin.x - vp_w / 2) / v.zoom,
            v.center.y + (s.y - origin.y - vp_h / 2) / v.zoom};
}

RectD visible_rect(const PageView &v, double vp_w, double vp_h)
{
    const double hw = vp_w / 2 / v.zoom, hh = vp_h / 2 / v.zoom;
    return {v.center.x - hw, v.center.y - hh, v.center.x + hw, v.center.y + hh};
}

void view_clamp(PageView &v, const RectD &page, double vp_w, double vp_h)
{
    (void)vp_w;
    (void)vp_h;
    v.center.x = std::clamp(v.center.x, page.x0, page.x1);
    v.center.y = std::clamp(v.center.y, page.y0, page.y1);
}

void view_fit(PageView &v, const RectD &page, double vp_w, double vp_h)
{
    const double z = quantize_zoom(fit_zoom(page, vp_w, vp_h));
    v.zoom = z;
    v.anchor = z;
    v.fit = true;
    v.center = {(page.x0 + page.x1) / 2, (page.y0 + page.y1) / 2};
}

void view_zoom_at(PageView &v, const RectD &page, double vp_w, double vp_h, double zoom, Vec2d at,
                  bool exact)
{
    const double fit = fit_zoom(page, vp_w, vp_h);
    zoom = quantize_zoom(std::clamp(zoom, min_zoom(fit), kZoomMax));
    // the page point under `at` stays under `at`
    const Vec2d p = screen_to_page(v, {0, 0}, vp_w, vp_h, at);
    v.zoom = zoom;
    v.center.x = p.x - (at.x - vp_w / 2) / zoom;
    v.center.y = p.y - (at.y - vp_h / 2) / zoom;
    if (exact) v.anchor = zoom;
    v.fit = false;
    view_clamp(v, page, vp_w, vp_h);
}

void view_pan(PageView &v, const RectD &page, double vp_w, double vp_h, Vec2d delta)
{
    v.center.x -= delta.x / v.zoom;
    v.center.y -= delta.y / v.zoom;
    v.fit = false;
    view_clamp(v, page, vp_w, vp_h);
}

int zoom_percent(double zoom)
{
    return (int)std::lround(zoom * 100.0);
}

}  // namespace annoter
