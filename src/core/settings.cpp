#include "core/settings.h"

#include <algorithm>
#include <cstdlib>
#include <cstdio>

namespace annoter {

// No iostreams: they would add half a megabyte to the exe.
std::string Settings::serialize() const
{
    std::string o = "# Annoter settings\n";
    o += std::string("theme=") + (dark ? "dark" : "light") + "\n";
    if (window_w > 0 && window_h > 0)
        o += "window=" + std::to_string(window_w) + " " + std::to_string(window_h) + " " + (maximized ? "1" : "0") + "\n";
    for (const auto &r : recent)
        o += "recent=" + std::to_string(r.opened) + "|" + std::to_string(r.pages) + "|" + std::to_string(r.annots) + "|" +
             r.path + "\n";
    return o;
}

Settings Settings::parse(const std::string &text)
{
    Settings s;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos) nl = text.size();
        std::string line = text.substr(pos, nl - pos);
        pos = nl + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
        if (key == "theme") {
            s.dark = val != "light";
        } else if (key == "window") {
            int w = 0, h = 0, m = 0;
            if (std::sscanf(val.c_str(), "%d %d %d", &w, &h, &m) >= 2) {
                if (w > 0 && h > 0 && w < 100000 && h < 100000) {
                    s.window_w = w;
                    s.window_h = h;
                    s.maximized = m != 0;
                }
            }
        } else if (key == "recent") {
            // opened|pages|annots|path -- the path is last and may hold '|'
            size_t a = val.find('|'), b, c;
            if (a == std::string::npos || (b = val.find('|', a + 1)) == std::string::npos ||
                (c = val.find('|', b + 1)) == std::string::npos)
                continue;
            RecentFile r;
            r.opened = std::strtoll(val.substr(0, a).c_str(), nullptr, 10);
            r.pages = std::atoi(val.substr(a + 1, b - a - 1).c_str());
            r.annots = std::atoi(val.substr(b + 1, c - b - 1).c_str());
            r.path = val.substr(c + 1);
            if (r.path.empty() || (int)s.recent.size() >= kMaxRecent) continue;
            if (std::none_of(s.recent.begin(), s.recent.end(),
                             [&](const RecentFile &x) { return x.path == r.path; }))
                s.recent.push_back(r);
        }
    }
    return s;
}

void Settings::touch_recent(const std::string &path, int pages, int annots, long long now)
{
    RecentFile r;
    r.path = path;
    auto it = std::find_if(recent.begin(), recent.end(), [&](const RecentFile &x) { return x.path == path; });
    if (it != recent.end()) {
        r = *it;
        recent.erase(it);
    }
    if (pages >= 0) r.pages = pages;
    if (annots >= 0) r.annots = annots;
    r.opened = now;
    recent.insert(recent.begin(), r);
    if ((int)recent.size() > kMaxRecent) recent.resize(kMaxRecent);
}

void Settings::forget_recent(const std::string &path)
{
    recent.erase(std::remove_if(recent.begin(), recent.end(), [&](const RecentFile &x) { return x.path == path; }),
                 recent.end());
}

}  // namespace annoter
