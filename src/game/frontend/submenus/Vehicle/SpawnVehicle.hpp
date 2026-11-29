#pragma once
#include "core/frontend/manager/Category.hpp"
#include "game/frontend/items/Items.hpp"
#include <map>
#include <vector>
#include <utility>
#include <cstddef>
#include <cstdint>

namespace Nexus::Submenus
{
	using VehicleHash = std::uint64_t;

	// Fixed C-ABI record copied by KaxusMenu.dll. `name` only has to remain
	// valid for the duration of SetSpawnerVehicles; the menu owns its copy.
	struct VehicleCatalogWire
	{
		VehicleHash hash;
		std::uint32_t label;
		std::uint8_t classIndex;
		std::uint8_t reserved[3];
		const char* name;
	};
	static_assert(sizeof(VehicleCatalogWire) == 24, "Victory/Kaxus vehicle catalog ABI changed");

	std::shared_ptr<Category> BuildSpawnVehicleMenu();

	// Nexus UI native-menu accessors
	bool AreSpawnerVehiclesLoaded();
	void SetSpawnerVehicles(const VehicleCatalogWire* vehicles, std::size_t count);
	const std::map<int, std::vector<std::pair<VehicleHash, std::string>>>& GetSpawnerVehiclesByClass();
	std::string GetSpawnerVehicleClassName(int classIndex);
	void DrawVehicleCatalogBrowser();
	void SpawnVehicleByHash(VehicleHash hash);
	bool TakePendingVehicleSpawn(VehicleHash& hash);
	void DeleteCurrentVehicle();

	// 3D vehicle preview (shared between Click UI and Nexus UI)
	void StartVehiclePreview(VehicleHash hash);
	void StopVehiclePreview();
	void DrawVehiclePreviewBox();
	VehicleHash GetCurrentPreviewHash();
	bool IsVehiclePreviewActive();
}
