#include "core/backend/FiberPool.hpp"
#include "core/commands/Command.hpp"
#include "core/commands/Commands.hpp"
#include "core/frontend/manager/UIManager.hpp"
#include "core/renderer/Renderer.hpp"
#include "core/commands/ListCommand.hpp"
#include "core/frontend/manager/styles/Themes.hpp"

namespace Nexus::Features
{
	// As in NexusV2's UIManager.cpp: 4 Click UI, 5 Nexus UI.
	static const std::vector<std::pair<int, const char*>> g_StyleOptions = {
		{4, "Click UI"},
		{5, "Nexus UI"},
	};
	ListCommand _StyleSelector{"styleselector", "UI Style", "Choose the UI style", g_StyleOptions, 5};
}

namespace Nexus
{
    Renderer::Renderer() = default;
    Renderer::~Renderer() = default;

    IStateSerializer::IStateSerializer(const std::string& name)
        : m_SerComponentName(name), m_IsDirty(false)
    {
    }

    Commands::Commands() : IStateSerializer("sandbox") {}
    void Commands::AddBoolCommandImpl(BoolCommand* command) { m_BoolCommands.push_back(command); }
    void Commands::AddCommandImpl(Command* command) { m_Commands.emplace(command->GetHash(), command); }
    Command* Commands::GetCommandImpl(joaat_t hash)
    {
        const auto found = m_Commands.find(hash);
        return found == m_Commands.end() ? nullptr : found->second;
    }
    void Commands::SaveStateImpl(nlohmann::json&) {}
    void Commands::LoadStateImpl(nlohmann::json&) {}
    void FiberPool::PushImpl(std::function<void()> callback) { callback(); }

    void UIManager::AddSubmenuImpl(const std::shared_ptr<Submenu>&& submenu)
    {
        if (!m_ActiveSubmenu)
            m_ActiveSubmenu = submenu;
        m_Submenus.push_back(submenu);
    }

    void UIManager::SetActiveSubmenuImpl(const std::shared_ptr<Submenu> submenu) { m_ActiveSubmenu = submenu; }
    std::shared_ptr<Submenu> UIManager::GetActiveSubmenuImpl() { return m_ActiveSubmenu; }
    void UIManager::DrawImpl()
    {
        switch (Features::_StyleSelector.GetState())
        {
        case 5: RenderNexusTitleOverlay(); break;
        default: RenderSidebarTheme(); break;
        }
    }
}
