#include <vector>
#include <memory>
#include <ctime>
#include <cfloat>
#include "game/frontend/Menu.hpp"
#include "core/frontend/manager/UIManager.hpp"
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include "core/localization/Localization.hpp"
#include "core/renderer/TextureManager.hpp"
#include <imgui_internal.h>

// Recolors leftover violet (hardcoded text/frames in individual widgets) of the main window and its children.
static void RemapMainWindowColors()
{
    ImGuiWindow* mainWindow = ImGui::FindWindowByName("##NoxMain");
    if (!mainWindow)
        return;
    ImGuiContext& context = *ImGui::GetCurrentContext();
    for (ImGuiWindow* window : context.Windows)
        if (window && window->RootWindow == mainWindow)
            Nexus::RemapPurpleToAccent(window->DrawList);
}
#include <algorithm>
#include <cmath>
#include <string>

#define ICON_FA_STAR "\xef\x80\x85"
#define ICON_FA_KEY "\xef\x82\x84"
#define ICON_FA_USER "\xef\x80\x87"
#define ICON_FA_GLOBE "\xef\x82\xac"
#define ICON_FA_MONEY_BILL "\xef\x83\x96"
#define ICON_FA_WALLET "\xef\x95\x95"
#define ICON_FA_PIGGY_BANK "\xef\x93\x93"
#define ICON_FA_CROSSHAIRS "\xef\x81\x9b"
#define ICON_FA_SHIELD_ALT "\xef\x8f\xad"
#define ICON_FA_SIGNAL "\xef\x80\x92"
#define ICON_FA_DESKTOP "\xef\x84\x88"
#define ICON_FA_INFO_CIRCLE "\xef\x81\x9a"
#define ICON_FA_SEARCH "\xef\x80\x82"


namespace Nexus
{
    // Fixed menu dimensions
    static constexpr float MENU_WIDTH = 750.0f;
    static constexpr float MENU_HEIGHT = 650.0f;
    static constexpr float SIDEBAR_WIDTH = 55.0f;
    static constexpr float HEADER_HEIGHT = 30.0f;
    static constexpr float CORNER_RADIUS = 12.0f;

    // Search state
    static bool s_SearchActive = false;
    static char s_SearchBuf[128] = {};


