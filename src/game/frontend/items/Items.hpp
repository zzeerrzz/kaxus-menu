#pragma once
#include "core/frontend/manager/UIItem.hpp"
#include "core/frontend/widgets/Toggle.hpp"
#include "core/util/Joaat.hpp"
#include "game/frontend/GUI.hpp"

namespace Nexus
{
	class BoolCommand;
	class PlayerCommand;
	class ListCommand;
	class IntCommand;
	class FloatCommand;
	class Vector3Command;
	class Command;
	class ColorCommand;
	class StringCommand;
	class CommandLink;

	class Button : public UIItem
	{
	public:
		explicit Button(const std::string_view& Name, std::function<void()> OnClick, ImVec2 size = {0, 0}, const std::string_view& information = "Empty");
		void Draw() override;
		std::string_view GetName() override { return m_Name; }
		std::string_view GetDescription() override { return m_Information; }
		joaat_t GetId() override { return 0; }
		void OnSelect() override;

	private:
		std::string m_Name;
		std::string m_Information;
		std::function<void()> m_OnClick;
		ImVec2 m_Size;
	};

	class CommandItem : public UIItem
	{
	public:
		explicit CommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt);
		void Draw() override;
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
		void OnSelect() override;

	private:
		Command* m_Command;
		std::optional<std::string> m_LabelOverride;
	};

	class PlayerCommandItem : public UIItem
	{
	public:
		explicit PlayerCommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt);
		void Draw() override;
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
		void OnSelect() override;

	private:
		PlayerCommand* m_Command;
		std::optional<std::string> m_LabelOverride;
	};

	class BoolCommandItem : public UIItem
	{
	public:
		explicit BoolCommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt);
		void Draw() override;
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
		void OnSelect() override;
		BoolCommand* GetCommand() const { return m_Command; }

	private:
		BoolCommand* m_Command;
		std::optional<std::string> m_LabelOverride;
	};

	class IntCommandItem : public UIItem
	{
	public:
		explicit IntCommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt, bool use_slider = true);
		void Draw() override;
		IntCommand* GetCommand() const { return m_Command; }
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
	private:
		bool m_useSlider;
		IntCommand* m_Command;
		std::optional<std::string> m_LabelOverride;
	};

	class FloatCommandItem : public UIItem
	{
	public:
		explicit FloatCommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt, bool use_slider = true);
		void Draw() override;
		FloatCommand* GetCommand() const { return m_Command; }
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;

	private:
		bool m_useSlider;
		FloatCommand* m_Command;
		std::optional<std::string> m_LabelOverride;
	};

	class ToggleSlider : public UIItem
	{
	public:
		explicit ToggleSlider(joaat_t bool_id, joaat_t float_id, const std::string& label_override = "");
		void Draw() override;
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
		BoolCommand* GetBoolCommand() const { return m_BoolCommand; }
		FloatCommand* GetFloatCommand() const { return m_FloatCommand; }

	private:
		BoolCommand* m_BoolCommand;
		FloatCommand* m_FloatCommand;
		std::string m_LabelOverride;
	};

	class Vector3CommandItem : public UIItem
	{
	public:
		explicit Vector3CommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt);
		void Draw() override;
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
		Vector3Command* GetCommand() const { return m_Command; }

	private:
		Vector3Command* m_Command;
		std::optional<std::string> m_LabelOverride;
		std::string m_CurrentCategory{};
		std::string m_CurrentFilter{};
	};

	class ListCommandItem : public UIItem
	{
	public:
		explicit ListCommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt);
		void Draw() override;
		ListCommand* GetCommand() const { return m_Command; }
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;

	private:
		ListCommand* m_Command;
		std::optional<std::string> m_LabelOverride;
	};

	class ConditionalItem : public UIItem
	{
	public:
		explicit ConditionalItem(joaat_t bool_cmd_id, std::shared_ptr<UIItem> to_draw, bool negate = false);
		explicit ConditionalItem(std::function<bool()> condition_fn, std::shared_ptr<UIItem> to_draw, bool negate = false);
		void Draw() override;
		bool CanDraw() override;
		std::shared_ptr<UIItem> GetWrappedItem() const { return m_Item; }
		std::string_view GetName() override { return m_Item ? m_Item->GetName() : "Unknown"; }
		std::string_view GetDescription() override { return m_Item ? m_Item->GetDescription() : ""; }
		void OnSelect() override { if (m_Item) m_Item->OnSelect(); }

	private:
		BoolCommand* m_Condition;
		std::function<bool()> m_ConditionFn;
		std::shared_ptr<UIItem> m_Item;
		bool m_Negate;
	};

	class PlayerDataBoolItem;

	class ImGuiItem : public UIItem
	{
	public:
		explicit ImGuiItem(std::function<void()> callback);
		explicit ImGuiItem(std::function<void()> callback, bool full_width);
		void Draw() override;
		bool IsFullWidth() override { return m_FullWidth; }
		void SetFullWidth(bool full_width) { m_FullWidth = full_width; }

	private:
		std::function<void()> m_Callback;
		bool m_FullWidth;
	};

	class Group : public UIItem
	{
	public:
		explicit Group(const std::string& name, int items_per_row = 1);
		void Draw() override;
		bool IsFullWidth() override { return m_FullWidth; }

		void SetFullWidth(bool v = true) { m_FullWidth = v; }
		size_t GetItemCount() const { return m_Items.size(); }
		std::string_view GetName() override { return m_Name; }
		const std::vector<std::shared_ptr<UIItem>>& GetItems() const { return m_Items; }

		void AddItem(std::shared_ptr<UIItem>&& item)
		{
			m_Items.push_back(std::move(item));
		}

	private:
		std::string m_Name;
		int m_ItemsPerRow;
		bool m_FullWidth = false;
		std::vector<std::shared_ptr<UIItem>> m_Items;
	};

	class InputTextWithHint : public UIItem
	{
	public:
		explicit InputTextWithHint(std::string label, std::string hint, std::string* buf, int flags = ImGuiInputTextFlags_None, std::function<void()> cb = nullptr, ImGuiInputTextCallback inputCallback = nullptr);
		void Draw() override;
		std::string_view GetName() override { return m_Id.starts_with("##") ? std::string_view(m_Hint) : std::string_view(m_Id); }
		const std::string& GetValue() const { return *m_Buf; }
		void SetValue(std::string value) { *m_Buf = std::move(value); if (m_Callback) m_Callback(); }

	private:
		std::string m_Id;
		std::string m_Hint;
		std::string* m_Buf;
		int m_Flags;
		std::function<void()> m_Callback;
		ImGuiInputTextCallback m_ImGuiInputTextCallback;
	};

	class ColorCommandItem : public UIItem
	{
	public:
		explicit ColorCommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt);
		void Draw() override;
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
		ColorCommand* GetCommand() const { return m_Command; }

	private:
		ColorCommand* m_Command;
		std::optional<std::string> m_LabelOverride;
	};

	class StringCommandItem : public UIItem
	{
	public:
		explicit StringCommandItem(joaat_t id, std::optional<std::string> label_override = std::nullopt);
		void Draw() override;
		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
		StringCommand* GetCommand() const { return m_Command; }

	private:
		StringCommand* m_Command;
		std::optional<std::string> m_LabelOverride;
		std::optional<std::string> m_CurrentInput = std::nullopt;
	};

	class NumberInputItem : public UIItem
	{
	public:
		enum class NumberType
		{
			INTEGER,
			FLOAT
		};

		NumberInputItem(joaat_t command_id, NumberType type, std::optional<std::string> label_override = std::nullopt);
		void Draw() override;

		std::string_view GetName() override;
		std::string_view GetDescription() override;
		joaat_t GetId() override;
		NumberType GetNumberType() const { return m_Type; }
		IntCommand* GetIntCommand() const { return m_Type == NumberType::INTEGER ? m_IntCommand : nullptr; }
		FloatCommand* GetFloatCommand() const { return m_Type == NumberType::FLOAT ? m_FloatCommand : nullptr; }

	private:
		union
		{
			IntCommand* m_IntCommand;
			FloatCommand* m_FloatCommand;
		};
		NumberType m_Type;
		std::optional<std::string> m_LabelOverride;
		std::optional<std::string> m_CurrentInput = std::nullopt;
		bool m_IsEditing = false;

		void DrawIntegerInput();
		void DrawFloatInput();
	};

	class TabItem : public UIItem
	{
	public:
		explicit TabItem(const std::string& name);
		void Draw() override;

		std::string_view GetName() override { return m_Name; }
		const std::vector<std::shared_ptr<UIItem>>& GetItems() const { return m_Items; }

		void AddItem(std::shared_ptr<UIItem>&& item)
		{
			m_Items.push_back(std::move(item));
		}

		void SetColumns(int columns) { m_Columns = columns; }

	private:
		std::string m_Name;
		int m_Columns = 1;
		std::vector<std::shared_ptr<UIItem>> m_Items;
	};

	class TabBarItem : public UIItem
	{
	public:
		explicit TabBarItem(const std::string& id);
		void Draw() override;
		bool IsFullWidth() override { return true; }

		std::string_view GetName() override { return m_Id; }
		const std::vector<std::shared_ptr<TabItem>>& GetTabs() const { return m_Tabs; }

		void AddItem(std::shared_ptr<TabItem>&& tab)
		{
			m_Tabs.push_back(std::move(tab));
		}

	private:
		std::string m_Id;
		std::vector<std::shared_ptr<TabItem>> m_Tabs;
	};

	class CollapsingHeaderItem : public UIItem
	{
	public:
		explicit CollapsingHeaderItem(const std::string& name);
		void Draw() override;

		std::string_view GetName() override { return m_Name; }
		const std::vector<std::shared_ptr<UIItem>>& GetItems() const { return m_Items; }

		void AddItem(std::shared_ptr<UIItem>&& item)
		{
			m_Items.push_back(std::move(item));
		}

	private:
		std::string m_Name;
		std::vector<std::shared_ptr<UIItem>> m_Items;
	};
}
