#include "Submenu.hpp"
#include "styles/ThemeSettings.hpp"

namespace Nexus
{
	void Submenu::SetActiveCategory(const std::shared_ptr<Category> category)
	{
		m_ActiveCategory = category;
	}

	void Submenu::AddCategory(std::shared_ptr<Category>&& category)
	{
		if (!m_ActiveCategory)
			m_ActiveCategory = category;

		m_Categories.push_back(std::move(category));
	}

	void Submenu::DrawCategorySelectors()
	{
		float totalWidth = ImGui::GetContentRegionAvail().x;
		float currentWidth = 0.0f;
		auto& style = ImGui::GetStyle();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		ImVec2 startPos = ImGui::GetCursorScreenPos();

		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(5, 0));

		for (auto& category : m_Categories)
		{
			if (category)
			{
				float buttonWidth = category->GetLength();
				bool active = category == GetActiveCategory();

				if (currentWidth + buttonWidth > totalWidth)
				{
					currentWidth = 0.0f;
				}
				else if (currentWidth > 0.0f)
				{
					ImGui::SameLine();
				}

				if (active)
				{
					ImGui::PushStyleColor(ImGuiCol_Button, g_ThemeSettings.AccentColor); // Theme Accent
					ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(g_ThemeSettings.AccentColor.x + 0.1f, g_ThemeSettings.AccentColor.y + 0.1f, g_ThemeSettings.AccentColor.z + 0.1f, 1.0f));
					ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(g_ThemeSettings.AccentColor.x - 0.1f, g_ThemeSettings.AccentColor.y - 0.1f, g_ThemeSettings.AccentColor.z - 0.1f, 1.0f));
					ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
				}
				else
				{
					ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.12f, 0.15f, 0.5f));
					ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.20f, 0.25f, 0.8f));
					ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.65f, 1.0f));
				}

				if (Nexus::LocalizedImGui::Button(category->m_Name.data(), ImVec2(buttonWidth, 30)))
				{
					SetActiveCategory(category);
				}

				if (active)
					ImGui::PopStyleColor(4);
				else
					ImGui::PopStyleColor(3);

				currentWidth += buttonWidth + style.ItemSpacing.x;
			}
		}
		
		float lineY = ImGui::GetItemRectMax().y + 1.0f;
		dl->AddLine(ImVec2(startPos.x, lineY), ImVec2(startPos.x + totalWidth, lineY), ImGui::GetColorU32(g_ThemeSettings.AccentColor), 1.0f);

		ImGui::PopStyleVar(2);
		ImGui::Spacing();
	}

	void Submenu::Draw()
	{
		if (m_ActiveCategory)
		{
			m_ActiveCategory->Draw();
		}
	}
}
