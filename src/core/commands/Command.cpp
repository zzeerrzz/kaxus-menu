#include "core/util/Joaat.hpp"
#include "Command.hpp"
#include "Commands.hpp"
#include "core/localization/Localization.hpp"

namespace Nexus
{
	Command::Command(std::string name, std::string label, std::string description, int num_args) :
	    m_Name(name),
	    m_Label(label),
	    m_Description(description),
	    m_NumArgs(num_args),
	    m_Hash(Joaat(name))
	{
		Commands::AddCommand(this);
	}

	void Command::Call()
	{
		OnCall();
	}

	const std::string& Command::GetLabel()
	{
		const auto revision = Localization::GetRevision();
		if (m_TranslationRevision != revision)
		{
			m_TranslatedLabel = Localization::Translate(m_Label);
			m_TranslatedDescription = Localization::Translate(m_Description);
			m_TranslationRevision = revision;
		}
		return m_TranslatedLabel;
	}

	const std::string& Command::GetDescription()
	{
		GetLabel();
		return m_TranslatedDescription;
	}

	void Command::MarkDirty()
	{
		Commands::MarkDirty();
	}
}
