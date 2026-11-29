#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <imgui.h>

namespace Nexus
{
	// Background Preset Types
	enum class BackgroundPreset
	{
		Gradient,      // Dynamic gradient based on accent
		Dark,          // Pure dark
		Cyberpunk,     // Neon-style
		Galaxy,        // Space-like
		Sunset,        // Warm colors
		Ocean,         // Cool blue tones
		Matrix,        // Green terminal style
		Custom         // User image from Documents/Nexus
	};

	// Global Theme Settings - Shared between Settings UI and rendering
	struct ThemeSettings
	{
		// Nexus native menu layout. These values are intentionally independent
		// from the ClickGUI so controller users can build their own profile.
		float NexusMenuWidth = 0.238f;
		float NexusRowHeight = 0.044f;
		float NexusTextScale = 0.39f;
		float NexusDescriptionScale = 0.39f;
		float NexusToggleScale = 1.15f;
		float NexusTabScale = 1.15f;
		float NexusHighlightHeight = 1.0f;
		float NexusHighlightWidth = 1.0f;
		int NexusVisibleRows = 8;
		float NexusMenuOpacity = 0.86f;
		float NexusHeaderOpacity = 0.96f;
		float NexusHighlightOpacity = 0.86f;
		bool NexusScrollbar = true;
		bool NexusScrollbarOutside = true;
		float NexusScrollbarWidth = 0.0045f;
		bool NexusOptionIcons = true;
		float NexusOptionContentInset = 0.0f;
		float NexusOptionIconSpacing = 0.032f;
		int NexusTabContentMode = 2; // 0 text + icon, 1 text only, 2 icon only
		bool NexusTabsEverywhere = true;
		int NexusHeaderMode = 0; // 0 animated logo, 1 custom image, 2 accent gradient, 3 minimal
		bool NexusOfficialBackgroundColorized = false;
		ImVec4 NexusOfficialBackgroundColor = ImVec4(0.60f, 0.25f, 0.90f, 1.0f);
		int NexusAccentPreset = 0;
		ImVec4 NexusAccentColor = ImVec4(0.60f, 0.25f, 0.90f, 1.0f);

		// Panel Opacity (for glass panels)
		float PanelOpacity = 0.50f;

		// Accent Color (primary color for palette generation)
		ImVec4 AccentColor = ImVec4(0.60f, 0.25f, 0.90f, 1.0f);

		// Background settings
		BackgroundPreset CurrentPreset = BackgroundPreset::Custom;
		float BackgroundOpacity = 1.0f;
		float BackgroundBlur = 0.0f;
		
		// For custom image
		bool CustomImageLoaded = false;

		// ClickGUI (Sidebar style) appearance, all driven by the accent color
		bool SyncHardcodedColors = true;  // hue-shift leftover purple UI colors to the accent
		bool TintPanels = true;           // dark panels pick up a faint accent tint
		bool ColorizeLogo = true;         // background logo follows the accent
		int HeaderMode = 0;               // 0 dark, 1 accent gradient, 2 custom image
		float HeaderImageOpacity = 0.85f;
		std::string CustomBackgroundPath; // last image picked in the menu

		// Player Info Settings
		bool ShowPlayerInfo = true;
		bool PlayerInfoDetached = false;
		ImVec2 PlayerInfoPos = ImVec2(500, 300);
		float PlayerInfoOpacity = 0.96f;
		float PlayerInfoScale = 1.0f;
		float PlayerInfoRounding = 10.0f;

		// Character Preview — separate tall panel (left of menu by default)
		bool PlayerInfoShowPreview = false;
		bool PreviewDetached = false;
		ImVec2 PreviewPos = ImVec2(80, 120);
		float PreviewScale = 1.0f;
		float PreviewWidth = 200.0f;   // base px before scale
		float PreviewHeight = 520.0f;  // tall enough for full body
		float PreviewOpacity = 0.96f;
		float PreviewRounding = 10.0f;
		// Ped drawn by the game's own UI ped scene instead of a clone staged in the world
		bool PreviewUiScene = true;
		// Draw the player's own ped (current pose) rather than an idle clone
		bool PreviewUiLivePose = true;
		bool PreviewUiBackdrop = true;
		bool PreviewUiHold = true;
		int PreviewUiPreset = 0;
		float PreviewUiOffsetX = 0.0f;
		float PreviewUiOffsetY = 0.0f;
		float PreviewUiOffsetZ = 0.0f;

