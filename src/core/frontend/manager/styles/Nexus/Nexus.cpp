#include "core/frontend/manager/styles/Themes.hpp"
#include "core/frontend/manager/UIManager.hpp"
#include "game/frontend/GUI.hpp"
#include "game/frontend/Menu.hpp"
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include "game/frontend/items/Items.hpp"
#include "core/commands/BoolCommand.hpp"
#include "core/commands/IntCommand.hpp"
#include "core/commands/FloatCommand.hpp"
#include "core/commands/ListCommand.hpp"
#include "core/commands/ColorCommand.hpp"
#include "core/commands/StringCommand.hpp"
#include "core/commands/Vector3Command.hpp"
#include "core/commands/Command.hpp"
#include "core/commands/Commands.hpp"
#include "core/renderer/TextureManager.hpp"
#include "game/gta/Natives.hpp"
#include "game/gta/VehicleModel.hpp"
#include "game/backend/PersonalVehicles.hpp"
#include "game/backend/SavedLocations.hpp"
#include "game/backend/PresetTeleports.hpp"
#include "game/frontend/submenus/Vehicle/SpawnVehicle.hpp"
#include "KaxusFeatures.hpp"
#include "game/frontend/submenus/Vehicle/SavedVehicles.hpp"
#include "game/frontend/native/NativeMenuInput.hpp"
#include "game/frontend/submenus/WorldNative.hpp"
#include "game/frontend/submenus/Self/SelfNative.hpp"
#include "game/backend/Self.hpp"
#include "core/backend/FiberPool.hpp"
#include "core/backend/ScriptMgr.hpp"
#include "core/frontend/Notifications.hpp"
#include "core/localization/Localization.hpp"
#include "types/pad/ControllerInputs.hpp"
#include <GTAVMenuBase/menu.h>
#include "core/frontend/manager/styles/Nexus/NexusImGuiPending.hpp"
#include <unordered_set>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <ShlObj.h>
#include "kaxus/Paths.hpp"

namespace Nexus
{
	static NativeMenu::Menu nexusMenu;
	static bool g_NexusInitialized = false;
	static std::atomic_bool g_NexusMenuOpen{false};
	static bool g_PrevToggleInput = false;
	static int g_ToggleCooldown = 0; // Prevents double-toggle
	static float g_SafeZoneSize = 1.0f; // Cached from script thread for render thread
	static bool g_HudStateCaptured = false;
	static bool g_HudWasVisible = true;
	static bool g_RadarWasVisible = true;

	static std::unordered_set<std::string> g_Favorites;
    static std::string g_SelectedItem;
    static std::string g_SearchQuery;
    static bool g_SearchEditing = false;
	static bool g_SavedTeleportNameEditing = false;
	static bool g_SavedTeleportCategoryEditing = false;
	static std::string g_SavedTeleportName;
	static std::string g_SavedTeleportCategory = "Default";
	static int g_PresetTeleportCategoryIndex = 0;
	static int g_PresetTeleportLocationIndex = 0;

	static std::string g_CurrentNavigationPath = "";
	static std::mutex g_MainMenuIconMutex;
	static bool g_ShowMainMenuIcons = false;
	static std::vector<std::string> g_MainMenuIcons;
	static std::atomic_int g_RootTab{0};
	// GTA VI under Victory has no online sections: Local, Progress (Recovery), Tools.
	static constexpr std::array<std::string_view, 3> g_RootTabNames{"Local", "Progress", "Tools"};
	static constexpr std::array<std::string_view, 3> g_RootTabIcons{
		"\xef\x80\x87", "\xef\x82\x91", "\xef\x80\x93"};
	static std::string g_LastSavedNexusConfig;
	static ULONGLONG g_LastNexusSaveTick = 0;
	static std::mutex g_AdvancedPanelMutex;
	static std::shared_ptr<UIItem> g_AdvancedPanelItem;
	static std::string g_AdvancedPanelTitle;
	static std::atomic_bool g_AdvancedPanelOpen{false};
	static std::atomic_bool g_AdvancedUp{false}, g_AdvancedDown{false}, g_AdvancedLeft{false};
	static std::atomic_bool g_AdvancedRight{false}, g_AdvancedAccept{false};

	static void CloseAdvancedPanel()
	{
		std::lock_guard lock(g_AdvancedPanelMutex);
		g_AdvancedPanelItem.reset();
		g_AdvancedPanelTitle.clear();
		g_AdvancedPanelOpen.store(false, std::memory_order_release);
		g_AdvancedUp = g_AdvancedDown = g_AdvancedLeft = g_AdvancedRight = g_AdvancedAccept = false;
	}

	static void OpenAdvancedPanel(const std::shared_ptr<UIItem>& item, std::string title)
	{
		if (!item) return;
		std::lock_guard lock(g_AdvancedPanelMutex);
		g_AdvancedPanelItem = item;
		g_AdvancedPanelTitle = std::move(title);
		g_AdvancedPanelOpen.store(true, std::memory_order_release);
	}

	static std::filesystem::path NexusUiSettingsPath()
	{
		return Kaxus::SettingsFile("nexus_ui.json"); // Kaxus: Documents/Kaxus, seeded from Documents/Nexus
	}

	static nlohmann::json Vec4ToJson(const ImVec4& value)
	{
		return nlohmann::json::array({value.x, value.y, value.z, value.w});
	}

	static void JsonToVec4(const nlohmann::json& value, ImVec4& target)
	{
		if (value.is_array() && value.size() == 4)
			target = ImVec4(value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>());
	}

	static nlohmann::json SerializeNexusUiSettings()
	{
		return {{"version", 1}, {"root_tab", g_RootTab.load(std::memory_order_relaxed)},
			{"menu_width", g_ThemeSettings.NexusMenuWidth}, {"row_height", g_ThemeSettings.NexusRowHeight},
			{"text_scale", g_ThemeSettings.NexusTextScale}, {"description_scale", g_ThemeSettings.NexusDescriptionScale},
			{"toggle_scale", g_ThemeSettings.NexusToggleScale}, {"tab_scale", g_ThemeSettings.NexusTabScale},
			{"highlight_height", g_ThemeSettings.NexusHighlightHeight}, {"highlight_width", g_ThemeSettings.NexusHighlightWidth},
			{"visible_rows", g_ThemeSettings.NexusVisibleRows}, {"menu_opacity", g_ThemeSettings.NexusMenuOpacity},
			{"header_opacity", g_ThemeSettings.NexusHeaderOpacity}, {"highlight_opacity", g_ThemeSettings.NexusHighlightOpacity},
			{"scrollbar", g_ThemeSettings.NexusScrollbar}, {"scrollbar_outside", g_ThemeSettings.NexusScrollbarOutside},
			{"scrollbar_width", g_ThemeSettings.NexusScrollbarWidth}, {"option_icons", g_ThemeSettings.NexusOptionIcons},
			{"option_content_inset", g_ThemeSettings.NexusOptionContentInset}, {"option_icon_spacing", g_ThemeSettings.NexusOptionIconSpacing},
			{"tab_content_mode", g_ThemeSettings.NexusTabContentMode}, {"tabs_everywhere", g_ThemeSettings.NexusTabsEverywhere},
			{"header_mode", g_ThemeSettings.NexusHeaderMode},
			{"official_background_colorized", g_ThemeSettings.NexusOfficialBackgroundColorized},
			{"official_background_color", Vec4ToJson(g_ThemeSettings.NexusOfficialBackgroundColor)},
			{"accent_preset", g_ThemeSettings.NexusAccentPreset}, {"accent_color", Vec4ToJson(g_ThemeSettings.NexusAccentColor)}};
	}

	template <typename T> static void LoadValue(const nlohmann::json& json, const char* key, T& target)
	{
		if (const auto it = json.find(key); it != json.end()) target = it->get<T>();
	}

	static void LoadNexusUiSettings()
	{
		try
		{
			std::ifstream stream(NexusUiSettingsPath());
			if (!stream) { g_LastSavedNexusConfig = SerializeNexusUiSettings().dump(2); return; }
			nlohmann::json json; stream >> json;
			int rootTab = g_RootTab.load(std::memory_order_relaxed); LoadValue(json, "root_tab", rootTab);
			g_RootTab.store(std::clamp(rootTab, 0, static_cast<int>(g_RootTabNames.size()) - 1), std::memory_order_relaxed);
			LoadValue(json, "menu_width", g_ThemeSettings.NexusMenuWidth); LoadValue(json, "row_height", g_ThemeSettings.NexusRowHeight);
			LoadValue(json, "text_scale", g_ThemeSettings.NexusTextScale); LoadValue(json, "description_scale", g_ThemeSettings.NexusDescriptionScale);
			LoadValue(json, "toggle_scale", g_ThemeSettings.NexusToggleScale); LoadValue(json, "tab_scale", g_ThemeSettings.NexusTabScale);
			LoadValue(json, "highlight_height", g_ThemeSettings.NexusHighlightHeight); LoadValue(json, "highlight_width", g_ThemeSettings.NexusHighlightWidth);
			LoadValue(json, "visible_rows", g_ThemeSettings.NexusVisibleRows); LoadValue(json, "menu_opacity", g_ThemeSettings.NexusMenuOpacity);
			LoadValue(json, "header_opacity", g_ThemeSettings.NexusHeaderOpacity); LoadValue(json, "highlight_opacity", g_ThemeSettings.NexusHighlightOpacity);
			LoadValue(json, "scrollbar", g_ThemeSettings.NexusScrollbar); LoadValue(json, "scrollbar_outside", g_ThemeSettings.NexusScrollbarOutside);
			LoadValue(json, "scrollbar_width", g_ThemeSettings.NexusScrollbarWidth); LoadValue(json, "option_icons", g_ThemeSettings.NexusOptionIcons);
			LoadValue(json, "option_content_inset", g_ThemeSettings.NexusOptionContentInset); LoadValue(json, "option_icon_spacing", g_ThemeSettings.NexusOptionIconSpacing);
			LoadValue(json, "tab_content_mode", g_ThemeSettings.NexusTabContentMode); LoadValue(json, "tabs_everywhere", g_ThemeSettings.NexusTabsEverywhere);
			LoadValue(json, "header_mode", g_ThemeSettings.NexusHeaderMode); LoadValue(json, "official_background_colorized", g_ThemeSettings.NexusOfficialBackgroundColorized);
			LoadValue(json, "accent_preset", g_ThemeSettings.NexusAccentPreset);
			if (const auto it = json.find("official_background_color"); it != json.end()) JsonToVec4(*it, g_ThemeSettings.NexusOfficialBackgroundColor);
			if (const auto it = json.find("accent_color"); it != json.end()) JsonToVec4(*it, g_ThemeSettings.NexusAccentColor);
			g_LastSavedNexusConfig = SerializeNexusUiSettings().dump(2);
		}
		catch (const std::exception& e) { LOG(WARNING) << "Could not load Nexus UI settings: " << e.what(); g_LastSavedNexusConfig = SerializeNexusUiSettings().dump(2); }
	}

