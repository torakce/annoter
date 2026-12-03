#include "core/svg_path.h"

#include <doctest/doctest.h>

#include <cmath>

using namespace annoter;

TEST_CASE("lines, relative commands and implicit line-tos")
{
    auto p = parse_svg_path("M4 7h16M4 12h16M4 17h16");
    REQUIRE(p.size() == 3);
    CHECK(p[0].points.size() == 2);
    CHECK(p[2].points[1].x == doctest::Approx(20));
    CHECK(p[2].points[1].y == doctest::Approx(17));
    p = parse_svg_path("M14.5 6l-6 6 6 6");
    REQUIRE(p.size() == 1);
    REQUIRE(p[0].points.size() == 3);
    CHECK(p[0].points[1].x == doctest::Approx(8.5));
    CHECK(p[0].points[2].y == doctest::Approx(18));
}

TEST_CASE("closed shapes")
{
    auto p = parse_svg_path("M4 4h7v7H4zM13 4h7v7h-7z");
    REQUIRE(p.size() == 2);
    CHECK(p[0].closed);
    CHECK(p[1].closed);
    CHECK(p[1].points[3].x == doctest::Approx(13));
}

TEST_CASE("arcs: a full circle from two half arcs")
{
    auto p = parse_svg_path("M12 5a7 7 0 1 1 0 14a7 7 0 1 1 0-14z");
    REQUIRE(p.size() == 1);
    for (const auto &q : p[0].points) CHECK(std::hypot(q.x - 12, q.y - 12) == doctest::Approx(7).epsilon(1e-3));
    CHECK(p[0].points.back().y == doctest::Approx(5));
}

TEST_CASE("compact numbers and flags")
{
    // "1.5.5" is 1.5 then .5; arc flags without separators
    auto p = parse_svg_path("M0 0L1.5.5M0 0a1 1 0 01 2 0");
    REQUIRE(p.size() == 2);
    CHECK(p[0].points[1].x == doctest::Approx(1.5));
    CHECK(p[0].points[1].y == doctest::Approx(0.5));
    CHECK(p[1].points.back().x == doctest::Approx(2));
    // the hand icon, with a relative cubic
    p = parse_svg_path("M16 10V8.5a1.5 1.5 0 0 1 3 0v5c0 4-2.7 7-6.5 7-2.8 0-4.4-1.4-5.8-3.6");
    REQUIRE(p.size() == 1);
    CHECK(p[0].points.back().x == doctest::Approx(6.7).epsilon(1e-3));
    CHECK(p[0].points.back().y == doctest::Approx(16.9).epsilon(1e-3));
}

TEST_CASE("malformed data keeps what was read")
{
    auto p = parse_svg_path("M0 0L10 0L");
    REQUIRE(p.size() == 1);
    CHECK(p[0].points.size() == 2);
    CHECK(parse_svg_path("").empty());
    CHECK(parse_svg_path(nullptr).empty());
}
