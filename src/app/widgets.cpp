#include "app/widgets.h"

#include "app/theme.h"
#include "core/svg_path.h"

#include <imgui_internal.h>

#include <cmath>
#include <unordered_map>
#include <vector>

extern const unsigned char embed_IBMPlexSans_Regular_ttf[];
extern const unsigned int embed_IBMPlexSans_Regular_ttf_size;
extern const unsigned char embed_IBMPlexSans_SemiBold_ttf[];
extern const unsigned int embed_IBMPlexSans_SemiBold_ttf_size;
extern const unsigned char embed_IBMPlexMono_Regular_ttf[];
extern const unsigned int embed_IBMPlexMono_Regular_ttf_size;

namespace annoter {

namespace {

UiFonts g_fonts;
float g_scale = 1.0f;

ImFont *add_font(const unsigned char *data, unsigned size, const char *name)
{
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;   // static data in the exe
    cfg.OversampleH = 2;
    cfg.OversampleV = 1;
    snprintf(cfg.Name, sizeof cfg.Name, "%s", name);
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF((void *)data, (int)size, 13.0f, &cfg);
}

}  // namespace

UiFonts &fonts()
{
    return g_fonts;
}

void load_fonts()
{
    g_fonts.sans = add_font(embed_IBMPlexSans_Regular_ttf, embed_IBMPlexSans_Regular_ttf_size, "IBM Plex Sans");
    g_fonts.semibold =
        add_font(embed_IBMPlexSans_SemiBold_ttf, embed_IBMPlexSans_SemiBold_ttf_size, "IBM Plex Sans SemiBold");
    g_fonts.mono = add_font(embed_IBMPlexMono_Regular_ttf, embed_IBMPlexMono_Regular_ttf_size, "IBM Plex Mono");
}

float ui_scale()
{
    return g_scale;
}

void set_ui_scale(float s)
{
    g_scale = s > 0 ? s : 1.0f;
}

void text(ImDrawList *dl, ImFont *f, float size, ImVec2 pos, ImU32 col, const char *s, const char *end)
{
    dl->AddText(f, S(size * kEm), ImVec2(std::round(pos.x), std::round(pos.y)), col, s, end);
}

ImVec2 text_size(ImFont *f, float size, const char *s, const char *end)
{
    return f->CalcTextSizeA(S(size * kEm), FLT_MAX, 0.0f, s, end);
}

void text_ellipsis(ImDrawList *dl, ImFont *f, float size, ImVec2 pos, float max_w, ImU32 col, const std::string &s)
{
    const char *b = s.c_str(), *e = b + s.size();
    if (text_size(f, size, b, e).x <= max_w) {
        text(dl, f, size, pos, col, b, e);
        return;
    }
    const char *dots = "\xE2\x80\xA6";   // U+2026
    const float dw = text_size(f, size, dots).x;
    // drop whole UTF-8 characters from the end until it fits
    while (e > b) {
        --e;
        while (e > b && ((unsigned char)*e & 0xC0) == 0x80) --e;
        if (text_size(f, size, b, e).x + dw <= max_w) break;
    }
    std::string out(b, e);
    out += dots;
    text(dl, f, size, pos, col, out.c_str());
}

void text_vcenter(ImDrawList *dl, ImFont *f, float size, float x, float y0, float y1, ImU32 col, const char *s)
{
    const ImVec2 ts = text_size(f, size, s);
    text(dl, f, size, ImVec2(x, (y0 + y1 - ts.y) * 0.5f), col, s);
}

void icon(ImDrawList *dl, const char *d, ImVec2 c, float box, ImU32 col, float stroke)
{
    static std::unordered_map<const char *, std::vector<SubPath>> cache;
    auto it = cache.find(d);
    if (it == cache.end()) it = cache.emplace(d, parse_svg_path(d)).first;
    const float k = box / 24.0f;
    const ImVec2 o(c.x - box * 0.5f, c.y - box * 0.5f);
    const float th = std::max(1.0f, stroke * k);
    std::vector<ImVec2> pts;
    for (const SubPath &sp : it->second) {
        pts.clear();
        for (const PathPoint &p : sp.points) pts.push_back(ImVec2(o.x + p.x * k, o.y + p.y * k));
        if (sp.closed && pts.size() > 2 && pts.front().x == pts.back().x && pts.front().y == pts.back().y)
            pts.pop_back();
        dl->AddPolyline(pts.data(), (int)pts.size(), col, th, (sp.closed ? ImDrawFlags_Closed : ImDrawFlags_None) | ImDrawFlags_AALineEnds);
        if (!sp.closed) {   // round caps, as the design's stroke-linecap
            dl->AddCircleFilled(pts.front(), th * 0.5f, col, 8);
            dl->AddCircleFilled(pts.back(), th * 0.5f, col, 8);
        }
    }
}

void soft_shadow(ImDrawList *dl, ImVec2 a, ImVec2 b, float rounding, float spread, float alpha)
{
    // a few expanding rounded rectangles, fading out, shifted down a bit
    const int n = 6;
    for (int i = n; i >= 1; --i) {
        const float t = (float)i / n;
        const float g = spread * t;
        const float al = alpha * (1.0f - t) * (1.0f - t) * 0.55f;
        dl->AddRectFilled(ImVec2(a.x - g, a.y - g + spread * 0.33f), ImVec2(b.x + g, b.y + g + spread * 0.33f),
                          IM_COL32(0, 0, 0, (int)(al * 255)), rounding + g);
    }
}

void dashed_rect(ImDrawList *dl, ImVec2 a, ImVec2 b, float r, ImU32 col, float th, float dash, float gap)
{
    // outline as a path, then dashes along it
    dl->PathClear();
    dl->PathRect(a, b, r);
    std::vector<ImVec2> pts(dl->_Path.Data, dl->_Path.Data + dl->_Path.Size);
    dl->PathClear();
    if (pts.size() < 2) return;
    pts.push_back(pts.front());
    float pos = 0;
    bool on = true;
    float left = dash;
    ImVec2 cur = pts[0];
    std::vector<ImVec2> seg{cur};
    for (size_t i = 1; i < pts.size(); ++i) {
        ImVec2 p = pts[i];
        float dx = p.x - cur.x, dy = p.y - cur.y, len = std::sqrt(dx * dx + dy * dy);
        while (len > 0) {
            float step = std::min(left, len);
            ImVec2 q(cur.x + dx / len * step, cur.y + dy / len * step);
            if (on) seg.push_back(q);
            cur = q;
            len -= step;
            left -= step;
            dx = p.x - cur.x;
            dy = p.y - cur.y;
            if (left <= 0) {
                if (on && seg.size() > 1) dl->AddPolyline(seg.data(), (int)seg.size(), col, th);
                on = !on;
                left = on ? dash : gap;
                seg.assign(1, cur);
            }
        }
        cur = p;
        if (on) seg.push_back(p); else seg.assign(1, p);
    }
    if (on && seg.size() > 1) dl->AddPolyline(seg.data(), (int)seg.size(), col, th);
    (void)pos;
}

bool hit(const char *id, ImVec2 a, ImVec2 b, bool *hovered, bool *held, bool enabled)
{
    ImGui::SetCursorScreenPos(a);
    const ImVec2 size(std::max(1.0f, b.x - a.x), std::max(1.0f, b.y - a.y));
    if (!enabled) ImGui::BeginDisabled();
    const bool clicked = ImGui::InvisibleButton(id, size);
    if (!enabled) ImGui::EndDisabled();
    if (hovered) *hovered = enabled && ImGui::IsItemHovered();
    if (held) *held = enabled && ImGui::IsItemActive();
    if (enabled && ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
    return clicked && enabled;
}

void tooltip(const char *s)
{
    if (!s || !*s) return;
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
        const Theme &t = theme();
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, S(8, 5));
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(6));
        ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::ColorConvertU32ToFloat4(t.pill));
        ImGui::PushFont(fonts().sans, 12.0f * kEm);
        ImGui::SetTooltip("%s", s);
        ImGui::PopFont();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }
}

bool icon_button(const char *id, ImVec2 a, ImVec2 b, const char *d, float box, float stroke, ImU32 fg, ImU32 bg_on,
                 bool on, bool enabled, const char *tip, float rounding)
{
    const Theme &t = theme();
    bool hov = false, held = false;
    const bool clicked = hit(id, a, b, &hov, &held, enabled);
    tooltip(tip);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    if (on)
        dl->AddRectFilled(a, b, bg_on, rounding);
    else if (hov)
        dl->AddRectFilled(a, b, t.seg, rounding);
    icon(dl, d, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), S(box), enabled ? fg : t.icon_off, stroke);
    return clicked;
}

}  // namespace annoter