	static void SaveNexusUiSettingsIfChanged(bool force)
	{
		const std::string serialized = SerializeNexusUiSettings().dump(2);
		if (serialized == g_LastSavedNexusConfig || (!force && GetTickCount64() - g_LastNexusSaveTick < 350)) return;
		try
		{
			const auto path = NexusUiSettingsPath(); std::filesystem::create_directories(path.parent_path());
			const std::string temporary = path.string() + ".tmp";
			{ std::ofstream stream(temporary, std::ios::trunc); stream << serialized; if (!stream) throw std::runtime_error("write failed"); }
			if (!MoveFileExA(temporary.c_str(), path.string().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) throw std::runtime_error("atomic replace failed");
			g_LastSavedNexusConfig = serialized; g_LastNexusSaveTick = GetTickCount64();
		}
		catch (const std::exception& e) { LOG(WARNING) << "Could not save Nexus UI settings: " << e.what(); }
	}

	static void SetNexusHudIsolation(bool enabled)
	{
		if (enabled)
		{
			if (!g_HudStateCaptured)
			{
				g_HudWasVisible = !HUD::IS_HUD_HIDDEN();
				g_RadarWasVisible = !HUD::IS_RADAR_HIDDEN();
				g_HudStateCaptured = true;
			}
			// Unlike HIDE_HUD_AND_RADAR_THIS_FRAME, DISPLAY_HUD also closes persistent
			// frontend scaleforms such as the GTA Online player list.
			HUD::DISPLAY_HUD(false);
			HUD::DISPLAY_RADAR(false);
			HUD::THEFEED_HIDE_THIS_FRAME();
			HUD::HIDE_HELP_TEXT_THIS_FRAME();
			// The online scoreboard is a persistent freemode scaleform. Disabling D-pad
			// down alone can leave it waiting forever for the release edge, so explicitly
			// publish a zero value on every input group while Nexus owns the controls.
			for (int inputGroup = 0; inputGroup < 3; ++inputGroup)
				PAD::SET_CONTROL_VALUE_NEXT_FRAME(inputGroup,
					static_cast<int>(ControllerInputs::INPUT_MULTIPLAYER_INFO), 0.0f);
		}
		else if (g_HudStateCaptured)
		{
			HUD::DISPLAY_HUD(g_HudWasVisible);
			HUD::DISPLAY_RADAR(g_RadarWasVisible);
			g_HudStateCaptured = false;
		}
	}

	static int GetRootTabForSection(std::string_view section)
	{
		if (section == "Self" || section == "Weapons" || section == "Vehicle" || section == "World")
			return 0;
		if (section == "Recovery")
			return 1;
		return 2;
	}

	// Whether a root tab lists anything (Local always has Search and Favorites): an empty tab
	// left the main menu inactive, so LB/RB only scrolled and the menu stayed stuck on it.
	static bool RootTabHasEntries(int tab)
	{
		if (tab == 0)
			return true;
		for (const auto& submenu : UIManager::GetSubmenus())
			if (GetRootTabForSection(submenu->m_Name) == tab)
				return true;
		return false;
	}

	// The next root tab with entries, from `tab` in `direction` (+1 RB, -1 LB).
	static int NextRootTab(int tab, int direction)
	{
		const int count = static_cast<int>(g_RootTabNames.size());
		for (int step = 0; step < count; ++step)
		{
			tab = (tab + direction + count) % count;
			if (RootTabHasEntries(tab))
				return tab;
		}
		return 0;
	}

	static void ApplyNexusAccentPreset(int preset)
	{
		static constexpr std::array<ImVec4, 8> colors{
			ImVec4(0.60f, 0.25f, 0.90f, 1.0f), ImVec4(0.15f, 0.48f, 0.95f, 1.0f),
			ImVec4(0.92f, 0.20f, 0.32f, 1.0f), ImVec4(0.16f, 0.75f, 0.44f, 1.0f),
			ImVec4(0.96f, 0.63f, 0.12f, 1.0f), ImVec4(0.08f, 0.76f, 0.82f, 1.0f),
			ImVec4(0.92f, 0.92f, 0.96f, 1.0f), ImVec4(0.95f, 0.30f, 0.72f, 1.0f)};
		g_ThemeSettings.NexusAccentPreset = std::clamp(preset, 0, static_cast<int>(colors.size()) - 1);
		// Nexus owns its palette. Changing the controller UI must never mutate the ClickGUI theme.
		g_ThemeSettings.NexusAccentColor = colors[g_ThemeSettings.NexusAccentPreset];
	}

	static void RenderNativeNexusCustomization(const std::string& menuId)
	{
		if (!nexusMenu.CurrentMenu(menuId))
			return;
		nexusMenu.Title("Nexus UI");
		g_CurrentNavigationPath = "Home > Tools > Settings > Nexus UI";

		static const std::vector<std::string> accentNames{
			"Purple", "Blue", "Red", "Green", "Gold", "Cyan", "White", "Pink"};
		int accent = g_ThemeSettings.NexusAccentPreset;
		if (nexusMenu.StringArray("Accent color", accentNames, accent,
			{"Choose the main color used by selections, tabs, and the scrollbar."}))
			ApplyNexusAccentPreset(accent);

		static const std::vector<std::string> headerModes{
			"Animated logo", "Custom image", "Accent gradient", "Minimal"};
		if (nexusMenu.StringArray("Header style", headerModes, g_ThemeSettings.NexusHeaderMode,
			{"Choose the image or visual treatment used in the Nexus header."})) {}
		if (g_ThemeSettings.NexusHeaderMode == 0)
		{
			if (nexusMenu.Option("Sync official 3D background color",
				{"Replace the official header and notification animations' purple tint with the current accent color."}))
			{
				g_ThemeSettings.NexusOfficialBackgroundColor = g_ThemeSettings.NexusAccentColor;
				g_ThemeSettings.NexusOfficialBackgroundColorized = true;
			}
			if (g_ThemeSettings.NexusOfficialBackgroundColorized
				&& nexusMenu.Option("Restore official 3D background color",
					{"Remove accent colorization and restore the official animation colors."}))
			{
				g_ThemeSettings.NexusOfficialBackgroundColorized = false;
			}
		}

		nexusMenu.FloatOption("Menu width", g_ThemeSettings.NexusMenuWidth, 0.18f, 0.40f, 0.005f,
			{"Adjust the width of the native Nexus menu."});
		nexusMenu.FloatOption("Row height", g_ThemeSettings.NexusRowHeight, 0.034f, 0.065f, 0.001f,
			{"Adjust vertical spacing between menu options."});
		nexusMenu.FloatOption("Text size", g_ThemeSettings.NexusTextScale, 0.30f, 0.52f, 0.01f,
			{"Adjust the size of option and value text."});
		nexusMenu.FloatOption("Description text size", g_ThemeSettings.NexusDescriptionScale, 0.28f, 0.46f, 0.01f,
			{"Adjust help text independently; wrapping remains responsive to menu width."});
		nexusMenu.FloatOption("Toggle size", g_ThemeSettings.NexusToggleScale, 0.85f, 1.65f, 0.05f,
			{"Adjust checkbox size and the space reserved before toggle labels."});
		nexusMenu.FloatOption("Category bar size", g_ThemeSettings.NexusTabScale, 0.85f, 1.45f, 0.05f,
			{"Adjust the height and text size of the top category bar."});
		static const std::vector<std::string> tabContentModes{"Text and icons", "Text only", "Icons only"};
		if (nexusMenu.StringArray("Top category content", tabContentModes, g_ThemeSettings.NexusTabContentMode,
			{"Choose whether top categories show labels, symbols, or both."})) {}
		static const std::vector<std::string> tabVisibilityModes{"Everywhere", "Home only"};
		int tabVisibility = g_ThemeSettings.NexusTabsEverywhere ? 0 : 1;
		if (nexusMenu.StringArray("Top category visibility", tabVisibilityModes, tabVisibility,
			{"Keep LB/RB category navigation available inside submenus or show it only on Home."}))
			g_ThemeSettings.NexusTabsEverywhere = tabVisibility == 0;
		if (nexusMenu.BoolOption("Option icons", g_ThemeSettings.NexusOptionIcons,
			{"Show or hide the icon column on the Nexus home page."})) {}
		nexusMenu.FloatOption("Option content inset", g_ThemeSettings.NexusOptionContentInset, -0.008f, 0.030f, 0.002f,
			{"Move home-page icons and labels together toward the left or right edge."});
		nexusMenu.FloatOption("Icon and text spacing", g_ThemeSettings.NexusOptionIconSpacing, 0.024f, 0.055f, 0.002f,
			{"Adjust the space reserved between each home-page icon and its label."});
		nexusMenu.FloatOption("Selection height", g_ThemeSettings.NexusHighlightHeight, 0.35f, 1.0f, 0.05f,
			{"Adjust the height of the colored selected row."});
		nexusMenu.FloatOption("Selection width", g_ThemeSettings.NexusHighlightWidth, 0.55f, 1.0f, 0.05f,
			{"Adjust the width of the colored selected row."});
		nexusMenu.IntOption("Visible rows", g_ThemeSettings.NexusVisibleRows, 5, 14, 1,
			{"Choose how many options are visible before scrolling."});
		nexusMenu.FloatOption("Menu opacity", g_ThemeSettings.NexusMenuOpacity, 0.35f, 1.0f, 0.05f,
			{"Adjust the opacity of option, footer, and help backgrounds."});
		nexusMenu.FloatOption("Header opacity", g_ThemeSettings.NexusHeaderOpacity, 0.35f, 1.0f, 0.05f,
			{"Adjust the opacity of the image and breadcrumb header."});
		nexusMenu.FloatOption("Highlight opacity", g_ThemeSettings.NexusHighlightOpacity, 0.35f, 1.0f, 0.05f,
			{"Adjust the strength of the selected row."});
		if (nexusMenu.BoolOption("Scrollbar", g_ThemeSettings.NexusScrollbar,
			{"Show a stable position indicator on long lists."})) {}
		nexusMenu.FloatOption("Scrollbar width", g_ThemeSettings.NexusScrollbarWidth, 0.0015f, 0.012f, 0.0005f,
			{"Adjust the thickness of the external position indicator."});
		static const std::vector<std::string> scrollbarPositions{"Inside", "Outside"};
		int scrollbarPosition = g_ThemeSettings.NexusScrollbarOutside ? 1 : 0;
		if (nexusMenu.StringArray("Scrollbar position", scrollbarPositions, scrollbarPosition,
			{"Place the scrollbar inside or just outside the menu frame."}))
			g_ThemeSettings.NexusScrollbarOutside = scrollbarPosition == 1;

		if (nexusMenu.Option("Reset Nexus layout",
			{"Restore the balanced default dimensions without changing the ClickGUI."}))
		{
			g_ThemeSettings.NexusMenuWidth = 0.238f;
			g_ThemeSettings.NexusRowHeight = 0.044f;
			g_ThemeSettings.NexusTextScale = 0.39f;
			g_ThemeSettings.NexusDescriptionScale = 0.39f;
			g_ThemeSettings.NexusToggleScale = 1.15f;
			g_ThemeSettings.NexusTabScale = 1.15f;
			g_ThemeSettings.NexusTabContentMode = 2;
			g_ThemeSettings.NexusTabsEverywhere = true;
			g_ThemeSettings.NexusOptionIcons = true;
			g_ThemeSettings.NexusOptionContentInset = 0.0f;
			g_ThemeSettings.NexusOptionIconSpacing = 0.032f;
			g_ThemeSettings.NexusHighlightHeight = 1.0f;
			g_ThemeSettings.NexusHighlightWidth = 1.0f;
			g_ThemeSettings.NexusVisibleRows = 8;
			g_ThemeSettings.NexusMenuOpacity = 0.86f;
			g_ThemeSettings.NexusHeaderOpacity = 0.96f;
			g_ThemeSettings.NexusHighlightOpacity = 0.86f;
			g_ThemeSettings.NexusScrollbar = true;
			g_ThemeSettings.NexusScrollbarOutside = true;
			g_ThemeSettings.NexusScrollbarWidth = 0.0045f;
			g_ThemeSettings.NexusOfficialBackgroundColorized = false;
		}
	}

	static std::vector<std::string> GetMainSectionHelp(std::string_view section)
	{
		if (section == "Self")
			return {"Manage your character, movement, abilities, appearance, and wanted level."};
		if (section == "Weapons")
			return {"Configure weapons, ammunition, aiming behavior, and combat options."};
		if (section == "Vehicle")
			return {"Spawn, customize, repair, save, and control vehicles."};
		if (section == "World")
			return {"Control weather, time, traffic, nearby entities, and the game world."};
		if (section == "Recovery")
			return {"Manage progression, statistics, unlocks, and recovery options."};
		if (section == "Settings")
			return {"Customize the interface, language, controls, and menu preferences."};
		if (section == "Debug")
			return {"Open developer diagnostics and testing tools."};
		return {};
	}

	static std::shared_ptr<UIItem> UnwrapItem(const std::shared_ptr<UIItem>& item)
	{
		if (auto cond = std::dynamic_pointer_cast<ConditionalItem>(item))
		{
			if (!cond->CanDraw()) return nullptr;
			return UnwrapItem(cond->GetWrappedItem()); // Recursive unwrap for nested conditionals
		}
		return item;
	}

	static std::string GetItemLabel(const std::shared_ptr<UIItem>& item)
	{
		std::string name(item->GetName());
		if (name.empty() || name == "Unknown Item")
			return "";
		return name;
	}

	// Whether an item is drawn only through ImGui (no native option for it)
	static bool UsesImGuiOnlyUi(const std::shared_ptr<UIItem>& item)
	{
		return std::dynamic_pointer_cast<ImGuiItem>(item) != nullptr;
	}

	static bool IsControllerUnavailableLeaf(const std::shared_ptr<UIItem>& rawItem)
	{
		auto item = UnwrapItem(rawItem);
		if (!item || !item->CanDraw())
			return false;

		if (std::dynamic_pointer_cast<Group>(item))
			return false;
		if (std::dynamic_pointer_cast<CollapsingHeaderItem>(item))
			return false;
		if (std::dynamic_pointer_cast<TabBarItem>(item))
			return false;
		if (std::dynamic_pointer_cast<BoolCommandItem>(item))
			return false;
		if (std::dynamic_pointer_cast<IntCommandItem>(item))
			return false;
		if (std::dynamic_pointer_cast<FloatCommandItem>(item))
			return false;
		if (std::dynamic_pointer_cast<ListCommandItem>(item))
			return false;
		if (std::dynamic_pointer_cast<CommandItem>(item))
			return false;
		if (std::dynamic_pointer_cast<Button>(item))
			return false;
		if (std::dynamic_pointer_cast<ColorCommandItem>(item)
			|| std::dynamic_pointer_cast<StringCommandItem>(item)
			|| std::dynamic_pointer_cast<Vector3CommandItem>(item)
			|| std::dynamic_pointer_cast<ToggleSlider>(item)
			|| std::dynamic_pointer_cast<InputTextWithHint>(item)
			|| std::dynamic_pointer_cast<NumberInputItem>(item))
			return false;

		return true;
	}

	static void RenderAdvancedPanelOption(const std::shared_ptr<UIItem>& item, const std::string& label,
		const std::vector<std::string>& details)
	{
		const std::vector<std::string> help = details.empty()
			? std::vector<std::string>{Localization::Translate(
				  "Open every advanced control without leaving Nexus UI. Press Back to return.")}
			: details;
		if (nexusMenu.Option(label, help))
			OpenAdvancedPanel(item, label);
		nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Editor);
	}

