#include "ThemeSettings.hpp"

#include <ShlObj.h>
#include "kaxus/Paths.hpp"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace Nexus
{
	namespace
	{
		std::string g_LastSavedTheme;
		ULONGLONG g_LastSaveTick = 0;

		std::filesystem::path ThemeFilePath()
		{
			return Kaxus::SettingsFile("clickgui_theme.json"); // Kaxus: Documents/Kaxus, seeded from Documents/Nexus
		}

		nlohmann::json Serialize()
		{
			const auto& t = g_ThemeSettings;
			return {
			    {"accent", {t.AccentColor.x, t.AccentColor.y, t.AccentColor.z, t.AccentColor.w}},
			    {"panel_opacity", t.PanelOpacity},
			    {"background_opacity", t.BackgroundOpacity},
			    {"preset", static_cast<int>(t.CurrentPreset)},
			    {"header_mode", t.HeaderMode},
			    {"header_image_opacity", t.HeaderImageOpacity},
			    {"sync_hardcoded_colors", t.SyncHardcodedColors},
			    {"tint_panels", t.TintPanels},
			    {"colorize_logo", t.ColorizeLogo},
			    {"custom_background_path", t.CustomBackgroundPath},
			};
		}
	}

	void LoadThemeSettingsFromDisk()
	{
		try
		{
			const auto path = ThemeFilePath();
			if (path.empty() || !std::filesystem::exists(path))
			{
				g_LastSavedTheme = Serialize().dump(2);
				return;
			}

			std::ifstream stream(path);
			nlohmann::json json = nlohmann::json::parse(stream, nullptr, true, true);
			auto& t = g_ThemeSettings;
			if (json.contains("accent") && json["accent"].is_array() && json["accent"].size() == 4)
			{
				t.AccentColor = ImVec4(json["accent"][0], json["accent"][1], json["accent"][2], json["accent"][3]);
				// The interface colors persist on their own; do not re-derive them at startup.
				g_LastAppliedAccent = t.AccentColor;
			}
			t.PanelOpacity = std::clamp(json.value("panel_opacity", t.PanelOpacity), 0.1f, 1.0f);
			t.BackgroundOpacity = std::clamp(json.value("background_opacity", t.BackgroundOpacity), 0.0f, 1.5f);
			const int preset = json.value("preset", static_cast<int>(t.CurrentPreset));
			if (preset >= static_cast<int>(BackgroundPreset::Gradient) && preset <= static_cast<int>(BackgroundPreset::Custom))
				t.CurrentPreset = static_cast<BackgroundPreset>(preset);
			t.HeaderMode = std::clamp(json.value("header_mode", t.HeaderMode), 0, 2);
			t.HeaderImageOpacity = std::clamp(json.value("header_image_opacity", t.HeaderImageOpacity), 0.0f, 1.0f);
			t.SyncHardcodedColors = json.value("sync_hardcoded_colors", t.SyncHardcodedColors);
			t.TintPanels = json.value("tint_panels", t.TintPanels);
			t.ColorizeLogo = json.value("colorize_logo", t.ColorizeLogo);
			t.CustomBackgroundPath = json.value("custom_background_path", t.CustomBackgroundPath);
			g_LastSavedTheme = Serialize().dump(2);
		}
		catch (const std::exception& e)
		{
			LOG(WARNING) << "Could not load clickgui_theme.json: " << e.what();
			g_LastSavedTheme = Serialize().dump(2);
		}
	}

	void SaveThemeSettingsIfChanged()
	{
		const ULONGLONG now = GetTickCount64();
		if (now - g_LastSaveTick < 500)
			return;
		g_LastSaveTick = now;

		try
		{
			const std::string serialized = Serialize().dump(2);
			if (serialized == g_LastSavedTheme)
				return;
			const auto path = ThemeFilePath();
			if (path.empty())
				return;
			std::filesystem::create_directories(path.parent_path());
			const auto temporary = path.string() + ".tmp";
			{
				std::ofstream stream(temporary, std::ios::trunc);
				stream << serialized;
				if (!stream)
					return;
			}
			std::error_code ec;
			std::filesystem::rename(temporary, path, ec);
			if (ec)
			{
				std::filesystem::remove(path, ec);
				std::filesystem::rename(temporary, path, ec);
			}
			if (!ec)
				g_LastSavedTheme = serialized;
		}
		catch (const std::exception& e)
		{
			LOG(WARNING) << "Could not save clickgui_theme.json: " << e.what();
		}
	}
}
