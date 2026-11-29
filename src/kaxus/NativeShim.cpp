#include "kaxus/NativeShim.hpp"
#include "game/frontend/Menu.hpp"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Kaxus::Shim
{
	namespace
	{
		// GTA text scale to ImGui pixels: a scale of 1.0 is this share of the screen height.
		constexpr float kTextHeight = 0.072f;
		// GTA's safe zone setting (GET_SAFE_ZONE_SIZE): 1.0 is the whole screen.
		constexpr float kSafeZone = 1.0f;
		// SET_SCRIPT_GFX_ALIGN('L', 'T'): draws are placed from the safe zone's top-left corner.
		bool g_AlignLeft = false;
		bool g_AlignTop = false;

		ImVec2 Aligned(float x, float y)
		{
			const float offset = (1.0f - kSafeZone) * 0.5f;
			return {x + (g_AlignLeft ? offset : 0.0f), y + (g_AlignTop ? offset : 0.0f)};
		}

		struct TextState
		{
			std::string text;
			int font = 0;
			float scale = 1.0f;
			ImU32 colour = IM_COL32_WHITE;
			int justify = 1;
			float wrapStart = 0.0f;
			float wrapEnd = 1.0f;
		} g_Text;

		ImVec2 Screen()
		{
			const auto size = ImGui::GetIO().DisplaySize;
			return {std::max(size.x, 1.0f), std::max(size.y, 1.0f)};
		}

		ImDrawList* List()
		{
			return ImGui::GetBackgroundDrawList();
		}

		ImFont* Font()
		{
			using namespace Nexus::Menu::Font;
			ImFont* font = g_SelectedFontIndex > 0 ? GetActiveFont() : g_SidebarFont;
			return font ? font : ImGui::GetFont();
		}

		float PixelSize(float scale)
		{
			return std::max(6.0f, scale * kTextHeight * Screen().y);
		}

		ImU32 Rgba(int r, int g, int b, int a)
		{
			return IM_COL32(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255), std::clamp(a, 0, 255));
		}

		void ResetText()
		{
			g_Text = TextState{};
		}

		// Controls: GTA's control ids, the ImGui keys that stand for them (pad, and the
		// keyboard where GTA PC has no VK path in GTAVMenuBase).
		const std::unordered_map<int, std::vector<ImGuiKey>>& Bindings()
		{
			static const std::unordered_map<int, std::vector<ImGuiKey>> map{
				{172, {ImGuiKey_GamepadDpadUp}},    // INPUT_CELLPHONE_UP
				{173, {ImGuiKey_GamepadDpadDown}},  // INPUT_CELLPHONE_DOWN
				{174, {ImGuiKey_GamepadDpadLeft}},  // INPUT_CELLPHONE_LEFT
				{175, {ImGuiKey_GamepadDpadRight}}, // INPUT_CELLPHONE_RIGHT
				{176, {ImGuiKey_GamepadFaceDown}},  // INPUT_CELLPHONE_SELECT
				{177, {ImGuiKey_GamepadFaceRight}}, // INPUT_CELLPHONE_CANCEL
				{187, {ImGuiKey_GamepadDpadDown}},  // INPUT_FRONTEND_DOWN
				{188, {ImGuiKey_GamepadDpadUp}},    // INPUT_FRONTEND_UP
				{189, {ImGuiKey_GamepadDpadLeft}},  // INPUT_FRONTEND_LEFT
				{190, {ImGuiKey_GamepadDpadRight}}, // INPUT_FRONTEND_RIGHT
				{201, {ImGuiKey_GamepadFaceDown}},  // INPUT_FRONTEND_ACCEPT
				{202, {ImGuiKey_GamepadFaceRight}}, // INPUT_FRONTEND_CANCEL
				{203, {ImGuiKey_GamepadFaceLeft, ImGuiKey_Space}}, // INPUT_FRONTEND_X
				{204, {ImGuiKey_GamepadFaceUp, ImGuiKey_Tab}},     // INPUT_FRONTEND_Y
				{205, {ImGuiKey_GamepadL1, ImGuiKey_Q}},           // INPUT_FRONTEND_LB
				{206, {ImGuiKey_GamepadR1, ImGuiKey_E}},           // INPUT_FRONTEND_RB
			};
			return map;
		}

		const std::vector<ImGuiKey>* KeysFor(int action)
		{
			const auto& map = Bindings();
			const auto found = map.find(action);
			return found == map.end() ? nullptr : &found->second;
		}

		// On-screen keyboard: an ImGui popup in place of GTA's.
		struct Keyboard
		{
			bool open = false;
			int status = 1; // GTA: 0 editing, 1 done, 2 cancelled
			char buffer[256]{};
			int maxLength = 64;
			bool focus = false;
		} g_Keyboard;

		void DrawKeyboard()
		{
			if (!g_Keyboard.open)
				return;
			const auto screen = Screen();
			ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.4f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
			ImGui::SetNextWindowSize(ImVec2(std::min(520.0f, screen.x - 40.0f), 0.0f), ImGuiCond_Always);
			if (ImGui::Begin("##KaxusOnscreenKeyboard", nullptr,
					ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
			{
				if (g_Keyboard.focus)
				{
					ImGui::SetKeyboardFocusHere();
					g_Keyboard.focus = false;
				}
				ImGui::SetNextItemWidth(-1);
				const int limit = std::clamp(g_Keyboard.maxLength + 1, 2, static_cast<int>(sizeof(g_Keyboard.buffer)));
				if (ImGui::InputText("##text", g_Keyboard.buffer, limit, ImGuiInputTextFlags_EnterReturnsTrue))
				{
					g_Keyboard.status = 1;
					g_Keyboard.open = false;
				}
				else if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight))
				{
					g_Keyboard.status = 2;
					g_Keyboard.open = false;
				}
			}
			ImGui::End();
		}

		void Arrow(ImDrawList* list, ImVec2 centre, ImVec2 half, float heading, ImU32 colour, bool left)
		{
			// A filled chevron pointing right (or left), turned by heading degrees.
			const float s = left ? -1.0f : 1.0f;
			ImVec2 p[3] = {{-0.45f * s, -0.7f}, {0.55f * s, 0.0f}, {-0.45f * s, 0.7f}};
			const float rad = heading * 3.14159265f / 180.0f;
			const float c = std::cos(rad), sn = std::sin(rad);
			// commonmenu arrows: the arrow fills about the middle half of the texture.
			const float r = std::min(half.x, half.y) * 0.5f;
			for (auto& v : p)
				v = ImVec2(centre.x + (v.x * c - v.y * sn) * r, centre.y + (v.x * sn + v.y * c) * r);
			list->AddTriangleFilled(p[0], p[1], p[2], colour);
		}
	}

	void BeginFrame()
	{
		DrawKeyboard();
	}

	void DrawRect(float x, float y, float w, float h, int r, int g, int b, int a)
	{
		const auto s = Screen();
		const auto at = Aligned(x, y);
		x = at.x;
		y = at.y;
		List()->AddRectFilled(ImVec2((x - w * 0.5f) * s.x, (y - h * 0.5f) * s.y),
			ImVec2((x + w * 0.5f) * s.x, (y + h * 0.5f) * s.y), Rgba(r, g, b, a));
	}

	void DrawSprite(const char* dict, const char* name, float x, float y, float w, float h, float heading,
		int r, int g, int b, int a)
	{
		const auto s = Screen();
		const auto at = Aligned(x, y);
		x = at.x;
		y = at.y;
		const ImVec2 min((x - w * 0.5f) * s.x, (y - h * 0.5f) * s.y);
		const ImVec2 max((x + w * 0.5f) * s.x, (y + h * 0.5f) * s.y);
		const ImVec2 centre((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
		const ImVec2 half((max.x - min.x) * 0.5f, (max.y - min.y) * 0.5f);
		const ImU32 colour = Rgba(r, g, b, a);
		auto* list = List();
		const std::string_view n = name ? name : "";
		const std::string_view d = dict ? dict : "";

		if (d == "commonmenu" && (n == "gradient_bgd" || n == "interaction_bgd"))
		{
			// Dark panel, slightly lighter at the top (the texture is a soft vertical gradient).
			const ImU32 top = colour;
			const ImU32 bottom = Rgba(r * 3 / 4, g * 3 / 4, b * 3 / 4, a);
			list->AddRectFilledMultiColor(min, max, top, top, bottom, bottom);
		}
		else if (d == "commonmenu" && n == "gradient_nav")
		{
			// Highlight bar: solid, fading a little to the right.
			const ImU32 right = Rgba(r, g, b, a * 4 / 5);
			list->AddRectFilledMultiColor(min, max, colour, right, right, colour);
		}
		else if (d == "commonmenu" && n.starts_with("shop_box_"))
		{
			const bool ticked = n.find("tick") != std::string_view::npos;
			const float side = std::min(half.x, half.y) * 1.6f;
			const ImVec2 bmin(centre.x - side * 0.5f, centre.y - side * 0.5f);
			const ImVec2 bmax(centre.x + side * 0.5f, centre.y + side * 0.5f);
			const float rounding = side * 0.18f;
			if (ticked)
			{
				list->AddRectFilled(bmin, bmax, colour, rounding);
				const ImU32 mark = n.ends_with("b") ? IM_COL32(20, 20, 24, 255) : IM_COL32(12, 12, 16, 255);
				const ImVec2 p1(bmin.x + side * 0.22f, bmin.y + side * 0.52f);
				const ImVec2 p2(bmin.x + side * 0.42f, bmin.y + side * 0.72f);
				const ImVec2 p3(bmin.x + side * 0.78f, bmin.y + side * 0.30f);
				list->AddLine(p1, p2, mark, std::max(1.5f, side * 0.12f));
				list->AddLine(p2, p3, mark, std::max(1.5f, side * 0.12f));
			}
			else
				list->AddRect(bmin, bmax, colour, rounding, 0, std::max(1.2f, side * 0.09f));
		}
		else if (d == "commonmenu" && (n == "arrowright" || n == "arrowleft"))
			Arrow(list, centre, half, heading, colour, n == "arrowleft");
		else
			list->AddRectFilled(min, max, colour);
	}

	void GfxAlign(int horizontal, int vertical)
	{
		g_AlignLeft = horizontal == 'L';
		g_AlignTop = vertical == 'T';
	}

	void GfxAlignReset()
	{
		g_AlignLeft = g_AlignTop = false;
	}

	float SafeZoneSize()
	{
		return kSafeZone;
	}

	void ScreenResolution(int* x, int* y)
	{
		const auto s = Screen();
		if (x)
			*x = static_cast<int>(s.x);
		if (y)
			*y = static_cast<int>(s.y);
	}

	float AspectRatio()
	{
		const auto s = Screen();
		return s.x / s.y;
	}

	void TextBegin(const char*)
	{
		g_Text.text.clear();
	}

	void TextAdd(const char* text)
	{
		if (text)
			g_Text.text += text;
	}

	void TextFont(int font)
	{
		g_Text.font = font;
	}

	void TextScale(float size)
	{
		g_Text.scale = size;
	}

	void TextColour(int r, int g, int b, int a)
	{
		g_Text.colour = Rgba(r, g, b, a);
	}

	void TextJustify(int justify)
	{
		g_Text.justify = justify;
	}

	void TextWrap(float start, float end)
	{
		g_Text.wrapStart = start;
		g_Text.wrapEnd = end;
	}

	void TextDraw(float x, float y)
	{
		const auto s = Screen();
		ImFont* font = Font();
		const float size = PixelSize(g_Text.scale);
		const char* text = g_Text.text.c_str();
		const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
		const auto at = Aligned(x, y);
		const float alignShift = at.x - x;
		y = at.y;
		float px = at.x * s.x;
		if (g_Text.justify == 0)
			px -= extent.x * 0.5f;
		else if (g_Text.justify == 2)
			px = (g_Text.wrapEnd + alignShift) * s.x - extent.x;
		List()->AddText(font, size, ImVec2(std::round(px), std::round(y * s.y)), g_Text.colour, text);
		ResetText();
	}

	float TextWidth()
	{
		const float width = Font()->CalcTextSizeA(PixelSize(g_Text.scale), FLT_MAX, 0.0f, g_Text.text.c_str()).x;
		ResetText();
		return width / Screen().x;
	}

	float FrameTime()
	{
		return ImGui::GetIO().DeltaTime;
	}

	std::uint32_t Joaat(const char* text)
	{
		std::uint32_t h = 0;
		for (const char* c = text ? text : ""; *c; ++c)
		{
			h += static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(*c)));
			h += h << 10;
			h ^= h >> 6;
		}
		h += h << 3;
		h ^= h >> 11;
		h += h << 15;
		return h;
	}

	void KeyboardOpen(const char* defaultText, int maxLength)
	{
		g_Keyboard.open = true;
		g_Keyboard.status = 0;
		g_Keyboard.maxLength = maxLength;
		g_Keyboard.focus = true;
		std::strncpy(g_Keyboard.buffer, defaultText ? defaultText : "", sizeof(g_Keyboard.buffer) - 1);
	}

	int KeyboardUpdate()
	{
		return g_Keyboard.open ? 0 : g_Keyboard.status;
	}

	const char* KeyboardResult()
	{
		return g_Keyboard.buffer;
	}

	bool ControlPressed(int action)
	{
		if (const auto* keys = KeysFor(action))
			return std::any_of(keys->begin(), keys->end(), [](ImGuiKey key) { return ImGui::IsKeyDown(key); });
		return false;
	}

	bool ControlJustPressed(int action)
	{
		if (const auto* keys = KeysFor(action))
			return std::any_of(keys->begin(), keys->end(), [](ImGuiKey key) { return ImGui::IsKeyPressed(key, false); });
		return false;
	}

	bool ControlJustReleased(int action)
	{
		if (const auto* keys = KeysFor(action))
			return std::any_of(keys->begin(), keys->end(), [](ImGuiKey key) { return ImGui::IsKeyReleased(key); });
		return false;
	}

	const char* ControlButtonString(int)
	{
		return "";
	}
}
