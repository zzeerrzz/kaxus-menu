#pragma once
// Kaxus keeps its settings in Documents\Kaxus, apart from NexusV2's
// Documents\Nexus (the GTA V menu). A file not there yet starts as a copy of
// NexusV2's, so the look worked on there carries over.
#include <ShlObj.h>
#include <filesystem>
#include <system_error>

namespace Kaxus
{
	inline std::filesystem::path SettingsFile(const char* name)
	{
		char documents[MAX_PATH]{};
		if (FAILED(SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, documents)))
			return std::filesystem::path("Kaxus") / name;
		const auto ours = std::filesystem::path(documents) / "Kaxus" / name;
		const auto nexus = std::filesystem::path(documents) / "Nexus" / name;
		std::error_code error;
		if (!std::filesystem::exists(ours, error) && std::filesystem::exists(nexus, error))
		{
			std::filesystem::create_directories(ours.parent_path(), error);
			std::filesystem::copy_file(nexus, ours, error);
		}
		return ours;
	}
}
