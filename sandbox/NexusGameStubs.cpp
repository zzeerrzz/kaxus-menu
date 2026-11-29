// GTA V parts of NexusV2 that Nexus.cpp calls: personal and saved vehicles, the
// vehicle spawner, Ammu-Nation, HUD pages. None of
// them exists for GTA VI yet, so here they do nothing and show nothing: the Nexus
// UI only reaches them for submenus named as in NexusV2 ("Vehicle" > "Spawner"...).
// GUI is the one real piece: its open state is the menu's.
#include "core/backend/ScriptMgr.hpp"
#include "KaxusFeatures.hpp"
#include <mutex>
#include <optional>
#include "game/backend/PersonalVehicles.hpp"
#include "game/backend/PresetTeleports.hpp"
#include "game/backend/SavedLocations.hpp"
#include "game/backend/Self.hpp"
#include "game/frontend/GUI.hpp"
#include "game/frontend/native/NativeMenuInput.hpp"
#include "game/frontend/submenus/Self/SelfNative.hpp"
#include "game/frontend/submenus/Vehicle/SavedVehicles.hpp"
#include "game/frontend/submenus/Vehicle/SpawnVehicle.hpp"
#include "game/frontend/submenus/WorldNative.hpp"
#include "game/gta/Entity.hpp"
#include "game/gta/Ped.hpp"
#include "game/gta/ScriptGlobal.hpp"
#include "game/gta/Vehicle.hpp"
#include "game/gta/VehicleModel.hpp"
#include <imgui.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <unordered_map>

namespace Nexus
{
	GUI::GUI() { m_IsOpen = true; }
	GUI::~GUI() = default;
	void GUI::ToggleMouse() {}

	Self::Self() = default;

	Script::~Script() = default;
	void ScriptMgr::DestroyImpl() {}
	void ScriptMgr::YieldImpl(std::optional<std::chrono::high_resolution_clock::duration>) {}

	void* ScriptGlobal::Get() const { return nullptr; }

	void Entity::PopulateHandle() {}
	bool Entity::IsValid() const { return false; }
	rage::fvector3 Entity::GetPosition() { return {}; }
	float Entity::GetHeading() { return 0.0f; }
	void Entity::SetHeading(float) {}
	void Ped::SetInVehicle(Vehicle, int) {}
	void Ped::TeleportTo(const rage::fvector3&) {}
	std::string Vehicle::GetFullName() { return {}; }
	Vector3 Vehicle::GetSpawnLocRelToPed(int, joaat_t) { return {}; }

	void PersonalVehicles::UpdateImpl() {}
	bool PersonalVehicles::PersonalVehicle::Request(bool) { return false; }
	Vehicle PersonalVehicles::PersonalVehicle::Clone(rage::fvector3, float) { return Vehicle(0); }
	std::string PersonalVehicles::PersonalVehicle::GetGarage() { return {}; }
	std::string PersonalVehicles::PersonalVehicle::GetName() { return m_Name; }
	std::string PersonalVehicles::PersonalVehicle::GetPlate() { return m_Plate; }
	joaat_t PersonalVehicles::PersonalVehicle::GetModel() const { return m_Model; }

	bool SavedLocations::SaveNewLocationImpl(const std::string&, SavedLocation) { return false; }
	bool SavedLocations::DeleteSavedLocationImpl(const std::string&, const std::string&) { return false; }
	SavedLocation* SavedLocations::GetSavedLocationByNameImpl(std::string) { return nullptr; }

	const std::vector<PresetTeleportCategory>& GetPresetTeleportCategories()
	{
		static const std::vector<PresetTeleportCategory> none;
		return none;
	}

	const char* VehicleModel::GetModSlotName(Hash, int, int) { return ""; }
	std::string VehicleModel::GetModName(Hash, int, int, int, int) { return {}; }

	namespace NativeMenuUi
	{
		bool UpdateNativeTextInput() { return false; }
		void BeginNativeTextInput(std::string_view, int, std::function<void(std::string)>) {}
	}
}

