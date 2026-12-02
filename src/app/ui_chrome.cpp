// Top bar (menu, tabs, actions), main menu, tool rail.
#include "app/app.h"
#include "app/icons.h"
#include "app/theme.h"
#include "app/widgets.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace annoter {

namespace {

ImU32 fade(ImU32 c, float a)
{
    const unsigned al = (unsigned)(((c >> IM_COL32_A_SHIFT) & 0xFF) * a);
    return (c & ~IM_COL32_A_MASK) | (al << IM_COL32_A_SHIFT);
}

struct ToolInfo {
    Tool tool;
    const char *label;
    const char *key;
    const char *icon;
    bool ready;   // available in this step
};

const ToolInfo kTools[3][3] = {
    {{Tool::Select, "Select", "V", icons::kSelect, true},
     {Tool::Pan, "Pan (or middle button, anywhere)", "H", icons::kHand, true},
     {Tool::Select, nullptr, nullptr, nullptr, false}},
    {{Tool::Text, "Text (drag from a point: text with an arrow)", "T", icons::kText, false},
     {Tool::Arrow, "Arrow / line", "A", icons::kArrow, false},
     {Tool::Shape, "Shape", "R", icons::kShape, false}},
    {{Tool::Gdt, "GD&T frame", "G", icons::kGdt, false},
     {Tool::Dimension, "Dimension", "D", icons::kDimension, false},
     {Tool::Select, nullptr, nullptr, nullptr, false}},
};

}  // namespace

