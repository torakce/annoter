// The user's settings: one small text file in the user's config folder
// (never next to the exe, which may sit on a read-only stick).
//
//   theme=dark
//   window=1600 1000 0          width height maximized
//   recent=<opened>|<pages>|<annotations>|<path>
//
// Unknown lines are ignored, so older and newer versions can share it.
#pragma once

#include <string>
#include <vector>

namespace annoter {

constexpr int kMaxRecent = 10;

struct RecentFile {
    std::string path;          // UTF-8
    int pages = 0;
    int annots = -1;           // -1: not known
    long long opened = 0;      // seconds since 1970 (UTC)
};

struct Settings {
    bool dark = true;
    int window_w = 0, window_h = 0;   // logical px, 0 = default
    bool maximized = false;
    std::vector<RecentFile> recent;   // most recent first

    std::string serialize() const;
    static Settings parse(const std::string &text);

    // Puts `path` first (max kMaxRecent entries). pages / annots < 0 keep
    // what was known.
    void touch_recent(const std::string &path, int pages, int annots, long long now);
    void forget_recent(const std::string &path);
};

}  // namespace annoter
