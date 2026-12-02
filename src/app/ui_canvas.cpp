// The drawing area: the page, wheel zoom, panning, the bottom pill, the
// mini-map and the all-folios overview.
#include "app/app.h"
#include "app/icons.h"
#include "app/theme.h"
#include "app/widgets.h"
#include "core/text.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace annoter {

namespace {

ImVec2 page_screen(const Document &d, const Viewport &vp, double px, double py)
{
    const Vec2d s = page_to_screen(d.view(), {0, 0}, vp.w / vp.ui_scale, vp.h / vp.ui_scale, {px, py});
    return ImVec2((float)(vp.x + s.x * vp.ui_scale), (float)(vp.y + s.y * vp.ui_scale));
}

}  // namespace

void App::ui_canvas(ImVec2 a, ImVec2 b)
{
    Document &d = *active_doc();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    draw_canvas_background(dl, a, b);
    if (overview_[active_]) {
        ui_overview(d, a, b);
        return;
    }

    // the canvas takes clicks and the wheel; the overlays drawn after it
    // (pill, mini-map) take precedence where they are
    ImGui::SetCursorScreenPos(a);
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##canvas", ImVec2(b.x - a.x, b.y - a.y),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle |
                               ImGuiButtonFlags_MouseButtonRight);
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    const ImGuiIO &io = ImGui::GetIO();
    if (hovered && io.MouseWheel != 0.0f) {
        // one notch per wheel step, around the cursor
        static float acc = 0;
        acc += io.MouseWheel;
        while (acc >= 1.0f) {
            d.zoom_step(+1, canvas_, io.MousePos);
            acc -= 1.0f;
        }
        while (acc <= -1.0f) {
            d.zoom_step(-1, canvas_, io.MousePos);
            acc += 1.0f;
        }
    }
    const bool pan_drag = active && (ImGui::IsMouseDown(ImGuiMouseButton_Middle) ||
                                     (tool_ == Tool::Pan && ImGui::IsMouseDown(ImGuiMouseButton_Left)));
    if (pan_drag && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) d.pan(io.MouseDelta, canvas_);
    panning_ = pan_drag;
    if (hovered || active) {
        if (pan_drag) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        else if (tool_ == Tool::Pan) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }

    d.update_view(canvas_);

    // the sheet's shadow, then the page
    const RectD &pb = d.bounds(d.page());
    const ImVec2 sa = page_screen(d, canvas_, pb.x0, pb.y0), sb = page_screen(d, canvas_, pb.x1, pb.y1);
    dl->PushClipRect(a, b, true);
    soft_shadow(dl, sa, sb, 0, S(18), theme().shadow_alpha);
    dl->PopClipRect();
    d.draw_page(dl, canvas_);

    ui_pill(d);
    ui_minimap(d);
}

