#include "Toggle.hpp"
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include <cmath>

namespace Nexus
{
	bool DrawToggle(const char* label, bool* value, float width)
	{
		constexpr float size = 18.0f;
		constexpr float rounding = 6.0f;
		constexpr float rowH = 22.0f;
		constexpr float labelGap = 10.0f;

		const char* labelEnd = label;
		while (*labelEnd && !(labelEnd[0] == '#' && labelEnd[1] == '#'))
			labelEnd++;
		const bool hasLabel = labelEnd > label;

		float itemW = width;
		if (width < 0.0f)
			itemW = ImGui::GetContentRegionAvail().x;
		else if (width == 0.0f)
			itemW = 2.0f + size + (hasLabel ? labelGap + ImGui::CalcTextSize(label, labelEnd).x : 2.0f);

		const ImVec2 p = ImGui::GetCursorScreenPos();

		ImGui::PushID(label);
		const bool pressed = ImGui::InvisibleButton("##toggle", ImVec2(std::max(itemW, size + 4.0f), rowH), ImGuiButtonFlags_EnableNav);
		ImGui::PopID();

		bool changed = false;
		if (pressed)
		{
			*value = !*value;
			changed = true;
		}

		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec4& ac = g_ThemeSettings.AccentColor;
		const ImVec2 boxMin(p.x + 2.0f, p.y + (rowH - size) / 2.0f);
		const ImVec2 boxMax(boxMin.x + size, boxMin.y + size);

		if (*value)
		{
			dl->AddRectFilled(boxMin, boxMax, ImGui::GetColorU32(ac), rounding);
			dl->AddRect(ImVec2(boxMin.x - 0.5f, boxMin.y - 0.5f), ImVec2(boxMax.x + 0.5f, boxMax.y + 0.5f),
				ImGui::GetColorU32(ImVec4(ac.x, ac.y, ac.z, 0.3f)), rounding + 0.5f, 0, 1.0f);

			const float pulse = 2.0f + 1.5f * sinf((float)ImGui::GetTime() * 3.0f);
			dl->AddCircleFilled(ImVec2(boxMin.x + size / 2.0f, boxMin.y + size / 2.0f), pulse,
				ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 0.86f)), 16);
		}
		else
		{
			dl->AddRectFilled(boxMin, boxMax, ImGui::GetColorU32(ImVec4(0.15f, 0.15f, 0.18f, 1.0f)), rounding);
			dl->AddRect(boxMin, boxMax, ImGui::GetColorU32(ImVec4(0.3f, 0.3f, 0.35f, 0.5f)), rounding, 0, 1.0f);
		}

		if (hasLabel)
		{
			const float textX = boxMax.x + labelGap;
			const float textY = p.y + (rowH - ImGui::GetTextLineHeight()) / 2.0f;
			const ImVec4 clip(textX, textY, ImGui::GetItemRectMax().x + 1.0f, textY + ImGui::GetTextLineHeight() + 2.0f);
			dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(textX, textY), ImGui::GetColorU32(ImGuiCol_Text), label, labelEnd, 0.0f, &clip);
		}

		return changed;
	}
}