namespace Nexus::Submenus
{
	namespace SelfNative
	{
		void RenderAmmuNationMain(NativeMenu::Menu&, const std::string&, std::string&) {}
		void RenderAmmuNationSubmenus(NativeMenu::Menu&, const std::string&, std::string&) {}
		void RenderPlayerModelMain(NativeMenu::Menu&, const std::string&, std::string&) {}
		void RenderPlayerModelSubmenus(NativeMenu::Menu&, const std::string&, std::string&) {}
	}
	namespace WorldNative
	{
		void RenderHudHotkeys(NativeMenu::Menu&, std::string&) {}
		void RenderHudInfoWindow(NativeMenu::Menu&, std::string&) {}
		void RenderHudModifiers(NativeMenu::Menu&, std::string&) {}
	}

	namespace
	{
		std::map<int, std::vector<std::pair<VehicleHash, std::string>>> g_SpawnerVehicles;
		std::unordered_map<VehicleHash, std::pair<int, std::string>> g_SpawnerLookup;
		std::atomic<bool> g_SpawnerLoaded{false};
		std::atomic<VehicleHash> g_PendingSpawn{0};
		VehicleHash g_PreviewHash = 0;
		VehicleHash g_ClickSelection = 0;
		// A newer catalog from Victory (real names), swapped in on the render thread.
		std::mutex g_PendingCatalogLock;
		std::optional<std::pair<std::map<int, std::vector<std::pair<VehicleHash, std::string>>>,
			std::unordered_map<VehicleHash, std::pair<int, std::string>>>> g_PendingCatalog;

		void ApplyPendingCatalog()
		{
			std::lock_guard lock(g_PendingCatalogLock);
			if (!g_PendingCatalog)
				return;
			g_SpawnerVehicles = std::move(g_PendingCatalog->first);
			g_SpawnerLookup = std::move(g_PendingCatalog->second);
			g_PendingCatalog.reset();
			g_SpawnerLoaded.store(true, std::memory_order_release);
		}

		struct PreviewPoint { float x, y, z; };

		std::string Lower(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return text;
		}

		ImVec2 ProjectPreview(const PreviewPoint& point, const ImVec2& centre, float yaw, float pitch, float zoom)
		{
			const float cy = std::cos(yaw), sy = std::sin(yaw);
			const float cp = std::cos(pitch), sp = std::sin(pitch);
			const float rx = point.x * cy - point.y * sy;
			const float ry = point.x * sy + point.y * cy;
			const float rz = point.z * cp - ry * sp;
			const float depth = 5.4f + point.z * sp + ry * cp;
			const float scale = zoom / std::max(2.0f, depth);
			return {centre.x + rx * scale, centre.y - rz * scale};
		}