void App::ui_pill(Document &d)
{
    const Theme &t = theme();
    const UiFonts &f = fonts();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const std::string page = std::to_string(d.page() + 1);
    const std::string pages = "/ " + std::to_string(d.pages());
    const std::string zoom = std::to_string(zoom_percent(d.view().zoom)) + " %";
    const float folio_w = S(10 + 15 + 8) + text_size(f.sans, 13, "Folio ").x + text_size(f.mono, 13, page.c_str()).x +
                          text_size(f.sans, 13, " ").x + text_size(f.sans, 13, pages.c_str()).x + S(10);
    const float zoom_w = std::max(S(48), text_size(f.mono, 12, zoom.c_str()).x + S(6));
    const float fit_w = text_size(f.semibold, 12.5f, "Fit").x + S(20);
    const float w = S(4) + S(30) + S(2) + folio_w + S(2) + S(30) + S(2 + 9 + 2) + S(30) + S(2) + zoom_w + S(2) + S(30) +
                    S(2 + 2) + fit_w + S(4);
    const float h = S(38);
    const float cx = canvas_.x + canvas_.w * 0.5f;
    const ImVec2 a(std::round(cx - w * 0.5f), std::round(canvas_.y + canvas_.h - S(14) - h));
    const ImVec2 b(a.x + w, a.y + h);
    soft_shadow(dl, a, b, S(11), S(16), t.shadow_alpha);
    dl->AddRectFilled(a, b, t.pill, S(11));
    dl->AddRect(a, b, t.pill_border, S(11), S(1));
    ImGui::SetNextItemAllowOverlap();
    hit("##pillbg", a, b);   // the pill is not part of the drawing
    const float cy = (a.y + b.y) * 0.5f;
    float x = a.x + S(4);
    auto square = [&](const char *id, const char *ic, const char *tip, bool enabled) {
        const bool c = icon_button(id, ImVec2(x, cy - S(15)), ImVec2(x + S(30), cy + S(15)), ic, 16, 2.0f, t.icon,
                                   t.seg, false, enabled, tip, S(7));
        x += S(30 + 2);
        return c;
    };
    if (square("##prev", icons::kPrev, "Previous folio (PgUp)", d.page() > 0)) cmd_page(-1);
    {
        bool hov = false;
        const ImVec2 fa(x, cy - S(15)), fb(x + folio_w, cy + S(15));
        if (hit("##folio", fa, fb, &hov)) cmd_overview(true);
        tooltip("All folios (F3)");
        if (hov) dl->AddRectFilled(fa, fb, t.seg, S(7));
        float tx = fa.x + S(10);
        icon(dl, icons::kGrid, ImVec2(tx + S(7.5f), cy), S(15), t.text, 1.8f);
        tx += S(15 + 8);
        text_vcenter(dl, f.sans, 13, tx, fa.y, fb.y, t.text, "Folio ");
        tx += text_size(f.sans, 13, "Folio ").x;
        text_vcenter(dl, f.mono, 13, tx, fa.y, fb.y, t.text, page.c_str());
        tx += text_size(f.mono, 13, page.c_str()).x + text_size(f.sans, 13, " ").x;
        text_vcenter(dl, f.sans, 13, tx, fa.y, fb.y, t.text2, pages.c_str());
        x = fb.x + S(2);
    }
    if (square("##next", icons::kNext, "Next folio (PgDn)", d.page() + 1 < d.pages())) cmd_page(+1);
    dl->AddLine(ImVec2(x + S(2.5f), cy - S(11)), ImVec2(x + S(2.5f), cy + S(11)), t.sep, S(1));
    x += S(4 + 1 + 4) - S(2);
    const ImVec2 mid(canvas_.x + canvas_.w / 2, canvas_.y + canvas_.h / 2);
    if (square("##zoomout", icons::kZoomOut, "Zoom out (Ctrl+\xE2\x88\x92 or wheel)", true)) d.zoom_step(-1, canvas_, mid);
    text_vcenter(dl, f.mono, 12, x - S(2) + (zoom_w - text_size(f.mono, 12, zoom.c_str()).x) * 0.5f, a.y, b.y, t.text,
                 zoom.c_str());
    x += zoom_w;
    if (square("##zoomin", icons::kZoomIn, "Zoom in (Ctrl++ or wheel)", true)) d.zoom_step(+1, canvas_, mid);
    {
        const bool on = d.view().fit;
        bool hov = false;
        const ImVec2 fa(x + S(2) - S(2), cy - S(14)), fb(fa.x + fit_w, cy + S(14));
        if (hit("##fit", fa, fb, &hov)) d.fit(canvas_);
        tooltip("Fit the folio (Ctrl+0)");
        if (on) dl->AddRectFilled(fa, fb, t.accent_soft, S(7));
        else if (hov) dl->AddRectFilled(fa, fb, t.seg, S(7));
        text_vcenter(dl, f.semibold, 12.5f, fa.x + S(10), fa.y, fb.y, on ? t.accent_fg : t.text, "Fit");
    }
}

void App::ui_minimap(Document &d)
{
    const PageView &v = d.view();
    const RectD &pb = d.bounds(d.page());
    const double fit = fit_zoom(pb, canvas_.w / canvas_.ui_scale, canvas_.h / canvas_.ui_scale);
    if (v.fit || v.zoom <= fit * 1.05) return;
    const Theme &t = theme();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    // the page, 160 px wide (or 113 px high for a portrait page), in a pill
    const double k = std::min(S(160) / pb.w(), S(113) / pb.h());
    const float mw = (float)(pb.w() * k), mh = (float)(pb.h() * k);
    const ImVec2 b(canvas_.x + canvas_.w - S(14), canvas_.y + canvas_.h - S(14));
    const ImVec2 a(b.x - mw - S(10), b.y - mh - S(10));
    soft_shadow(dl, a, b, S(10), S(16), t.shadow_alpha);
    dl->AddRectFilled(a, b, t.pill, S(10));
    dl->AddRect(a, b, t.pill_border, S(10), S(1));
    hit("##minimap", a, b);
    tooltip("Where you are on the folio");
    const ImVec2 ma(a.x + S(5), a.y + S(5)), mb(ma.x + mw, ma.y + mh);
    dl->AddRectFilled(ma, mb, IM_COL32_WHITE, S(3));
    if (const Thumb *th = d.thumb(d.page())) dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)th->tex), ma, mb);
    // the visible rectangle, at least 6 px
    const RectD vis = visible_rect(v, canvas_.w / canvas_.ui_scale, canvas_.h / canvas_.ui_scale);
    float x0 = (float)(ma.x + (std::clamp(vis.x0, pb.x0, pb.x1) - pb.x0) * k);
    float y0 = (float)(ma.y + (std::clamp(vis.y0, pb.y0, pb.y1) - pb.y0) * k);
    float x1 = (float)(ma.x + (std::clamp(vis.x1, pb.x0, pb.x1) - pb.x0) * k);
    float y1 = (float)(ma.y + (std::clamp(vis.y1, pb.y0, pb.y1) - pb.y0) * k);
    if (x1 - x0 < S(6)) { const float c = (x0 + x1) * 0.5f; x0 = c - S(3); x1 = c + S(3); }
    if (y1 - y0 < S(6)) { const float c = (y0 + y1) * 0.5f; y0 = c - S(3); y1 = c + S(3); }
    dl->PushClipRect(ma, mb, true);
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(53, 102, 224, 31), S(2));
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), t.accent, S(2), S(1.5f));
    dl->PopClipRect();
}

