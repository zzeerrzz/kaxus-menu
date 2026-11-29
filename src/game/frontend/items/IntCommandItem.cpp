#include "Items.hpp"
#include "core/commands/Command.hpp"
#include "core/commands/Commands.hpp"
#include "core/commands/IntCommand.hpp"
#include "core/frontend/widgets/imgui_filled_slider.hpp"
#include "core/localization/Localization.hpp"

namespace Nexus
{
	IntCommandItem::IntCommandItem(joaat_t id, std::optional<std::string> label_override, bool use_slider) :
	    m_useSlider(use_slider),
	    m_Command(Commands::GetCommand<IntCommand>(id)),
	    m_LabelOverride(label_override)
	{
	}

	void IntCommandItem::Draw()
	{
		if (!m_Command)
		{
			Nexus::LocalizedImGui::Text("Unknown!");
			return;
		}

		int value = m_Command->GetState();
		const auto translatedLabel = Localization::Translate(m_LabelOverride.value_or(m_Command->GetLabel()));
		const char* label = translatedLabel.c_str();

		ImGui::PushID(this);
		const auto min = m_Command->GetMinimum();
		const auto max = m_Command->GetMaximum();
		if (m_useSlider && min && max)
		{
			ImGui::SetNextItemWidth(-1);
			if (ImGui::SliderIntFilled(label, &value, *min, *max))
				m_Command->SetState(value);
		}
		else
		{
			ImGui::BeginGroup();
			Nexus::LocalizedImGui::TextWrapped("%s", label);
			ImGui::SetNextItemWidth(-1);
			if (Nexus::LocalizedImGui::InputInt("##Value", &value))
				m_Command->SetState(value);
			ImGui::EndGroup();
		}
		ImGui::PopID();
	}

	std::string_view IntCommandItem::GetName()
	{
		if (!m_Command) return "Unknown int!";
		return m_LabelOverride.has_value() ? m_LabelOverride.value() : m_Command->GetLabel();
	}

	std::string_view IntCommandItem::GetDescription()
	{
		return m_Command ? m_Command->GetDescription() : "";
	}

	joaat_t IntCommandItem::GetId()
	{
		return m_Command ? m_Command->GetHash() : 0;
	}
}
