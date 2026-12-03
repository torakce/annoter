// Drawing helpers shared by the UI: scaled sizes, fonts, the design's
// icons (24 x 24 SVG paths), buttons drawn the way proposal 3 draws them.
//
// Every size in the UI code is written in the design's pixels (the
// prototype's CSS px) and goes through S(), the display's content scale.
#pragma once

#include <imgui.h>

#include <string>

namespace annoter {

struct UiFonts {
    ImFont *sans = nullptr;      // IBM Plex Sans Regular (400, 500)
    ImFont *semibold = nullptr;  // IBM Plex Sans SemiBold (600, 700)
    ImFont *mono = nullptr;      // IBM Plex Mono Regular
};

UiFonts &fonts();
void load_fonts();   // from the fonts embedded in the exe

float ui_scale();
void set_ui_scale(float s);
inline float S(float px) { return px * ui_scale(); }
inline ImVec2 S(float x, float y) { return ImVec2(x * ui_scale(), y * ui_scale()); }

// ImGui sizes a font by its line height (ascent - descent), CSS by its em:
// for IBM Plex the line is 1.3 em, so a design size of 13 px is 16.9 here.
constexpr float kEm = 1.3f;

// Text at a design font size (CSS px), top-left at `pos`.
void text(ImDrawList *dl, ImFont *f, float size, ImVec2 pos, ImU32 col, const char *s, const char *end = nullptr);
ImVec2 text_size(ImFont *f, float size, const char *s, const char *end = nullptr);
// Text clipped to `max_w` with an ellipsis.
void text_ellipsis(ImDrawList *dl, ImFont *f, float size, ImVec2 pos, float max_w, ImU32 col, const std::string &s);
// Text vertically centred in [y0, y1].
void text_vcenter(ImDrawList *dl, ImFont *f, float size, float x, float y0, float y1, ImU32 col, const char *s);

// One of the design's 24 x 24 icons, drawn in a `box` square centred at
// `c`, stroked with the design's stroke width (in 24-unit space).
void icon(ImDrawList *dl, const char *svg_d, ImVec2 c, float box, ImU32 col, float stroke);

// Soft shadow of a rounded rectangle (the design's box-shadow).
void soft_shadow(ImDrawList *dl, ImVec2 a, ImVec2 b, float rounding, float spread, float alpha);

// Dashed rounded rectangle (the start page's drop zone).
void dashed_rect(ImDrawList *dl, ImVec2 a, ImVec2 b, float rounding, ImU32 col, float thickness, float dash, float gap);

// The drawing area's background: canvas colour with the 22 px dot grid.
void draw_canvas_background(ImDrawList *dl, ImVec2 a, ImVec2 b);

// Hit area for a custom-drawn control at screen rect [a, b]. Returns
// clicked; *hovered and *held tell how to draw it.
bool hit(const char *id, ImVec2 a, ImVec2 b, bool *hovered = nullptr, bool *held = nullptr, bool enabled = true);

// Tooltip on the last hit area, after the usual delay.
void tooltip(const char *s);

// Square icon button of the chrome (menu, rail, pill): transparent, `bg`
// when hovered. `fg` is the icon colour.
bool icon_button(const char *id, ImVec2 a, ImVec2 b, const char *svg_d, float icon_box, float stroke,
                 ImU32 fg, ImU32 bg_on, bool on, bool enabled, const char *tip, float rounding);

}  // namespace annoter