		struct PlayerInfoContent
		{
			bool RID = true;
			bool Platform = true;
			bool Rank = true;
			bool KD = true;
			bool Kills = true;
			bool Deaths = true;
			bool ModderStatus = true;
			bool Money = true;
			bool Stats = true; // Arena, Car Meet, etc.
			bool Network = true; // IP, Connection Type
			bool IpLookup = true; // City, ISP, etc.
			bool HealthArmor = true;
			bool Position = true;
			bool Activity = true; // Vehicle, speed, distance, wanted level
			bool Connection = true; // Ping, Host
			bool Map = true; // Live game map under the card
		} PlayerInfoContent;

		// Per-tag icon visibility (player list + player info card)
		struct TagIcons
		{
			bool Enabled = true;   // Master toggle
			bool Host = true;
			bool Friend = true;
			bool Modder = true;
			bool Cheater = true;
			bool Rockstar = true;
			bool Invincible = true;
		} TagIcons;
	};

	// Global instance - accessible from anywhere
	inline ThemeSettings g_ThemeSettings;

	struct AccentPreset
	{
		const char* Name;
		ImVec4 Color;
	};

	inline const AccentPreset kAccentPresets[] = {
		{"Violet", ImVec4(0.60f, 0.25f, 0.90f, 1.0f)}, {"Blue", ImVec4(0.15f, 0.48f, 0.95f, 1.0f)},
		{"Red", ImVec4(0.92f, 0.20f, 0.32f, 1.0f)},    {"Green", ImVec4(0.16f, 0.75f, 0.44f, 1.0f)},
		{"Lime", ImVec4(0.78f, 0.95f, 0.15f, 1.0f)},   {"Orange", ImVec4(0.96f, 0.63f, 0.12f, 1.0f)},
		{"Cyan", ImVec4(0.08f, 0.76f, 0.82f, 1.0f)},   {"Pink", ImVec4(0.95f, 0.30f, 0.72f, 1.0f)},
		{"White", ImVec4(0.92f, 0.92f, 0.96f, 1.0f)},
	};

	// Neutral dark surface that optionally picks up a faint tint of the accent color.
	inline ImVec4 TintedDark(float r, float g, float b, float a, float strength = 0.05f)
	{
		if (!g_ThemeSettings.TintPanels)
			return ImVec4(r, g, b, a);
		const ImVec4& c = g_ThemeSettings.AccentColor;
		return ImVec4(r + c.x * strength, g + c.y * strength, b + c.z * strength, a);
	}

