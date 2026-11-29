#pragma once

#include <string>
#include <vector>

namespace Nexus
{
	struct PresetTeleportLocation
	{
		std::string name;
		float x{};
		float y{};
		float z{};
	};

	struct PresetTeleportCategory
	{
		std::string name;
		std::vector<PresetTeleportLocation> locations;
	};

	const std::vector<PresetTeleportCategory>& GetPresetTeleportCategories();
}