// The design's icons: 24 x 24 SVG path data copied from
// docs/design/proposal3/prototype.dc.html.
#pragma once

namespace annoter::icons {

inline constexpr const char *kMenu = "M4 7h16M4 12h16M4 17h16";
inline constexpr const char *kClose = "M6 6l12 12M18 6L6 18";
inline constexpr const char *kPlus = "M12 5v14M5 12h14";
inline constexpr const char *kSearch = "M10.5 4a6.5 6.5 0 1 1 0 13a6.5 6.5 0 1 1 0-13zM15.5 15.5L20 20";
inline constexpr const char *kUndo = "M9 14L4 9l5-5M4 9h10.5a5.5 5.5 0 0 1 0 11H11";
inline constexpr const char *kRedo = "M15 14l5-5-5-5M20 9H9.5a5.5 5.5 0 0 0 0 11H13";
inline constexpr const char *kList = "M9 6h11M9 12h11M9 18h11M4.5 5.5h.01M4.5 11.5h.01M4.5 17.5h.01";
inline constexpr const char *kPrev = "M14.5 6l-6 6 6 6";
inline constexpr const char *kNext = "M9.5 6l6 6-6 6";
inline constexpr const char *kGrid = "M4 4h7v7H4zM13 4h7v7h-7zM4 13h7v7H4zM13 13h7v7h-7z";
inline constexpr const char *kZoomOut = "M6 12h12";
inline constexpr const char *kZoomIn = "M12 6v12M6 12h12";

inline constexpr const char *kSelect = "M6 3.5l12 7.2-5.3 1.4-2.7 5.4z";
inline constexpr const char *kHand =
    "M7 11V6.5a1.5 1.5 0 0 1 3 0V11M10 10.5V5a1.5 1.5 0 0 1 3 0v5.5M13 10.5V6a1.5 1.5 0 0 1 3 0v6.5M16 10V8.5a1.5 1.5 "
    "0 0 1 3 0v5c0 4-2.7 7-6.5 7-2.8 0-4.4-1.4-5.8-3.6L4.3 14a1.5 1.5 0 0 1 2.4-1.7L8 14";
inline constexpr const char *kText = "M5 6.5V4.5h14v2M12 4.5v15M9 19.5h6";
inline constexpr const char *kArrow = "M5 19L19 5M10.5 5H19v8.5";
inline constexpr const char *kShape = "M4 5h9v9H4zM16.5 11a3.5 3.5 0 1 1 0 7a3.5 3.5 0 1 1 0-7z";
inline constexpr const char *kGdt =
    "M3 8h18v8H3zM9.5 8v8M15.5 8v8M6.25 10.25a1.75 1.75 0 1 1 0 3.5a1.75 1.75 0 1 1 0-3.5z";
inline constexpr const char *kDimension = "M4 7v10M20 7v10M4 12h16M7 9.5L4 12l3 2.5M17 9.5l3 2.5-3 2.5";

}  // namespace annoter::icons
