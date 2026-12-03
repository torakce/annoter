// A small SVG path parser for the design's icons (24 x 24 path data from
// docs/design/proposal3/prototype.dc.html): M L H V C S Q A Z in absolute
// and relative forms, flattened into polylines the UI strokes or fills.
#pragma once

#include <vector>

namespace annoter {

struct PathPoint {
    float x = 0, y = 0;
};

struct SubPath {
    std::vector<PathPoint> points;
    bool closed = false;
};

// Parses and flattens `d`. Malformed data stops the parse; what was read
// before is kept.
std::vector<SubPath> parse_svg_path(const char *d);

}  // namespace annoter
