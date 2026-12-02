// The start page ("New tab"): open a drawing, recent files.
#include "app/app.h"
#include "app/platform.h"
#include "app/theme.h"
#include "app/widgets.h"
#include "core/text.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace annoter {

namespace {

void dotted_background(ImDrawList *dl, ImVec2 a, ImVec2 b, ImU32 bg, ImU32 dot)
{
    dl->AddRectFilled(a, b, bg);
    const float step = S(22), r = std::max(1.0f, S(1));
    for (float y = a.y + step * 0.5f; y < b.y; y += step)
        for (float x = a.x + step * 0.5f; x < b.x; x += step)
            dl->AddRectFilled(ImVec2(x - r * 0.5f, y - r * 0.5f), ImVec2(x + r * 0.5f, y + r * 0.5f), dot);
}

}  // namespace

void draw_canvas_background(ImDrawList *dl, ImVec2 a, ImVec2 b)
{
    dotted_background(dl, a, b, theme().canvas, theme().dots);
}

void App::ui_start(ImVec2 a, ImVec2 b)
{
    const Theme &t = theme();
    const UiFonts &f = fonts();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    draw_canvas_background(dl, a, b);

    const int nrec = (int)settings_.recent.size();
    const float w = std::min(S(640), b.x - a.x - S(32));
    const float list_h = nrec ? S(28 + 8 + 14) + S(62) * nrec : 0;
    const float h = S(24 + 18) + S(150) + list_h;
    const float x = std::round((a.x + b.x - w) * 0.5f);
    float y = std::round(std::max(a.y + S(24), (a.y + b.y - h) * 0.5f - S(30)));

    text(dl, f.semibold, 24, ImVec2(x, y), t.text, "Open a drawing");
    y += S(24 + 18 + 4);

    // drop zone
    const ImVec2 za(x, y), zb(x + w, y + S(150));
    dl->AddRectFilled(za, zb, t.card, S(14));
    dashed_rect(dl, ImVec2(za.x + S(0.75f), za.y + S(0.75f)), ImVec2(zb.x - S(0.75f), zb.y - S(0.75f)), S(14),
                t.input_border, S(1.5f), S(4), S(3));
    const char *drop = "Drop one or more PDFs anywhere in this window";
    const ImVec2 ds = text_size(f.sans, 14.5f, drop);
    const float block = ds.y + S(12 + 34);
    float by = (za.y + zb.y - block) * 0.5f;
    text(dl, f.sans, 14.5f, ImVec2((za.x + zb.x - ds.x) * 0.5f, by), t.text, drop);
    by += ds.y + S(12);
    const char *open = "Open file\xE2\x80\xA6";
    const char *key = "Ctrl+O";
    const float bw = text_size(f.semibold, 13, open).x + S(32);
    const float kw = text_size(f.mono, 12, key).x;
    const float rowx = (za.x + zb.x - (bw + S(10) + kw)) * 0.5f;
    bool hov = false;
    const ImVec2 oa(rowx, by), ob(rowx + bw, by + S(34));
    if (hit("##openfile", oa, ob, &hov)) cmd_open_dialog();
    dl->AddRectFilled(oa, ob, hov ? (t.accent & 0x00FFFFFF) | 0xE6000000 : t.accent, S(8));
    text_vcenter(dl, f.semibold, 13, oa.x + S(16), oa.y, ob.y, IM_COL32_WHITE, open);
    text_vcenter(dl, f.mono, 12, ob.x + S(10), oa.y, ob.y, t.text3, key);
    y = zb.y;

    if (!nrec) return;
    y += S(28);
    text(dl, f.semibold, 11, ImVec2(x, y), t.text2, "RECENT");
    y += S(14 + 8);
    const ImVec2 la(x, y), lb(x + w, y + S(62) * nrec);
    dl->AddRectFilled(la, lb, t.card, S(12));
    dl->AddRect(la, lb, t.pill_border, S(12), S(1));
    const long long now = now_seconds();
    std::string open_path;
    for (int i = 0; i < nrec; ++i) {
        const RecentFile &r = settings_.recent[i];
        const ImVec2 ra(x, y + S(62) * i), rb(x + w, y + S(62) * (i + 1));
        ImGui::PushID(i);
        bool rh = false;
        if (hit("##recent", ra, rb, &rh)) open_path = r.path;
        tooltip(r.path.c_str());
        ImGui::PopID();
        if (rh)
            dl->AddRectFilled(ImVec2(ra.x + S(1), ra.y + (i ? 0 : S(1))), ImVec2(rb.x - S(1), rb.y - (i + 1 < nrec ? 0 : S(1))),
                              t.seg, i == 0 ? S(11) : 0,
                              i == 0 ? (nrec == 1 ? ImDrawFlags_RoundAll : ImDrawFlags_RoundTop)
                                     : (i + 1 == nrec ? ImDrawFlags_RoundBottom : ImDrawFlags_RoundNone));
        if (i) dl->AddLine(ImVec2(ra.x + S(1), ra.y), ImVec2(rb.x - S(1), ra.y), t.border, S(1));
        const float cy = (ra.y + rb.y) * 0.5f;
        // thumbnail, 60 x 42
        const ImVec2 ta(ra.x + S(14), cy - S(21)), tb(ra.x + S(14 + 60), cy + S(21));
        dl->AddRectFilled(ta, tb, IM_COL32_WHITE, S(3));
        if (SDL_Texture *tex = recent_thumb(r.path)) {
            float tw = 0, th = 0;
            SDL_GetTextureSize(tex, &tw, &th);
            const float k = std::min((tb.x - ta.x) / tw, (tb.y - ta.y) / th);
            const float iw = tw * k, ih = th * k;
            const ImVec2 ia((ta.x + tb.x - iw) * 0.5f, (ta.y + tb.y - ih) * 0.5f);
            dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)tex), ia, ImVec2(ia.x + iw, ia.y + ih));
        }
        dl->AddRect(ta, tb, t.border, S(3), S(1));
        // name and folder
        const float nx = tb.x + S(14);
        const float meta_x = rb.x - S(14 + 84 + 150);
        const float name_w = meta_x - nx - S(14);
        const float lh1 = text_size(f.sans, 13.5f, "Ag").y, lh2 = text_size(f.sans, 12, "Ag").y;
        const float ty = cy - (lh1 + S(2) + lh2) * 0.5f;
        text_ellipsis(dl, f.sans, 13.5f, ImVec2(nx, ty), name_w, t.text, file_name(r.path));
        text_ellipsis(dl, f.sans, 12, ImVec2(nx, ty + lh1 + S(2)), name_w, t.text2, folder_of(r.path));
        // meta and date
        const std::string meta = r.pages > 0 ? recent_meta(r.pages, r.annots) : std::string();
        text_vcenter(dl, f.sans, 12, meta_x, ra.y, rb.y, t.text2, meta.c_str());
        const std::string when = when_label(r.opened, now);
        const float ww = text_size(f.sans, 12, when.c_str()).x;
        text_vcenter(dl, f.sans, 12, rb.x - S(14) - ww, ra.y, rb.y, t.text2, when.c_str());
    }
    if (!open_path.empty()) {
        if (!file_exists(open_path)) {
            show_error("Annoter", file_name(open_path) + " was not found. It is removed from the recent files.\n\n" +
                                      open_path);
            settings_.forget_recent(open_path);
            save_settings();
        } else {
            open_paths({open_path});
        }
    }
}

}  // namespace annoter