void App::ui_top_bar(ImVec2 a, ImVec2 b)
{
    const Theme &t = theme();
    const UiFonts &f = fonts();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, t.chrome);
    dl->AddLine(ImVec2(a.x, b.y - S(0.5f)), ImVec2(b.x, b.y - S(0.5f)), t.border, S(1));
    const float cy = (a.y + b.y) * 0.5f;

    // main menu
    float x = a.x + S(9);
    if (icon_button("##menu", ImVec2(x, cy - S(17)), ImVec2(x + S(34), cy + S(17)), icons::kMenu, 19, 1.7f, t.icon,
                    t.seg, menu_open_, true, "Menu", S(8))) {
        menu_open_ = !menu_open_;
        if (menu_open_) ImGui::OpenPopup("##mainmenu");
    }
    x += S(34 + 4 + 6);

    // right-hand group, laid out from the right edge
    Document *doc = active_doc();
    float rx = b.x - S(10);
    if (doc) {
        // Save: "Saved" until step 2 brings changes
        const char *save = "Saved";
        const float sw = text_size(f.semibold, 13, save).x + S(32);
        ImVec2 sa(rx - sw, cy - S(16)), sb(rx, cy + S(16));
        hit("##save", sa, sb, nullptr, nullptr, false);
        tooltip("Save (Ctrl+S)");
        dl->AddRectFilled(sa, sb, t.save_off, S(8));
        text_vcenter(dl, f.semibold, 13, sa.x + S(16), sa.y, sb.y, t.save_off_fg, save);
        rx = sa.x - S(6);

        // annotation list button with the count
        const int n = doc->total_annots();
        const std::string count = n >= 0 ? std::to_string(n) : "-";
        const float lw = S(9 + 16 + 7) + text_size(f.mono, 12.5f, count.c_str()).x + S(9);
        ImVec2 la(rx - lw, cy - S(16)), lb(rx, cy + S(16));
        hit("##list", la, lb, nullptr, nullptr, false);
        tooltip("Annotation list (F4)");
        dl->AddRectFilled(la, lb, t.btn_off_bg, S(8));
        dl->AddRect(la, lb, t.btn_off_border, S(8), S(1));
        icon(dl, icons::kList, ImVec2(la.x + S(9 + 8), cy), S(16), t.btn_off_fg, 1.8f);
        text_vcenter(dl, f.mono, 12.5f, la.x + S(9 + 16 + 7), la.y, lb.y, t.btn_off_fg, count.c_str());
        rx = la.x - S(6);
        dl->AddLine(ImVec2(rx - S(0.5f), cy - S(11)), ImVec2(rx - S(0.5f), cy + S(11)), t.sep, S(1));
        rx -= S(1 + 6);

        icon_button("##redo", ImVec2(rx - S(34), cy - S(17)), ImVec2(rx, cy + S(17)), icons::kRedo, 19, 1.7f, t.icon,
                    t.seg, false, false, "Redo (Ctrl+Y)", S(8));
        rx -= S(34 + 2);
        icon_button("##undo", ImVec2(rx - S(34), cy - S(17)), ImVec2(rx, cy + S(17)), icons::kUndo, 19, 1.7f, t.icon,
                    t.seg, false, false, "Undo (Ctrl+Z)", S(8));
        rx -= S(34 + 4);
    }
    icon_button("##commands", ImVec2(rx - S(34), cy - S(17)), ImVec2(rx, cy + S(17)), icons::kSearch, 18, 1.8f,
                t.icon, t.seg, false, false, "Find a command (Ctrl+K)", S(8));
    rx -= S(34 + 8);

    // tabs, bottom-aligned, 34 px high
    const float ty0 = b.y - S(34), ty1 = b.y;
    const float max_right = rx - S(34);   // room for "+"
    struct TabDraw {
        std::string name;
        bool on, dirty;
        int index;   // -1: the start page
    };
    std::vector<TabDraw> list;
    for (int i = 0; i < (int)tabs_.size(); ++i) list.push_back({tabs_[i]->name(), !new_tab_ && i == active_, false, i});
    if (new_tab_) list.push_back({"New tab", true, false, -1});
    const int count = (int)list.size();
    // each tab: 12 + text + 4 + 24 + 5, at most 250, shrunk to fit
    const float fixed = S(12 + 4 + 24 + 5);
    float room = std::max(S(80), (max_right - x - S(2) * count) / std::max(1, count));
    int close_index = -2, pick_index = -2;
    for (int k = 0; k < count; ++k) {
        const TabDraw &td = list[k];
        ImFont *font = td.on ? f.semibold : f.sans;
        const float dot = td.dirty ? S(6 + 7) : 0;
        float w = fixed + dot + text_size(font, 12.5f, td.name.c_str()).x;
        w = std::min({w, S(250), room});
        const ImVec2 ta(x, ty0), tb(x + w, ty1);
        if (td.on) {
            dl->AddRectFilled(ta, tb, t.tab_on, S(8), ImDrawFlags_RoundTop);
            dl->PathClear();
            dl->PathLineTo(ImVec2(ta.x + S(0.5f), tb.y));
            dl->PathArcTo(ImVec2(ta.x + S(8.5f), ta.y + S(8.5f)), S(8), 3.14159265f, 4.71238898f);
            dl->PathArcTo(ImVec2(tb.x - S(8.5f), ta.y + S(8.5f)), S(8), 4.71238898f, 6.28318531f);
            dl->PathLineTo(ImVec2(tb.x - S(0.5f), tb.y));
            dl->PathStroke(t.tab_border, S(1));
        }
        ImGui::PushID(k);
        bool hov = false;
        if (hit("##tab", ta, ImVec2(tb.x - S(29), tb.y), &hov)) pick_index = td.index;
        tooltip(td.index >= 0 ? tabs_[td.index]->path().c_str() : nullptr);
        if (hov && !td.on) dl->AddRectFilled(ta, tb, fade(t.seg, 0.6f), S(8), ImDrawFlags_RoundTop);
        float tx = ta.x + S(12);
        if (td.dirty) {
            dl->AddCircleFilled(ImVec2(tx + S(3), (ty0 + ty1) * 0.5f), S(3), t.accent_fg);
            tx += S(13);
        }
        dl->PushClipRect(ta, ImVec2(tb.x - S(29), tb.y), true);
        text_ellipsis(dl, font, 12.5f, ImVec2(tx, (ty0 + ty1 - text_size(font, 12.5f, "Ag").y) * 0.5f),
                      tb.x - S(29) - tx, td.on ? t.text : t.text2, td.name);
        dl->PopClipRect();
        const ImVec2 ca(tb.x - S(5 + 24), (ty0 + ty1) * 0.5f - S(12)), cb(tb.x - S(5), (ty0 + ty1) * 0.5f + S(12));
        if (icon_button("##close", ca, cb, icons::kClose, 12, 2.4f, t.text3, t.seg, false, true, "Close (Ctrl+W)",
                        S(6)))
            close_index = td.index;
        ImGui::PopID();
        x = tb.x + S(2);
    }
    if (icon_button("##newtab", ImVec2(x + S(2), cy - S(15) - S(1)), ImVec2(x + S(32), cy + S(15) - S(1)),
                    icons::kPlus, 15, 2.0f, t.icon, t.seg, false, true, "New tab (Ctrl+T)", S(7)))
        cmd_new_tab();
    if (close_index != -2) {
        if (close_index == -1) cmd_close_tab(-1); else cmd_close_tab(close_index);
    } else if (pick_index != -2) {
        if (pick_index >= 0) cmd_select_tab(pick_index);
    }
}

