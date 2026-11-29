#pragma once

#include "core/util/Joaat.hpp"
#include <GTAVMenuBase/menu.h>
#include <string>
#include <cstdint>

namespace Nexus::Submenus::SelfNative
{
	void EnsureAmmuNationCatalog();
	bool IsAmmuNationCatalogReady();
	joaat_t GetAmmuNationSelectedHash();
	const std::string& GetAmmuNationSelectedName();

	void RenderAmmuNationMain(NativeMenu::Menu& menu, const std::string& menuId, std::string& navigationPath);
	void RenderAmmuNationSubmenus(NativeMenu::Menu& menu, const std::string& menuId, std::string& navigationPath);

	void RenderPlayerModelMain(NativeMenu::Menu& menu, const std::string& menuId, std::string& navigationPath);
	void RenderPlayerModelSubmenus(NativeMenu::Menu& menu, const std::string& menuId, std::string& navigationPath);
}