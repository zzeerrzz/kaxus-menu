#pragma once
#include <algorithm>
#include <cmath>
#include <imgui_internal.h>

namespace ImGui
{
    // Shared label/value row. Leave the value visible even in a narrow column.
    inline void DrawSliderHeader(ImDrawList* drawList, ImVec2 pos, float width,
        const char* label, const char* labelEnd, const char* value, const char* valueEnd)
    {
        const float right = pos.x + width;
        const float bottom = pos.y + GetTextLineHeight();
        const float valueX = std::max(pos.x, right - CalcTextSize(value, valueEnd).x);
        const float labelRight = valueX - GetStyle().ItemInnerSpacing.x;
        if (labelEnd != label && labelRight > pos.x)
            RenderTextEllipsis(drawList, pos, ImVec2(labelRight, bottom), labelRight, label, labelEnd, nullptr);

        RenderTextClipped(ImVec2(valueX, pos.y), ImVec2(right, bottom), value, valueEnd,
            nullptr, ImVec2(1.0f, 0.0f));
    }

    inline bool SliderFilled(const char* label, ImGuiDataType type, void* value, const void* min,
        const void* max, const char* format, ImGuiSliderFlags flags)
    {
        if (GetCurrentWindowRead()->SkipItems)
            return false;

        const bool showHeader = format && *format;
        const float width = CalcItemWidth();
        const ImVec2 headerPos = GetCursorScreenPos();
        if (showHeader)
        {
            const ImGuiNextItemData sliderData = GImGui->NextItemData;
            GImGui->NextItemData.ClearFlags();
            BeginGroup();
            Dummy(ImVec2(width, GetTextLineHeight()));
            GImGui->NextItemData = sliderData;
        }

        // Keep ImGui's drag, keyboard/gamepad and direct numeric input behavior.
        PushID(label);
        constexpr const char* sliderId = "##Slider";
        const bool editing = TempInputIsActive(GetID(sliderId));
        const ImVec4 transparent(0, 0, 0, 0);
        if (!editing)
        {
            PushStyleColor(ImGuiCol_Text, transparent);
            PushStyleColor(ImGuiCol_FrameBg, transparent);
            PushStyleColor(ImGuiCol_FrameBgHovered, transparent);
            PushStyleColor(ImGuiCol_FrameBgActive, transparent);
        }
        PushStyleColor(ImGuiCol_SliderGrab, transparent);
        PushStyleColor(ImGuiCol_SliderGrabActive, transparent);
        PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        PushStyleVar(ImGuiStyleVar_GrabMinSize, 1.0f);
        SetNextItemWidth(width);
        const bool changed = SliderScalar(sliderId, type, value, min, max, format, flags);
        PopStyleVar(2);
        PopStyleColor(editing ? 2 : 6);
        PopID();

        auto* drawList = GetWindowDrawList();
        if (IsItemVisible() && !TempInputIsActive(GetItemID()))
        {
            const auto fraction = [](auto v, auto low, auto high) {
                if (low == high)
                    return 0.0f;
                const double ratio = (double(v) - low) / (double(high) - low);
                return std::isfinite(ratio) ? static_cast<float>(std::clamp(ratio, 0.0, 1.0)) : 0.0f;
            };
            const float fill = type == ImGuiDataType_S32
                ? fraction(*static_cast<int*>(value), *static_cast<const int*>(min), *static_cast<const int*>(max))
                : fraction(*static_cast<float*>(value), *static_cast<const float*>(min), *static_cast<const float*>(max));

            constexpr float rounding = 4.0f;
            const ImVec2 itemMin = GetItemRectMin();
            const ImVec2 itemMax = GetItemRectMax();
            const float height = std::min(11.0f, itemMax.y - itemMin.y);
            const float y = (itemMin.y + itemMax.y - height) * 0.5f;
            drawList->AddRectFilled(ImVec2(itemMin.x, y), ImVec2(itemMax.x, y + height),
                GetColorU32(ImVec4(0.14f, 0.13f, 0.17f, 1.0f)), rounding);
            const float filled = (itemMax.x - itemMin.x) * fill;
            if (filled > 0.0f)
                drawList->AddRectFilled(ImVec2(itemMin.x, y), ImVec2(itemMin.x + filled, y + height),
                    GetColorU32(ImGuiCol_CheckMark), std::min(rounding, filled * 0.5f));
        }

        if (showHeader)
        {
            char text[64];
            const char* end = text + DataTypeFormatString(text, IM_ARRAYSIZE(text), type, value, format);
            DrawSliderHeader(drawList, headerPos, width, label, FindRenderedTextEnd(label), text, end);
            EndGroup();
        }
        return changed;
    }

    inline bool SliderFloatFilled(const char* label, float* value, float min, float max,
        const char* format = "", ImGuiSliderFlags flags = 0)
    {
        if (!format || !*format)
            flags |= ImGuiSliderFlags_NoRoundToFormat;
        return SliderFilled(label, ImGuiDataType_Float, value, &min, &max, format, flags);
    }

    inline bool SliderIntFilled(const char* label, int* value, int min, int max,
        const char* format = "%d", ImGuiSliderFlags flags = 0)
    {
        return SliderFilled(label, ImGuiDataType_S32, value, &min, &max, format, flags);
    }
}
