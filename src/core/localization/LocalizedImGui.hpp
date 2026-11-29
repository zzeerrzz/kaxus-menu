#pragma once

#include "Localization.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <string>
#include <utility>
#include <vector>

// Drop-in wrappers for the direct ImGui calls used by custom editors. Keeping
// translation here avoids changing their layout, IDs, callbacks or state.
namespace Nexus::LocalizedImGui
{
	inline std::string Label(const char* text)
	{
		return Localization::TranslateLabel(text ? text : "");
	}

	template<typename... Args>
	inline void Text(const char* format, Args&&... args)
	{
		const auto translated = Label(format);
		ImGui::Text(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline void TextWrapped(const char* format, Args&&... args)
	{
		const auto translated = Label(format);
		ImGui::TextWrapped(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline void TextDisabled(const char* format, Args&&... args)
	{
		const auto translated = Label(format);
		ImGui::TextDisabled(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline void TextColored(const ImVec4& color, const char* format, Args&&... args)
	{
		const auto translated = Label(format);
		ImGui::TextColored(color, translated.c_str(), std::forward<Args>(args)...);
	}

	inline void TextUnformatted(const char* text, const char* textEnd = nullptr)
	{
		const std::string source = textEnd && text ? std::string(text, textEnd) : std::string(text ? text : "");
		const auto translated = Localization::TranslateLabel(source);
		ImGui::TextUnformatted(translated.c_str());
	}

	template<typename... Args>
	inline void BulletText(const char* format, Args&&... args)
	{
		const auto translated = Label(format);
		ImGui::BulletText(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline void SetTooltip(const char* format, Args&&... args)
	{
		const auto translated = Label(format);
		ImGui::SetTooltip(translated.c_str(), std::forward<Args>(args)...);
	}

	inline bool Button(const char* label, const ImVec2& size = ImVec2(0, 0))
	{
		const auto translated = Label(label);
		return ImGui::Button(translated.c_str(), size);
	}

	inline bool SmallButton(const char* label)
	{
		const auto translated = Label(label);
		return ImGui::SmallButton(translated.c_str());
	}

	template<typename... Args>
	inline bool Checkbox(const char* label, Args&&... args)
	{
		const auto translated = Label(label);
		return ImGui::Checkbox(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline bool RadioButton(const char* label, Args&&... args)
	{
		const auto translated = Label(label);
		return ImGui::RadioButton(translated.c_str(), std::forward<Args>(args)...);
	}

	inline bool Selectable(const char* label, bool selected = false, ImGuiSelectableFlags flags = 0, const ImVec2& size = ImVec2(0, 0))
	{
		const auto translated = Label(label);
		return ImGui::Selectable(translated.c_str(), selected, flags, size);
	}

	inline bool Selectable(const char* label, bool* selected, ImGuiSelectableFlags flags = 0, const ImVec2& size = ImVec2(0, 0))
	{
		const auto translated = Label(label);
		return ImGui::Selectable(translated.c_str(), selected, flags, size);
	}

	template<typename... Args>
	inline bool CollapsingHeader(const char* label, Args&&... args)
	{
		const auto translated = Label(label);
		return ImGui::CollapsingHeader(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline bool BeginTabItem(const char* label, Args&&... args)
	{
		const auto translated = Label(label);
		return ImGui::BeginTabItem(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline bool BeginCombo(const char* label, const char* preview, Args&&... args)
	{
		const auto translatedLabel = Label(label);
		const auto translatedPreview = Label(preview);
		return ImGui::BeginCombo(translatedLabel.c_str(), translatedPreview.c_str(), std::forward<Args>(args)...);
	}

	inline bool Combo(const char* label, int* currentItem, const char* const items[], int itemCount, int popupMaxHeight = -1)
	{
		const auto translatedLabel = Label(label);
		std::vector<std::string> translatedItems;
		std::vector<const char*> itemPointers;
		translatedItems.reserve(itemCount);
		itemPointers.reserve(itemCount);
		for (int i = 0; i < itemCount; ++i)
			translatedItems.push_back(Label(items[i]));
		for (const auto& item : translatedItems)
			itemPointers.push_back(item.c_str());
		return ImGui::Combo(translatedLabel.c_str(), currentItem, itemPointers.data(), itemCount, popupMaxHeight);
	}

	inline bool Combo(const char* label, int* currentItem, const char* zeroSeparatedItems, int popupMaxHeight = -1)
	{
		const auto translatedLabel = Label(label);
		std::string translatedItems;
		for (const char* item = zeroSeparatedItems; item && *item; item += std::char_traits<char>::length(item) + 1)
		{
			translatedItems += Label(item);
			translatedItems.push_back('\0');
		}
		translatedItems.push_back('\0');
		return ImGui::Combo(translatedLabel.c_str(), currentItem, translatedItems.c_str(), popupMaxHeight);
	}

	template<typename... Args>
	inline bool Combo(const char* label, Args&&... args)
	{
		const auto translated = Label(label);
		return ImGui::Combo(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline bool TreeNode(const char* label, Args&&... args)
	{
		const auto translated = Label(label);
		return ImGui::TreeNode(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline bool InputText(const char* label, Args&&... args)
	{
		const auto translated = Label(label);
		return ImGui::InputText(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline bool InputTextMultiline(const char* label, Args&&... args)
	{
		const auto translated = Label(label);
		return ImGui::InputTextMultiline(translated.c_str(), std::forward<Args>(args)...);
	}

	template<typename... Args>
	inline bool InputTextWithHint(const char* label, const char* hint, Args&&... args)
	{
		const auto translatedLabel = Label(label);
		const auto translatedHint = Label(hint);
		return ImGui::InputTextWithHint(translatedLabel.c_str(), translatedHint.c_str(), std::forward<Args>(args)...);
	}

#define NEXUS_LOCALIZED_NUMERIC_WIDGET(Name) \
	template<typename... Args> inline bool Name(const char* label, Args&&... args) \
	{ \
		const auto translated = Label(label); \
		return ImGui::Name(translated.c_str(), std::forward<Args>(args)...); \
	}

	NEXUS_LOCALIZED_NUMERIC_WIDGET(SliderInt)
	NEXUS_LOCALIZED_NUMERIC_WIDGET(SliderFloat)
	NEXUS_LOCALIZED_NUMERIC_WIDGET(DragInt)
	NEXUS_LOCALIZED_NUMERIC_WIDGET(DragFloat)
	NEXUS_LOCALIZED_NUMERIC_WIDGET(InputInt)
	NEXUS_LOCALIZED_NUMERIC_WIDGET(InputFloat)
	NEXUS_LOCALIZED_NUMERIC_WIDGET(ColorEdit3)
	NEXUS_LOCALIZED_NUMERIC_WIDGET(ColorEdit4)
	NEXUS_LOCALIZED_NUMERIC_WIDGET(InputFloat3)

#undef NEXUS_LOCALIZED_NUMERIC_WIDGET

	inline bool InputScalar(const char* label, ImGuiDataType dataType, void* data, const void* step = nullptr,
		const void* stepFast = nullptr, const char* format = nullptr, ImGuiInputTextFlags flags = 0)
	{
		const auto translated = Label(label);
		return ImGui::InputScalar(translated.c_str(), dataType, data, step, stepFast, format, flags);
	}
}
