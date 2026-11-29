#pragma once

namespace Nexus
{
	// Menu-styled drop-in for ImGui::Checkbox. width 0 fits the label, a negative width fills the row.
	bool DrawToggle(const char* label, bool* value, float width = 0.0f);
}
