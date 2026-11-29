#pragma once

#include "core/frontend/manager/Category.hpp"
#include "game/frontend/items/Items.hpp"

namespace Nexus
{
	// Forward declarations of each theme's render function, append when adding new themes
	extern void RenderClassicTheme();
	extern void RenderModernTheme();
	extern void RenderModernVTheme();
	extern void RenderModularTheme();
	extern void RenderSidebarTheme();
	extern void RenderTraditionalTheme(); // Retained but unused in UIManager for now (or maybe reused)
	extern void RenderNexusTheme();
	extern void RenderNexusTitleOverlay(); // Called from render thread (DrawImpl) for ImGui overlay
	extern bool IsNexusMenuOpen();
	extern void SetupStyle();
	extern void DefaultStyle();
}