void App::ui_overview(Document &d, ImVec2 a, ImVec2 b)
{
    const Theme &t = theme();
    const UiFonts &f = fonts();
    ImGui::SetCursorScreenPos(a);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, S(36, 26));
    ImGui::BeginChild("##overview", ImVec2(b.x - a.x, b.y - a.y), ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float x0 = ImGui::GetCursorScreenPos().x;
    const float w = ImGui::GetContentRegionAvail().x;
    float y = ImGui::GetCursorScreenPos().y;

    // header: title, counts, back button
    text(dl, f.semibold, 18, ImVec2(x0, y + S(4)), t.text, "All folios");
    const float tw = text_size(f.semibold, 18, "All folios").x;
    const int total = d.total_annots();
    std::string sub = count_label(d.pages(), "folio", "folios");
    if (total >= 0) sub += " \xC2\xB7 " + count_label(total, "annotation", "annotations");
    text(dl, f.sans, 13, ImVec2(x0 + tw + S(12), y + S(9)), t.text2, sub.c_str());
    const std::string back = "Back to folio " + std::to_string(d.page() + 1);
    const float bw = text_size(f.sans, 13, back.c_str()).x + S(8) + text_size(f.sans, 11.5f, "Esc").x + S(24);
    const ImVec2 ba(x0 + w - bw, y), bb(x0 + w, y + S(32));
    bool hov = false;
    if (hit("##back", ba, bb, &hov)) cmd_overview(false);
    dl->AddRectFilled(ba, bb, hov ? t.seg : t.pill, S(8));
    dl->AddRect(ba, bb, t.pill_border, S(8), S(1));
    text_vcenter(dl, f.sans, 13, ba.x + S(12), ba.y, bb.y, t.text, back.c_str());
    text_vcenter(dl, f.sans, 11.5f, ba.x + S(12) + text_size(f.sans, 13, back.c_str()).x + S(8), ba.y, bb.y, t.text3,
                 "Esc");
    y += S(32 + 22);

    // grid of 5 columns, 22 px apart; cells in the design's 99 : 70 ratio
    const int cols = 5;
    const float gap = S(22);
    const float cw = (w - gap * (cols - 1)) / cols;
    const float ch = cw * 70.0f / 99.0f;
    const float label_h = S(8) + text_size(f.sans, 13, "Ag").y;
    const float row_h = ch + label_h + gap;
    const int rows = (d.pages() + cols - 1) / cols;
    // only the visible rows are drawn (plans with hundreds of folios)
    const float view_top = a.y, view_bottom = b.y;
    int pick = -1;
    for (int r = 0; r < rows; ++r) {
        const float ry = y + r * row_h;
        if (ry + row_h < view_top || ry > view_bottom) continue;
        for (int c = 0; c < cols; ++c) {
            const int p = r * cols + c;
            if (p >= d.pages()) break;
            const ImVec2 ca(x0 + c * (cw + gap), ry), cb(ca.x + cw, ry + ch);
            const bool cur = p == d.page();
            ImGui::PushID(p);
            bool ch_hov = false;
            if (hit("##folio", ca, ImVec2(cb.x, cb.y + label_h), &ch_hov)) pick = p;
            ImGui::PopID();
            // the page fitted in the cell, white sheet, ring
            const RectD &pr = d.bounds(p);
            const float k = std::min(cw / (float)pr.w(), ch / (float)pr.h());
            const float iw = (float)pr.w() * k, ih = (float)pr.h() * k;
            const ImVec2 ia((ca.x + cb.x - iw) * 0.5f, (ca.y + cb.y - ih) * 0.5f), ib(ia.x + iw, ia.y + ih);
            dl->AddRectFilled(ia, ib, IM_COL32_WHITE, S(4));
            if (const Thumb *th = d.thumb(p)) dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)th->tex), ia, ib);
            if (cur)
                dl->AddRect(ImVec2(ia.x - S(1), ia.y - S(1)), ImVec2(ib.x + S(1), ib.y + S(1)), t.accent, S(5), S(2));
            else
                dl->AddRect(ia, ib, ch_hov ? t.input_border : t.pill_border, S(4), S(1));
            const std::string label = "Folio " + std::to_string(p + 1);
            text(dl, cur ? f.semibold : f.sans, 13, ImVec2(ca.x, cb.y + S(8)), cur ? t.accent_fg : t.text,
                 label.c_str());
            const int n = d.page_annots(p);
            if (n > 0) {
                const std::string al = count_label(n, "annotation", "annotations");
                const float aw = text_size(f.sans, 12, al.c_str()).x;
                text(dl, f.sans, 12, ImVec2(cb.x - aw, cb.y + S(9)), t.text2, al.c_str());
            }
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(x0, y + rows * row_h));
    ImGui::Dummy(ImVec2(w, S(14)));
    ImGui::EndChild();
    if (pick >= 0) {
        d.go_to_page(pick, canvas_);
        cmd_overview(false);
    }
}

}  // namespace annoter
