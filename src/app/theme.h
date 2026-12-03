// Colour tokens of proposal 3 (docs/design/proposal3/prototype.dc.html,
// THEMES), dark (default) and light.
#pragma once

#include <imgui.h>

namespace annoter {

struct Theme {
    ImU32 chrome, panel, border, canvas, dots;
    ImU32 text, text2, text3, icon, icon_off;
    ImU32 accent, accent_soft, accent_fg;
    ImU32 pill, pill_border, seg, seg_on;
    ImU32 input, input_border, row_sel, sep, card, tab_on, tab_border;
    ImU32 save_off, save_off_fg;
    ImU32 btn_on_bg, btn_on_fg, btn_on_border, btn_off_bg, btn_off_fg, btn_off_border;
    ImU32 scrim;
    ImU32 shadow;          // colour of the soft shadow under pills and popovers
    float shadow_alpha;    // its strength
    ImU32 sheet_shadow;
};

const Theme &theme();
bool theme_dark();
void set_theme_dark(bool dark);

// ImGui style (popups, tooltips, scroll bars) from the tokens, scaled.
void apply_imgui_style(float ui_scale);

}  // namespace annoter
