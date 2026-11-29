#include "Items.hpp"
#include "core/commands/Command.hpp"
#include "core/commands/Commands.hpp"
#include "core/commands/ListCommand.hpp"
#include <algorithm>
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include "core/localization/Localization.hpp"

namespace Nexus
{
	ListCommandItem::ListCommandItem(joaat_t id, std::optional<std::string> label_override) :
	    m_Command(Commands::GetCommand<ListCommand>(id)),
	    m_LabelOverride(label_override)
	{
	}

	void ListCommandItem::Draw()
	{
		if (!m_Command)
		{
			Nexus::LocalizedImGui::Text("Unknown list!");
			return;
		}

        const int current = m_Command->GetState();
        const auto& list = m_Command->GetList();
        std::vector<std::string> translatedValues;
        translatedValues.reserve(list.size());
        for (const auto& [value, name] : list)
            translatedValues.push_back(Localization::Translate(name));
        const char* selected = translatedValues.empty() ? "" : translatedValues.front().c_str();
        float longest = 0.0f;
        for (size_t i = 0; i < list.size(); ++i)
        {
            longest = std::max(longest, ImGui::CalcTextSize(translatedValues[i].c_str()).x);
            if (list[i].first == current)
                selected = translatedValues[i].c_str();
        }

        const std::string label = Localization::Translate(m_LabelOverride.value_or(m_Command->GetLabel()));
        const float available = ImGui::GetContentRegionAvail().x;
        const float spacing = ImGui::GetStyle().ItemInnerSpacing.x + 4.0f;
        const float besideLabel = available - ImGui::CalcTextSize(label.c_str()).x - spacing;
        const bool inlineLabel = besideLabel >= 88.0f;
        const float width = std::max(1.0f, std::min(std::max(88.0f, longest + 29.0f),
            inlineLabel ? besideLabel : available));
        const auto& accent = g_ThemeSettings.AccentColor;

        ImGui::BeginGroup();
        ImGui::PushID(this);
        if (!inlineLabel)
            Nexus::LocalizedImGui::TextUnformatted(label.c_str());

        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.105f, 0.102f, 0.135f, 0.97f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.15f, 0.14f, 0.19f, 0.98f));
        ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.075f, 0.073f, 0.095f, 0.99f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(accent.x, accent.y, accent.z, 0.24f));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.105f, 0.102f, 0.135f, 0.97f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.18f, 0.16f, 0.23f, 0.98f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 2.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 5.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);

        ImGui::SetNextItemWidth(width);
        ImGui::BeginDisabled(list.empty());
        if (Nexus::LocalizedImGui::BeginCombo("##Value", selected, ImGuiComboFlags_HeightRegular))
        {
            for (size_t i = 0; i < list.size(); ++i)
            {
				const auto& [value, name] = list[i];
                ImGui::PushID(value);
                if (Nexus::LocalizedImGui::Selectable(translatedValues[i].c_str(), value == current) && value != current)
                    m_Command->SetState(value);
                if (value == current)
                    ImGui::SetItemDefaultFocus();
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        ImGui::PopStyleVar(4);
        ImGui::PopStyleColor(6);

        if (inlineLabel)
        {
            ImGui::SameLine(0.0f, spacing);
            Nexus::LocalizedImGui::TextUnformatted(label.c_str());
        }
        ImGui::PopID();
        ImGui::EndGroup();
	}

	std::string_view ListCommandItem::GetName()
	{
		if (!m_Command) return "Unknown list!";
		return m_LabelOverride.has_value() ? m_LabelOverride.value() : m_Command->GetLabel();
	}

	std::string_view ListCommandItem::GetDescription()
	{
		return m_Command ? m_Command->GetDescription() : "";
	}

	joaat_t ListCommandItem::GetId()
	{
		return m_Command ? m_Command->GetHash() : 0;
	}
}