void App::ui_main_menu()
{
    const Theme &t = theme();
    const UiFonts &f = fonts();
    ImGui::SetNextWindowPos(ImVec2(S(9), S(42)));
    ImGui::SetNextWindowSize(ImVec2(S(280), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, S(6, 6));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(12));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::ColorConvertU32ToFloat4(t.pill));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(t.pill_border));
    const bool open = ImGui::BeginPopup("##mainmenu", ImGuiWindowFlags_NoMove);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
    if (!open) {
        menu_open_ = false;
        return;
    }
    struct Item {
        const char *label, *key;
        bool sep, enabled;
        int action;
    };
    const bool has_doc = active_doc() != nullptr;
    const Item items[] = {
        {"Open\xE2\x80\xA6", "Ctrl+O", false, true, 1},
        {"Find a command\xE2\x80\xA6", "Ctrl+K", false, false, 0},
        {"Save as\xE2\x80\xA6", "Ctrl+Shift+S", true, false, 0},
        {"Export as images\xE2\x80\xA6", "", false, false, 0},
        {"Export the list of annotations\xE2\x80\xA6", "", false, false, 0},
        {"Insert folios\xE2\x80\xA6", "", true, false, 0},
        {"Document properties", "Alt+Enter", false, false, 0},
        {"Keyboard shortcuts", "?", false, false, 0},
        {"Light / dark theme", "", true, true, 2},
        {"Close the tab", "Ctrl+W", false, has_doc || (new_tab_ && !tabs_.empty()), 3},
    };
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float x0 = ImGui::GetCursorScreenPos().x, w = S(268);
    int run = 0;
    for (const Item &it : items) {
        if (it.sep) {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            dl->AddLine(ImVec2(x0 + S(6), p.y + S(5.5f)), ImVec2(x0 + w - S(6), p.y + S(5.5f)), t.sep, S(1));
            ImGui::Dummy(ImVec2(w, S(11)));
        }
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const ImVec2 a(x0, p.y), b(x0 + w, p.y + S(34));
        bool hov = false;
        if (hit(it.label, a, b, &hov, nullptr, it.enabled)) run = it.action;
        if (hov) dl->AddRectFilled(a, b, t.seg, S(7));
        text_vcenter(dl, f.sans, 13, a.x + S(10), a.y, b.y, it.enabled ? t.text : t.icon_off, it.label);
        if (*it.key) {
            const float kw = text_size(f.sans, 11.5f, it.key).x;
            text_vcenter(dl, f.sans, 11.5f, b.x - S(10) - kw, a.y, b.y, it.enabled ? t.text3 : t.icon_off, it.key);
        }
        ImGui::SetCursorScreenPos(ImVec2(x0, b.y));
        ImGui::Dummy(ImVec2(w, 0));
    }
    if (run) {
        ImGui::CloseCurrentPopup();
        menu_open_ = false;
    }
    ImGui::EndPopup();
    if (run == 1) cmd_open_dialog();
    if (run == 2) cmd_toggle_theme();
    if (run == 3) cmd_close_tab(new_tab_ ? -1 : active_);
}

void App::ui_tool_rail(ImVec2 a, ImVec2 b)
{
    const Theme &t = theme();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, t.chrome);
    dl->AddLine(ImVec2(b.x - S(0.5f), a.y), ImVec2(b.x - S(0.5f), b.y), t.border, S(1));
    const bool has_doc = active_doc() != nullptr;
    const float op = has_doc ? 1.0f : 0.35f;
    const float cx = (a.x + b.x) * 0.5f;
    float y = a.y + S(8);
    for (int g = 0; g < 3; ++g) {
        if (g > 0) {
            dl->AddLine(ImVec2(cx - S(19), y), ImVec2(cx + S(19), y), fade(t.border, op), S(1));
            y += S(1 + 6);
        }
        int n = 0;
        for (const ToolInfo &ti : kTools[g]) {
            if (!ti.label) continue;
            if (n++) y += S(3);
            const bool on = has_doc && tool_ == ti.tool;
            const ImVec2 ba(cx - S(19), y), bb(cx + S(19), y + S(38));
            const std::string tip = std::string(ti.label) + "  (" + ti.key + ")";
            const ImU32 fg = on ? t.accent_fg : (ti.ready ? t.icon : t.icon_off);
            ImGui::PushID(ti.key);
            if (icon_button("##tool", ba, bb, ti.icon, 20, 1.7f, fade(fg, op), t.accent_soft, on, has_doc && ti.ready,
                            tip.c_str(), S(9)))
                tool_ = ti.tool;
            ImGui::PopID();
            y += S(38);
        }
        y += S(6);
    }
}

}  // namespace annoter
