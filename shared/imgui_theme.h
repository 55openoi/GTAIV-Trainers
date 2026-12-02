#pragma once
#include "imgui.h"
#include <windows.h>
#include <cstdio>

namespace gta4 {

inline bool IsSystemChineseLocale() {
    LANGID lang = GetUserDefaultUILanguage();
    return PRIMARYLANGID(lang) == LANG_CHINESE;
}

inline int DetectDefaultLanguageIdx() {
    return IsSystemChineseLocale() ? 0 : 1; // 0 = ZhCN, 1 = EnUS
}

inline constexpr const char* kLanguageNames[] = {
    "简体中文",
    "English"
};
inline constexpr int kLanguageCount = 2;

inline constexpr const char* kThemeNames[] = {
    "GTA Online 霓虹蓝",
    "VIP 暗金",
    "洛圣都紫罗兰"
};
inline constexpr const char* kThemeNamesEn[] = {
    "GTA Online Neon Cyan",
    "VIP Executive Gold",
    "Los Santos Violet"
};
inline constexpr int kThemeCount = static_cast<int>(sizeof(kThemeNames) / sizeof(kThemeNames[0]));

inline void LoadChineseFriendlyFont(float sizePixels = 17.0f) {
    ImGuiIO& io = ImGui::GetIO();
    char winDir[MAX_PATH] = "C:\\Windows";
    UINT len = GetWindowsDirectoryA(winDir, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        std::snprintf(winDir, sizeof(winDir), "C:\\Windows");
    }
    const char* fontFiles[] = { "msyh.ttc", "msyhbd.ttc", "simhei.ttf", "simsun.ttc" };
    for (const char* name : fontFiles) {
        char path[MAX_PATH] = {};
        std::snprintf(path, sizeof(path), "%s\\Fonts\\%s", winDir, name);
        DWORD attr = GetFileAttributesA(path);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            if (io.Fonts->AddFontFromFileTTF(path, sizePixels)) {
                return;
            }
        }
    }
    io.Fonts->AddFontDefault();
}

// 0: Online Neon Cyan, 1: Executive Gold, 2: Los Santos Violet
inline void ApplyOnlineMenuStyle(int themeIdx) {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 8.0f;
    s.ChildRounding = 6.0f;
    s.FrameRounding = 5.0f;
    s.GrabRounding = 4.0f;
    s.PopupRounding = 6.0f;
    s.ScrollbarRounding = 6.0f;
    s.TabRounding = 5.0f;
    s.WindowBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    s.ItemSpacing = ImVec2(8.0f, 6.0f);
    s.WindowPadding = ImVec2(12.0f, 10.0f);
    s.FramePadding = ImVec2(8.0f, 5.0f);

    ImVec4 accent(0.18f, 0.72f, 0.98f, 1.0f);
    ImVec4 accentHover(0.28f, 0.80f, 1.00f, 1.0f);
    ImVec4 accentActive(0.10f, 0.58f, 0.86f, 1.0f);
    if (themeIdx == 1) {
        accent = ImVec4(0.92f, 0.69f, 0.22f, 1.0f);
        accentHover = ImVec4(0.98f, 0.78f, 0.34f, 1.0f);
        accentActive = ImVec4(0.78f, 0.56f, 0.14f, 1.0f);
    } else if (themeIdx == 2) {
        accent = ImVec4(0.76f, 0.36f, 0.96f, 1.0f);
        accentHover = ImVec4(0.84f, 0.48f, 1.00f, 1.0f);
        accentActive = ImVec4(0.62f, 0.24f, 0.82f, 1.0f);
    }

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text]                 = ImVec4(0.94f, 0.95f, 0.97f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.55f, 0.58f, 0.64f, 1.00f);
    c[ImGuiCol_WindowBg]             = ImVec4(0.06f, 0.07f, 0.09f, 0.94f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.09f, 0.10f, 0.13f, 0.90f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.08f, 0.09f, 0.12f, 0.96f);
    c[ImGuiCol_Border]               = ImVec4(accent.x, accent.y, accent.z, 0.45f);
    c[ImGuiCol_FrameBg]              = ImVec4(0.13f, 0.15f, 0.19f, 1.00f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.18f, 0.21f, 0.27f, 1.00f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.22f, 0.25f, 0.32f, 1.00f);
    c[ImGuiCol_TitleBg]              = ImVec4(0.04f, 0.05f, 0.07f, 1.00f);
    c[ImGuiCol_TitleBgActive]        = ImVec4(0.07f, 0.09f, 0.13f, 1.00f);
    c[ImGuiCol_CheckMark]            = accent;
    c[ImGuiCol_SliderGrab]           = accent;
    c[ImGuiCol_SliderGrabActive]     = accentHover;
    c[ImGuiCol_Button]               = ImVec4(accent.x * 0.65f, accent.y * 0.65f, accent.z * 0.65f, 0.72f);
    c[ImGuiCol_ButtonHovered]        = accent;
    c[ImGuiCol_ButtonActive]         = accentActive;
    c[ImGuiCol_Header]               = ImVec4(accent.x, accent.y, accent.z, 0.35f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(accent.x, accent.y, accent.z, 0.65f);
    c[ImGuiCol_HeaderActive]         = accent;
    c[ImGuiCol_Tab]                  = ImVec4(0.11f, 0.13f, 0.17f, 1.00f);
    c[ImGuiCol_TabHovered]           = ImVec4(accent.x, accent.y, accent.z, 0.75f);
    c[ImGuiCol_TabSelected]          = ImVec4(accent.x * 0.85f, accent.y * 0.85f, accent.z * 0.85f, 0.90f);
    c[ImGuiCol_Separator]            = ImVec4(0.22f, 0.25f, 0.31f, 0.75f);
}

} // namespace gta4
