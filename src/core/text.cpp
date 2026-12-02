#include "core/text.h"

#include <ctime>

namespace annoter {

namespace {

bool local_tm(long long t, std::tm &out)
{
    const std::time_t tt = (std::time_t)t;
#ifdef _WIN32
    return localtime_s(&out, &tt) == 0;
#else
    return localtime_r(&tt, &out) != nullptr;
#endif
}

}  // namespace

std::string file_name(const std::string &path)
{
    const auto i = path.find_last_of("/\\");
    return i == std::string::npos ? path : path.substr(i + 1);
}

std::string folder_of(const std::string &path)
{
    const auto i = path.find_last_of("/\\");
    if (i == std::string::npos) return std::string();
    if (i == 0) return path.substr(0, 1);                       // "/file"
    if (i == 2 && path[1] == ':') return path.substr(0, 3);     // "C:\file"
    return path.substr(0, i);
}

std::string count_label(int n, const char *singular, const char *plural)
{
    return std::to_string(n) + " " + (n == 1 ? singular : plural);
}

std::string recent_meta(int pages, int annots)
{
    std::string s = count_label(pages, "folio", "folios");
    if (annots > 0) s += " \xC2\xB7 " + count_label(annots, "annotation", "annotations");
    return s;
}

std::string when_label(long long opened, long long now)
{
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    std::tm a{}, b{};
    if (opened <= 0 || !local_tm(opened, a) || !local_tm(now, b)) return std::string();
    if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday) return "Today";
    std::string s = std::to_string(a.tm_mday) + " " + months[a.tm_mon];
    if (a.tm_year != b.tm_year) s += " " + std::to_string(1900 + a.tm_year);
    return s;
}

}  // namespace annoter
