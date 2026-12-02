#include "core/view_math.h"

#include <doctest/doctest.h>

#include <cmath>

using namespace annoter;

namespace {
const RectD kA0{0, 0, 3370, 2384};   // landscape A0, points
bool on_grid(double z)
{
    const double k = std::log2(z) * kLevelsPerOctave;
    return std::fabs(k - std::round(k)) < 1e-6;
}
}  // namespace

TEST_CASE("zooms are on the engine's 2^(1/768) grid")
{
    CHECK(quantize_zoom(1.0) == 1.0);
    CHECK(on_grid(quantize_zoom(0.4271)));
    CHECK(quantize_zoom(0.4271) == doctest::Approx(0.4271).epsilon(0.001));
    CHECK(quantize_zoom(-1) == 1.0);
}

TEST_CASE("fit shows the whole page with the margin")
{
    const double z = fit_zoom(kA0, 1388, 856);
    CHECK(kA0.w() * z <= 1388 - 2 * kFitMargin + 1e-9);
    CHECK(kA0.h() * z <= 856 - 2 * kFitMargin + 1e-9);
    CHECK((kA0.w() * z == doctest::Approx(1388 - 2 * kFitMargin) || kA0.h() * z == doctest::Approx(856 - 2 * kFitMargin)));
    PageView v;
    view_fit(v, kA0, 1388, 856);
    CHECK(v.fit);
    CHECK(v.exact());
    CHECK(on_grid(v.zoom));
    CHECK(v.center.x == doctest::Approx(1685));
    CHECK(v.center.y == doctest::Approx(1192));
}

TEST_CASE("wheel notches land on powers of 2^(1/3) and come back to fit")
{
    PageView v;
    view_fit(v, kA0, 1388, 856);
    const double fit = v.zoom;
    view_zoom_at(v, kA0, 1388, 856, next_notch(v.zoom, +1, v.anchor), {694, 428}, false);
    const double k = std::log2(v.zoom) * 3;
    CHECK(std::fabs(k - std::round(k)) < 1e-6);
    CHECK(v.zoom > fit);
    CHECK_FALSE(v.exact());
    CHECK_FALSE(v.fit);
    // out again: stops on fit (the anchor), exactly
    view_zoom_at(v, kA0, 1388, 856, next_notch(v.zoom, -1, v.anchor), {694, 428}, false);
    CHECK(v.zoom == fit);
    CHECK(v.exact());
    // 100 % is exact and on the notch grid
    CHECK(next_notch(0.9, +1, 0) == doctest::Approx(1.0));
    CHECK(next_notch(1.0, +1, 0) == doctest::Approx(std::exp2(1.0 / 3)));
    CHECK(next_notch(1.0, -1, 0) == doctest::Approx(std::exp2(-1.0 / 3)));
}

TEST_CASE("zoom keeps the point under the cursor")
{
    PageView v;
    view_fit(v, kA0, 1388, 856);
    const Vec2d at{300, 200};
    const Vec2d before = screen_to_page(v, {0, 0}, 1388, 856, at);
    view_zoom_at(v, kA0, 1388, 856, 2.0, at, false);
    const Vec2d after = screen_to_page(v, {0, 0}, 1388, 856, at);
    CHECK(after.x == doctest::Approx(before.x).epsilon(1e-9));
    CHECK(after.y == doctest::Approx(before.y).epsilon(1e-9));
    const Vec2d s = page_to_screen(v, {0, 0}, 1388, 856, before);
    CHECK(s.x == doctest::Approx(at.x));
    CHECK(s.y == doctest::Approx(at.y));
}

TEST_CASE("zoom limits")
{
    PageView v;
    view_fit(v, kA0, 1388, 856);
    view_zoom_at(v, kA0, 1388, 856, 1000, {694, 428}, false);
    CHECK(v.zoom <= kZoomMax * 1.001);
    view_zoom_at(v, kA0, 1388, 856, 1e-6, {694, 428}, false);
    CHECK(v.zoom >= min_zoom(fit_zoom(kA0, 1388, 856)) * 0.999);
    CHECK(zoom_percent(0.62) == 62);
}

TEST_CASE("panning keeps the page reachable")
{
    PageView v;
    view_fit(v, kA0, 1388, 856);
    view_zoom_at(v, kA0, 1388, 856, 3.0, {694, 428}, false);
    view_pan(v, kA0, 1388, 856, {-800, -400});
    CHECK_FALSE(v.fit);
    view_pan(v, kA0, 1388, 856, {1e7, 1e7});
    CHECK(v.center.x == doctest::Approx(kA0.x0));
    CHECK(v.center.y == doctest::Approx(kA0.y0));
    const RectD r = visible_rect(v, 1388, 856);
    CHECK(r.w() == doctest::Approx(1388 / v.zoom));
}
