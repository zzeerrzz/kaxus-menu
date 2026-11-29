#pragma once

#include <GTAVMenuBase/menu.h>
#include <string>

namespace Nexus::Submenus::WorldNative
{
	bool& HudInfoWindowOpen();

	void RenderHudInfoWindow(NativeMenu::Menu& menu, std::string& navigationPath);
	void RenderHudModifiers(NativeMenu::Menu& menu, std::string& navigationPath);
	void RenderHudHotkeys(NativeMenu::Menu& menu, std::string& navigationPath);
}