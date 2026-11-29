#include "Menu.hpp"
#include "game/frontend/fonts/Fonts.hpp"
#include "core/frontend/manager/UIManager.hpp"
#include "core/renderer/Renderer.hpp"
#include <ShlObj.h>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#define LOG(level) std::clog << "\n"

namespace Nexus
{
	// Get Documents/Nexus path
	static std::string GetNexusDocumentsPath()
	{
		char path[MAX_PATH];
		if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, path)))
		{
			return std::string(path) + "\\Nexus";
		}
		return "";
	}

	static const ImWchar* GetGlyphRangesCyrillicOnly()
	{
		static const ImWchar ranges[] =
		    {
		        0x0400,
		        0x052F, // Cyrillic + Cyrillic Supplement
		        0x2DE0,
		        0x2DFF, // Cyrillic Extended-A
		        0xA640,
		        0xA69F, // Cyrillic Extended-B
		        0,
		    };
		return &ranges[0];
	}

	static ImFont* CreateFontWithCyrillicSupport(ImGuiIO& io, float size)
	{
		ImFontConfig FontCfg{};
		FontCfg.FontDataOwnedByAtlas = false;

		auto font = io.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(Fonts::MainFont), sizeof(Fonts::MainFont), size, &FontCfg, io.Fonts->GetGlyphRangesDefault());

		// just use Arial for Cyrillic
		FontCfg.MergeMode = true;
		io.Fonts->AddFontFromFileTTF((std::filesystem::path(std::getenv("SYSTEMROOT")) / "Fonts" / "arial.ttf").string().c_str(), size, &FontCfg, GetGlyphRangesCyrillicOnly());

		return font;
	}

	// Load a custom font at multiple sizes
	static void LoadCustomFont(ImGuiIO& io, const std::string& fontPath, const std::string& fontName)
	{
		Menu::Font::CustomFont cf;
		cf.Name = fontName;

		ImFontConfig FontCfg{};
		FontCfg.FontDataOwnedByAtlas = true;

		try
		{
			// Regular size (like g_DefaultFont)
			cf.Regular = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), Menu::Font::g_DefaultFontSize, &FontCfg, io.Fonts->GetGlyphRangesDefault());
			
			// Small size (like g_OptionsFont)
			cf.Small = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), Menu::Font::g_OptionsFontSize, nullptr, io.Fonts->GetGlyphRangesDefault());
			
			// Title size (like g_OverlayFont)
			cf.Title = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), Menu::Font::g_OverlayFontSize, nullptr, io.Fonts->GetGlyphRangesDefault());

			if (cf.Regular)
			{
				Menu::Font::g_CustomFonts.push_back(cf);
				LOG(INFO) << "Loaded custom font: " << fontName;
			}
		}
		catch (...)
		{
			LOG(WARNING) << "Failed to load font: " << fontName;
		}
	}

	// Scan and load all custom fonts
	static void LoadAllCustomFonts(ImGuiIO& io)
	{
		Menu::Font::g_CustomFonts.clear();
		
		std::string fontsPath = GetNexusDocumentsPath() + "\\Fonts";


		try
		{
			if (!std::filesystem::is_directory(fontsPath))
				return;
			for (const auto& entry : std::filesystem::directory_iterator(fontsPath))
			{
				if (entry.is_regular_file())
				{
					std::string ext = entry.path().extension().string();
					std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
					
					if (ext == ".ttf" || ext == ".otf")
					{
						LoadCustomFont(io, entry.path().string(), entry.path().stem().string());
					}
				}
			}
		}
		catch (const std::exception& e)
		{
			LOG(WARNING) << "Error scanning fonts folder: " << e.what();
		}

		LOG(INFO) << "Loaded " << Menu::Font::g_CustomFonts.size() << " custom fonts";
	}

	void Menu::SetupFonts()
	{
		auto& IO = ImGui::GetIO();
		IO.LogFilename = NULL;
		ImFontConfig FontCfg{};
		FontCfg.FontDataOwnedByAtlas = false;

		IO.Fonts->Clear();
		
		// Load default fonts
		Menu::Font::g_DefaultFont = CreateFontWithCyrillicSupport(IO, Menu::Font::g_DefaultFontSize);
		Menu::Font::g_OptionsFont = CreateFontWithCyrillicSupport(IO, Menu::Font::g_OptionsFontSize);
		// A text font independent of custom/icon/title fonts for descriptions and help cards.
		const auto descriptionFontPath = std::filesystem::path(std::getenv("SYSTEMROOT")) / "Fonts" / "segoeui.ttf";
		Menu::Font::g_DescriptionFont = std::filesystem::exists(descriptionFontPath)
		    ? IO.Fonts->AddFontFromFileTTF(descriptionFontPath.string().c_str(), 16.f, nullptr, IO.Fonts->GetGlyphRangesCyrillic())
		    : Menu::Font::g_OptionsFont;
		if (!Menu::Font::g_DescriptionFont) Menu::Font::g_DescriptionFont = Menu::Font::g_OptionsFont;

        const auto textFont = std::filesystem::path(std::getenv("SYSTEMROOT")) / "Fonts" / "segoeui.ttf";
        Menu::Font::g_SidebarFont = std::filesystem::exists(textFont)
            ? IO.Fonts->AddFontFromFileTTF(textFont.string().c_str(), 15.0f, nullptr, IO.Fonts->GetGlyphRangesCyrillic())
            : Menu::Font::g_DefaultFont;

		Menu::Font::g_ChildTitleFont = CreateFontWithCyrillicSupport(IO, Menu::Font::g_ChildTitleFontSize);
		Menu::Font::g_ChatFont = CreateFontWithCyrillicSupport(IO, Menu::Font::g_ChatFontSize);
		Menu::Font::g_OverlayFont = CreateFontWithCyrillicSupport(IO, Menu::Font::g_OverlayFontSize);
		static const ImWchar full_range[] = {0x0020, 0xFFFF, 0};
		Menu::Font::g_AwesomeFont = IO.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(Fonts::IconFont), sizeof(Fonts::IconFont), Menu::Font::g_AwesomeFontSize, &FontCfg, full_range);

		// Load requested Ethnocentric font
		std::string ethnocentricPath = GetNexusDocumentsPath() + "\\Fonts\\Ethnocentric-Regular.otf";
		if (std::filesystem::exists(ethnocentricPath))
		{
			Menu::Font::g_EthnocentricFont = IO.Fonts->AddFontFromFileTTF(ethnocentricPath.c_str(), Menu::Font::g_EthnocentricFontSize, nullptr, IO.Fonts->GetGlyphRangesDefault());
		}
		else
		{
		    // Fallback if file doesn't exist
			Menu::Font::g_EthnocentricFont = Menu::Font::g_ChildTitleFont;
		}

		// Load custom fonts from Documents/Nexus/Fonts
		LoadAllCustomFonts(IO);

		// Build the font atlas with all fonts
		IO.Fonts->Build();

		UIManager::SetOptionsFont(Menu::Font::g_OptionsFont);
	}
}