    void RenderSidebarTheme()
    {
        auto activeSubmenu = Nexus::UIManager::GetActiveSubmenu();
        UpdateAccentPaletteIfNeeded();
        
        bool popupOpen = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
        if (!popupOpen)
            Nexus::UIManager::ResetHoveredItem();

        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float menuWidth = std::min(MENU_WIDTH, std::max(300.0f, screen.x - 16.0f));
        const float menuHeight = std::min(MENU_HEIGHT, std::max(220.0f, screen.y - 16.0f));
        
        {
            static bool s_ThemeLoaded = false;
            if (!s_ThemeLoaded)
            {
                s_ThemeLoaded = true;
                LoadThemeSettingsFromDisk();
            }
            SaveThemeSettingsIfChanged();
        }

        // --- Thin, clean style ---
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, CORNER_RADIUS);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 3));
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8, 2));
        ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 8.0f); // Thin slider grab
        ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 3.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f); // Subtle border on frames
        // ImGui 1.92 draws TabBarBorder under tabs in TabSelected color — doubles the
        // active-tab bottom edge into a useless second purple bar on every page.
        ImGui::PushStyleVar(ImGuiStyleVar_TabBarBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_TabBarOverlineSize, 0.0f);
        
        ImGui::PushStyleColor(ImGuiCol_WindowBg, TintedDark(0.040f, 0.040f, 0.040f, std::clamp(g_ThemeSettings.PanelOpacity, 0.0f, 1.0f), 0.03f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 0.35f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f)); // Transparent child bg
        ImGui::PushStyleColor(ImGuiCol_FrameBg, TintedDark(0.065f, 0.065f, 0.065f, 0.80f, 0.07f)); // Dark frame bg
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(g_ThemeSettings.AccentColor.x * 0.3f, g_ThemeSettings.AccentColor.y * 0.3f, g_ThemeSettings.AccentColor.z * 0.3f, 0.50f));
        ImGui::PushStyleColor(ImGuiCol_Button, TintedDark(0.13f, 0.13f, 0.13f, 0.96f, 0.08f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 0.38f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 0.56f));
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 0.80f));
        ImGui::PushStyleColor(ImGuiCol_CheckMark, ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(g_ThemeSettings.AccentColor.x * 0.3f, g_ThemeSettings.AccentColor.y * 0.3f, g_ThemeSettings.AccentColor.z * 0.3f, 0.40f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(g_ThemeSettings.AccentColor.x * 0.5f, g_ThemeSettings.AccentColor.y * 0.5f, g_ThemeSettings.AccentColor.z * 0.5f, 0.60f));
        ImGui::PushStyleColor(ImGuiCol_Tab, ImVec4(g_ThemeSettings.AccentColor.x * 0.4f, g_ThemeSettings.AccentColor.y * 0.4f, g_ThemeSettings.AccentColor.z * 0.4f, 0.60f));
        ImGui::PushStyleColor(ImGuiCol_TabHovered, ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 0.80f));
        ImGui::PushStyleColor(ImGuiCol_TabActive, ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 0.40f));
        
        ImGui::SetNextWindowPos(ImVec2((screen.x - menuWidth) / 2.0f, std::max(8.0f, (screen.y - menuHeight) / 2.0f - 28.0f)), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(menuWidth, menuHeight), ImGuiCond_Always);

        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse 
            | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoResize;
        
        ImGui::PushFont(Menu::Font::g_SelectedFontIndex > 0
            ? Menu::Font::GetActiveFont() : Menu::Font::g_SidebarFont);
        ImVec2 pos(0, 0);
        ImVec2 curSize(0, 0);
        if (ImGui::Begin("##NoxMain", nullptr, flags))
        {
            pos = ImGui::GetWindowPos();
            curSize = ImGui::GetWindowSize();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImU32 accentCol = ImGui::GetColorU32(g_ThemeSettings.AccentColor);
            const ImVec4& ac = g_ThemeSettings.AccentColor;

            // ── Background (behind everything, clipped to window) ──
            TryLoadBackgroundFromDocuments();
            {
                float bgX = pos.x + SIDEBAR_WIDTH;
                float bgY = pos.y + HEADER_HEIGHT;
                float bgW = curSize.x - SIDEBAR_WIDTH;
                float bgH = curSize.y - HEADER_HEIGHT;

                const ImVec2 bgMin(bgX, bgY);
                const ImVec2 bgMax(bgX + bgW, bgY + bgH);
                const float opacity = std::clamp(g_ThemeSettings.BackgroundOpacity, 0.0f, 1.0f);
                dl->PushClipRect(bgMin, bgMax, true);
                if (g_ThemeSettings.CurrentPreset == BackgroundPreset::Custom && g_BackgroundTexture.IsLoaded)
                    DrawBackgroundImage(dl, bgMin, ImVec2(bgW, bgH), opacity);
                else
                {
                    if (g_ThemeSettings.CurrentPreset != BackgroundPreset::Custom)
                    {
                        ImU32 topLeft, topRight, bottomRight, bottomLeft;
                        GetBackgroundColors(topLeft, topRight, bottomRight, bottomLeft);
                        dl->AddRectFilledMultiColor(bgMin, bgMax, topLeft, topRight, bottomRight, bottomLeft);
                    }
                    if (g_ThemeSettings.ColorizeLogo)
                        DrawSidebarLogoTinted(dl, bgMin, bgMax, opacity, g_ThemeSettings.AccentColor);
                    else
                        DrawSidebarLogo(dl, bgMin, bgMax, opacity);
                }
                dl->PopClipRect();
            }

            // ── Neon glow along the edges ──
            {
                ImU32 glowCore = ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.25f));
                ImU32 glowMid  = ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.10f));
                ImU32 glowOut  = ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.0f));
                float glowSize = 18.0f;
                float halfW = curSize.x / 2.0f;
                float halfH = curSize.y / 2.0f;
                float centerX = pos.x + halfW;
                float centerY = pos.y + halfH;
                float glowLen = 120.0f; // Half-length of neon strip

                // Top edge (center)
                ImVec2 tl1(centerX - glowLen, pos.y);
                ImVec2 tl2(centerX + glowLen, pos.y);
                dl->AddRectFilledMultiColor(
                    ImVec2(tl1.x, tl1.y - glowSize), ImVec2(tl2.x, tl2.y + 2.0f),
                    glowOut, glowOut, glowCore, glowCore);
                // Extra inner glow line
                dl->AddLine(ImVec2(centerX - glowLen * 0.7f, pos.y), ImVec2(centerX + glowLen * 0.7f, pos.y),
                    ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.5f)), 1.5f);

                // Bottom edge (center)
                float botY = pos.y + curSize.y;
                dl->AddRectFilledMultiColor(
                    ImVec2(centerX - glowLen, botY - 2.0f), ImVec2(centerX + glowLen, botY + glowSize),
                    glowCore, glowCore, glowOut, glowOut);
                dl->AddLine(ImVec2(centerX - glowLen * 0.7f, botY), ImVec2(centerX + glowLen * 0.7f, botY),
                    ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.5f)), 1.5f);

                // Left edge (center)
                dl->AddRectFilledMultiColor(
                    ImVec2(pos.x - glowSize, centerY - glowLen), ImVec2(pos.x + 2.0f, centerY + glowLen),
                    glowOut, glowCore, glowCore, glowOut);
                dl->AddLine(ImVec2(pos.x, centerY - glowLen * 0.7f), ImVec2(pos.x, centerY + glowLen * 0.7f),
                    ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.5f)), 1.5f);

                // Right edge (center)
                float rightX = pos.x + curSize.x;
                dl->AddRectFilledMultiColor(
                    ImVec2(rightX - 2.0f, centerY - glowLen), ImVec2(rightX + glowSize, centerY + glowLen),
                    glowCore, glowOut, glowOut, glowCore);
                dl->AddLine(ImVec2(rightX, centerY - glowLen * 0.7f), ImVec2(rightX, centerY + glowLen * 0.7f),
                    ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.5f)), 1.5f);
            }

            // 1. Outer border (thin accent)
            dl->AddRect(pos, ImVec2(pos.x + curSize.x, pos.y + curSize.y), 
                ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.30f)), CORNER_RADIUS, ImDrawFlags_None, 1.0f);

            // 2. Header
            ImU32 headerCol = ImGui::GetColorU32(TintedDark(0.04f, 0.04f, 0.045f, 1.0f, 0.04f));
            dl->AddRectFilled(pos, ImVec2(pos.x + curSize.x, pos.y + HEADER_HEIGHT), 
                headerCol, CORNER_RADIUS, ImDrawFlags_RoundCornersTop);
            if (g_ThemeSettings.HeaderMode == 1)
            {
                const ImVec4& hc = g_ThemeSettings.AccentColor;
                const ImU32 gradLeft = ImGui::GetColorU32(ImVec4(hc.x * 0.55f, hc.y * 0.55f, hc.z * 0.55f, 0.55f));
                const ImU32 gradRight = ImGui::GetColorU32(ImVec4(hc.x * 0.10f, hc.y * 0.10f, hc.z * 0.10f, 0.0f));
                dl->AddRectFilledMultiColor(ImVec2(pos.x + SIDEBAR_WIDTH, pos.y + 1.0f),
                    ImVec2(pos.x + curSize.x - CORNER_RADIUS, pos.y + HEADER_HEIGHT), gradLeft, gradRight, gradRight, gradLeft);
            }
            else if (g_ThemeSettings.HeaderMode == 2 && g_BackgroundTexture.IsLoaded)
            {
                DrawBackgroundImage(dl, pos, ImVec2(curSize.x, HEADER_HEIGHT), g_ThemeSettings.HeaderImageOpacity,
                    CORNER_RADIUS, ImDrawFlags_RoundCornersTop);
                dl->AddRectFilled(pos, ImVec2(pos.x + curSize.x, pos.y + HEADER_HEIGHT), IM_COL32(0, 0, 0, 90),
                    CORNER_RADIUS, ImDrawFlags_RoundCornersTop);
            }
            dl->AddLine(ImVec2(pos.x, pos.y + HEADER_HEIGHT), ImVec2(pos.x + curSize.x, pos.y + HEADER_HEIGHT),
                ImGui::GetColorU32(ImVec4(0.3f, 0.3f, 0.35f, 0.3f)));

            float contentAreaX = pos.x + SIDEBAR_WIDTH;
            float contentAreaW = curSize.x - SIDEBAR_WIDTH;
            float centerY = pos.y + (HEADER_HEIGHT / 2.0f) + 1.0f;

            // --- Header Right Icons (Search + Star) ---
            float icoSz = 14.0f;
            float rightPad = 15.0f;
            ImU32 iconWhite = IM_COL32(220, 220, 220, 255);

            // Star icon
            ImVec2 starSz = Nexus::Menu::Font::g_AwesomeFont->CalcTextSizeA(icoSz, FLT_MAX, 0.0f, ICON_FA_STAR);
            float starX = pos.x + curSize.x - rightPad - starSz.x;
            ImGui::SetCursorScreenPos(ImVec2(starX - 4.0f, pos.y + 2.0f));
            if (ImGui::InvisibleButton("##HdrFav", ImVec2(starSz.x + 8.0f, HEADER_HEIGHT - 4.0f)))
            { /* TODO: Toggle favorites */ }
            dl->AddText(Nexus::Menu::Font::g_AwesomeFont, icoSz, ImVec2(starX, centerY - (starSz.y / 2.0f)),
                ImGui::IsItemHovered() ? accentCol : iconWhite, ICON_FA_STAR);

            // Search icon
            ImVec2 searchSz = Nexus::Menu::Font::g_AwesomeFont->CalcTextSizeA(icoSz, FLT_MAX, 0.0f, ICON_FA_SEARCH);
            float searchX = starX - searchSz.x - 18.0f;
            ImGui::SetCursorScreenPos(ImVec2(searchX - 4.0f, pos.y + 2.0f));
            if (ImGui::InvisibleButton("##HdrSrch", ImVec2(searchSz.x + 8.0f, HEADER_HEIGHT - 4.0f)))
            {
                s_SearchActive = !s_SearchActive;
                if (!s_SearchActive) s_SearchBuf[0] = '\0';
            }
            dl->AddText(Nexus::Menu::Font::g_AwesomeFont, icoSz, ImVec2(searchX, centerY - (searchSz.y / 2.0f)),
                (ImGui::IsItemHovered() || s_SearchActive) ? accentCol : iconWhite, ICON_FA_SEARCH);

            // --- Header Center Text ---
            // Available width for title text = space between sidebar and icons
            float titleAreaRight = searchX - 10.0f;
            float titleAreaW = titleAreaRight - contentAreaX;

            static bool s_SearchWasActive = false;
            if (s_SearchActive)
            {
                float inputW = std::min(210.0f, std::max(40.0f, titleAreaW - 24.0f));
                // Right-aligned: the field opens just left of the search icon that toggles it.
                float inputX = std::max(contentAreaX + 14.0f, titleAreaRight - inputW);
                float inputY = pos.y + std::max(3.0f, (HEADER_HEIGHT - ImGui::GetFontSize() - 2.0f) * 0.5f);
                ImGui::SetCursorScreenPos(ImVec2(inputX, inputY));
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 1));
                ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
                ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0, 0, 0, 0));
                ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0, 0, 0, 0));
                ImGui::PushItemWidth(inputW);

                if (!s_SearchWasActive)
                    ImGui::SetKeyboardFocusHere();
                s_SearchWasActive = true;

                Nexus::LocalizedImGui::InputTextWithHint("##HdrSearchInput", "Rechercher...", s_SearchBuf, sizeof(s_SearchBuf), ImGuiInputTextFlags_AutoSelectAll);
                const bool searchEditing = ImGui::IsItemActive();
                if (ImGui::IsKeyPressed(ImGuiKey_Escape))
                {
                    s_SearchActive = false;
                    s_SearchBuf[0] = '\0';
                }

                float lineY = std::floor(inputY + ImGui::GetFrameHeight()) + 0.5f;
                dl->AddLine(ImVec2(inputX, lineY), ImVec2(inputX + inputW, lineY),
                    searchEditing ? accentCol : IM_COL32(125, 125, 140, 100), 1.0f);

                ImGui::PopItemWidth();
                ImGui::PopStyleColor(3);
                ImGui::PopStyleVar(3);
            }
            else
                s_SearchWasActive = false;

            // 3. Sidebar
            float sidebarTop = pos.y + HEADER_HEIGHT;
            dl->AddRectFilled(ImVec2(pos.x, sidebarTop), ImVec2(pos.x + SIDEBAR_WIDTH, pos.y + curSize.y),
                ImGui::GetColorU32(ImVec4(0.05f, 0.05f, 0.07f, 1.0f)), CORNER_RADIUS, ImDrawFlags_RoundCornersBottomLeft);
            dl->AddLine(ImVec2(pos.x + SIDEBAR_WIDTH, sidebarTop), ImVec2(pos.x + SIDEBAR_WIDTH, pos.y + curSize.y),
                ImGui::GetColorU32(ImVec4(0.3f, 0.3f, 0.35f, 0.2f)));

            const auto& submenus = Nexus::UIManager::GetSubmenus();
            for (size_t i = 0; i < submenus.size(); ++i)
            {
                auto& submenu = submenus[i];
                float iconY = sidebarTop + 15.0f + i * 45.0f;
                bool active = (submenu == activeSubmenu);
                
                float fontSize = active ? 24.0f : 20.0f;
                ImVec2 iSize = Nexus::Menu::Font::g_AwesomeFont->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, submenu->m_Icon.c_str());
                ImVec2 iconPos(pos.x + (SIDEBAR_WIDTH - iSize.x) / 2.0f, iconY);

                ImGui::SetCursorScreenPos(ImVec2(pos.x, iconY - 5));
                if (ImGui::InvisibleButton(std::string("##Sub" + std::to_string(i)).c_str(), ImVec2(SIDEBAR_WIDTH, 40)))
                    Nexus::UIManager::SetActiveSubmenu(submenu);

                if (ImGui::IsItemHovered())
                {
                    Nexus::UIManager::SetSelectedSubmenuIndex(i);
                    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 5));
                    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.0f);
                    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
                    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.05f, 0.05f, 0.07f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Border, g_ThemeSettings.AccentColor);

					std::string name = Localization::Translate(submenu->m_Name);
                    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
                    ImVec2 textSize = Nexus::Menu::Font::g_DefaultFont->CalcTextSizeA(16.0f, FLT_MAX, 0.0f, name.c_str());

                    ImGui::SetNextWindowPos(ImVec2(pos.x - textSize.x - 30.0f, iconY + 5.0f));
                    ImGui::BeginTooltip();
                    Nexus::LocalizedImGui::Text(name.c_str());
                    ImGui::EndTooltip();

                    ImGui::PopStyleColor(2);
                    ImGui::PopStyleVar(3);
                }

                if (active)
                {
                    dl->AddText(Nexus::Menu::Font::g_AwesomeFont, fontSize, iconPos, accentCol, submenu->m_Icon.c_str());
                    dl->AddRectFilled(ImVec2(pos.x, iconY - 2), ImVec2(pos.x + 3, iconY + iSize.y + 2), accentCol, 2.0f);
                }
                else
                {
                    dl->AddText(Nexus::Menu::Font::g_AwesomeFont, fontSize, iconPos, 
                        ImGui::GetColorU32(ImVec4(0.6f, 0.6f, 0.65f, 0.9f)), submenu->m_Icon.c_str());
                }
            }

            // 4. Content Area
            if (activeSubmenu)
            {
                float cX = pos.x + SIDEBAR_WIDTH + 15.0f;
                float cY = pos.y + HEADER_HEIGHT + 15.0f;
                float cW = curSize.x - SIDEBAR_WIDTH - 30.0f;
                float cH = curSize.y - HEADER_HEIGHT - 30.0f;

                ImGui::SetCursorScreenPos(ImVec2(cX, cY));

                // Search filter
                std::string searchFilter = s_SearchBuf;
                std::transform(searchFilter.begin(), searchFilter.end(), searchFilter.begin(), ::tolower);
                bool hasSearch = !searchFilter.empty();

                if (ImGui::BeginChild("##SubmenuContentOuter", ImVec2(cW, cH), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground))
                {

                    auto& categories = activeSubmenu->m_Categories;
                    
                    if (hasSearch)
                    {
                        // ---- SEARCH RESULTS MODE ----
                        if (ImGui::BeginChild("##SearchResults", ImVec2(0, 0), false, ImGuiWindowFlags_NoBackground))
                        {
                            ImGui::PushFont(Nexus::Menu::Font::g_EthnocentricFont);
                            Nexus::LocalizedImGui::TextColored(g_ThemeSettings.AccentColor, "SEARCH RESULTS");
                            ImGui::PopFont();
                            ImGui::Spacing();

                            float availX = ImGui::GetContentRegionAvail().x;
                            float colW = (availX - 10.0f) / 2.0f;
                            ImGui::Columns(2, nullptr, false);
                            ImGui::SetColumnWidth(0, colW + 5.0f);

                            // Count results first for column split
                            int resultCount = 0;
                            for (auto& sub : Nexus::UIManager::GetSubmenus())
                                for (auto& cat : sub->m_Categories)
                                    for (auto& item : cat->GetItems())
                                    {
                                        std::string nm(item->GetName());
                                        std::string nmL = nm;
                                        std::transform(nmL.begin(), nmL.end(), nmL.begin(), ::tolower);
                                        if (nmL.find(searchFilter) != std::string::npos) resultCount++;
                                    }
                            int splitIdx = (resultCount + 1) / 2;

                            int drawn = 0;
                            for (auto& sub : Nexus::UIManager::GetSubmenus())
                            {
                                for (auto& cat : sub->m_Categories)
                                {
                                    for (auto& item : cat->GetItems())
                                    {
                                        std::string nm(item->GetName());
                                        std::string nmL = nm;
                                        std::transform(nmL.begin(), nmL.end(), nmL.begin(), ::tolower);
                                        if (nmL.find(searchFilter) != std::string::npos)
                                        {
                                            if (drawn == splitIdx) ImGui::NextColumn();
                                            item->Draw();
                                            if (!popupOpen && ImGui::IsItemHovered(ImGuiHoveredFlags_RectOnly))
                                                Nexus::UIManager::SetHoveredItem(nm, std::string(item->GetDescription()), item->GetId());
                                            ImGui::Spacing();
                                            drawn++;
                                        }
                                    }
                                }
                            }
                            ImGui::Columns(1);
                            if (drawn == 0) Nexus::LocalizedImGui::TextDisabled("Aucun résultat trouvé.");
                        }
                        ImGui::EndChild();
                    }
                    else
                    {
                        // ---- DEFAULT LAYOUT ----
                        if (categories.size() > 1)
                        {
                            ImGui::PushStyleColor(ImGuiCol_Tab, ImVec4(0.12f, 0.12f, 0.15f, 0.5f));
                            ImGui::PushStyleColor(ImGuiCol_TabHovered, ImVec4(0.2f, 0.2f, 0.25f, 0.7f));
                            ImGui::PushStyleColor(ImGuiCol_TabActive, g_ThemeSettings.AccentColor);
                            ImGui::PushStyleColor(ImGuiCol_TabUnfocused, ImVec4(0.12f, 0.12f, 0.15f, 0.5f));
                            ImGui::PushStyleColor(ImGuiCol_TabUnfocusedActive, g_ThemeSettings.AccentColor);
                            ImGui::PushStyleVar(ImGuiStyleVar_TabRounding, 5.0f);
                            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 0));

                            if (ImGui::BeginTabBar("##SubmenuTabs", ImGuiTabBarFlags_NoTooltip | ImGuiTabBarFlags_FittingPolicyScroll))
                            {
                                for (auto& category : categories)
                                {
									const auto categoryName = Localization::Translate(category->m_Name);
									if (Nexus::LocalizedImGui::BeginTabItem(categoryName.c_str()))
                                    {
                                        activeSubmenu->SetActiveCategory(category);
                                        ImGui::EndTabItem();
                                    }
                                }
                                ImGui::EndTabBar();
                            }
                            ImGui::PopStyleVar(2);
                            ImGui::PopStyleColor(5);

                            ImGui::Separator();
                        }

                        auto activeCat = activeSubmenu->GetActiveCategory();
                        if (activeCat)
                        {
                            if (ImGui::BeginChild("##CategoryScroll", ImVec2(0, 0), false, ImGuiWindowFlags_NoBackground))
                            {
                                float availX = ImGui::GetContentRegionAvail().x;
                                auto& items = activeCat->GetItems();

                                bool hasFullWidth = false;
                                for (auto& item : items)
                                    if (item->IsFullWidth()) { hasFullWidth = true; break; }

                                if (hasFullWidth)
                                {
                                    for (auto& item : items)
                                    {
                                        item->Draw();
                                        if (!popupOpen && ImGui::IsItemHovered(ImGuiHoveredFlags_RectOnly))
                                            Nexus::UIManager::SetHoveredItem(std::string(item->GetName()), std::string(item->GetDescription()), item->GetId());
                                        ImGui::Spacing();
                                    }
                                }
                                else
                                {
                                    float colWidth = (availX - 10.0f) / 2.0f;
                                    ImGui::Columns(2, nullptr, false);
                                    ImGui::SetColumnWidth(0, colWidth + 5.0f);
                                    ImGui::SetColumnWidth(1, colWidth + 5.0f);

                                    size_t splitIndex = (items.size() + 1) / 2;
                                    for (size_t i = 0; i < items.size(); ++i)
                                    {
                                        if (i == splitIndex) ImGui::NextColumn();
                                        items[i]->Draw();
                                        if (!popupOpen && ImGui::IsItemHovered(ImGuiHoveredFlags_RectOnly))
                                        {
                                            Nexus::UIManager::SetHoveredItem(std::string(items[i]->GetName()), std::string(items[i]->GetDescription()), items[i]->GetId());
                                            Nexus::UIManager::SetSelectedItemIndex(i);
                                        }
                                        ImGui::Spacing();
                                    }
                                    ImGui::Columns(1);
                                }
                            }
                            ImGui::EndChild();
                        }
                    }
                    ImGui::EndChild(); // End SubmenuContentOuter
                }
            }
        }
        ImGui::End();
        ImGui::PopFont();
        ImGui::PopStyleColor(17);
        RemapMainWindowColors();
        ImGui::PopStyleVar(13);

        const bool showingPlayerInfo = false;
        const std::string& hoverDesc = Nexus::UIManager::GetHoveredItemDescription();
        if (!hoverDesc.empty() && !popupOpen && !showingPlayerInfo)
        {
            const std::string& hoverName = Nexus::UIManager::GetHoveredItemName();

            ImGui::SetNextWindowPos(ImVec2(pos.x, pos.y + curSize.y + 5.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(menuWidth, 0));

            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, CORNER_RADIUS);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(15, 12));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
            ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.06f, 0.08f, 0.98f));
            ImU32 borderCol = ImGui::GetColorU32(ImVec4(0.3f, 0.3f, 0.35f, 0.5f));
            ImGui::PushStyleColor(ImGuiCol_Border, borderCol);

            ImGuiWindowFlags descFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove 
                | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing 
                | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus;

            if (ImGui::Begin("##NoxDescCard", nullptr, descFlags))
            {
                ImGui::PushFont(Nexus::Menu::Font::g_EthnocentricFont);
                Nexus::LocalizedImGui::TextColored(g_ThemeSettings.AccentColor, "%s", hoverName.c_str());
                ImGui::PopFont();
                
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.9f, 0.95f, 0.9f));
                ImGui::PushFont(Nexus::Menu::Font::g_DescriptionFont);
                Nexus::LocalizedImGui::TextWrapped("%s", hoverDesc.c_str());
                ImGui::PopFont();
                ImGui::PopStyleColor();
                
                ImGui::Spacing();
                ImDrawList* card_dl = ImGui::GetWindowDrawList();
                ImVec2 lineStart = ImGui::GetCursorScreenPos();
                card_dl->AddLine(lineStart, ImVec2(lineStart.x + menuWidth - 30, lineStart.y), borderCol);
                ImGui::Dummy(ImVec2(0, 10));
                
                std::string hotkeyStr = "None";
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.65f, 0.8f));
                ImVec2 curPos = ImGui::GetCursorScreenPos();
                ImU32 iconCol = ImGui::GetColorU32(ImVec4(0.6f, 0.6f, 0.65f, 0.8f));
                
                card_dl->AddText(Nexus::Menu::Font::g_AwesomeFont, 14.5f, ImVec2(curPos.x, curPos.y + 2.0f), iconCol, ICON_FA_KEY);
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 18.0f);
                Nexus::LocalizedImGui::Text("Hotkey: %s", hotkeyStr.c_str());
                
                ImGui::SameLine(menuWidth - 150.0f);
                curPos = ImGui::GetCursorScreenPos();
                card_dl->AddText(Nexus::Menu::Font::g_AwesomeFont, 14.5f, ImVec2(curPos.x, curPos.y + 2.0f), iconCol, ICON_FA_STAR);
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 18.0f);
                Nexus::LocalizedImGui::Text("Favorite (F9)");
                
                ImGui::PopStyleColor();
            }
            ImGui::End();
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar(3);
        }
    }
}
