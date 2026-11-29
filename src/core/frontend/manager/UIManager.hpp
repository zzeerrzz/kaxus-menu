#pragma once
#include "core/localization/Localization.hpp"
#include "Category.hpp"
#include "Submenu.hpp"
#include "core/frontend/manager/styles/Themes.hpp"
#include <string>

namespace Nexus
{
	// Enum to represent different UI themes, append when adding new themes
	enum class UITheme
	{
		Classic = 0,
		Modern,
		ModernV,
		Modular,
		Sidebar,
		Traditional,
	};

	class UIManager
	{
	public:
		struct NavState
		{
			std::shared_ptr<UIItem> m_ParentItem; // The Group/List we are inside
			size_t m_PreviousIndex; // Where we were before entering
		};

		static void AddSubmenu(const std::shared_ptr<Submenu>&& submenu)
		{
			GetInstance().AddSubmenuImpl(std::move(submenu));
		}

		static void SetActiveSubmenu(const std::shared_ptr<Submenu> submenu)
		{
			GetInstance().SetActiveSubmenuImpl(submenu);
		}

		static void Draw()
		{
			GetInstance().DrawImpl();
		}

		static std::shared_ptr<Submenu> GetActiveSubmenu()
		{
			return GetInstance().GetActiveSubmenuImpl();
		}

		static std::shared_ptr<Category> GetActiveCategory()
		{
			return GetInstance().GetActiveCategoryImpl();
		}

		static void SetOptionsFont(ImFont* font)
		{
			GetInstance().m_OptionsFont = font;
		}

		static bool ShowingContentWindow()
		{
			return GetInstance().m_ShowContentWindow;
		}

		static void SetShowContentWindow(bool show)
		{
			GetInstance().m_ShowContentWindow = show;
		}

		static const std::vector<std::shared_ptr<Submenu>>& GetSubmenus()
		{
			return GetInstance().m_Submenus;
		}

		static ImFont* GetOptionsFont()
		{
			return GetInstance().m_OptionsFont;
		}

		static void UpdateInput()
		{
			GetInstance().UpdateInputImpl();
		}

		static void ScriptTick()
		{
			GetInstance().ScriptTickImpl();
		}

		static size_t GetSelectedSubmenuIndex() { return GetInstance().m_SubmenuIndex; }
		static void SetSelectedSubmenuIndex(size_t index) { GetInstance().m_SubmenuIndex = index; }
		static size_t GetSelectedCategoryIndex() { return GetInstance().m_CategoryIndex; }
		static void SetSelectedCategoryIndex(size_t index) { GetInstance().m_CategoryIndex = index; }
		static size_t GetSelectedItemIndex() { return GetInstance().m_ItemIndex; }
		static void SetSelectedItemIndex(size_t index) { GetInstance().m_ItemIndex = index; }
		static bool IsFocusOnSidebar() { return GetInstance().m_FocusOnSidebar; }
		static const std::vector<NavState>& GetNavStack() { return GetInstance().m_NavStack; }
		static const std::string& GetHoveredItemDescription() { return GetInstance().m_HoveredItemDescription; }
		static const std::string& GetHoveredItemName() { return GetInstance().m_HoveredItemName; }
		static joaat_t GetHoveredItemId() { return GetInstance().m_HoveredItemId; }
		static void SetHoveredItem(const std::string& name, const std::string& desc, joaat_t id = 0)
		{
			GetInstance().m_HoveredItemName = Localization::Translate(name);
			GetInstance().m_HoveredItemDescription = Localization::Translate(desc);
			GetInstance().m_HoveredItemId = id;
		}
		static void ResetHoveredItem()
		{
			GetInstance().m_HoveredItemName.clear();
			GetInstance().m_HoveredItemDescription.clear();
			GetInstance().m_HoveredItemId = 0;
		}

	private:
		static inline UIManager& GetInstance()
		{
			static UIManager instance;
			return instance;
		}

		void AddSubmenuImpl(const std::shared_ptr<Submenu>&& submenu);
		void SetActiveSubmenuImpl(const std::shared_ptr<Submenu> submenu);
		void DrawImpl();
		void UpdateInputImpl();
		void ScriptTickImpl();
		std::shared_ptr<Submenu> GetActiveSubmenuImpl();
		std::shared_ptr<Category> GetActiveCategoryImpl();

		std::shared_ptr<Submenu> m_ActiveSubmenu;
		std::vector<std::shared_ptr<Submenu>> m_Submenus;



		// Navigation State
		size_t m_SubmenuIndex = 0;
		size_t m_CategoryIndex = 0;
		size_t m_ItemIndex = 0;
		bool m_FocusOnSidebar = true;
		
		std::vector<NavState> m_NavStack;

		ImFont* m_OptionsFont = nullptr;
		bool m_ShowContentWindow = true;

		std::string m_HoveredItemDescription;
		std::string m_HoveredItemName;
		joaat_t m_HoveredItemId = 0;
	};
}
