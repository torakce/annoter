#include "core/settings.h"

#include <doctest/doctest.h>

using namespace annoter;

TEST_CASE("settings round-trip")
{
    Settings s;
    s.dark = false;
    s.window_w = 1600;
    s.window_h = 1000;
    s.maximized = true;
    s.touch_recent("C:\\Plans\\Ligne 4\\Bride|support.pdf", 15, 8, 1000);
    s.touch_recent("/home/u/plans/arbre.pdf", 4, -1, 2000);
    const Settings r = Settings::parse(s.serialize());
    CHECK_FALSE(r.dark);
    CHECK(r.window_w == 1600);
    CHECK(r.window_h == 1000);
    CHECK(r.maximized);
    REQUIRE(r.recent.size() == 2);
    CHECK(r.recent[0].path == "/home/u/plans/arbre.pdf");
    CHECK(r.recent[0].annots == -1);
    CHECK(r.recent[1].path == "C:\\Plans\\Ligne 4\\Bride|support.pdf");
    CHECK(r.recent[1].pages == 15);
    CHECK(r.recent[1].annots == 8);
    CHECK(r.recent[1].opened == 1000);
}

TEST_CASE("recent files: most recent first, at most 10, no duplicates")
{
    Settings s;
    for (int i = 0; i < 15; ++i) s.touch_recent("f" + std::to_string(i) + ".pdf", i + 1, 0, i);
    CHECK(s.recent.size() == (size_t)kMaxRecent);
    CHECK(s.recent.front().path == "f14.pdf");
    s.touch_recent("f10.pdf", -1, -1, 99);
    CHECK(s.recent.front().path == "f10.pdf");
    CHECK(s.recent.front().pages == 11);   // kept
    CHECK(s.recent.size() == (size_t)kMaxRecent);
    s.forget_recent("f10.pdf");
    CHECK(s.recent.size() == (size_t)kMaxRecent - 1);
}

TEST_CASE("settings parse ignores what it does not know")
{
    const Settings s = Settings::parse("# x\r\nfoo=bar\r\ntheme=dark\nwindow=abc\nrecent=bad\nrecent=1|2|3|a.pdf\n");
    CHECK(s.dark);
    CHECK(s.window_w == 0);
    REQUIRE(s.recent.size() == 1);
    CHECK(s.recent[0].path == "a.pdf");
}
