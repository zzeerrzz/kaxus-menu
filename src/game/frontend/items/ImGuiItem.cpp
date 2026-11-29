#include "Items.hpp"
#include "core/backend/FiberPool.hpp"

namespace Nexus
{
	ImGuiItem::ImGuiItem(std::function<void()> callback) :
	    m_Callback(callback),
	    m_FullWidth(false)
	{
	}

	ImGuiItem::ImGuiItem(std::function<void()> callback, bool full_width) :
	    m_Callback(callback),
	    m_FullWidth(full_width)
	{
	}

	void ImGuiItem::Draw()
	{
		m_Callback();
	}
}
