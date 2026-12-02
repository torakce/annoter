#include "app/theme.h"

namespace annoter {

namespace {

constexpr ImU32 rgb(unsigned hex, float a = 1.0f)
{
    return IM_COL32((hex >> 16) & 255, (hex >> 8) & 255, hex & 255, (int)(a * 255.0f + 0.5f));
}

const Theme kDark = {
    rgb(0x17181A), rgb(0x1B1C1F), rgb(0x2C2D31), rgb(0x232428), rgb(0xFFFFFF, 0.05f),
    rgb(0xECECEA), rgb(0xA9A9A5), rgb(0x8E8E8A), rgb(0xCDCDC9), rgb(0x5E5E5B),
    rgb(0x3566E0), rgb(0x5B8CFF, 0.16f), rgb(0x8DB0FF),
    rgb(0x1F2023), rgb(0x36373C), rgb(0x2A2B2F), rgb(0x3C3D42),
    rgb(0x141517), rgb(0x3E3F44), rgb(0x5B8CFF, 0.14f), rgb(0x36373C), rgb(0x1F2023), rgb(0x232428), rgb(0x2C2D31),
    rgb(0x2A2B2F), rgb(0xA9A9A5),
    rgb(0x5B8CFF, 0.18f), rgb(0xA9C2FF), rgb(0x8DB0FF, 0.55f), rgb(0x24252A), rgb(0xECECEA), rgb(0x36373C),
    rgb(0x000000, 0.35f),
    rgb(0x000000), 0.45f,
    rgb(0x000000, 0.5f),
};

const Theme kLight = {
    rgb(0xFFFFFF), rgb(0xFBFBFA), rgb(0xE3E3E0), rgb(0xE9E9E6), rgb(0x000000, 0.06f),
    rgb(0x1C1C1B), rgb(0x5F5F5A), rgb(0x6E6E68), rgb(0x3C3C39), rgb(0xB4B4AE),
    rgb(0x3451D1), rgb(0xE8ECFD), rgb(0x3451D1),
    rgb(0xFFFFFF), rgb(0xE3E3E0), rgb(0xF1F1EE), rgb(0xFFFFFF),
    rgb(0xFFFFFF), rgb(0xCFCFCA), rgb(0xEEF0FB), rgb(0xE3E3E0), rgb(0xFFFFFF), rgb(0xE9E9E6), rgb(0xE3E3E0),
    rgb(0xF1F1EE), rgb(0x5F5F5A),
    rgb(0xE8ECFD), rgb(0x3451D1), rgb(0x9FB0F5), rgb(0xFFFFFF), rgb(0x1C1C1B), rgb(0xE3E3E0),
    rgb(0x141414, 0.18f),
    rgb(0x141414), 0.12f,
    rgb(0x141414, 0.12f),
};

bool g_dark = true;

ImVec4 v4(ImU32 c)
{
    return ImGui::ColorConvertU32ToFloat4(c);
}

}  // namespace

const Theme &theme()
{
    return g_dark ? kDark : kLight;
}

bool theme_dark()
{
    return g_dark;
}

void set_theme_dark(bool dark)
{
    g_dark = dark;
}

void apply_imgui_style(float s)
{
    const Theme &t = theme();
    ImGuiStyle st;   // fresh defaults, then scaled once
    st.WindowPadding = ImVec2(0, 0);
    st.WindowBorderSize = 0;
    st.WindowRounding = 0;
    st.PopupRounding = 12;
    st.PopupBorderSize = 1;
    st.FrameRounding = 7;
    st.ItemSpacing = ImVec2(0, 0);
    st.ScrollbarSize = 10;
    st.ScrollbarRounding = 5;
    st.ChildBorderSize = 0;
    st.HoverDelayNormal = 0.45f;
    st.HoverStationaryDelay = 0.3f;
    ImVec4 *c = st.Colors;
    c[ImGuiCol_Text] = v4(t.text);
    c[ImGuiCol_TextDisabled] = v4(t.text3);
    c[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = v4(t.pill);
    c[ImGuiCol_Border] = v4(t.pill_border);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = v4(t.seg_on);
    c[ImGuiCol_ScrollbarGrabHovered] = v4(t.input_border);
    c[ImGuiCol_ScrollbarGrabActive] = v4(t.input_border);
    c[ImGuiCol_NavCursor] = v4(t.accent);
    c[ImGuiCol_ModalWindowDimBg] = v4(t.scrim);
    st.ScaleAllSizes(s);
    st.FontScaleDpi = s;
    ImGui::GetStyle() = st;
}

}  // namespace annoter
