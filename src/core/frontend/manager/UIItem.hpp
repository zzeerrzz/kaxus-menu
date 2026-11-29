#pragma once
#include "core/util/Joaat.hpp"

namespace Nexus
{
	// Preferably, all items should be saved in a global instance to make UI elements searchable
	class UIItem
	{
	public:
		virtual void Draw() = 0;
		virtual bool CanDraw()
		{
			return true;
		}

		virtual std::string_view GetName() { return "Unknown Item"; }
		virtual std::string_view GetDescription() { return ""; }
		virtual joaat_t GetId() { return 0; }
		virtual void OnSelect() {}
		virtual bool IsFullWidth() { return false; }
	};
}