	static void RenderSingleItem(const std::shared_ptr<UIItem>& rawItem, const std::string& parentId, int idx,
        const std::string& displayLabel = {})
	{
		auto item = UnwrapItem(rawItem);
		if (!item || !item->CanDraw()) return;

		const auto description = item->GetDescription();
		const auto details = description.empty() || description == "Empty"
			? std::vector<std::string>{} : std::vector<std::string>{std::string(description)};
		std::string label = displayLabel.empty() ? GetItemLabel(item) : displayLabel;

		if (IsControllerUnavailableLeaf(rawItem))
		{
			if (label.empty()) label = Localization::Translate("Open advanced controls");
			RenderAdvancedPanelOption(item, label, details);
			return;
		}

        if (label.empty())
            return;

        const bool container = std::dynamic_pointer_cast<Group>(item)
            || std::dynamic_pointer_cast<CollapsingHeaderItem>(item) || std::dynamic_pointer_cast<TabBarItem>(item);
        if (!container)
        {
            const std::string key = parentId + "/" + std::to_string(idx);
            if (nexusMenu.IsNextOptionSelected())
                g_SelectedItem = key;
            if (g_Favorites.contains(key))
                label = "* " + label;
        }

		// === BoolCommandItem → toggle ===
		if (auto boolItem = std::dynamic_pointer_cast<BoolCommandItem>(item))
		{
			auto* cmd = boolItem->GetCommand();
			if (cmd)
			{
				bool state = cmd->GetState();
				if (nexusMenu.BoolOption(label, state, details))
					cmd->SetState(state);
			}
			else nexusMenu.Option(label, details);
			return;
		}

		// === IntCommandItem → int slider ===
		if (auto intItem = std::dynamic_pointer_cast<IntCommandItem>(item))
		{
			auto* cmd = intItem->GetCommand();
			if (cmd)
			{
				int val = cmd->GetState();
				int mn = cmd->GetMinimum().value_or(0);
				int mx = cmd->GetMaximum().value_or(100);
				if (nexusMenu.IntOption(label, val, mn, mx, 1, details))
					cmd->SetState(val);
			}
			else nexusMenu.Option(label, details);
			return;
		}

		// === FloatCommandItem → float slider ===
		if (auto floatItem = std::dynamic_pointer_cast<FloatCommandItem>(item))
		{
			auto* cmd = floatItem->GetCommand();
			if (cmd)
			{
				float val = cmd->GetState();
				float mn = cmd->GetMinimum().value_or(0.0f);
				float mx = cmd->GetMaximum().value_or(100.0f);
				float step = (mx - mn) / 20.0f;
				if (step <= 0.0f) step = 0.1f;
				if (nexusMenu.FloatOption(label, val, mn, mx, step, details))
					cmd->SetState(val);
			}
			else nexusMenu.Option(label, details);
			return;
		}

		// === ListCommandItem → string array selector ===
		if (auto listItem = std::dynamic_pointer_cast<ListCommandItem>(item))
		{
			auto* cmd = listItem->GetCommand();
			if (cmd)
			{
				auto& list = cmd->GetList();
				if (!list.empty())
				{
					std::vector<std::string> displayStrings;
					int currentIterator = 0;
					int currentState = cmd->GetState();
					for (size_t i = 0; i < list.size(); ++i)
					{
						displayStrings.push_back(list[i].second);
						if (list[i].first == currentState) currentIterator = (int)i;
					}
                    if (nexusMenu.StringArray(label, displayStrings, currentIterator, details))
                        cmd->SetState(list[currentIterator].first);
				}
				else nexusMenu.Option(label, details);
			}
			else nexusMenu.Option(label, details);
			return;
		}

		if (auto toggleSlider = std::dynamic_pointer_cast<ToggleSlider>(item))
		{
			auto* boolCommand = toggleSlider->GetBoolCommand();
			auto* floatCommand = toggleSlider->GetFloatCommand();
			if (boolCommand) { bool enabled = boolCommand->GetState(); if (nexusMenu.BoolOption(label, enabled, details)) boolCommand->SetState(enabled); }
			if (floatCommand)
			{
				float value = floatCommand->GetState(); const float minimum = floatCommand->GetMinimum().value_or(0.0f); const float maximum = floatCommand->GetMaximum().value_or(100.0f);
				if (nexusMenu.FloatOption(label + " value", value, minimum, maximum, std::max(0.01f, (maximum - minimum) / 100.0f), details)) floatCommand->SetState(value);
			}
			return;
		}

		if (auto number = std::dynamic_pointer_cast<NumberInputItem>(item))
		{
			if (auto* command = number->GetIntCommand()) { int value = command->GetState(); if (nexusMenu.IntOption(label, value, command->GetMinimum().value_or(0), command->GetMaximum().value_or(100), 1, details)) command->SetState(value); }
			else if (auto* command = number->GetFloatCommand()) { float value = command->GetState(); const float minimum = command->GetMinimum().value_or(0.0f); const float maximum = command->GetMaximum().value_or(100.0f); if (nexusMenu.FloatOption(label, value, minimum, maximum, std::max(0.01f, (maximum - minimum) / 100.0f), details)) command->SetState(value); }
			return;
		}

		if (auto stringItem = std::dynamic_pointer_cast<StringCommandItem>(item))
		{
			if (auto* command = stringItem->GetCommand()) { const std::string current = command->GetString(); if (nexusMenu.Option(label + (current.empty() ? "" : ": " + current), details)) NativeMenuUi::BeginNativeTextInput(current, 128, [command](std::string value) { command->SetStringValue(value); }); }
			return;
		}
		if (auto input = std::dynamic_pointer_cast<InputTextWithHint>(item))
		{
			const std::string current = input->GetValue();
			if (nexusMenu.Option(label + (current.empty() ? "" : ": " + current), details)) NativeMenuUi::BeginNativeTextInput(current, 128, [input](std::string value) { input->SetValue(std::move(value)); });
			return;
		}

		if (auto vectorItem = std::dynamic_pointer_cast<Vector3CommandItem>(item))
		{
			if (auto* command = vectorItem->GetCommand()) { auto value = command->GetState(); bool changed = false; changed |= nexusMenu.FloatOption(label + " X", value.x, -10000.0f, 10000.0f, 0.1f, details); changed |= nexusMenu.FloatOption(label + " Y", value.y, -10000.0f, 10000.0f, 0.1f, details); changed |= nexusMenu.FloatOption(label + " Z", value.z, -10000.0f, 10000.0f, 0.1f, details); if (changed) command->SetState(value); }
			return;
		}
		if (auto colorItem = std::dynamic_pointer_cast<ColorCommandItem>(item))
		{
			if (auto* command = colorItem->GetCommand()) { auto value = command->GetState(); bool changed = false; changed |= nexusMenu.FloatOption(label + " R", value.x, 0.0f, 1.0f, 0.01f, details); changed |= nexusMenu.FloatOption(label + " G", value.y, 0.0f, 1.0f, 0.01f, details); changed |= nexusMenu.FloatOption(label + " B", value.z, 0.0f, 1.0f, 0.01f, details); changed |= nexusMenu.FloatOption(label + " A", value.w, 0.0f, 1.0f, 0.01f, details); if (changed) command->SetState(value); }
			return;
		}

		// === Group → submenu ===
		if (auto group = std::dynamic_pointer_cast<Group>(item))
		{
			std::string submenuId = parentId + "_g" + std::to_string(idx);
			std::vector<std::string> groupDetails = details;
			if (group->GetName() == "Saved Teleports")
			{
				groupDetails = {Localization::Translate(
					"Save, browse, and teleport to custom locations.")};
			}
			else if (group->GetName() == "Preset Teleports")
			{
				groupDetails = {Localization::Translate(
					"Browse preset destinations and teleport.")};
			}
			else if (group->GetName() == "General"
			    && g_CurrentNavigationPath.find("> Teleport") != std::string::npos
			    && g_CurrentNavigationPath.find("> Teleport >") == std::string::npos)
			{
				groupDetails = {Localization::Translate(
					"Quick waypoint, objective, and vehicle teleports.")};
			}
			nexusMenu.MenuOption(label, submenuId, groupDetails);
			return;
		}

		// === CollapsingHeaderItem → submenu with children ===
		if (auto header = std::dynamic_pointer_cast<CollapsingHeaderItem>(item))
		{
			std::string submenuId = parentId + "_h" + std::to_string(idx);
			nexusMenu.MenuOption(label, submenuId, details);
			return;
		}

		// === TabBarItem → submenu for each tab ===
		if (auto tabBar = std::dynamic_pointer_cast<TabBarItem>(item))
		{
			auto& tabs = tabBar->GetTabs();
			for (size_t t = 0; t < tabs.size(); ++t)
			{
				std::string tabLabel(tabs[t]->GetName());
				if (tabLabel.empty()) tabLabel = "Tab " + std::to_string(t);
				std::string tabId = parentId + "_tb" + std::to_string(idx) + "_t" + std::to_string(t);
				nexusMenu.MenuOption(tabLabel, tabId);
			}
			return;
		}

		// === CommandItem → action button ===
		if (auto cmdItem = std::dynamic_pointer_cast<CommandItem>(item))
		{
			if (nexusMenu.Option(label, details))
				cmdItem->OnSelect();
			return;
		}

		// === Button → action button ===
		if (auto button = std::dynamic_pointer_cast<Button>(item))
		{
			if (nexusMenu.Option(label, details))
				button->OnSelect();
			return;
		}
	}

	static void RenderItems(const std::vector<std::shared_ptr<UIItem>>& items, const std::string& parentId,
		const std::string& contextLabel = {})
	{
		int advancedCount = 0;
		for (const auto& item : items)
			if (IsControllerUnavailableLeaf(item)) ++advancedCount;
		int advancedIndex = 0;
		for (int i = 0; i < (int)items.size(); ++i)
		{
			if (IsControllerUnavailableLeaf(items[i]))
			{
				std::string label = GetItemLabel(UnwrapItem(items[i]));
				if (label.empty())
				{
					label = contextLabel.empty() ? Localization::Translate("Open advanced controls")
						: Localization::Translate("Open") + " " + Localization::Translate(contextLabel);
					if (advancedCount > 1) label += " " + std::to_string(++advancedIndex);
				}
				RenderSingleItem(items[i], parentId, i, label);
				continue;
			}
			RenderSingleItem(items[i], parentId, i);
		}
	}

	static void CollectSavedTeleportCategories(std::vector<std::string>& categories)
	{
		categories.clear();
		std::unordered_set<std::string> seen;
		const std::string activeCategory = g_SavedTeleportCategory.empty() ? "Default" : g_SavedTeleportCategory;
		auto addCategory = [&](const std::string& category) {
			const std::string normalized = category.empty() ? "Default" : category;
			if (seen.insert(normalized).second)
				categories.push_back(normalized);
		};
		addCategory(activeCategory);
		for (const auto& [category, _] : SavedLocations::GetAllSavedLocations())
			addCategory(category);
		if (categories.empty())
			categories.push_back("Default");
		std::sort(categories.begin(), categories.end());
		const auto defaultIt = std::find(categories.begin(), categories.end(), "Default");
		if (defaultIt != categories.end() && defaultIt != categories.begin())
		{
			std::string defaultCategory = *defaultIt;
			categories.erase(defaultIt);
			categories.insert(categories.begin(), defaultCategory);
		}
	}

	static void RenderNativeSavedTeleports(const std::string& menuId)
	{
		auto& saved = SavedLocations::GetAllSavedLocations();
		std::vector<std::string> categories;
		CollectSavedTeleportCategories(categories);
		if (!saved.contains(g_SavedTeleportCategory))
			g_SavedTeleportCategory = categories.front();

		if (nexusMenu.CurrentMenu(menuId))
		{
			nexusMenu.Title(Localization::Translate("Saved Teleports"));
			g_CurrentNavigationPath = Localization::Translate("Home > World > Teleport > Saved Teleports");

			int categoryIndex = 0;
			for (size_t i = 0; i < categories.size(); ++i)
			{
				if (categories[i] == g_SavedTeleportCategory)
					categoryIndex = static_cast<int>(i);
			}
			if (nexusMenu.StringArray(Localization::Translate("Category"), categories, categoryIndex,
				{Localization::Translate("Use Left and Right to choose the location category.")}))
			{
				g_SavedTeleportCategory = categories[categoryIndex];
				nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Choice);
			}

			const std::string nameLabel = g_SavedTeleportName.empty()
				? Localization::Translate("Location name") + ": " + Localization::Translate("Not set")
				: Localization::Translate("Location name") + ": " + g_SavedTeleportName;
			if (nexusMenu.Option(nameLabel,
				{Localization::Translate("Enter the name used to identify this saved location.")}))
			{
				MISC::DISPLAY_ONSCREEN_KEYBOARD(1, "FMMC_KEY_TIP8", "", g_SavedTeleportName.c_str(), "", "", "", 48);
				g_SavedTeleportNameEditing = true;
				nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Action);
			}

