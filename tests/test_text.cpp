#include "core/text.h"

#include <doctest/doctest.h>

#include <ctime>

using namespace annoter;

TEST_CASE("file name and folder, both separators")
{
    CHECK(file_name("C:\\Plans\\Ligne 4\\a.pdf") == "a.pdf");
    CHECK(folder_of("C:\\Plans\\Ligne 4\\a.pdf") == "C:\\Plans\\Ligne 4");
    CHECK(folder_of("\\\\serveur\\BE\\x.pdf") == "\\\\serveur\\BE");
    CHECK(folder_of("C:\\a.pdf") == "C:\\");
    CHECK(file_name("/home/u/a.pdf") == "a.pdf");
    CHECK(folder_of("/home/u/a.pdf") == "/home/u");
    CHECK(folder_of("/a.pdf") == "/");
    CHECK(folder_of("a.pdf").empty());
}

TEST_CASE("recent file meta, as the design writes it")
{
    CHECK(recent_meta(42, 0) == "42 folios");
    CHECK(recent_meta(42, -1) == "42 folios");
    CHECK(recent_meta(1, 3) == "1 folio \xC2\xB7 3 annotations");
    CHECK(recent_meta(4, 1) == "4 folios \xC2\xB7 1 annotation");
}

TEST_CASE("when a recent file was opened")
{
    std::tm tm{};
    tm.tm_year = 2026 - 1900;
    tm.tm_mon = 11;
    tm.tm_mday = 2;
    tm.tm_hour = 12;
    tm.tm_isdst = -1;
    const long long now = (long long)std::mktime(&tm);
    CHECK(when_label(now - 3600, now) == "Today");
    CHECK(when_label(now - 14 * 86400, now) == "18 Nov");
    CHECK(when_label(now - 400 * 86400, now) == "28 Oct 2025");
    CHECK(when_label(0, now).empty());
}