	// Many widgets hardcode violet text/background colors. Rotate every violet vertex of the menu to the
	// accent hue so changing the accent recolors the whole interface (colors already near the accent are kept).
	inline void RemapPurpleToAccent(ImDrawList* drawList)
	{
		if (!drawList || !g_ThemeSettings.SyncHardcodedColors)
			return;

		const ImVec4& accent = g_ThemeSettings.AccentColor;
		float accentH, accentS, accentV;
		ImGui::ColorConvertRGBtoHSV(accent.x, accent.y, accent.z, accentH, accentS, accentV);
		constexpr float kReferenceHue = 0.75f; // the original violet (270 degrees)
		float delta = accentH - kReferenceHue;
		if (delta > 0.5f) delta -= 1.0f;
		if (delta < -0.5f) delta += 1.0f;
		const float satScale = std::clamp(accentS / 0.6f, 0.0f, 1.0f);
		if (std::fabs(delta) < 0.012f && satScale > 0.99f)
			return;

		ImU32 lastIn = 0, lastOut = 0;
		for (ImDrawVert& vertex : drawList->VtxBuffer)
		{
			const ImU32 c = vertex.col;
			if (c == lastIn)
			{
				vertex.col = lastOut;
				continue;
			}
			lastIn = c;
			lastOut = c;
			float r = static_cast<float>((c >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f;
			float g = static_cast<float>((c >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f;
			float b = static_cast<float>((c >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f;
			if (!(b > g + 0.08f && b >= r))
				continue;
			float h, s, v;
			ImGui::ColorConvertRGBtoHSV(r, g, b, h, s, v);
			if (s < 0.12f || h < 0.68f || h > 0.84f || std::fabs(h - accentH) < 0.025f)
				continue;
			h = std::fmod(h + delta + 1.0f, 1.0f);
			s *= satScale;
			ImGui::ColorConvertHSVtoRGB(h, s, v, r, g, b);
			lastOut = (c & IM_COL32_A_MASK)
			    | (static_cast<ImU32>(std::clamp(r, 0.0f, 1.0f) * 255.0f + 0.5f) << IM_COL32_R_SHIFT)
			    | (static_cast<ImU32>(std::clamp(g, 0.0f, 1.0f) * 255.0f + 0.5f) << IM_COL32_G_SHIFT)
			    | (static_cast<ImU32>(std::clamp(b, 0.0f, 1.0f) * 255.0f + 0.5f) << IM_COL32_B_SHIFT);
			vertex.col = lastOut;
		}
	}

	// Persistence of the ClickGUI theme (Documents\Nexus\clickgui_theme.json), implemented in ThemePersistence.cpp
	void LoadThemeSettingsFromDisk();
	void SaveThemeSettingsIfChanged();

	// Get background colors for the current preset
	inline void GetBackgroundColors(ImU32& topLeft, ImU32& topRight, ImU32& bottomRight, ImU32& bottomLeft)
	{
		const ImVec4& accent = g_ThemeSettings.AccentColor;
		float opacity = g_ThemeSettings.BackgroundOpacity;

		switch (g_ThemeSettings.CurrentPreset)
		{
		case BackgroundPreset::Gradient:
			// Dynamic gradient based on accent
			topLeft = ImGui::GetColorU32(ImVec4(accent.x * 0.12f, accent.y * 0.05f, accent.z * 0.18f, opacity));
			topRight = ImGui::GetColorU32(ImVec4(0.05f, 0.05f, 0.07f, opacity));
			bottomLeft = ImGui::GetColorU32(ImVec4(0.05f, 0.05f, 0.07f, opacity));
			bottomRight = ImGui::GetColorU32(ImVec4(accent.x * 0.15f, accent.y * 0.08f, accent.z * 0.25f, opacity));
			break;

		case BackgroundPreset::Dark:
			// Pure dark
			topLeft = topRight = bottomLeft = bottomRight = ImGui::GetColorU32(ImVec4(0.05f, 0.05f, 0.06f, opacity));
			break;

		case BackgroundPreset::Cyberpunk:
			// Neon pink/cyan
			topLeft = ImGui::GetColorU32(ImVec4(0.15f, 0.02f, 0.20f, opacity));
			topRight = ImGui::GetColorU32(ImVec4(0.02f, 0.10f, 0.18f, opacity));
			bottomLeft = ImGui::GetColorU32(ImVec4(0.02f, 0.08f, 0.15f, opacity));
			bottomRight = ImGui::GetColorU32(ImVec4(0.18f, 0.02f, 0.15f, opacity));
			break;

		case BackgroundPreset::Galaxy:
			// Deep space purple/blue
			topLeft = ImGui::GetColorU32(ImVec4(0.08f, 0.02f, 0.15f, opacity));
			topRight = ImGui::GetColorU32(ImVec4(0.02f, 0.02f, 0.08f, opacity));
			bottomLeft = ImGui::GetColorU32(ImVec4(0.02f, 0.04f, 0.12f, opacity));
			bottomRight = ImGui::GetColorU32(ImVec4(0.10f, 0.02f, 0.18f, opacity));
			break;

		case BackgroundPreset::Sunset:
			// Warm orange/pink
			topLeft = ImGui::GetColorU32(ImVec4(0.20f, 0.08f, 0.05f, opacity));
			topRight = ImGui::GetColorU32(ImVec4(0.15f, 0.05f, 0.10f, opacity));
			bottomLeft = ImGui::GetColorU32(ImVec4(0.08f, 0.04f, 0.08f, opacity));
			bottomRight = ImGui::GetColorU32(ImVec4(0.18f, 0.06f, 0.08f, opacity));
			break;

		case BackgroundPreset::Ocean:
			// Cool blue/teal
			topLeft = ImGui::GetColorU32(ImVec4(0.02f, 0.08f, 0.15f, opacity));
			topRight = ImGui::GetColorU32(ImVec4(0.02f, 0.12f, 0.18f, opacity));
			bottomLeft = ImGui::GetColorU32(ImVec4(0.02f, 0.10f, 0.12f, opacity));
			bottomRight = ImGui::GetColorU32(ImVec4(0.02f, 0.06f, 0.10f, opacity));
			break;

		case BackgroundPreset::Matrix:
			// Green terminal
			topLeft = ImGui::GetColorU32(ImVec4(0.02f, 0.08f, 0.02f, opacity));
			topRight = ImGui::GetColorU32(ImVec4(0.02f, 0.05f, 0.02f, opacity));
			bottomLeft = ImGui::GetColorU32(ImVec4(0.02f, 0.06f, 0.02f, opacity));
			bottomRight = ImGui::GetColorU32(ImVec4(0.02f, 0.10f, 0.02f, opacity));
			break;

		default:
			// Default gradient
			topLeft = ImGui::GetColorU32(ImVec4(0.08f, 0.08f, 0.10f, opacity));
			topRight = topLeft;
			bottomLeft = topLeft;
			bottomRight = topLeft;
			break;
		}
	}

	// Get preset name for display
	inline const char* GetPresetName(BackgroundPreset preset)
	{
		switch (preset)
		{
		case BackgroundPreset::Gradient: return "Gradient (Accent)";
		case BackgroundPreset::Dark: return "Dark";
		case BackgroundPreset::Cyberpunk: return "Cyberpunk";
		case BackgroundPreset::Galaxy: return "Galaxy";
		case BackgroundPreset::Sunset: return "Sunset";
		case BackgroundPreset::Ocean: return "Ocean";
		case BackgroundPreset::Matrix: return "Matrix";
		case BackgroundPreset::Custom: return "Custom Image";
		default: return "Unknown";
		}
	}

	// Generate and apply a full color palette from the accent color
	inline void ApplyAccentPalette(const ImVec4& accent)
	{
		ImGuiStyle& style = ImGui::GetStyle();

		// Helper lambdas for color generation
		auto Darken = [](const ImVec4& c, float amount) -> ImVec4 {
			return ImVec4(c.x * (1.0f - amount), c.y * (1.0f - amount), c.z * (1.0f - amount), c.w);
		};

		auto Lighten = [](const ImVec4& c, float amount) -> ImVec4 {
			return ImVec4(c.x + (1.0f - c.x) * amount, c.y + (1.0f - c.y) * amount, c.z + (1.0f - c.z) * amount, c.w);
		};

		// Base colors derived from accent
		ImVec4 accentBright = Lighten(accent, 0.2f);
		ImVec4 accentDim = Darken(accent, 0.3f);
		ImVec4 accentDark = Darken(accent, 0.5f);

		// Text
		style.Colors[ImGuiCol_Text] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
		style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.55f, 1.00f);

		// Backgrounds (Dark with subtle accent tint)
		style.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f + accent.x * 0.02f, 0.06f + accent.y * 0.02f, 0.08f + accent.z * 0.02f, 0.96f);
		style.Colors[ImGuiCol_ChildBg] = ImVec4(0.08f, 0.08f, 0.10f, 0.40f);
		style.Colors[ImGuiCol_PopupBg] = ImVec4(0.08f, 0.08f, 0.10f, 0.95f);

		// Borders (Subtle accent)
		style.Colors[ImGuiCol_Border] = ImVec4(accent.x, accent.y, accent.z, 0.30f);
		style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

		// Frames (Dark with accent hover)
		style.Colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.12f, 0.15f, 1.00f);
		style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(accent.x, accent.y, accent.z, 0.40f);
		style.Colors[ImGuiCol_FrameBgActive] = ImVec4(accent.x, accent.y, accent.z, 0.60f);

		// Title bars
		style.Colors[ImGuiCol_TitleBg] = accentDark;
		style.Colors[ImGuiCol_TitleBgActive] = accentDim;
		style.Colors[ImGuiCol_TitleBgCollapsed] = Darken(accentDark, 0.2f);

		// Menus/tabs
		style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.08f, 0.08f, 0.10f, 1.00f);
		style.Colors[ImGuiCol_Tab] = accentDim;
		style.Colors[ImGuiCol_TabHovered] = accentBright;
		style.Colors[ImGuiCol_TabActive] = accent;
		style.Colors[ImGuiCol_TabUnfocused] = Darken(accentDim, 0.3f);
		style.Colors[ImGuiCol_TabUnfocusedActive] = accentDim;

		// Scrollbar
		style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.05f, 0.05f, 0.06f, 0.50f);
		style.Colors[ImGuiCol_ScrollbarGrab] = accentDim;
		style.Colors[ImGuiCol_ScrollbarGrabHovered] = accent;
		style.Colors[ImGuiCol_ScrollbarGrabActive] = accentBright;

		// Checkmarks, sliders
		style.Colors[ImGuiCol_CheckMark] = accentBright;
		style.Colors[ImGuiCol_SliderGrab] = accent;
		style.Colors[ImGuiCol_SliderGrabActive] = accentBright;

		// Buttons
		style.Colors[ImGuiCol_Button] = ImVec4(accent.x * 0.4f, accent.y * 0.4f, accent.z * 0.4f, 0.60f);
		style.Colors[ImGuiCol_ButtonHovered] = ImVec4(accent.x, accent.y, accent.z, 0.70f);
		style.Colors[ImGuiCol_ButtonActive] = ImVec4(accent.x, accent.y, accent.z, 0.90f);

		// Headers
		style.Colors[ImGuiCol_Header] = accentDim;
		style.Colors[ImGuiCol_HeaderHovered] = accent;
		style.Colors[ImGuiCol_HeaderActive] = accentBright;

		// Separators
		style.Colors[ImGuiCol_Separator] = ImVec4(accent.x, accent.y, accent.z, 0.40f);
		style.Colors[ImGuiCol_SeparatorHovered] = ImVec4(accent.x, accent.y, accent.z, 0.70f);
		style.Colors[ImGuiCol_SeparatorActive] = accentBright;

		// Resize grips
		style.Colors[ImGuiCol_ResizeGrip] = ImVec4(accent.x, accent.y, accent.z, 0.30f);
		style.Colors[ImGuiCol_ResizeGripHovered] = ImVec4(accent.x, accent.y, accent.z, 0.60f);
		style.Colors[ImGuiCol_ResizeGripActive] = accentBright;

		// Plots
		style.Colors[ImGuiCol_PlotLines] = accentBright;
		style.Colors[ImGuiCol_PlotLinesHovered] = Lighten(accentBright, 0.2f);
		style.Colors[ImGuiCol_PlotHistogram] = accent;
		style.Colors[ImGuiCol_PlotHistogramHovered] = accentBright;

		// Drag & drop
		style.Colors[ImGuiCol_DragDropTarget] = accentBright;

		// Navigation
		style.Colors[ImGuiCol_NavHighlight] = accentBright;
		style.Colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
		style.Colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.10f, 0.05f, 0.15f, 0.20f);

		// Modal
		style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.05f, 0.02f, 0.08f, 0.50f);
	}

	// Track last accent to avoid reapplying every frame
	inline ImVec4 g_LastAppliedAccent = ImVec4(-1, -1, -1, -1);

	// Call this every frame to check if accent changed and needs reapplication
	inline void UpdateAccentPaletteIfNeeded()
	{
		// Check if accent changed
		if (g_ThemeSettings.AccentColor.x != g_LastAppliedAccent.x ||
		    g_ThemeSettings.AccentColor.y != g_LastAppliedAccent.y ||
		    g_ThemeSettings.AccentColor.z != g_LastAppliedAccent.z)
		{
			ApplyAccentPalette(g_ThemeSettings.AccentColor);
			g_LastAppliedAccent = g_ThemeSettings.AccentColor;
		}
	}
}