			if (nexusMenu.Option(Localization::Translate("Create or rename category"),
				{Localization::Translate("Enter a category name for saved locations.")}))
			{
				MISC::DISPLAY_ONSCREEN_KEYBOARD(1, "FMMC_KEY_TIP8", "", g_SavedTeleportCategory.c_str(), "", "", "",
					32);
				g_SavedTeleportCategoryEditing = true;
				nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Action);
			}

			if (nexusMenu.Option(Localization::Translate("Save current location"),
				{Localization::Translate("Save your current position in the selected category.")}))
			{
				const std::string name = g_SavedTeleportName;
				const std::string category = g_SavedTeleportCategory.empty() ? "Default" : g_SavedTeleportCategory;
				FiberPool::Push([name, category] {
					if (name.empty())
					{
						Notifications::Show(Localization::Translate("Saved Teleports"),
							Localization::Translate("Enter a location name first."), NotificationType::Warning);
						return;
					}
					if (SavedLocations::GetSavedLocationByName(name))
					{
						Notifications::Show(Localization::Translate("Saved Teleports"),
							Localization::Translate("A saved location already uses this name."),
							NotificationType::Warning);
						return;
					}
					Entity entity = Self::GetPed();
					if (auto vehicle = Self::GetVehicle())
						entity = vehicle;
					const auto position = entity.GetPosition();
					SavedLocation location{name, position.x, position.y, position.z, entity.GetHeading()};
					if (SavedLocations::SaveNewLocation(category, location))
					{
						Notifications::Show(Localization::Translate("Saved Teleports"),
							Localization::Translate("Current location saved."), NotificationType::Success);
					}
				});
				nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Action);
			}

			const auto foundCategory = saved.find(g_SavedTeleportCategory);
			if (foundCategory == saved.end() || foundCategory->second.empty())
			{
				nexusMenu.Option(Localization::Translate("No saved locations"),
					{Localization::Translate("Save your current position to add the first location.")});
			}
			else
			{
				for (size_t i = 0; i < foundCategory->second.size(); ++i)
				{
					const auto& location = foundCategory->second[i];
					const float distance = rage::fvector3(location.x, location.y, location.z)
						.GetDistance(Self::GetPed().GetPosition());
					nexusMenu.MenuOption(location.name, menuId + "_location_" + std::to_string(i),
						{std::vformat(Localization::Translate("Distance: {:.0f} m"), std::make_format_args(distance)),
							Localization::Translate("Open teleport and delete actions.")});
				}
			}
		}

		const auto foundCategory = saved.find(g_SavedTeleportCategory);
		if (foundCategory == saved.end())
			return;

		const auto& locations = foundCategory->second;
		for (size_t i = 0; i < locations.size(); ++i)
		{
			const auto location = locations[i];
			const std::string locationId = menuId + "_location_" + std::to_string(i);
			const std::string deleteMenuId = locationId + "_delete";

			if (nexusMenu.CurrentMenu(locationId))
			{
				nexusMenu.Title(location.name);
				g_CurrentNavigationPath =
					Localization::Translate("Home > World > Teleport > Saved Teleports >") + " " + location.name;

				const float distance = rage::fvector3(location.x, location.y, location.z)
					.GetDistance(Self::GetPed().GetPosition());
				nexusMenu.Option(std::vformat(Localization::Translate("Distance: {:.0f} m"), std::make_format_args(distance)),
					{Localization::Translate("Current distance from this saved position.")});

				if (nexusMenu.Option(Localization::Translate("Teleport to this location"),
					{Localization::Translate("Move you and your current vehicle to this saved position.")}))
				{
					FiberPool::Push([location] {
						Entity teleportEntity = Self::GetPed();
						if (auto vehicle = Self::GetVehicle())
							teleportEntity = vehicle;
						const rage::fvector3 pos{location.x, location.y, location.z};
						Self::GetPed().TeleportTo(pos);
						teleportEntity.SetHeading(location.yaw);
						Notifications::Show(Localization::Translate("Saved Teleports"),
							Localization::Translate("Teleported to saved location."), NotificationType::Success);
					});
					nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Action);
				}

				nexusMenu.MenuOption(Localization::Translate("Delete this location"), deleteMenuId,
					{Localization::Translate("Open the deletion confirmation page.")});
			}

			if (nexusMenu.CurrentMenu(deleteMenuId))
			{
				nexusMenu.Title(Localization::Translate("Confirm deletion"));
				g_CurrentNavigationPath = Localization::Translate(
					"Home > World > Teleport > Saved Teleports > Delete");
				nexusMenu.Option(Localization::Translate("Location") + ": " + location.name,
					{Localization::Translate("This location will be permanently removed.")});
				const auto deleteHelp = std::string(Localization::Translate("Permanently delete this saved location."));
				if (nexusMenu.Option(Localization::Translate("Yes, delete"), {deleteHelp}))
				{
					SavedLocations::DeleteSavedLocation(g_SavedTeleportCategory, location.name);
					Notifications::Show(Localization::Translate("Saved Teleports"),
						Localization::Translate("Saved location deleted."), NotificationType::Success);
					nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Action);
				}
				nexusMenu.Option(Localization::Translate("No, keep location"),
					{Localization::Translate("Return without deleting this saved location.")});
			}
		}
	}

	static bool IsTeleportVehicleCommand(const std::shared_ptr<UIItem>& item)
	{
		if (auto cmdItem = std::dynamic_pointer_cast<CommandItem>(item))
		{
			const auto id = cmdItem->GetId();
			return id == "tptoclosestvehicle"_J || id == "tpintoclosestvehicle"_J || id == "tptopersonalvehicle"_J;
		}
		return false;
	}

	static void RenderNativeGeneralTeleports(const std::string& menuId, const std::shared_ptr<Group>& group)
	{
		static constexpr joaat_t kVehicleTeleport[] = {
		    "tptoclosestvehicle"_J,
		    "tpintoclosestvehicle"_J,
		    "tptopersonalvehicle"_J,
		};

		if (!nexusMenu.CurrentMenu(menuId))
			return;

		nexusMenu.Title(Localization::Translate("General"));
		g_CurrentNavigationPath = Localization::Translate("Home > World > Teleport > General");

		int idx = 0;
		for (const auto& raw : group->GetItems())
		{
			auto item = UnwrapItem(raw);
			if (!item || !item->CanDraw() || IsTeleportVehicleCommand(item))
				continue;
			RenderSingleItem(raw, menuId, idx++);
		}

		for (const auto hash : kVehicleTeleport)
		{
			auto* cmd = Commands::GetCommand(hash);
			if (!cmd)
				continue;
			const std::string description = cmd->GetDescription();
			if (nexusMenu.Option(cmd->GetLabel(),
			        description.empty() ? std::vector<std::string>{} : std::vector<std::string>{description}))
			{
				cmd->Call();
				nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Action);
			}
		}
	}

	static void RenderNativePresetTeleports(const std::string& menuId)
	{
		const auto& categories = GetPresetTeleportCategories();
		if (categories.empty())
			return;

		g_PresetTeleportCategoryIndex =
		    std::clamp(g_PresetTeleportCategoryIndex, 0, static_cast<int>(categories.size()) - 1);

		if (nexusMenu.CurrentMenu(menuId))
		{
			nexusMenu.Title(Localization::Translate("Preset Teleports"));
			g_CurrentNavigationPath = Localization::Translate("Home > World > Teleport > Preset Teleports");

			std::vector<std::string> categoryNames;
			categoryNames.reserve(categories.size());
			for (const auto& category : categories)
				categoryNames.push_back(category.name);

			if (nexusMenu.StringArray(Localization::Translate("Category"),
			        categoryNames,
			        g_PresetTeleportCategoryIndex,
			        {Localization::Translate("Use Left and Right to choose a preset category.")}))
			{
				g_PresetTeleportLocationIndex = 0;
				nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Choice);
			}

			const auto& locations = categories[g_PresetTeleportCategoryIndex].locations;
			if (locations.empty())
			{
				nexusMenu.Option(Localization::Translate("No locations in this category"),
				    {Localization::Translate("Choose another category to browse preset destinations.")});
			}
			else
			{
				g_PresetTeleportLocationIndex =
				    std::clamp(g_PresetTeleportLocationIndex, 0, static_cast<int>(locations.size()) - 1);

				std::vector<std::string> locationNames;
				locationNames.reserve(locations.size());
				for (const auto& location : locations)
					locationNames.push_back(location.name);

				if (nexusMenu.StringArray(Localization::Translate("Location"), locationNames, g_PresetTeleportLocationIndex,
				        {Localization::Translate("Use Left and Right to choose a preset location.")}))
					nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Choice);

				const auto& loc = locations[g_PresetTeleportLocationIndex];
				const auto teleportHelp = std::vformat(Localization::Translate("Teleport to {}."),
				    std::make_format_args(loc.name));
				if (nexusMenu.Option(Localization::Translate("Teleport"), {teleportHelp}))
				{
					FiberPool::Push([loc] {
						ENTITY::SET_ENTITY_COORDS(Self::GetPed().GetHandle(),
						    loc.x,
						    loc.y,
						    loc.z,
						    false,
						    false,
						    false,
						    false);
						Notifications::Show(Localization::Translate("Teleport"),
						    std::vformat(Localization::Translate("Teleported to {}"), std::make_format_args(loc.name)),
						    NotificationType::Success);
					});
					nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Action);
				}

				if (nexusMenu.Option(Localization::Translate("Teleport All"),
				        {Localization::Translate("Teleport every player to the selected location.")}))
				{
					Notifications::Show(Localization::Translate("Teleport"),
					    Localization::Translate("Teleport All - Coming Soon"),
					    NotificationType::Info);
					nexusMenu.SetLastHelpIcon(NativeMenu::Menu::HelpIcon::Action);
				}
			}
		}
	}

	static void RenderContainerSubmenus(const std::vector<std::shared_ptr<UIItem>>& items, const std::string& parentId,
	    std::string_view categoryName = {})
	{
		for (int i = 0; i < (int)items.size(); ++i)
		{
			auto item = UnwrapItem(items[i]);
			if (!item || !item->CanDraw()) continue;

			// === Group → Each group becomes a clean submenu ===
			if (auto group = std::dynamic_pointer_cast<Group>(item))
			{
				std::string submenuId = parentId + "_g" + std::to_string(i);
				const std::string name(group->GetName());
				if (name == "Saved Teleports")
				{
					RenderNativeSavedTeleports(submenuId);
				}
				else if (name == "Preset Teleports")
				{
					RenderNativePresetTeleports(submenuId);
				}
				else if (name == "General" && categoryName == "Teleport")
				{
					RenderNativeGeneralTeleports(submenuId, group);
				}
				else if (name == "Info Window")
				{
					if (nexusMenu.CurrentMenu(submenuId))
					{
						Submenus::WorldNative::RenderHudInfoWindow(nexusMenu, g_CurrentNavigationPath);
						RenderItems(group->GetItems(), submenuId, name);
					}
				}
				else if (name == "HUD Modifiers")
				{
					if (nexusMenu.CurrentMenu(submenuId))
						Submenus::WorldNative::RenderHudModifiers(nexusMenu, g_CurrentNavigationPath);
				}
				else if (name == "Hotkeys")
				{
					if (nexusMenu.CurrentMenu(submenuId))
						Submenus::WorldNative::RenderHudHotkeys(nexusMenu, g_CurrentNavigationPath);
				}
				else if (name == "Ammu-Nation")
				{
					if (nexusMenu.CurrentMenu(submenuId))
						Submenus::SelfNative::RenderAmmuNationMain(nexusMenu, submenuId, g_CurrentNavigationPath);
					Submenus::SelfNative::RenderAmmuNationSubmenus(nexusMenu, submenuId, g_CurrentNavigationPath);
				}
				else if (name == "Player Model")
				{
					if (nexusMenu.CurrentMenu(submenuId))
						Submenus::SelfNative::RenderPlayerModelMain(nexusMenu, submenuId, g_CurrentNavigationPath);
					Submenus::SelfNative::RenderPlayerModelSubmenus(nexusMenu, submenuId, g_CurrentNavigationPath);
				}
				else
				{
					if (nexusMenu.CurrentMenu(submenuId))
					{
						nexusMenu.Title(name.empty() ? " " : name);
						RenderItems(group->GetItems(), submenuId, name);
					}
				}
				if (name != "Saved Teleports"
				    && name != "Preset Teleports"
				    && !(name == "General" && categoryName == "Teleport")
				    && name != "Info Window"
				    && name != "HUD Modifiers"
				    && name != "Hotkeys"
				    && name != "Ammu-Nation"
				    && name != "Player Model")
					RenderContainerSubmenus(group->GetItems(), submenuId, categoryName);
			}

			// === CollapsingHeaderItem → render children in submenu ===
			if (auto header = std::dynamic_pointer_cast<CollapsingHeaderItem>(item))
			{
				std::string submenuId = parentId + "_h" + std::to_string(i);
				if (nexusMenu.CurrentMenu(submenuId))
				{
					std::string name(header->GetName());
					nexusMenu.Title(name.empty() ? " " : name);
					RenderItems(header->GetItems(), submenuId, name);
				}
				RenderContainerSubmenus(header->GetItems(), submenuId, categoryName);
			}

			// === TabBarItem → each tab becomes a submenu ===
			if (auto tabBar = std::dynamic_pointer_cast<TabBarItem>(item))
			{
				auto& tabs = tabBar->GetTabs();
				for (size_t t = 0; t < tabs.size(); ++t)
				{
					std::string tabId = parentId + "_tb" + std::to_string(i) + "_t" + std::to_string(t);
					if (nexusMenu.CurrentMenu(tabId))
					{
						std::string tabName(tabs[t]->GetName());
						nexusMenu.Title(tabName.empty() ? " " : tabName);
						RenderItems(tabs[t]->GetItems(), tabId, tabName);
					}
					RenderContainerSubmenus(tabs[t]->GetItems(), tabId, categoryName);
				}
			}
		}
	}


    static void RenderFilteredItems(const std::vector<std::shared_ptr<UIItem>>& items,
        const std::string& parentId, const std::string& breadcrumb, bool favoritesOnly, bool& found)
    {
        for (int i = 0; i < static_cast<int>(items.size()); ++i)
        {
            auto item = UnwrapItem(items[i]);
            if (!item || !item->CanDraw())
                continue;

            const auto name = GetItemLabel(item);
            if (auto group = std::dynamic_pointer_cast<Group>(item))
            {
                RenderFilteredItems(group->GetItems(), parentId + "_g" + std::to_string(i), breadcrumb + name + " / ", favoritesOnly, found);
                continue;
            }
            if (auto header = std::dynamic_pointer_cast<CollapsingHeaderItem>(item))
            {
                RenderFilteredItems(header->GetItems(), parentId + "_h" + std::to_string(i), breadcrumb + name + " / ", favoritesOnly, found);
                continue;
            }
            if (auto tabs = std::dynamic_pointer_cast<TabBarItem>(item))
            {
                const auto& entries = tabs->GetTabs();
                for (size_t t = 0; t < entries.size(); ++t)
                {
                    if (entries[t]->CanDraw())
                        RenderFilteredItems(entries[t]->GetItems(), parentId + "_tb" + std::to_string(i) + "_t" + std::to_string(t),
                            breadcrumb + std::string(entries[t]->GetName()) + " / ", favoritesOnly, found);
                }
                continue;
            }

            if (name.empty())
                continue;
            std::string haystack = breadcrumb + name + " " + std::string(item->GetDescription());
            std::transform(haystack.begin(), haystack.end(), haystack.begin(), Nexus::ToLower);
            if (favoritesOnly ? g_Favorites.contains(parentId + "/" + std::to_string(i))
                : !g_SearchQuery.empty() && haystack.find(g_SearchQuery) != std::string::npos)
            {
                found = true;
                RenderSingleItem(item, parentId, i, name);
            }
        }
    }

	// === Native vehicle spawner for controller mode ===
	static void RenderNativePersonalVehicles(const std::string& catId)
	{
		const std::string personalId = catId + "_personal";
		PersonalVehicles::Update();
		auto* spawnInside = Commands::GetCommand<BoolCommand>("spawninsidepv"_J);
		auto* spawnClone = Commands::GetCommand<BoolCommand>("spawnclonepv"_J);

		if (nexusMenu.CurrentMenu(personalId))
		{
			nexusMenu.Title("Personal Vehicles");
			g_CurrentNavigationPath = "Home > Vehicle > Spawner > Personal Vehicles";
			if (spawnInside) { bool value = spawnInside->GetState(); if (nexusMenu.BoolOption("Spawn Inside", value)) spawnInside->SetState(value); }
			if (spawnClone) { bool value = spawnClone->GetState(); if (nexusMenu.BoolOption("Spawn Clone", value)) spawnClone->SetState(value); }
			if (nexusMenu.Option("Refresh personal vehicles")) PersonalVehicles::Update();

			auto& vehicles = PersonalVehicles::GetPersonalVehicles();
			if (vehicles.empty())
			{
				nexusMenu.Option("No personal vehicles found", {"Join GTA Online and wait for your garage data to load."});
			}
			for (auto& [key, personalVehicle] : vehicles)
			{
				if (!personalVehicle) continue;
				const std::string detailId = personalId + "_" + std::to_string(Joaat(key));
				const std::string garage = personalVehicle->GetGarage().empty() ? "Unknown garage" : personalVehicle->GetGarage();
				nexusMenu.MenuOption(personalVehicle->GetName(), detailId, {garage, "Plate: " + personalVehicle->GetPlate()});
			}
		}

		auto& vehicles = PersonalVehicles::GetPersonalVehicles();
		for (auto& [key, personalVehicle] : vehicles)
		{
			if (!personalVehicle) continue;
			const std::string detailId = personalId + "_" + std::to_string(Joaat(key));
			if (!nexusMenu.CurrentMenu(detailId)) continue;
			nexusMenu.Title(personalVehicle->GetName());
			g_CurrentNavigationPath = "Home > Vehicle > Spawner > Personal Vehicles > " + personalVehicle->GetName();
			nexusMenu.Option("Garage: " + (personalVehicle->GetGarage().empty() ? std::string("Unknown") : personalVehicle->GetGarage()));
			nexusMenu.Option("Plate: " + personalVehicle->GetPlate());

			auto deliver = [key](bool enter, bool clone) {
				FiberPool::Push([key, enter, clone] {
					auto& currentVehicles = PersonalVehicles::GetPersonalVehicles();
					auto it = currentVehicles.find(key);
					if (it == currentVehicles.end() || !it->second) return;
					auto& vehicle = *it->second;
					bool success = false;
					if (clone)
					{
						auto coords = Vehicle::GetSpawnLocRelToPed(Self::GetPed().GetHandle(), vehicle.GetModel());
						auto handle = vehicle.Clone(coords, Self::GetPed().GetHeading());
						success = handle.IsValid();
						if (success && enter) { ScriptMgr::Yield(50ms); Self::GetPed().SetInVehicle(handle); }
					}
					else success = vehicle.Request(enter);
					Notifications::Show("Personal Vehicle", success ? "Vehicle delivered!" : "Failed to deliver vehicle.",
						success ? NotificationType::Success : NotificationType::Error);
				});
			};
			if (nexusMenu.Option("Deliver")) deliver(spawnInside && spawnInside->GetState(), spawnClone && spawnClone->GetState());
			if (nexusMenu.Option("Deliver and enter")) deliver(true, spawnClone && spawnClone->GetState());
			if (nexusMenu.Option("Spawn clone")) deliver(spawnInside && spawnInside->GetState(), true);
		}
	}

	static void RenderNativeSpawnerMain(const std::string& catId)
	{
		// Spawn toggles
		auto* cmdInside = Commands::GetCommand<BoolCommand>("spawninsideveh"_J);
		auto* cmdMaxed  = Commands::GetCommand<BoolCommand>("spawnvehmaxed"_J);
		auto* cmdGod    = Commands::GetCommand<BoolCommand>("spawnvehgodmode"_J);

		if (cmdInside) { bool v = cmdInside->GetState(); if (nexusMenu.BoolOption("Spawn Inside", v)) cmdInside->SetState(v); }
		if (cmdMaxed)  { bool v = cmdMaxed->GetState();  if (nexusMenu.BoolOption("Spawn Maxed", v))  cmdMaxed->SetState(v);  }
		if (cmdGod)    { bool v = cmdGod->GetState();    if (nexusMenu.BoolOption("Spawn with God Mode", v)) cmdGod->SetState(v); }

		if (nexusMenu.Option("Delete Current Vehicle"))
			Submenus::DeleteCurrentVehicle();

		nexusMenu.MenuOption("Personal Vehicles", catId + "_personal",
			{"Browse vehicles stored in your GTA Online garages."});

		// Vehicle class categories
		if (!Submenus::AreSpawnerVehiclesLoaded())
		{
			nexusMenu.Option("Loading vehicles...");
			return;
		}

		const auto& data = Submenus::GetSpawnerVehiclesByClass();
		for (const auto& [classIdx, vehicles] : data)
		{
			if (vehicles.empty()) continue;
			const std::string className = Submenus::GetSpawnerVehicleClassName(classIdx);
			std::string classMenuId = catId + "_vc" + std::to_string(classIdx);
			nexusMenu.MenuOption(className + " (" + std::to_string(vehicles.size()) + ")", classMenuId);
		}
	}

	static bool g_InSpawnerVehicleList = false;

	static void RenderNativeSpawnerSubmenus(const std::string& catId)
	{
		RenderNativePersonalVehicles(catId);
		if (!Submenus::AreSpawnerVehiclesLoaded())
			return;

		bool inVehicleList = false;
		const auto& data = Submenus::GetSpawnerVehiclesByClass();
		for (const auto& [classIdx, vehicles] : data)
		{
			if (vehicles.empty()) continue;
			const std::string className = Submenus::GetSpawnerVehicleClassName(classIdx);
			std::string classMenuId = catId + "_vc" + std::to_string(classIdx);

			if (nexusMenu.CurrentMenu(classMenuId))
			{
				inVehicleList = true;
				nexusMenu.Title(className);
				g_CurrentNavigationPath = "Home > Vehicle > Spawner > " + className;

				Submenus::VehicleHash highlightedHash = 0;
				for (const auto& [hash, name] : vehicles)
				{
					if (nexusMenu.IsNextOptionSelected())
						highlightedHash = hash;
					if (nexusMenu.Option(name))
						Submenus::SpawnVehicleByHash(hash);
				}

				if (highlightedHash && highlightedHash != Submenus::GetCurrentPreviewHash())
					Submenus::StartVehiclePreview(highlightedHash);
			}
		}

		if (g_InSpawnerVehicleList && !inVehicleList)
			Submenus::StopVehiclePreview();
		g_InSpawnerVehicleList = inVehicleList;
	}

	// === Native Saved Vehicles for controller mode ===
	static bool g_SV_Initialized = false;
	struct NativeSavedVehicleSelection
	{
		std::string folder;
		std::string fileName;
		std::string displayName;
		uint32_t modelHash = 0;
		bool deleted = false;
	};
	static std::optional<NativeSavedVehicleSelection> g_SV_Selected;
	static bool g_InSavedVehicleDetail = false;

	static std::string SavedVehicleMenuId(const std::string& catId, const std::string& folder, const std::string& fileName)
	{
		return catId + "_sv_" + std::to_string(Joaat(folder + "/" + fileName));
	}

	static void RenderNativeSavedVehiclesMain(const std::string& catId)
	{
		if (!g_SV_Initialized)
		{
			Submenus::RefreshSavedVehicleList();
			g_SV_Initialized = true;
		}

		auto* cmdInside = Commands::GetCommand<BoolCommand>("spawninsidesavedveh"_J);
		if (cmdInside)
		{
			bool v = cmdInside->GetState();
			if (nexusMenu.BoolOption("Spawn Inside", v))
				cmdInside->SetState(v);
		}

		if (nexusMenu.Option("Save Current Vehicle"))
		{
			FiberPool::Push([] {
				if (!Self::GetVehicle() || !Self::GetVehicle().IsValid())
				{
					Notifications::Show("Saved Vehicles", "You must be in a vehicle.", NotificationType::Warning);
					return;
				}
				std::string name = Self::GetVehicle().GetFullName();
				Submenus::SaveCurrentVehicleAs(name);
				Submenus::InvalidateSavedVehicleCache();
			});
		}

		if (nexusMenu.Option("Refresh List"))
		{
			Submenus::RefreshSavedVehicleList();
			Submenus::InvalidateSavedVehicleCache();
		}

		// Root vehicles (vehicles not in any folder)
		if (!Submenus::GetSavedVehicleFolder().empty())
			Submenus::SetSavedVehicleFolder("");
		auto& rootEntries = Submenus::GetSavedVehicleEntriesForFolder("");
		if (!rootEntries.empty())
		{
			for (auto& entry : rootEntries)
			{
				const auto vehicleMenuId = SavedVehicleMenuId(catId, "", entry.fileName);
				if (nexusMenu.MenuOption(entry.displayName, vehicleMenuId, {entry.fileName}))
					g_SV_Selected = NativeSavedVehicleSelection{"", entry.fileName, entry.displayName, entry.modelHash};
			}
		}

		// Folders as submenus
		auto& folders = Submenus::GetSavedVehicleFolders();
		for (auto& f : folders)
		{
			std::string folderMenuId = catId + "_svf_" + f;
			nexusMenu.MenuOption(f, folderMenuId);
		}

		if (rootEntries.empty() && folders.empty())
			nexusMenu.Option("No saved vehicles");
	}

	static void RenderNativeSavedVehiclesSubmenus(const std::string& catId)
	{
		auto* cmdInside = Commands::GetCommand<BoolCommand>("spawninsidesavedveh"_J);
		auto& folders = Submenus::GetSavedVehicleFolders();
		bool inDetail = false;

		for (auto& f : folders)
		{
			std::string folderMenuId = catId + "_svf_" + f;
			if (nexusMenu.CurrentMenu(folderMenuId))
			{
				nexusMenu.Title(f);
				g_CurrentNavigationPath = "Home > Vehicle > Saved Vehicles > " + f;

				if (Submenus::GetSavedVehicleFolder() != f)
					Submenus::SetSavedVehicleFolder(f);
				auto& entries = Submenus::GetSavedVehicleEntriesForFolder(f);
				if (entries.empty())
					nexusMenu.Option("Empty folder");
				else
				{
					for (auto& entry : entries)
					{
						const auto vehicleMenuId = SavedVehicleMenuId(catId, f, entry.fileName);
						if (nexusMenu.MenuOption(entry.displayName, vehicleMenuId, {entry.fileName}))
							g_SV_Selected = NativeSavedVehicleSelection{f, entry.fileName, entry.displayName, entry.modelHash};
					}
				}
			}
		}

		if (g_SV_Selected)
		{
			auto& selected = *g_SV_Selected;
			const auto vehicleMenuId = SavedVehicleMenuId(catId, selected.folder, selected.fileName);
			const auto deleteMenuId = vehicleMenuId + "_delete";
			if (nexusMenu.CurrentMenu(vehicleMenuId))
			{
				inDetail = true;
				nexusMenu.Title(selected.displayName);
				g_CurrentNavigationPath = "Home > Vehicle > Saved Vehicles > "
					+ (selected.folder.empty() ? std::string("Root") : selected.folder) + " > " + selected.displayName;
				if (Submenus::GetSavedVehicleFolder() != selected.folder)
					Submenus::SetSavedVehicleFolder(selected.folder);
				if (selected.modelHash)
					Submenus::StartSavedVehiclePreview(selected.modelHash, selected.fileName);

				nexusMenu.Option("File: " + selected.fileName);
				if (nexusMenu.Option("Spawn"))
					Submenus::SpawnSavedVehicle(selected.fileName, cmdInside ? cmdInside->GetState() : false);
				if (nexusMenu.Option("Spawn & Enter"))
					Submenus::SpawnSavedVehicle(selected.fileName, true);
				nexusMenu.MenuOption("Delete Vehicle", deleteMenuId);
			}

			if (nexusMenu.CurrentMenu(deleteMenuId))
			{
				inDetail = true;
				nexusMenu.Title("Confirm Delete");
				g_CurrentNavigationPath = "Home > Vehicle > Saved Vehicles > Delete";
				if (selected.deleted)
					nexusMenu.Option("Deleted - press Back");
				else
				{
					nexusMenu.Option("Delete " + selected.displayName + "?");
					if (nexusMenu.Option("Yes, Delete"))
					{
						if (Submenus::GetSavedVehicleFolder() != selected.folder)
							Submenus::SetSavedVehicleFolder(selected.folder);
						Submenus::DeleteSavedVehicle(selected.fileName);
						Submenus::InvalidateSavedVehicleCache();
						selected.deleted = true;
					}
				}
			}
		}

		if (g_InSavedVehicleDetail && !inDetail)
			Submenus::StopSavedVehiclePreview();
		g_InSavedVehicleDetail = inDetail;
	}

	// === Kaxus pages as native options (GTA VI lists sent by Victory) ===
	static std::string KaxusHex(std::uint64_t id)
	{
		char text[24]{};
		std::snprintf(text, sizeof(text), "%08llX", static_cast<unsigned long long>(id));
		return text;
	}

	// Recovery > Money: the cash held (read from the game; pressing it reads again) and fixed
	// amounts to add, as picked-up money is added.
	static void RenderNativeKaxusMoney(const std::string& catId)
	{
		if (!nexusMenu.CurrentMenu(catId))
			return;
		nexusMenu.Title("Money");
		g_CurrentNavigationPath = "Home > Recovery > Money";
		if (nexusMenu.Option(Kaxus::CashLine(), {"Press to read the cash the character holds again."}))
			Kaxus::Push(Kaxus::CommandKind::MoneyRefresh);
		for (const auto amount : Kaxus::MoneyAmounts)
			if (nexusMenu.Option(Kaxus::MoneyLabel(amount), {"Added to the cash the character holds, as picked-up money is."}))
				Kaxus::Push(Kaxus::CommandKind::GiveMoney, 0, amount);
	}

	static void RenderNativeKaxusWeapons(const std::string& catId)
	{
		const auto weapons = Kaxus::GetList(Kaxus::ListKind::Weapons);
		const auto groups = Kaxus::Groups(weapons);
		if (nexusMenu.CurrentMenu(catId))
		{
			nexusMenu.Title("Weapons");
			g_CurrentNavigationPath = "Home > Self > Weapons";
			if (weapons.empty())
				nexusMenu.Option("Loading the weapon list...", {"The list comes from the game once it has loaded."});
			else
			{
				if (nexusMenu.Option("Give all weapons", {"Every weapon of the game, 250 rounds each."}))
					Kaxus::Push(Kaxus::CommandKind::GiveAllWeapons);
				for (size_t g = 0; g < groups.size(); ++g)
				{
					const auto count = std::count_if(weapons.begin(), weapons.end(), [&](const Kaxus::ListItem& w) { return w.group == groups[g]; });
					nexusMenu.MenuOption(groups[g] + " (" + std::to_string(count) + ")", catId + "_wg" + std::to_string(g),
						{"Give one weapon of this kind."});
				}
			}
		}
		for (size_t g = 0; g < groups.size(); ++g)
		{
			if (!nexusMenu.CurrentMenu(catId + "_wg" + std::to_string(g)))
				continue;
			nexusMenu.Title(groups[g]);
			g_CurrentNavigationPath = "Home > Self > Weapons > " + groups[g];
			for (const auto& w : weapons)
				if (w.group == groups[g] && nexusMenu.Option(w.name, {"Give it with 250 rounds; draw it from the weapon wheel."}))
					Kaxus::Push(Kaxus::CommandKind::GiveWeapon, static_cast<std::uint32_t>(w.id));
		}
	}

	static void RenderNativeKaxusOutfit(const std::string& catId)
	{
		const std::string removedId = catId + "_removed";
		const auto removed = Kaxus::TakenOff();
		if (nexusMenu.CurrentMenu(catId))
		{
			nexusMenu.Title("Outfit");
			g_CurrentNavigationPath = "Home > Self > Outfit";
			if (nexusMenu.Option("Read what I'm wearing", {"List the pieces the character wears."}))
				Kaxus::Push(Kaxus::CommandKind::OutfitRefresh);
			nexusMenu.MenuOption("Taken off (" + std::to_string(removed.size()) + ")", removedId, {"Put back on what you took off."});
			for (const auto& item : Kaxus::GetList(Kaxus::ListKind::OutfitItems))
				if (nexusMenu.Option(item.name, {"Press to take it off.", "Variant " + KaxusHex(item.a)}))
					Kaxus::TakeOff(item);
		}
		if (nexusMenu.CurrentMenu(removedId))
		{
			nexusMenu.Title("Taken off");
			g_CurrentNavigationPath = "Home > Self > Outfit > Taken off";
			if (removed.empty())
				nexusMenu.Option("Nothing taken off", {"Pieces you take off are listed here."});
			for (const auto& item : removed)
				if (nexusMenu.Option(item.name, {"Press to put it back on."}))
					Kaxus::PutBackOn(item.id);
		}
	}

	static void RenderNativeKaxusEditor(const std::string& catId)
	{
		const auto parts = Kaxus::GetList(Kaxus::ListKind::VehicleItems);
		const auto groups = Kaxus::Groups(parts);
		const std::string tintId = catId + "_tint";
		if (nexusMenu.CurrentMenu(catId))
		{
			nexusMenu.Title("Editor");
			g_CurrentNavigationPath = "Home > Vehicle > Editor";
			if (nexusMenu.Option("Read again", {"The parts are read when you get in; this reads the vehicle again."}))
				Kaxus::Push(Kaxus::CommandKind::VehicleRefresh);
			nexusMenu.MenuOption("Tint", tintId, {"Colour the current vehicle."});
			if (parts.empty())
				nexusMenu.Option("No parts read yet", {"Get in a vehicle and read it."});
			for (size_t g = 0; g < groups.size(); ++g)
				nexusMenu.MenuOption(groups[g], catId + "_pg" + std::to_string(g), {"Install or remove parts of this slot."});
		}
		if (nexusMenu.CurrentMenu(tintId))
		{
			nexusMenu.Title("Tint");
			g_CurrentNavigationPath = "Home > Vehicle > Editor > Tint";
			nexusMenu.IntOption("Red", Kaxus::g_Tint[0], 0, 255, 5);
			nexusMenu.IntOption("Green", Kaxus::g_Tint[1], 0, 255, 5);
			nexusMenu.IntOption("Blue", Kaxus::g_Tint[2], 0, 255, 5);
			if (nexusMenu.Option("Apply tint", {"Apply this colour to the current vehicle."}))
				Kaxus::ApplyTint();
		}
		for (size_t g = 0; g < groups.size(); ++g)
		{
			if (!nexusMenu.CurrentMenu(catId + "_pg" + std::to_string(g)))
				continue;
			nexusMenu.Title(groups[g]);
			g_CurrentNavigationPath = "Home > Vehicle > Editor > " + groups[g];
			for (const auto& part : parts)
			{
				if (part.group != groups[g])
					continue;
				bool installed = Kaxus::IsPartInstalled(part);
				if (nexusMenu.BoolOption(part.name, installed, {"On: installed. Press to install or remove it."}))
					Kaxus::SetPartInstalled(part, installed);
			}
		}
	}

	void RenderNexusTheme()
	{
		if (!g_NexusInitialized)
		{
			nexusMenu.Initialize();
			nexusMenu.SetTranslator([](std::string_view text) { return Localization::Translate(text); });
			nexusMenu.SetFiles("NexusSettings.ini");
			nexusMenu.ReadSettings();
			LoadNexusUiSettings();
			nexusMenu.ApplyNexusPremiumLayout();

			// Make the native title background and text fully transparent
			// The ImGui animated banner overlay will replace it entirely
			nexusMenu.titleBackgroundColor = {0, 0, 0, 0};
			nexusMenu.titleTextColor = {0, 0, 0, 0};

            nexusMenu.optionsTextSelectColor = NativeMenu::solidWhite;
            nexusMenu.useSmoothScroll = false;
			g_NexusInitialized = true;
		}

		// === Synchronize with keyboard toggle (Insert key) ===
		// GUI::IsOpen() is toggled by WndProc (Insert key)
		// We detect changes and sync with g_NexusMenuOpen
		static bool g_PrevGUIOpen = false;
		bool guiOpen = GUI::IsOpen();
		if (guiOpen != g_PrevGUIOpen)
		{
			// GUI state changed (Insert was pressed)
			g_NexusMenuOpen = guiOpen;
			if (g_NexusMenuOpen)
				nexusMenu.OpenMenu();
			else
				nexusMenu.CloseMenu();
			g_ToggleCooldown = 15;
		}
		g_PrevGUIOpen = guiOpen;

		// === Controller toggle: RB + D-Pad Right ===
		// RB = INPUT_FRONTEND_RB (211), D-pad Right = INPUT_FRONTEND_RIGHT (195)
		// Disable both so GTA doesn't consume them, then read raw state.
		if (g_ToggleCooldown > 0)
			g_ToggleCooldown--;

		PAD::DISABLE_CONTROL_ACTION(2, (int)ControllerInputs::INPUT_FRONTEND_RB, true);
		PAD::DISABLE_CONTROL_ACTION(2, (int)ControllerInputs::INPUT_FRONTEND_RIGHT, true);
		bool rb = PAD::IS_DISABLED_CONTROL_PRESSED(2, (int)ControllerInputs::INPUT_FRONTEND_RB);
		bool right = PAD::IS_DISABLED_CONTROL_PRESSED(2, (int)ControllerInputs::INPUT_FRONTEND_RIGHT);
		bool toggleCombo = rb && right;

		// Rising edge detection — only toggle when combo transitions from false to true
		if (toggleCombo && !g_PrevToggleInput && g_ToggleCooldown <= 0)
		{
			g_NexusMenuOpen = !g_NexusMenuOpen;
			if (g_NexusMenuOpen)
				nexusMenu.OpenMenu();
			else
				nexusMenu.CloseMenu();
			g_ToggleCooldown = 15; // ~15 frames cooldown for stability

			// Sync GUI::IsOpen() so Insert key stays in sync
			if (GUI::IsOpen() != g_NexusMenuOpen)
				GUI::Toggle();
			g_PrevGUIOpen = g_NexusMenuOpen; // Prevent re-sync on next frame
		}
		g_PrevToggleInput = toggleCombo;

		if (!g_NexusMenuOpen)
		{
			CloseAdvancedPanel();
			SaveNexusUiSettingsIfChanged(true);
			SetNexusHudIsolation(false);
            g_SearchEditing = false;
			g_SavedTeleportNameEditing = false;
			g_SavedTeleportCategoryEditing = false;
            g_SelectedItem.clear();
			if (g_InSpawnerVehicleList)
			{
				Submenus::StopVehiclePreview();
				g_InSpawnerVehicleList = false;
			}
			if (g_InSavedVehicleDetail)
			{
				Submenus::StopSavedVehiclePreview();
				g_InSavedVehicleDetail = false;
			}
			// Make sure NativeMenu is also closed
			if (nexusMenu.IsThisOpen())
				nexusMenu.CloseMenu();
			return;
		}

		if (!nexusMenu.IsThisOpen())
			nexusMenu.OpenMenu();

		SetNexusHudIsolation(true);

		// Cache safe zone for the render thread (can only call natives here)
		g_SafeZoneSize = GRAPHICS::GET_SAFE_ZONE_SIZE();

		// Disable phone/D-pad and combat controls, but NOT look/camera (right joystick)
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_PHONE, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_CELLPHONE_UP, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_CELLPHONE_DOWN, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_CELLPHONE_LEFT, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_CELLPHONE_SELECT, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_CELLPHONE_CANCEL, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_ATTACK, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_AIM, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_SELECT_WEAPON, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_VEH_ATTACK, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_VEH_AIM, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_CHARACTER_WHEEL, true); // RB
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_VEH_EXIT, true);      // X / Triangle
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_JUMP, true);          // X on foot
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_CONTEXT, true);       // E / D-Pad Right (Interaction)
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_ENTER, true);         // Enter / F (Vehicle Enter)
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_INTERACTION_MENU, true); // M / Select
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_MP_TEXT_CHAT_ALL, true); // T (Chat)
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_MULTIPLAYER_INFO, true); // D-pad Down scoreboard
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_HUD_SPECIAL, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_DOWN, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_UP, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_LEFT, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_RIGHT, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_ACCEPT, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_CANCEL, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_X, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_LB, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_FRONTEND_RB, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_MAP, true); // Pause menu
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_SELECT_CHARACTER_MICHAEL, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_SELECT_CHARACTER_FRANKLIN, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_SELECT_CHARACTER_TREVOR, true);
		PAD::DISABLE_CONTROL_ACTION(0, (int)ControllerInputs::INPUT_SELECT_CHARACTER_MULTIPLAYER, true);
		// NOTE: INPUT_CELLPHONE_RIGHT is NOT disabled here so RB+Right toggle still works
		// NOTE: Right joystick (INPUT_LOOK_LR, INPUT_LOOK_UD) is NOT disabled — camera still works

		const bool controllerX = PAD::IS_DISABLED_CONTROL_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_X);
		const bool controllerRb = PAD::IS_DISABLED_CONTROL_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_RB);

		// LB/RB changes the root section wherever the category bar is enabled. From a
		// submenu it returns directly to the selected section's Home list. With a Home-only
		// bar, LB/RB keeps its list paging behavior inside submenus.
		// Controller chords keep priority so they never move the selection as a side effect.
		if (!right && !controllerX)
		{
			const bool lbPressed = PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_LB);
			const bool rbPressed = PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_RB);
			if ((nexusMenu.IsMainMenuActive() || g_ThemeSettings.NexusTabsEverywhere) && (lbPressed || rbPressed))
			{
				const int direction = rbPressed ? 1 : -1;
				g_RootTab.store(NextRootTab(g_RootTab.load(), direction));
				if (!nexusMenu.IsMainMenuActive())
					nexusMenu.GoToMainMenu();
				nexusMenu.ResetSelection();
			}
			else if (lbPressed)
				nexusMenu.MoveSelectionBy(-nexusMenu.maxDisplay);
			else if (rbPressed)
				nexusMenu.MoveSelectionBy(nexusMenu.maxDisplay);
		}

        if (g_SearchEditing)
        {
            const int status = MISC::UPDATE_ONSCREEN_KEYBOARD();
            if (status == 0)
                return;
            g_SearchEditing = false;
            if (status == 1)
            {
                const char* result = MISC::GET_ONSCREEN_KEYBOARD_RESULT();
                g_SearchQuery = result ? result : "";
                std::transform(g_SearchQuery.begin(), g_SearchQuery.end(), g_SearchQuery.begin(), Nexus::ToLower);
            }
        }

		if (g_SavedTeleportNameEditing || g_SavedTeleportCategoryEditing)
		{
			const int status = MISC::UPDATE_ONSCREEN_KEYBOARD();
			if (status == 0)
				return;
			const bool editName = g_SavedTeleportNameEditing;
			g_SavedTeleportNameEditing = false;
			g_SavedTeleportCategoryEditing = false;
			if (status == 1)
			{
				const char* result = MISC::GET_ONSCREEN_KEYBOARD_RESULT();
				if (editName)
					g_SavedTeleportName = result ? result : "";
				else
					g_SavedTeleportCategory = result && *result ? result : "Default";
			}
		}

		nexusMenu.ConfigureNexusLayout(g_ThemeSettings.NexusMenuWidth, g_ThemeSettings.NexusRowHeight,
			g_ThemeSettings.NexusTextScale, g_ThemeSettings.NexusDescriptionScale,
			g_ThemeSettings.NexusToggleScale,
			g_ThemeSettings.NexusHighlightHeight, g_ThemeSettings.NexusHighlightWidth,
			g_ThemeSettings.NexusVisibleRows, g_ThemeSettings.NexusScrollbar,
			g_ThemeSettings.NexusScrollbarOutside, g_ThemeSettings.NexusScrollbarWidth);
        const auto accent = g_ThemeSettings.NexusAccentColor;
        const auto color = ImGui::ColorConvertFloat4ToU32(accent);
        nexusMenu.optionsBackgroundSelectColor = {
            int((color >> IM_COL32_R_SHIFT) & 255), int((color >> IM_COL32_G_SHIFT) & 255),
            int((color >> IM_COL32_B_SHIFT) & 255),
			static_cast<int>(std::clamp(g_ThemeSettings.NexusHighlightOpacity, 0.0f, 1.0f) * 255.0f)};
		nexusMenu.optionsBackgroundColor = {6, 6, 10,
			static_cast<int>(std::clamp(g_ThemeSettings.NexusMenuOpacity, 0.0f, 1.0f) * 255.0f)};
		bool advancedPanel = g_AdvancedPanelOpen.load(std::memory_order_acquire);
		if (advancedPanel)
		{
			g_AdvancedUp = PAD::IS_DISABLED_CONTROL_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_UP);
			g_AdvancedDown = PAD::IS_DISABLED_CONTROL_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_DOWN);
			g_AdvancedLeft = PAD::IS_DISABLED_CONTROL_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_LEFT);
			g_AdvancedRight = PAD::IS_DISABLED_CONTROL_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_RIGHT);
			g_AdvancedAccept = PAD::IS_DISABLED_CONTROL_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_ACCEPT);
			if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_CANCEL))
			{
				CloseAdvancedPanel();
				advancedPanel = false;
			}
		}
		const bool nativeTextInput = NativeMenuUi::UpdateNativeTextInput();
		nexusMenu.disableInput = advancedPanel || ImGui::GetIO().WantTextInput || nativeTextInput;
        if (!nexusMenu.disableInput && !controllerRb && !g_SelectedItem.empty()
            && PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, (int)ControllerInputs::INPUT_FRONTEND_X))
        {
            if (g_Favorites.erase(g_SelectedItem) == 0)
			{
                g_Favorites.insert(g_SelectedItem);
				Notifications::Show("Nexus", Localization::Translate("Added to favorites"), NotificationType::Success, 2200);
			}
			else
			{
				Notifications::Show("Nexus", Localization::Translate("Removed from favorites"), NotificationType::Info, 2200);
			}
        }
        g_SelectedItem.clear();
        nexusMenu.CheckKeys();

		// === Build menu from UIManager ===
		const auto& submenus = UIManager::GetSubmenus();

		// Main menu — use empty title (we'll overlay the animation)
		const bool inMainMenu = nexusMenu.CurrentMenu("mainmenu");
		const bool showRootTabs = inMainMenu || g_ThemeSettings.NexusTabsEverywhere;
		nexusMenu.showRootTabShortcut = showRootTabs;
		std::vector<std::string> frameMainMenuIcons;
		nexusMenu.helpTextIconIndent = 0.036f;
		if (inMainMenu)
		{
			g_CurrentNavigationPath = "Home";
			nexusMenu.optionContentOffset = g_ThemeSettings.NexusOptionContentInset;
			nexusMenu.optionLeadingIconIndent = g_ThemeSettings.NexusOptionIcons
				? g_ThemeSettings.NexusOptionIconSpacing : 0.0f;
			nexusMenu.Title(" "); // Empty title — animated overlay replaces it
			nexusMenu.Subtitle("Nexus");

			// A tab saved by an earlier run may be empty here: back to Local.
			if (!RootTabHasEntries(g_RootTab.load()))
				g_RootTab.store(0);
			const int activeRootTab = g_RootTab.load();
			if (activeRootTab == 0)
			{
				nexusMenu.MenuOption("Search", "nexus_search", {"Find an option by name or description."});
				frameMainMenuIcons.emplace_back(g_ThemeSettings.NexusOptionIcons ? "\xef\x80\x82" : ""); // fa-search
				nexusMenu.MenuOption("Favorites", "nexus_favorites", {"Press X / Square on an option to add or remove it."});
				frameMainMenuIcons.emplace_back(g_ThemeSettings.NexusOptionIcons ? "\xef\x80\x85" : ""); // fa-star
			}
			for (size_t i = 0; i < submenus.size(); ++i)
			{
				if (GetRootTabForSection(submenus[i]->m_Name) != activeRootTab)
					continue;
				std::string subId = "sub_" + std::to_string(i);
				nexusMenu.MenuOption(submenus[i]->m_Name, subId, GetMainSectionHelp(submenus[i]->m_Name));
				frameMainMenuIcons.push_back(g_ThemeSettings.NexusOptionIcons ? submenus[i]->m_Icon : "");
			}
		}
		else
		{
			nexusMenu.optionContentOffset = 0.0f;
			nexusMenu.optionLeadingIconIndent = 0.0f;
		}
		{
			std::lock_guard lock(g_MainMenuIconMutex);
			g_ShowMainMenuIcons = inMainMenu;
			g_MainMenuIcons = std::move(frameMainMenuIcons);
		}
		nexusMenu.SetOverlayMainMenuIconsActive(inMainMenu);
		nexusMenu.SetOverlayRootTabsActive(showRootTabs);

        const bool searchPage = nexusMenu.CurrentMenu("nexus_search");
        const bool favoritesPage = nexusMenu.CurrentMenu("nexus_favorites");
        if (searchPage || favoritesPage)
        {
            g_CurrentNavigationPath = searchPage ? "Search" : "Favorites";
            nexusMenu.Title(" ");
            if (searchPage && nexusMenu.Option(g_SearchQuery.empty() ? "Enter search" : "Search: " + g_SearchQuery))
            {
                MISC::DISPLAY_ONSCREEN_KEYBOARD(1, "FMMC_KEY_TIP8", "", g_SearchQuery.c_str(), "", "", "", 64);
                g_SearchEditing = true;
            }

            bool found = false;
            for (size_t i = 0; i < submenus.size(); ++i)
            {
                const auto& sub = submenus[i];
                for (size_t c = 0; c < sub->m_Categories.size(); ++c)
                {
                    const auto& category = sub->m_Categories[c];
                    const auto parent = "sub_" + std::to_string(i) + "_c" + std::to_string(c);
                    RenderFilteredItems(category->GetItems(), parent, sub->m_Name + " / " + category->m_Name + " / ", favoritesPage, found);
                }
            }
            if (!found)
                nexusMenu.Option(favoritesPage ? "No favorites yet" : "No matching options");
        }

		for (size_t i = 0; i < submenus.size(); ++i)
		{
			auto& sub = submenus[i];
			std::string subId = "sub_" + std::to_string(i);

			if (nexusMenu.CurrentMenu(subId))
			{
				nexusMenu.Title(sub->m_Name);
				g_CurrentNavigationPath = "Home > " + sub->m_Name;
				for (size_t c = 0; c < sub->m_Categories.size(); ++c)
				{
					std::string catId = subId + "_c" + std::to_string(c);
					nexusMenu.MenuOption(sub->m_Categories[c]->m_Name, catId);
				}
			}

			{
				for (size_t c = 0; c < sub->m_Categories.size(); ++c)
				{
					auto& cat = sub->m_Categories[c];
					std::string catId = subId + "_c" + std::to_string(c);

					bool isSpawner = (sub->m_Name == "Vehicle" && cat->m_Name == "Spawner");
					bool isSavedVeh = (sub->m_Name == "Vehicle" && cat->m_Name == "Saved Vehicles");
					const bool isNexusCustomization = sub->m_Name == "Settings" && cat->m_Name == "Customize";

					if (sub->m_Name == "Self" && cat->m_Name == "Weapons") { RenderNativeKaxusWeapons(catId); continue; }
					if (sub->m_Name == "Self" && cat->m_Name == "Outfit") { RenderNativeKaxusOutfit(catId); continue; }
					if (sub->m_Name == "Vehicle" && cat->m_Name == "Editor") { RenderNativeKaxusEditor(catId); continue; }
					if (sub->m_Name == "Recovery" && cat->m_Name == "Money") { RenderNativeKaxusMoney(catId); continue; }

					if (nexusMenu.CurrentMenu(catId))
					{
						if (isNexusCustomization)
							RenderNativeNexusCustomization(catId);
						else
						{
							nexusMenu.Title(cat->m_Name);
							g_CurrentNavigationPath = "Home > " + sub->m_Name + " > " + cat->m_Name;
						}
						if (isNexusCustomization)
							{}
						else if (isSpawner)
							RenderNativeSpawnerMain(catId);
						else if (isSavedVeh)
							RenderNativeSavedVehiclesMain(catId);
						else
							RenderItems(cat->GetItems(), catId, cat->m_Name);
					}

					if (isSpawner)
						RenderNativeSpawnerSubmenus(catId);
					else if (isSavedVeh)
						RenderNativeSavedVehiclesSubmenus(catId);
					else if (isNexusCustomization)
						{}
					else
						RenderContainerSubmenus(cat->GetItems(), catId, cat->m_Name);
				}
			}
		}


		nexusMenu.showFavoriteShortcut = !g_SelectedItem.empty();
		nexusMenu.selectedIsFavorite = nexusMenu.showFavoriteShortcut && g_Favorites.contains(g_SelectedItem);
		nexusMenu.EndMenu();
		nexusMenu.PublishOverlayFrame(g_SafeZoneSize);
		SaveNexusUiSettingsIfChanged(false);

	}


	static void RenderNexusAdvancedPanel(const ImVec2& nativePanelMax)
	{
		static bool navFlagsOverridden = false;
		static ImGuiConfigFlags previousNavFlags = ImGuiConfigFlags_None;
		auto& io = ImGui::GetIO();
		if (!g_AdvancedPanelOpen.load(std::memory_order_acquire))
		{
			if (navFlagsOverridden)
			{
				constexpr ImGuiConfigFlags navFlags = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
				io.ConfigFlags = (io.ConfigFlags & ~navFlags) | previousNavFlags;
				navFlagsOverridden = false;
			}
			return;
		}

		std::shared_ptr<UIItem> item;
		std::string title;
		{
			std::lock_guard lock(g_AdvancedPanelMutex);
			item = g_AdvancedPanelItem;
			title = g_AdvancedPanelTitle;
		}
		if (!item) { CloseAdvancedPanel(); return; }

		constexpr ImGuiConfigFlags navFlags = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
		if (!navFlagsOverridden)
		{
			previousNavFlags = io.ConfigFlags & navFlags;
			io.ConfigFlags |= navFlags;
			navFlagsOverridden = true;
		}
		io.AddKeyEvent(ImGuiKey_GamepadDpadUp, g_AdvancedUp.load(std::memory_order_relaxed));
		io.AddKeyEvent(ImGuiKey_GamepadDpadDown, g_AdvancedDown.load(std::memory_order_relaxed));
		io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, g_AdvancedLeft.load(std::memory_order_relaxed));
		io.AddKeyEvent(ImGuiKey_GamepadDpadRight, g_AdvancedRight.load(std::memory_order_relaxed));
		io.AddKeyEvent(ImGuiKey_GamepadFaceDown, g_AdvancedAccept.load(std::memory_order_relaxed));

		const ImVec2 display = io.DisplaySize;
		const float rightSpace = display.x - nativePanelMax.x - 18.0f;
		const bool beside = rightSpace >= 430.0f;
		const float width = beside ? rightSpace : std::min(760.0f, display.x - 40.0f);
		const ImVec2 position = beside ? ImVec2(nativePanelMax.x + 10.0f, 20.0f)
			: ImVec2((display.x - width) * 0.5f, 20.0f);
		ImGui::SetNextWindowPos(position, ImGuiCond_Always);
		ImGui::SetNextWindowSize(ImVec2(width, std::max(360.0f, display.y - 40.0f)), ImGuiCond_Always);
		ImGui::SetNextWindowFocus();
		const ImVec4 accent = g_ThemeSettings.NexusAccentColor;
		ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.025f, 0.028f, 0.038f, 0.97f));
		ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(accent.x * 0.28f, accent.y * 0.28f, accent.z * 0.28f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(accent.x * 0.55f, accent.y * 0.55f, accent.z * 0.55f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(accent.x, accent.y, accent.z, 0.72f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
		bool open = true;
		const std::string windowTitle = Localization::Translate(title) + "###NexusAdvancedPanel";
		if (ImGui::Begin(windowTitle.c_str(), &open,
			ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::TextDisabled("%s", Localization::Translate("Controller: D-pad to navigate, A to select, B to return to Nexus.").c_str());
			ImGui::Separator();
			ImGui::PushID(item.get());
			item->Draw();
			ImGui::PopID();
		}
		ImGui::End();
		ImGui::PopStyleVar(2);
		ImGui::PopStyleColor(4);
		if (!open || ImGui::IsKeyPressed(ImGuiKey_Escape)) CloseAdvancedPanel();
	}

	// Called from the RENDER THREAD (DrawImpl) to draw ImGui overlay on the NativeMenu title bar
	void RenderNexusTitleOverlay()
	{
		if (!g_NexusMenuOpen)
		{
			RenderNexusAdvancedPanel(ImVec2{});
			return;
		}

		auto* drawList = ImGui::GetBackgroundDrawList();
		auto displaySize = ImGui::GetIO().DisplaySize;
		const auto layout = nexusMenu.GetOverlayFrame();
		if (layout.frameId == 0)
			return;

		float menuLeft = layout.menuX - layout.menuWidth / 2.0f;
		float menuTop = layout.menuY;
		float menuW = layout.menuWidth;
		float titleH = layout.titleHeight;
		const float safeOffset = (1.0f - layout.safeZoneSize) * 0.5f;

		// Convert NativeMenu normalized coords to screen pixels (with safe zone)
		float pixelX = (menuLeft + safeOffset) * displaySize.x;
		float pixelY = (menuTop + safeOffset) * displaySize.y;
		float pixelW = menuW * displaySize.x;
		float pixelH = titleH * displaySize.y;

        const ImVec2 titleMin(pixelX, pixelY);
        const ImVec2 titleMax(pixelX + pixelW, pixelY + pixelH);
		const float headerOpacity = std::clamp(g_ThemeSettings.NexusHeaderOpacity, 0.0f, 1.0f);
		const int headerAlpha = static_cast<int>(headerOpacity * 255.0f);
		const ImU32 accentColor = ImGui::ColorConvertFloat4ToU32(g_ThemeSettings.NexusAccentColor);
		const ImU32 accentDark = IM_COL32(
			static_cast<int>(g_ThemeSettings.NexusAccentColor.x * 70.0f),
			static_cast<int>(g_ThemeSettings.NexusAccentColor.y * 70.0f),
			static_cast<int>(g_ThemeSettings.NexusAccentColor.z * 70.0f), headerAlpha);
		drawList->AddRectFilled(titleMin, titleMax, IM_COL32(12, 12, 16, headerAlpha));
        drawList->PushClipRect(titleMin, titleMax, true);
		const float tabScale = std::clamp(g_ThemeSettings.NexusTabScale, 0.85f, 1.45f);
        const float breadcrumbHeight = layout.showRootTabs
			? std::clamp(32.0f * tabScale, 30.0f, 44.0f)
			: 26.0f;
        const float bottom = std::max(titleMin.y, titleMax.y - breadcrumbHeight);
		const ImVec2 artMax(titleMax.x, bottom);
		if (g_ThemeSettings.NexusHeaderMode == 2)
			drawList->AddRectFilledMultiColor(titleMin, artMax, accentDark,
				IM_COL32(12, 12, 16, headerAlpha), IM_COL32(12, 12, 16, headerAlpha), accentDark);
		else if (g_ThemeSettings.NexusHeaderMode == 1)
		{
			// A custom image is always rendered untouched. Official color synchronization
			// deliberately does not leak into user-provided backgrounds.
			DrawSidebarLogo(drawList, titleMin, artMax, headerOpacity * 0.55f);
			TryLoadBackgroundFromDocuments();
			DrawBackgroundImage(drawList, titleMin, ImVec2(titleMax.x - titleMin.x, bottom - titleMin.y), headerOpacity);
		}
		else if (g_ThemeSettings.NexusHeaderMode == 0)
			DrawSidebarLogo(drawList, titleMin, artMax, headerOpacity,
				g_ThemeSettings.NexusOfficialBackgroundColorized
					? g_ThemeSettings.NexusOfficialBackgroundColor
					: ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

		drawList->AddRectFilled(ImVec2(titleMin.x, bottom), titleMax,
			IM_COL32(0, 0, 0, static_cast<int>(165.0f * headerOpacity)));
		ImFont* headerFont = Menu::Font::g_SelectedFontIndex > 0 ? Menu::Font::GetActiveFont() : Menu::Font::g_SidebarFont;
		if (layout.showRootTabs)
		{
			const int activeTab = g_RootTab.load();
			// The selected category grows into the primary position. Widths are animated
			// on the render thread so controller navigation stays fluid and deterministic.
			static std::array<float, 4> tabWeights{1.55f, 1.0f, 1.0f, 1.0f};
			const float animation = 1.0f - std::exp(-ImGui::GetIO().DeltaTime * 11.0f);
			float totalWeight = 0.0f;
			for (size_t tab = 0; tab < tabWeights.size(); ++tab)
			{
				const float target = static_cast<int>(tab) == activeTab ? 1.55f : 1.0f;
				tabWeights[tab] += (target - tabWeights[tab]) * animation;
				totalWeight += tabWeights[tab];
			}
			float cursorX = titleMin.x;
			for (size_t tab = 0; tab < g_RootTabNames.size(); ++tab)
			{
				const float tabWidth = pixelW * tabWeights[tab] / totalWeight;
				const float x0 = cursorX;
				const float x1 = tab + 1 == g_RootTabNames.size() ? titleMax.x : x0 + tabWidth;
				if (static_cast<int>(tab) == activeTab)
				{
					drawList->AddRectFilled(ImVec2(x0, bottom), ImVec2(x1, titleMax.y),
						(accentColor & 0x00FFFFFFu) | (190u << IM_COL32_A_SHIFT));
					drawList->AddRectFilled(ImVec2(x0, titleMax.y - 3.0f), ImVec2(x1, titleMax.y), accentColor);
				}
				else if (tab > 0)
					drawList->AddLine(ImVec2(x0, bottom + 7.0f), ImVec2(x0, titleMax.y - 7.0f), IM_COL32(255, 255, 255, 18));
				const auto tabLabel = Localization::Translate(g_RootTabNames[tab]);
				const float fontSize = std::clamp(14.5f * tabScale
					* (static_cast<int>(tab) == activeTab ? 1.08f : 1.0f), 13.0f, 20.0f);
				const ImU32 contentColor = static_cast<int>(tab) == activeTab
					? IM_COL32(255, 255, 255, 255) : IM_COL32(170, 170, 180, 255);
				const int contentMode = std::clamp(g_ThemeSettings.NexusTabContentMode, 0, 2);
				const bool showText = contentMode != 2 || !Menu::Font::g_AwesomeFont;
				const bool showIcon = contentMode != 1 && Menu::Font::g_AwesomeFont;
				const float iconSize = fontSize * 0.92f;
				const char* icon = g_RootTabIcons[tab].data();
				const ImVec2 labelSize = showText
					? headerFont->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, tabLabel.c_str()) : ImVec2{};
				const ImVec2 iconTextSize = showIcon
					? Menu::Font::g_AwesomeFont->CalcTextSizeA(iconSize, FLT_MAX, 0.0f, icon) : ImVec2{};
				const float gap = showText && showIcon ? 7.0f : 0.0f;
				const float contentWidth = labelSize.x + iconTextSize.x + gap;
				float contentX = x0 + (tabWidth - contentWidth) * 0.5f;
				if (showIcon)
				{
					drawList->AddText(Menu::Font::g_AwesomeFont, iconSize,
						ImVec2(contentX, bottom + (breadcrumbHeight - iconTextSize.y) * 0.5f), contentColor, icon);
					contentX += iconTextSize.x + gap;
				}
				if (showText)
					drawList->AddText(headerFont, fontSize,
						ImVec2(contentX, bottom + (breadcrumbHeight - labelSize.y) * 0.5f), contentColor, tabLabel.c_str());
				cursorX = x1;
			}
		}
		else
		{
			const auto translatedPath = Localization::TranslatePath(g_CurrentNavigationPath);
			const float fontSize = 13.0f;
			drawList->AddText(headerFont, fontSize,
				ImVec2(pixelX + 10.0f, bottom + (breadcrumbHeight - fontSize) * 0.5f),
				IM_COL32(220, 220, 226, 255), translatedPath.c_str());
		}
        drawList->PopClipRect();

		// Draw the same white Font Awesome glyphs used by the ClickGUI, inside each native option row.
		std::vector<std::string> mainMenuIcons;
		bool showMainMenuIcons = false;
		{
			std::lock_guard lock(g_MainMenuIconMutex);
			showMainMenuIcons = g_ShowMainMenuIcons;
			mainMenuIcons = g_MainMenuIcons;
		}
		const float labelLeftPx = (menuLeft + layout.menuTextMargin + layout.optionContentOffset + safeOffset) * displaySize.x;
		if (layout.showMainMenuIcons && showMainMenuIcons && Menu::Font::g_AwesomeFont && !mainMenuIcons.empty())
		{
			const float optionHeightPx = layout.optionHeight * displaySize.y;
			const float firstOptionTopPx = (menuTop + titleH + layout.optionHeight + safeOffset) * displaySize.y;
			const float iconSize = std::clamp(optionHeightPx * 0.40f, 11.0f, 15.0f);
			const float iconColumnPx = layout.optionLeadingIconIndent * displaySize.x;
			const int currentOption = layout.currentOption;
			const int firstVisible = currentOption > layout.maxDisplay
				? currentOption - layout.maxDisplay + 1 : 1;

			for (size_t index = 0; index < mainMenuIcons.size(); ++index)
			{
				const int optionIndex = static_cast<int>(index) + 1;
				if (optionIndex < firstVisible || optionIndex >= firstVisible + layout.maxDisplay)
					continue;
				const auto& icon = mainMenuIcons[index];
				if (icon.empty())
					continue;
				const int row = optionIndex - firstVisible;
				const ImVec2 iconTextSize = Menu::Font::g_AwesomeFont->CalcTextSizeA(iconSize, FLT_MAX, 0.0f, icon.c_str());
				const float iconX = labelLeftPx + std::max(3.0f, (iconColumnPx - iconTextSize.x) * 0.5f);
				const ImVec2 iconPos(iconX, firstOptionTopPx + row * optionHeightPx
					+ (optionHeightPx - iconTextSize.y) * 0.5f);
				drawList->AddText(Menu::Font::g_AwesomeFont, iconSize, iconPos,
					IM_COL32(245, 245, 248, 255), icon.c_str());
			}
		}

		// Contextual help glyph — Y comes from the script-thread layout snapshot (no cross-thread drift).
		if (Menu::Font::g_AwesomeFont && layout.optionCount > 0 && layout.helpIconCenterY > 0.f)
		{
			const char* helpGlyph = "\xef\x81\x9a"; // fa-info-circle
			switch (nexusMenu.GetSelectedHelpIcon())
			{
			case NativeMenu::Menu::HelpIcon::Folder: helpGlyph = "\xef\x81\xbc"; break; // fa-folder-open
			case NativeMenu::Menu::HelpIcon::Toggle: helpGlyph = "\xef\x88\x85"; break; // fa-toggle-on
			case NativeMenu::Menu::HelpIcon::Slider: helpGlyph = "\xef\x87\x9e"; break; // fa-sliders
			case NativeMenu::Menu::HelpIcon::Choice: helpGlyph = "\xef\x83\x8a"; break; // fa-list-ul
			case NativeMenu::Menu::HelpIcon::Action: helpGlyph = "\xef\x83\xa7"; break; // fa-bolt
			case NativeMenu::Menu::HelpIcon::Editor: helpGlyph = "\xef\x81\x84"; break; // fa-edit
			default: break;
			}

			const float iconSize = std::clamp(layout.optionHeight * displaySize.y * 0.38f, 11.0f, 14.0f);
			const ImVec2 glyphSize = Menu::Font::g_AwesomeFont->CalcTextSizeA(iconSize, FLT_MAX, 0.0f, helpGlyph);
			const float helpColumnPx = layout.helpTextIconIndent * displaySize.x;
			const float glyphX = labelLeftPx + std::max(3.0f, (helpColumnPx - glyphSize.x) * 0.5f);
			const float glyphCenterPx = (layout.helpIconCenterY + safeOffset) * displaySize.y;
			const ImVec2 glyphPosition(glyphX, glyphCenterPx - glyphSize.y * 0.5f);
			drawList->AddText(Menu::Font::g_AwesomeFont, iconSize, glyphPosition,
				IM_COL32(245, 245, 248, 255), helpGlyph);
		}
        if (g_InSpawnerVehicleList)
            Submenus::DrawVehiclePreviewBox();
		if (g_InSavedVehicleDetail)
			Submenus::DrawSavedVehiclePreviewBox();
		RenderNexusAdvancedPanel(titleMax);
    }

	bool IsNexusMenuOpen()
	{
		return g_NexusMenuOpen.load(std::memory_order_relaxed);
	}
}
