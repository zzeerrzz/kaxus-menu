#pragma once
#include "game/frontend/GUI.hpp"
#include <vector>
#include <string>

namespace Nexus::Menu
{
	extern void Init();
	extern void SetupFonts();

	namespace Font
	{
		inline ImFont* g_DefaultFont = nullptr;
		inline ImFont* g_SidebarFont = nullptr;
		inline float g_DefaultFontSize = 16.5f;

		inline ImFont* g_OptionsFont = nullptr;
		inline ImFont* g_DescriptionFont = nullptr;
		inline float g_OptionsFontSize = 15.0f;

		inline ImFont* g_ChildTitleFont = nullptr;
		inline float g_ChildTitleFontSize = 13.0f;

		inline ImFont* g_ChatFont = nullptr;
		inline float g_ChatFontSize = 24.0f;

		inline ImFont* g_OverlayFont = nullptr;
		inline float g_OverlayFontSize = 30.0f;

		inline ImFont* g_AwesomeFont = nullptr;
		inline float g_AwesomeFontSize = 30.0f;

		inline ImFont* g_EthnocentricFont = nullptr;
		inline float g_EthnocentricFontSize = 16.0f;

		// Custom fonts system
		struct CustomFont
		{
			std::string Name;
			ImFont* Regular = nullptr;    // Same as DefaultFont size
			ImFont* Small = nullptr;      // Same as OptionsFont size
			ImFont* Title = nullptr;      // Same as OverlayFont size
		};

		inline std::vector<CustomFont> g_CustomFonts;
		inline int g_SelectedFontIndex = 0; // 0 = Default, 1+ = Custom fonts

		// Get current active font (either default or selected custom)
		inline ImFont* GetActiveFont()
		{
			if (g_SelectedFontIndex > 0 && g_SelectedFontIndex <= (int)g_CustomFonts.size())
			{
				auto& cf = g_CustomFonts[g_SelectedFontIndex - 1];
				return cf.Regular ? cf.Regular : g_DefaultFont;
			}
			return g_DefaultFont;
		}

		inline ImFont* GetActiveOptionsFont()
		{
			if (g_SelectedFontIndex > 0 && g_SelectedFontIndex <= (int)g_CustomFonts.size())
			{
				auto& cf = g_CustomFonts[g_SelectedFontIndex - 1];
				return cf.Small ? cf.Small : g_OptionsFont;
			}
			return g_OptionsFont;
		}

		inline ImFont* GetActiveTitleFont()
		{
			if (g_SelectedFontIndex > 0 && g_SelectedFontIndex <= (int)g_CustomFonts.size())
			{
				auto& cf = g_CustomFonts[g_SelectedFontIndex - 1];
				return cf.Title ? cf.Title : g_OverlayFont;
			}
			return g_OverlayFont;
		}
	}
}
