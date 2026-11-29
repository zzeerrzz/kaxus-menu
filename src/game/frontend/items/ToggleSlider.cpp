#include "Items.hpp"
#include "core/commands/Commands.hpp"
#include "core/commands/FloatCommand.hpp"
#include "core/commands/BoolCommand.hpp"
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include "core/frontend/widgets/imgui_filled_slider.hpp"
#include "core/localization/Localization.hpp"
#include <cstdio>
#include <cmath>

namespace Nexus
{
	ToggleSlider::ToggleSlider(joaat_t bool_id, joaat_t float_id, const std::string& label_override) :
	    m_BoolCommand(Commands::GetCommand<BoolCommand>(bool_id)),
	    m_FloatCommand(Commands::GetCommand<FloatCommand>(float_id)),
	    m_LabelOverride(label_override)
	{
	}

	void ToggleSlider::Draw()
	{
		if (!m_BoolCommand || !m_FloatCommand)
		{
			Nexus::LocalizedImGui::Text("Unknown toggle slider!");
			return;
		}

		bool enabled = m_BoolCommand->GetState();
		float value = m_FloatCommand->GetState();
		const auto translatedLabel = Localization::Translate(!m_LabelOverride.empty() ? m_LabelOverride : m_FloatCommand->GetLabel());
		const char* label = translatedLabel.c_str();

		ImGui::BeginGroup();

		// Row 1: [Toggle] Label | Value
		ImVec2 p = ImGui::GetCursorScreenPos();
		float availWidth = ImGui::GetContentRegionAvail().x;
		float toggleSize = 18.0f;
		float rounding = 6.0f; // App-icon style rounding
		float rowH = 22.0f;
		ImDrawList* dl = ImGui::GetWindowDrawList();

		// Toggle button (left side)
		char toggleId[64];
		snprintf(toggleId, sizeof(toggleId), "##toggle_%s", label);
		const bool pressed = ImGui::InvisibleButton(toggleId, ImVec2(toggleSize + 5, rowH), ImGuiButtonFlags_EnableNav);

		if (pressed)
		{
			enabled = !enabled;
			m_BoolCommand->SetState(enabled);
		}

		// Toggle box position (vertically centered)
		float boxX = p.x + 2.0f;
		float boxY = p.y + (rowH - toggleSize) / 2.0f;

		if (enabled)
		{
			// Filled rounded square (accent color)
			dl->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + toggleSize, boxY + toggleSize),
				ImGui::GetColorU32(g_ThemeSettings.AccentColor), rounding);
			dl->AddRect(ImVec2(boxX - 0.5f, boxY - 0.5f), ImVec2(boxX + toggleSize + 0.5f, boxY + toggleSize + 0.5f),
				ImGui::GetColorU32(ImVec4(g_ThemeSettings.AccentColor.x, g_ThemeSettings.AccentColor.y, g_ThemeSettings.AccentColor.z, 0.3f)),
				rounding + 0.5f, 0, 1.0f);

			// PULSING DOT (synced via ImGui::GetTime())
			float t = (float)ImGui::GetTime();
			float pulse = 2.0f + 1.5f * sinf(t * 3.0f);
			float cx = boxX + toggleSize / 2.0f;
			float cy = boxY + toggleSize / 2.0f;
			dl->AddCircleFilled(ImVec2(cx, cy), pulse, IM_COL32(255, 255, 255, 220), 16);
		}
		else
		{
			dl->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + toggleSize, boxY + toggleSize),
				ImGui::GetColorU32(ImVec4(0.15f, 0.15f, 0.18f, 1.0f)), rounding);
			dl->AddRect(ImVec2(boxX, boxY), ImVec2(boxX + toggleSize, boxY + toggleSize),
				ImGui::GetColorU32(ImVec4(0.3f, 0.3f, 0.35f, 0.5f)), rounding, 0, 1.0f);
		}

		// Label (clipped to content region)
		float textX = boxX + toggleSize + 10.0f;
		float textY = p.y + (rowH - ImGui::GetTextLineHeight()) / 2.0f;
		float rightEdge = p.x + availWidth;

		char valStr[32];
		snprintf(valStr, sizeof(valStr), "%.3f", value);
		float valWidth = ImGui::CalcTextSize(valStr).x;
		float labelClipX = rightEdge - valWidth - 8.0f;
		ImVec4 labelClip(textX, textY, labelClipX, textY + ImGui::GetTextLineHeight() + 2.0f);
		dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(textX, textY), IM_COL32_WHITE, label, nullptr, 0.0f, &labelClip);

		// Value (right aligned, clipped)
		float valX = rightEdge - valWidth;
		ImVec4 valClip(valX, textY, rightEdge, textY + ImGui::GetTextLineHeight() + 2.0f);
		dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(valX, textY), ImGui::GetColorU32(ImVec4(1,1,1,0.7f)), valStr, nullptr, 0.0f, &valClip);

		ImGui::Dummy(ImVec2(0, rowH)); // Space for row 1

		// Row 2: Slider
		char sliderId[64];
		snprintf(sliderId, sizeof(sliderId), "##slider_%s", label);
		ImGui::SetNextItemWidth(-1);
		float minVal = m_FloatCommand->GetMinimum().value_or(1.0f);
		float maxVal = m_FloatCommand->GetMaximum().value_or(150.0f);

		if (ImGui::SliderFloatFilled(sliderId, &value, minVal, maxVal))
		{
			m_FloatCommand->SetState(value);
		}

		ImGui::EndGroup();
	}

	std::string_view ToggleSlider::GetName()
	{
		if (!m_FloatCommand) return "Unknown toggle slider!";
		return !m_LabelOverride.empty() ? m_LabelOverride : m_FloatCommand->GetLabel();
	}

	std::string_view ToggleSlider::GetDescription()
	{
		if (m_FloatCommand) return m_FloatCommand->GetDescription();
		if (m_BoolCommand) return m_BoolCommand->GetDescription();
		return "";
	}

	joaat_t ToggleSlider::GetId()
	{
		return m_FloatCommand ? m_FloatCommand->GetHash() : 0;
	}
}
