#include "Items.hpp"
#include "core/commands/BoolCommand.hpp"
#include "core/commands/Commands.hpp"
#include "core/localization/Localization.hpp"

namespace Nexus
{
	BoolCommandItem::BoolCommandItem(joaat_t id, std::optional<std::string> label_override) :
	    m_Command(Commands::GetCommand<BoolCommand>(id)),
	    m_LabelOverride(label_override)
	{
	}

	void BoolCommandItem::Draw()
	{
		if (!m_Command)
		{
			Nexus::LocalizedImGui::Text("Unknown toggle!");
			return;
		}

		bool enabled = m_Command->GetState();
		const auto translatedLabel = Localization::Translate(m_LabelOverride.value_or(m_Command->GetLabel()));
		const char* label = translatedLabel.c_str();

		// Labels can be shared by different commands (for example Kortz prep options).
		ImGui::PushID(static_cast<int>(m_Command->GetHash()));
		if (DrawToggle(label, &enabled, -1.0f))
			m_Command->SetState(enabled);
		ImGui::PopID();
	}

	std::string_view BoolCommandItem::GetName()
	{
		if (!m_Command) return "Unknown toggle!";
		return m_LabelOverride.has_value() ? m_LabelOverride.value() : m_Command->GetLabel();
	}

	std::string_view BoolCommandItem::GetDescription()
	{
		return m_Command ? m_Command->GetDescription() : "";
	}

	joaat_t BoolCommandItem::GetId()
	{
		return m_Command ? m_Command->GetHash() : 0;
	}

	void BoolCommandItem::OnSelect()
	{
		if (m_Command)
		{
			m_Command->SetState(!m_Command->GetState());
		}
	}
}
