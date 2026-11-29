#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace Nexus::Localization
{
	std::string Translate(std::string_view text);
	// Translates the visible part of an ImGui label while preserving its ##/### ID.
	std::string TranslateLabel(std::string_view text);
	std::string TranslatePath(std::string_view path);
	std::uint64_t GetRevision();
	void Reload();
	std::filesystem::path GetLanguageDirectory();
}
