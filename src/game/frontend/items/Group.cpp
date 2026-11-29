#include "Items.hpp"
#include "core/frontend/manager/UIManager.hpp"
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include "core/localization/Localization.hpp"

namespace Nexus
{
	Group::Group(const std::string& name, int items_per_row) :
	    m_Name(name),
	    m_ItemsPerRow(items_per_row)
	{
	}

	void Group::Draw()
	{
		const auto translatedName = Localization::Translate(m_Name);
		ImGui::PushID(this);
		
		float width = ImGui::GetContentRegionAvail().x;
		const ImVec4& ac = g_ThemeSettings.AccentColor;
		
		// Cherax-style: dark bg with low opacity, no visible border
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.30f));
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(ac.x, ac.y, ac.z, 0.0f)); // No border
		ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 6));

		std::string childName = m_Name.empty() ? "##GroupContent" : m_Name;
		if (ImGui::BeginChild(childName.c_str(), ImVec2(width, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
		{
			bool hasVisibleTitle = !m_Name.empty() && m_Name.rfind("##", 0) != 0;
			if (hasVisibleTitle)
			{
				const ImVec4& ac = g_ThemeSettings.AccentColor;
				ImVec2 titleSize = ImGui::CalcTextSize(translatedName.c_str());
				float contentW = ImGui::GetContentRegionAvail().x;
				float titleX = (contentW - titleSize.x) / 2.0f;
				float lineGap = 8.0f;
				float lineY = ImGui::GetCursorScreenPos().y + titleSize.y / 2.0f;
				float startX = ImGui::GetCursorScreenPos().x;

				ImDrawList* dl = ImGui::GetWindowDrawList();
				ImU32 lineCol = ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.20f));
				float leftEnd = startX + titleX - lineGap;
				float rightStart = startX + titleX + titleSize.x + lineGap;
				float rightEnd = startX + contentW;
				if (leftEnd > startX + 4.0f)
					dl->AddLine(ImVec2(startX, lineY), ImVec2(leftEnd, lineY), lineCol, 1.0f);
				if (rightStart < rightEnd - 4.0f)
					dl->AddLine(ImVec2(rightStart, lineY), ImVec2(rightEnd, lineY), lineCol, 1.0f);

				ImGui::SetCursorPosX(titleX);
				Nexus::LocalizedImGui::TextColored(ImVec4(1, 1, 1, 0.70f), "%s", translatedName.c_str());
				ImGui::Spacing();
			}

			// Draw items
			if (m_ItemsPerRow > 1)
			{
				ImGui::Columns(m_ItemsPerRow, nullptr, false);
				for (auto& item : m_Items)
				{
					if (item)
					{
						item->Draw();
						if (ImGui::IsItemHovered(ImGuiHoveredFlags_RectOnly))
						{
							Nexus::UIManager::SetHoveredItem(std::string(item->GetName()), std::string(item->GetDescription()), item->GetId());
						}
						ImGui::NextColumn();
					}
				}
				ImGui::Columns(1);
			}
			else
			{
				for (auto& item : m_Items)
				{
					if (item)
					{
						item->Draw();
						if (ImGui::IsItemHovered(ImGuiHoveredFlags_RectOnly))
						{
							Nexus::UIManager::SetHoveredItem(std::string(item->GetName()), std::string(item->GetDescription()), item->GetId());
						}
					}
				}
			}
		}
		ImGui::EndChild();
		
		ImGui::PopStyleVar(3);
		ImGui::PopStyleColor(2);
		
		ImGui::PopID();
		
		// Small spacing after each card
		ImGui::Dummy(ImVec2(0, 2));
	}
}
