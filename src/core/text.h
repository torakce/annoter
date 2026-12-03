// Small text helpers of the UI, kept here so they are tested headless.
#pragma once

#include <string>

namespace annoter {

// Last component of a path ('/' or '\' separators).
std::string file_name(const std::string &path);
// Everything before the last component, without the trailing separator.
std::string folder_of(const std::string &path);

// "42 folios", "1 folio · 3 annotations" (annotations left out when 0 or
// unknown).
std::string recent_meta(int pages, int annots);

// "1 annotation", "3 annotations".
std::string count_label(int n, const char *singular, const char *plural);

// When a recent file was opened: "Today", "18 Nov",
// "18 Nov 2025" (another year). Local time.
std::string when_label(long long opened, long long now);

}  // namespace annoter
