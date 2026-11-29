#include "Items.hpp"
#include "core/commands/Commands.hpp"
#include "core/commands/FloatCommand.hpp"
#include "core/frontend/widgets/imgui_filled_slider.hpp"
#include "core/localization/Localization.hpp"

namespace Nexus
{
	FloatCommandItem::FloatCommandItem(joaat_t id, std::optional<std::string> label_override, bool use_slider) :
	    m_Command(Commands::GetCommand<FloatCommand>(id)),
	    m_LabelOverride(label_override),
	    m_useSlider(use_slider)
	{
	}

	void FloatCommandItem::Draw()
	{
		if (!m_Command)
		{
			Nexus::LocalizedImGui::Text("Unknown float!");
			return;
		}

		float value = m_Command->GetState();
		const auto translatedLabel = Localization::Translate(m_LabelOverride.value_or(m_Command->GetLabel()));
		const char* label = translatedLabel.c_str();

		ImGui::PushID(this);
		ImGui::SetNextItemWidth(-1);
		if (ImGui::SliderFloatFilled(label, &value, m_Command->GetMinimum().value_or(0.0f),
		    m_Command->GetMaximum().value_or(100.0f), "%.3f", ImGuiSliderFlags_NoRoundToFormat))
			m_Command->SetState(value);
		ImGui::PopID();
	}

	std::string_view FloatCommandItem::GetName()
	{
		if (!m_Command) return "Unknown float!";
		return m_LabelOverride.has_value() ? m_LabelOverride.value() : m_Command->GetLabel();
	}

	std::string_view FloatCommandItem::GetDescription()
	{
		return m_Command ? m_Command->GetDescription() : "";
	}

	joaat_t FloatCommandItem::GetId()
	{
		return m_Command ? m_Command->GetHash() : 0;
	}
}