		void DrawPreviewCuboid(ImDrawList* draw, const ImVec2& centre, float yaw, float pitch, float zoom,
			PreviewPoint low, PreviewPoint high, ImU32 colour)
		{
			const std::array<PreviewPoint, 8> points{{
				{low.x, low.y, low.z}, {high.x, low.y, low.z}, {high.x, high.y, low.z}, {low.x, high.y, low.z},
				{low.x, low.y, high.z}, {high.x, low.y, high.z}, {high.x, high.y, high.z}, {low.x, high.y, high.z}}};
			std::array<ImVec2, 8> projected{};
			for (std::size_t i = 0; i < points.size(); ++i)
				projected[i] = ProjectPreview(points[i], centre, yaw, pitch, zoom);
			constexpr int edges[][2]{{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
			for (const auto& edge : edges)
				draw->AddLine(projected[edge[0]], projected[edge[1]], colour, 2.0f);
		}
	}

	bool AreSpawnerVehiclesLoaded() { return g_SpawnerLoaded.load(std::memory_order_acquire); }

	void SetSpawnerVehicles(const VehicleCatalogWire* vehicles, std::size_t count)
	{
		if (!vehicles || count == 0)
			return;
		std::map<int, std::vector<std::pair<VehicleHash, std::string>>> classes;
		std::unordered_map<VehicleHash, std::pair<int, std::string>> lookup;
		for (std::size_t i = 0; i < count; ++i)
		{
			const auto& source = vehicles[i];
			if (!source.hash)
				continue;
			std::string name = source.name && *source.name ? source.name : "Vehicle " + std::to_string(i + 1);
			classes[source.classIndex].emplace_back(source.hash, name);
			lookup.emplace(source.hash, std::pair<int, std::string>{source.classIndex, std::move(name)});
		}
		for (auto& [_, entries] : classes)
			std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
		// Victory sends a first catalog early, then the one with the game's names: the latest wins.
		std::lock_guard lock(g_PendingCatalogLock);
		g_PendingCatalog.emplace(std::move(classes), std::move(lookup));
		g_SpawnerLoaded.store(true, std::memory_order_release);
	}

	const std::map<int, std::vector<std::pair<VehicleHash, std::string>>>& GetSpawnerVehiclesByClass()
	{
		ApplyPendingCatalog();
		return g_SpawnerVehicles;
	}

	std::string GetSpawnerVehicleClassName(int classIndex)
	{
		static constexpr std::array<const char*, 23> names{
			"Compacts", "Sedans", "SUVs", "Coupes", "Muscle", "Sports Classics", "Sports", "Super",
			"Motorcycles", "Off-road", "Industrial", "Utility", "Vans", "Cycles", "Boats", "Helicopters",
			"Planes", "Service", "Emergency", "Military", "Commercial", "Trains", "Open Wheel"};
		if (classIndex >= 0 && classIndex < static_cast<int>(names.size()))
			return names[classIndex];
		return "Class " + std::to_string(classIndex);
	}

	VehicleHash GetCurrentPreviewHash() { return g_PreviewHash; }
	// The preview is the real vehicle, see-through and turning in front of the player (Victory,
	// mods/actions.rs): a new one replaces the last, and it goes when the preview stops.
	void StartVehiclePreview(VehicleHash hash)
	{
		if (!hash || hash == g_PreviewHash)
			return;
		g_PreviewHash = hash;
		Kaxus::Push(Kaxus::CommandKind::PreviewSet, 0, hash);
	}
	void StopVehiclePreview()
	{
		if (!g_PreviewHash)
			return;
		g_PreviewHash = 0;
		Kaxus::Push(Kaxus::CommandKind::PreviewClear);
	}
	bool IsVehiclePreviewActive() { return g_PreviewHash != 0; }

	void DrawVehiclePreviewBox()
	{
		if (!g_PreviewHash || ImGui::GetCurrentContext() == nullptr)
			return;
		const auto found = g_SpawnerLookup.find(g_PreviewHash);
		const int vehicleClass = found == g_SpawnerLookup.end() ? -1 : found->second.first;
		const std::string name = found == g_SpawnerLookup.end() ? "Unknown vehicle" : found->second.second;
		const ImVec2 display = ImGui::GetIO().DisplaySize;
		ImGui::SetNextWindowPos({display.x - 390.0f, 90.0f}, ImGuiCond_Always);
		ImGui::SetNextWindowSize({360.0f, 0.0f}, ImGuiCond_Always);
		ImGui::SetNextWindowBgAlpha(0.90f);
		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize
			| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_AlwaysAutoResize;
		if (ImGui::Begin("Vehicle Preview##KaxusVehicles", nullptr, flags))
		{
			ImGui::TextUnformatted(name.c_str());
			ImGui::TextDisabled("%s  |  0x%016llX", GetSpawnerVehicleClassName(vehicleClass).c_str(),
				static_cast<unsigned long long>(g_PreviewHash));
			ImGui::TextDisabled("Shown in front of you, see-through and turning.");
			ImGui::TextDisabled("Enter / double-click / Spawn to make it for real.");
		}
		ImGui::End();
	}

	void DrawVehicleCatalogBrowser()
	{
		ApplyPendingCatalog();
		if (!AreSpawnerVehiclesLoaded())
		{
			ImGui::TextDisabled("Loading the GTA VI vehicle registry...");
			return;
		}
		static char search[96]{};
		static int classFilter = -1;
		ImGui::SetNextItemWidth(-1.0f);
		ImGui::InputTextWithHint("##vehicle-search", "Search vehicles, makes, hashes or classes...", search, sizeof(search));
		const std::string classLabel = classFilter < 0 ? "All classes" : GetSpawnerVehicleClassName(classFilter);
		ImGui::SetNextItemWidth(-1.0f);
		if (ImGui::BeginCombo("##vehicle-class", classLabel.c_str()))
		{
			if (ImGui::Selectable("All classes", classFilter < 0)) classFilter = -1;
			for (const auto& [classIndex, entries] : g_SpawnerVehicles)
			{
				const std::string option = GetSpawnerVehicleClassName(classIndex) + " (" + std::to_string(entries.size()) + ")";
				if (ImGui::Selectable(option.c_str(), classFilter == classIndex)) classFilter = classIndex;
			}
			ImGui::EndCombo();
		}
		const std::string query = Lower(search);
		ImGui::BeginChild("##vehicle-results", {0.0f, 360.0f}, ImGuiChildFlags_Borders);
		for (const auto& [classIndex, entries] : g_SpawnerVehicles)
		{
			if (classFilter >= 0 && classFilter != classIndex) continue;
			for (const auto& [hash, name] : entries)
			{
				char hashText[24]{};
				std::snprintf(hashText, sizeof(hashText), "%016llx", static_cast<unsigned long long>(hash));
				if (!query.empty() && Lower(name).find(query) == std::string::npos
					&& std::string(hashText).find(query) == std::string::npos
					&& Lower(GetSpawnerVehicleClassName(classIndex)).find(query) == std::string::npos)
					continue;
				const std::string row = name + "##" + hashText;
				if (ImGui::Selectable(row.c_str(), g_ClickSelection == hash, ImGuiSelectableFlags_AllowDoubleClick))
				{
					g_ClickSelection = hash;
					StartVehiclePreview(hash);
					if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) SpawnVehicleByHash(hash);
				}
			}
		}
		ImGui::EndChild();
		ImGui::BeginDisabled(g_ClickSelection == 0);
		if (ImGui::Button("Spawn selected vehicle", {-1.0f, 38.0f})) SpawnVehicleByHash(g_ClickSelection);
		ImGui::EndDisabled();
		DrawVehiclePreviewBox();
	}

