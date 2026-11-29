#include "Items.hpp"
#include <algorithm>
#include "core/backend/FiberPool.hpp"
#include "core/localization/Localization.hpp"

namespace Nexus
{
	Button::Button(const std::string_view& name, std::function<void()> onClick, const ImVec2 size, const std::string_view& information) :
	    m_Name(name),
	    m_Information(information),
	    m_OnClick(onClick),
	    m_Size(size)
	{
	}

	void Button::Draw()
	{
        const auto translatedName = Localization::Translate(m_Name);
        const auto translatedInformation = Localization::Translate(m_Information);
        const float available = ImGui::GetContentRegionAvail().x;
        ImVec2 buttonSize = m_Size;
        if (buttonSize.x == 0.0f && available > 0.0f)
        {
            const float horizontalPadding = ImGui::GetStyle().FramePadding.x * 2.0f;
            const float naturalWidth = ImGui::CalcTextSize(translatedName.c_str()).x + horizontalPadding;
            buttonSize.x = std::min(available, naturalWidth);
            if (naturalWidth > available)
            {
                const auto wrapped = ImGui::CalcTextSize(translatedName.c_str(), nullptr, false,
                    std::max(1.0f, available - horizontalPadding));
                buttonSize.y = wrapped.y + ImGui::GetStyle().FramePadding.y * 2.0f;
            }
        }

        if (Nexus::LocalizedImGui::Button(translatedName.c_str(), buttonSize))
            OnSelect();

		// Show tooltip for information
		if (!m_Information.empty() && ImGui::IsItemHovered())
		{
			Nexus::LocalizedImGui::SetTooltip("%s", translatedInformation.c_str());
		}
	}
	void Button::OnSelect()
	{
		if (m_OnClick != nullptr)
		{
			FiberPool::Push(m_OnClick);
		}
	}
}
