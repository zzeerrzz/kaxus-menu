#pragma once
#include "core/frontend/manager/Category.hpp"
#include "game/frontend/items/Items.hpp"
#include <string>
#include <vector>

namespace Nexus::Submenus
{
	std::shared_ptr<Category> BuildSavedVehiclesMenu();

	struct SavedVehicleInfo
	{
		std::string fileName;
		std::string displayName;
		uint32_t modelHash;
	};

	void RefreshSavedVehicleList();
	bool IsSavedVehicleListReady();
	const std::string& GetSavedVehicleFolder();
	void SetSavedVehicleFolder(const std::string& folder);
	const std::vector<std::string>& GetSavedVehicleFolders();
	const std::vector<SavedVehicleInfo>& GetSavedVehicleEntries();
	void SpawnSavedVehicle(const std::string& fileName, bool spawnInside);
	void DeleteSavedVehicle(const std::string& fileName);
	void SaveCurrentVehicleAs(const std::string& name);
	const std::vector<SavedVehicleInfo>& GetSavedVehicleEntriesForFolder(const std::string& folder);
	void InvalidateSavedVehicleCache();
	void StartSavedVehiclePreview(uint32_t hash, const std::string& fileName);
	void StopSavedVehiclePreview();
	void DrawSavedVehiclePreviewBox();
	bool IsSavedVehiclePreviewActive();
}
