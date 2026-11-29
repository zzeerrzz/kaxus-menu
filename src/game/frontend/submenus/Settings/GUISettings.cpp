#include "GUISettings.hpp"
#include "core/frontend/widgets/imgui_filled_slider.hpp"
#include "game/frontend/items/Items.hpp"
#include "core/frontend/manager/UIManager.hpp"
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include "core/frontend/Notifications.hpp"
#include "core/renderer/TextureManager.hpp"
#include "core/commands/ColorCommand.hpp"
#include "core/commands/FloatCommand.hpp"
#include <algorithm>
#include <filesystem>
#include <ShlObj.h>
#include <shellapi.h>
#include <commdlg.h>
#include <atomic>
#include <mutex>
#include <thread>

namespace Nexus
{
	static std::map<std::string, float> g_RoundingValues;
	static std::unique_ptr<ColorCommand> g_ColorCommands[ImGuiCol_COUNT];
	static std::map<std::string, std::unique_ptr<FloatCommand>> g_FloatCommands;

	static std::string GetNexusDocumentsPath()
	{
		char path[MAX_PATH];
		if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, path)))
			return std::string(path) + "\\Nexus";
		return "";
	}

	void SyncColorCommandsToStyle()
	{
		if (!g_ColorCommands[0]) return;
		auto& style = ImGui::GetStyle();
		for (int i = 0; i < ImGuiCol_COUNT; ++i)
			style.Colors[i] = g_ColorCommands[i]->GetState();
	}

	void SyncStyleToColorCommands()
	{
		if (!g_ColorCommands[0]) return;
		auto& style = ImGui::GetStyle();
		for (int i = 0; i < ImGuiCol_COUNT; ++i)
			g_ColorCommands[i]->SetState(style.Colors[i]);
	}

	void ApplyThemeToImGui()
	{
		SyncColorCommandsToStyle();
		auto& style = ImGui::GetStyle();
		style.WindowRounding = g_RoundingValues["WindowRounding"];
		style.FrameRounding = g_RoundingValues["FrameRounding"];
		style.GrabRounding = g_RoundingValues["GrabRounding"];
		style.ScrollbarRounding = g_RoundingValues["ScrollbarRounding"];
		style.ChildRounding = g_RoundingValues["ChildRounding"];
		style.PopupRounding = g_RoundingValues["PopupRounding"];
		style.TabRounding = g_RoundingValues["TabRounding"];
	}

	static std::string PrettyPrintLabel(std::string label)
	{
		if (label.find("ImGuiCol_") == 0)
			label = label.substr(9);

		std::string result = "";
		for (size_t i = 0; i < label.length(); ++i)
		{
			if (i > 0 && isupper(label[i]) && !isupper(label[i - 1]))
				result += " ";
			result += label[i];
		}
		return result;
	}

	static void DrawColorsTab()
	{
		bool changed = false;
		float availWidth = ImGui::GetContentRegionAvail().x;
		for (int i = 0; i < ImGuiCol_COUNT; ++i)
		{
			auto& cmd = g_ColorCommands[i];
			if (!cmd) continue;
			ImVec4 col = cmd->GetState();
			const char* styleName = ImGui::GetStyleColorName(i);
			std::string label = PrettyPrintLabel(styleName);

			ImGui::BeginGroup();
			Nexus::LocalizedImGui::Text("%s", label.c_str());
			char rgbaBuf[64];
			snprintf(rgbaBuf, sizeof(rgbaBuf), "R:%d G:%d B:%d A:%d", (int)(col.x * 255), (int)(col.y * 255), (int)(col.z * 255), (int)(col.w * 255));
			ImGui::SameLine(availWidth - ImGui::CalcTextSize(rgbaBuf).x - 45.0f);
			Nexus::LocalizedImGui::TextColored(ImVec4(1, 1, 1, 0.4f), "%s", rgbaBuf);
			ImGui::SameLine(availWidth - 40.0f);
			if (ImGui::ColorButton(label.c_str(), col, ImGuiColorEditFlags_AlphaPreview | ImGuiColorEditFlags_NoTooltip, ImVec2(35, 20)))
				ImGui::OpenPopup(std::string("Popup" + label).c_str());
			if (ImGui::BeginPopup(std::string("Popup" + label).c_str()))
			{
				if (ImGui::ColorPicker4("##pickerEditor", (float*)&col, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreview))
				{
					cmd->SetState(col);
					changed = true;
				}
				ImGui::EndPopup();
			}
			ImGui::EndGroup();
			ImGui::Spacing();
		}
		if (changed) { SyncColorCommandsToStyle(); }
	}

	// The file dialog runs on its own thread so the game keeps rendering while it is open.
	static std::atomic<bool> s_PickerOpen{false};
	static std::atomic<bool> s_HasPicked{false};
	static std::mutex s_PickMutex;
	static std::wstring s_PickedPath;

	static void OpenBackgroundImagePicker()
	{
		if (s_PickerOpen.exchange(true))
			return;
		const HWND owner = GetForegroundWindow();
		std::thread([owner] {
			wchar_t file[MAX_PATH]{};
			OPENFILENAMEW ofn{};
			ofn.lStructSize = sizeof(ofn);
			ofn.hwndOwner = owner;
			ofn.lpstrFile = file;
			ofn.nMaxFile = MAX_PATH;
			ofn.lpstrFilter = L"Images (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0All files\0*.*\0";
			ofn.lpstrTitle = L"Choose a menu background image";
			ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
			if (GetOpenFileNameW(&ofn))
			{
				std::lock_guard lock(s_PickMutex);
				s_PickedPath = file;
				s_HasPicked = true;
			}
			s_PickerOpen = false;
		}).detach();
	}

	static std::string PickedPathAsUtf8()
	{
		std::wstring picked;
		{
			std::lock_guard lock(s_PickMutex);
			picked = s_PickedPath;
		}
		const int length = WideCharToMultiByte(CP_UTF8, 0, picked.c_str(), -1, nullptr, 0, nullptr, nullptr);
		if (length <= 1)
			return {};
		std::string utf8(static_cast<size_t>(length - 1), '\0');
		WideCharToMultiByte(CP_UTF8, 0, picked.c_str(), -1, utf8.data(), length, nullptr, nullptr);
		return utf8;
	}

	static void DrawRoundingTab()
	{
		bool changed = false;
		for (auto& [k, v] : g_RoundingValues)
		{
			float newVal = v;
			ImGui::BeginGroup();
			ImGui::SetNextItemWidth(-1);
			if (ImGui::SliderFloatFilled((PrettyPrintLabel(k) + "##" + k).c_str(), &newVal, 0.0f, 20.0f,
			    "%.1f", ImGuiSliderFlags_NoRoundToFormat))
			{
				v = newVal;
				changed = true;
			}
			ImGui::EndGroup();
		}
		if (changed) { ApplyThemeToImGui(); }
	}

	void InitializeColorCommands()
	{
		static bool initialized = false;
		if (initialized) return;
		auto& style = ImGui::GetStyle();
		for (int i = 0; i < ImGuiCol_COUNT; ++i)
		{
			const char* name = ImGui::GetStyleColorName(i);
			g_ColorCommands[i] = std::make_unique<ColorCommand>(name, name, "Style color", style.Colors[i]);
		}
		g_RoundingValues["WindowRounding"] = style.WindowRounding;
		g_RoundingValues["FrameRounding"] = style.FrameRounding;
		g_RoundingValues["GrabRounding"] = style.GrabRounding;
		g_RoundingValues["ScrollbarRounding"] = style.ScrollbarRounding;
		g_RoundingValues["ChildRounding"] = style.ChildRounding;
		g_RoundingValues["PopupRounding"] = style.PopupRounding;
		g_RoundingValues["TabRounding"] = style.TabRounding;
		initialized = true;
	}

	std::shared_ptr<Category> DrawGUISettingsMenu()
	{
		InitializeColorCommands();
		auto cat = std::make_shared<Category>("Customize");

		auto backgroundGroup = std::make_shared<Group>("Background");
		backgroundGroup->AddItem(std::make_unique<ImGuiItem>([] {
			Nexus::LocalizedImGui::Text("Active Preset:");
			const char* pName = GetPresetName(g_ThemeSettings.CurrentPreset);
			ImGui::SetNextItemWidth(-1);
			if (Nexus::LocalizedImGui::BeginCombo("##BgCombo", pName))
			{
				BackgroundPreset presets[] = { BackgroundPreset::Custom, BackgroundPreset::Gradient, BackgroundPreset::Dark, BackgroundPreset::Cyberpunk, BackgroundPreset::Galaxy, BackgroundPreset::Sunset, BackgroundPreset::Ocean, BackgroundPreset::Matrix };
				for (auto p : presets)
					if (Nexus::LocalizedImGui::Selectable(GetPresetName(p), g_ThemeSettings.CurrentPreset == p))
						g_ThemeSettings.CurrentPreset = p;
				ImGui::EndCombo();
			}
			ImGui::Spacing();
			ImGui::SetNextItemWidth(-1);
			ImGui::SliderFloatFilled("Intensity##BgIntensity", &g_ThemeSettings.BackgroundOpacity, 0.5f, 1.5f, "%.2f");
		}));

		backgroundGroup->AddItem(std::make_unique<ImGuiItem>([] {
			if (s_HasPicked.exchange(false))
			{
				const std::string picked = PickedPathAsUtf8();
				if (!picked.empty())
				{
					RequestBackgroundImage(picked);
					g_ThemeSettings.CurrentPreset = BackgroundPreset::Custom;
					g_ThemeSettings.CustomBackgroundPath = picked;
				}
			}

			ImGui::Spacing();
			const std::string current = GetBackgroundImagePath();
			if (current.empty())
				Nexus::LocalizedImGui::TextDisabled("No custom image (put bg.png in Documents\\Nexus or choose one below)");
			else
				ImGui::TextDisabled("%s", std::filesystem::path(current).filename().string().c_str());

			if (Nexus::LocalizedImGui::Button("Choose image...", ImVec2(-1, 0)))
				OpenBackgroundImagePicker();
			if (Nexus::LocalizedImGui::Button("Reload image", ImVec2(-1, 0)))
			{
				if (!current.empty())
					RequestBackgroundImage(current);
			}
			if (Nexus::LocalizedImGui::Button("Remove image", ImVec2(-1, 0)))
			{
				RequestClearBackgroundImage();
				g_ThemeSettings.CustomBackgroundPath.clear();
			}

			ImGui::Spacing();
			Nexus::LocalizedImGui::Text("Header Style:");
			const char* headerModes[] = {"Dark", "Accent gradient", "Custom image"};
			ImGui::SetNextItemWidth(-1);
			Nexus::LocalizedImGui::Combo("##HeaderMode", &g_ThemeSettings.HeaderMode, headerModes, IM_ARRAYSIZE(headerModes));
			if (g_ThemeSettings.HeaderMode == 2)
			{
				ImGui::SetNextItemWidth(-1);
				ImGui::SliderFloatFilled("Header Image Opacity##HdrImgOp", &g_ThemeSettings.HeaderImageOpacity, 0.1f, 1.0f, "%.2f");
			}
		}));

		auto accentGroup = std::make_shared<Group>("Accent & Theme");
		accentGroup->AddItem(std::make_unique<ImGuiItem>([] {
			Nexus::LocalizedImGui::Text("Global Accent Color:");
			ImGui::SetNextItemWidth(-1);
			if (Nexus::LocalizedImGui::ColorEdit4("##AccentColor", (float*)&g_ThemeSettings.AccentColor, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview))
			{
				ApplyAccentPalette(g_ThemeSettings.AccentColor);
				g_LastAppliedAccent = g_ThemeSettings.AccentColor;
				SyncStyleToColorCommands();
			}
			ImGui::Spacing();
			ImGui::SetNextItemWidth(-1);
			ImGui::SliderFloatFilled("Panel Opacity##PanelOp", &g_ThemeSettings.PanelOpacity, 0.1f, 1.0f, "%.2f");
		}));

		accentGroup->AddItem(std::make_unique<ImGuiItem>([] {
			ImGui::Spacing();
			Nexus::LocalizedImGui::Text("Accent Presets:");
			int index = 0;
			for (const auto& preset : kAccentPresets)
			{
				ImGui::PushID(index);
				if (index > 0)
					ImGui::SameLine();
				if (ImGui::ColorButton("##accentpreset", preset.Color,
				        ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoAlpha, ImVec2(22.0f, 22.0f)))
				{
					g_ThemeSettings.AccentColor = preset.Color;
					ApplyAccentPalette(g_ThemeSettings.AccentColor);
					g_LastAppliedAccent = g_ThemeSettings.AccentColor;
					SyncStyleToColorCommands();
				}
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", preset.Name);
				ImGui::PopID();
				++index;
			}
			ImGui::Spacing();
			DrawToggle("Sync all colors to accent", &g_ThemeSettings.SyncHardcodedColors);
			DrawToggle("Tint panels with accent", &g_ThemeSettings.TintPanels);
			DrawToggle("Colorize background logo", &g_ThemeSettings.ColorizeLogo);
		}));

		auto colorsGroup = std::make_shared<Group>("Interface Colors");
		colorsGroup->AddItem(std::make_unique<ImGuiItem>([] {
			Nexus::LocalizedImGui::TextWrapped("Tip: These colors auto-update when you change the accent color above. Manual changes here will be overridden when the accent changes.");
			ImGui::Spacing();
			if (Nexus::LocalizedImGui::Button("Reset All from Accent Color", ImVec2(-1, 0)))
			{
				ApplyAccentPalette(g_ThemeSettings.AccentColor);
				g_LastAppliedAccent = g_ThemeSettings.AccentColor;
				SyncStyleToColorCommands();
			}
			ImGui::Spacing();
			DrawColorsTab();
		}));

		auto roundingGroup = std::make_shared<Group>("Borders & Rounding");
		roundingGroup->AddItem(std::make_unique<ImGuiItem>([] { DrawRoundingTab(); }));

		auto notifGroup = std::make_shared<Group>("Notifications");
		notifGroup->AddItem(std::make_unique<ImGuiItem>([] {
			Nexus::LocalizedImGui::Text("Position");
			const char* posNames[] = { "Top Left", "Top Right", "Bottom Left", "Bottom Right" };
			int currentPos = static_cast<int>(g_NotifSettings.Position);
			ImGui::SetNextItemWidth(-1);
			if (Nexus::LocalizedImGui::Combo("##NotifPos", &currentPos, posNames, IM_ARRAYSIZE(posNames)))
				g_NotifSettings.Position = static_cast<NotificationPosition>(currentPos);

			ImGui::Spacing();
			DrawToggle("Show Progress Bar", &g_NotifSettings.ShowProgressBar);

			ImGui::Spacing();
			if (Nexus::LocalizedImGui::Button("Test Notification", ImVec2(-1, 0)))
				Notifications::Show("Test", "This is a test notification", NotificationType::Info, 3000);
		}));

		auto toolsGroup = std::make_shared<Group>("Custom Assets");
		toolsGroup->AddItem(std::make_unique<Button>("Open Nexus Folder", [] {
			std::string p = GetNexusDocumentsPath();
			std::filesystem::create_directories(p);
			ShellExecuteA(NULL, "explore", p.c_str(), NULL, NULL, SW_SHOWNORMAL);
		}));
		toolsGroup->AddItem(std::make_unique<Button>("Open Fonts Folder", [] {
			std::string p = GetNexusDocumentsPath() + "\\Fonts";
			std::filesystem::create_directories(p);
			ShellExecuteA(NULL, "explore", p.c_str(), NULL, NULL, SW_SHOWNORMAL);
		}));

		cat->AddItem(std::move(backgroundGroup));
		cat->AddItem(std::move(accentGroup));
		cat->AddItem(std::move(colorsGroup));
		cat->AddItem(std::move(roundingGroup));
		cat->AddItem(std::move(notifGroup));
		cat->AddItem(std::move(toolsGroup));

		return cat;
	}
}