	void SpawnVehicleByHash(VehicleHash hash)
	{
		if (hash)
			g_PendingSpawn.store(hash, std::memory_order_release);
	}

	bool TakePendingVehicleSpawn(VehicleHash& hash)
	{
		hash = g_PendingSpawn.exchange(0, std::memory_order_acq_rel);
		return hash != 0;
	}
	void DeleteCurrentVehicle() {}

	const std::string& GetSavedVehicleFolder()
	{
		static const std::string root;
		return root;
	}
	const std::vector<std::string>& GetSavedVehicleFolders()
	{
		static const std::vector<std::string> none;
		return none;
	}
	const std::vector<SavedVehicleInfo>& GetSavedVehicleEntriesForFolder(const std::string&)
	{
		static const std::vector<SavedVehicleInfo> none;
		return none;
	}
	void SetSavedVehicleFolder(const std::string&) {}
	void RefreshSavedVehicleList() {}
	void InvalidateSavedVehicleCache() {}
	void SaveCurrentVehicleAs(const std::string&) {}
	void SpawnSavedVehicle(const std::string&, bool) {}
	void DeleteSavedVehicle(const std::string&) {}
	void StartSavedVehiclePreview(joaat_t, const std::string&) {}
	void StopSavedVehiclePreview() {}
	void DrawSavedVehiclePreviewBox() {}
}

// menumemutils.cpp looks for GTA V's script headers in the process to find the
// "recording" global; there is no GTA V here. 0: no such global.
#include "GTAVMenuBase/menumemutils.hpp"
namespace NativeMenu
{
	uint16_t FindRecordGlobal() { return 0; }
}
