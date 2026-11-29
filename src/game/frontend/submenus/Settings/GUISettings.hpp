#pragma once

#include "core/frontend/manager/Category.hpp"
#include "game/frontend/items/Items.hpp"

namespace Nexus
{
	std::shared_ptr<Category> DrawGUISettingsMenu();
	void InitializeColorCommands();
	void SyncColorCommandsToStyle();
	void ApplyThemeToImGui();
	void UpdateAccentPaletteIfNeeded();
}
