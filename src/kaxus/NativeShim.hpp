#pragma once
// The GTA V natives the Nexus UI (GTAVMenuBase + Nexus.cpp) uses to draw and to
// read input, done with ImGui: rectangles, sprites, text, screen size, controls.
// Coordinates are GTA's: 0..1 across and down the screen, rectangles and sprites
// given by their centre. Everything is drawn into ImGui's background draw list,
// in call order, so the ImGui overlay of Nexus.cpp lands on top.
#include <cstdint>
#include <tuple>
#include <type_traits>

namespace Kaxus::Shim
{
	// Native indices, as in Natives.hpp's NativeIndex.
	namespace Idx
	{
		constexpr int HAS_STREAMED_TEXTURE_DICT_LOADED = 1078;
		constexpr int DRAW_RECT = 1080;
		constexpr int SET_SCRIPT_GFX_ALIGN = 1083;
		constexpr int RESET_SCRIPT_GFX_ALIGN = 1084;
		constexpr int GET_SAFE_ZONE_SIZE = 1087;
		constexpr int DRAW_SPRITE = 1088;
		constexpr int GET_ACTUAL_SCREEN_RESOLUTION = 1113;
		constexpr int GET_ASPECT_RATIO = 1114;
		constexpr int HAS_SCALEFORM_MOVIE_LOADED = 1337;
		constexpr int BEGIN_TEXT_COMMAND_DISPLAY_TEXT = 1474;
		constexpr int END_TEXT_COMMAND_DISPLAY_TEXT = 1475;
		constexpr int BEGIN_TEXT_COMMAND_GET_SCREEN_WIDTH_OF_DISPLAY_TEXT = 1476;
		constexpr int END_TEXT_COMMAND_GET_SCREEN_WIDTH_OF_DISPLAY_TEXT = 1477;
		constexpr int ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME = 1497;
		constexpr int SET_TEXT_SCALE = 1569;
		constexpr int SET_TEXT_COLOUR = 1570;
		constexpr int SET_TEXT_CENTRE = 1571;
		constexpr int SET_TEXT_RIGHT_JUSTIFY = 1572;
		constexpr int SET_TEXT_JUSTIFICATION = 1573;
		constexpr int SET_TEXT_WRAP = 1575;
		constexpr int SET_TEXT_FONT = 1578;
		constexpr int GET_FRAME_TIME = 2070;
		constexpr int GET_HASH_KEY = 2093;
		constexpr int DISPLAY_ONSCREEN_KEYBOARD = 2285;
		constexpr int UPDATE_ONSCREEN_KEYBOARD = 2286;
		constexpr int GET_ONSCREEN_KEYBOARD_RESULT = 2287;
		constexpr int IS_CONTROL_PRESSED = 3814;
		constexpr int IS_CONTROL_JUST_PRESSED = 3816;
		constexpr int IS_CONTROL_JUST_RELEASED = 3817;
		constexpr int IS_DISABLED_CONTROL_PRESSED = 3824;
		constexpr int IS_DISABLED_CONTROL_JUST_PRESSED = 3826;
		constexpr int IS_DISABLED_CONTROL_JUST_RELEASED = 3827;
		constexpr int GET_CONTROL_INSTRUCTIONAL_BUTTONS_STRING = 3836;
	}

	void DrawRect(float x, float y, float w, float h, int r, int g, int b, int a);
	void DrawSprite(const char* dict, const char* name, float x, float y, float w, float h, float heading,
		int r, int g, int b, int a);
	void GfxAlign(int horizontal, int vertical);
	void GfxAlignReset();
	float SafeZoneSize();
	void ScreenResolution(int* x, int* y);
	float AspectRatio();
	void TextBegin(const char* format);
	void TextAdd(const char* text);
	void TextFont(int font);
	void TextScale(float size);
	void TextColour(int r, int g, int b, int a);
	void TextJustify(int justify);
	void TextWrap(float start, float end);
	void TextDraw(float x, float y);
	float TextWidth();
	float FrameTime();
	std::uint32_t Joaat(const char* text);
	void KeyboardOpen(const char* defaultText, int maxLength);
	int KeyboardUpdate();
	const char* KeyboardResult();
	bool ControlPressed(int action);
	bool ControlJustPressed(int action);
	bool ControlJustReleased(int action);
	const char* ControlButtonString(int action);

	// Once per frame, before the menu runs: what the controls did since the last frame.
	void BeginFrame();

	template<std::size_t I, typename... A>
	decltype(auto) Arg(A&&... args)
	{
		return std::get<I>(std::forward_as_tuple(std::forward<A>(args)...));
	}

	template<int index, typename Ret, typename... A>
	Ret Call(A&&... a)
	{
		using namespace Idx;
#define KX_A(i) Arg<i>(std::forward<A>(a)...)
		if constexpr (index == DRAW_RECT)
			DrawRect(KX_A(0), KX_A(1), KX_A(2), KX_A(3), KX_A(4), KX_A(5), KX_A(6), KX_A(7));
		else if constexpr (index == DRAW_SPRITE)
			DrawSprite(KX_A(0), KX_A(1), KX_A(2), KX_A(3), KX_A(4), KX_A(5), KX_A(6), KX_A(7), KX_A(8), KX_A(9), KX_A(10));
		else if constexpr (index == HAS_STREAMED_TEXTURE_DICT_LOADED || index == HAS_SCALEFORM_MOVIE_LOADED)
			return Ret(1);
		else if constexpr (index == SET_SCRIPT_GFX_ALIGN)
			GfxAlign(KX_A(0), KX_A(1));
		else if constexpr (index == RESET_SCRIPT_GFX_ALIGN)
			GfxAlignReset();
		else if constexpr (index == GET_SAFE_ZONE_SIZE)
			return SafeZoneSize();
		else if constexpr (index == GET_ACTUAL_SCREEN_RESOLUTION)
			ScreenResolution(KX_A(0), KX_A(1));
		else if constexpr (index == GET_ASPECT_RATIO)
			return AspectRatio();
		else if constexpr (index == BEGIN_TEXT_COMMAND_DISPLAY_TEXT || index == BEGIN_TEXT_COMMAND_GET_SCREEN_WIDTH_OF_DISPLAY_TEXT)
			TextBegin(KX_A(0));
		else if constexpr (index == ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME)
			TextAdd(KX_A(0));
		else if constexpr (index == SET_TEXT_FONT)
			TextFont(KX_A(0));
		else if constexpr (index == SET_TEXT_SCALE)
			TextScale(KX_A(1));
		else if constexpr (index == SET_TEXT_COLOUR)
			TextColour(KX_A(0), KX_A(1), KX_A(2), KX_A(3));
		else if constexpr (index == SET_TEXT_JUSTIFICATION)
			TextJustify(KX_A(0));
		else if constexpr (index == SET_TEXT_CENTRE)
		{
			if (KX_A(0))
				TextJustify(0);
		}
		else if constexpr (index == SET_TEXT_RIGHT_JUSTIFY)
		{
			if (KX_A(0))
				TextJustify(2);
		}
		else if constexpr (index == SET_TEXT_WRAP)
			TextWrap(KX_A(0), KX_A(1));
		else if constexpr (index == END_TEXT_COMMAND_DISPLAY_TEXT)
			TextDraw(KX_A(0), KX_A(1));
		else if constexpr (index == END_TEXT_COMMAND_GET_SCREEN_WIDTH_OF_DISPLAY_TEXT)
			return TextWidth();
		else if constexpr (index == GET_FRAME_TIME)
			return FrameTime();
		else if constexpr (index == GET_HASH_KEY)
			return Ret(Joaat(KX_A(0)));
		else if constexpr (index == DISPLAY_ONSCREEN_KEYBOARD)
			KeyboardOpen(KX_A(3), KX_A(7));
		else if constexpr (index == UPDATE_ONSCREEN_KEYBOARD)
			return KeyboardUpdate();
		else if constexpr (index == GET_ONSCREEN_KEYBOARD_RESULT)
			return KeyboardResult();
		else if constexpr (index == IS_CONTROL_PRESSED || index == IS_DISABLED_CONTROL_PRESSED)
			return Ret(ControlPressed(KX_A(1)));
		else if constexpr (index == IS_CONTROL_JUST_PRESSED || index == IS_DISABLED_CONTROL_JUST_PRESSED)
			return Ret(ControlJustPressed(KX_A(1)));
		else if constexpr (index == IS_CONTROL_JUST_RELEASED || index == IS_DISABLED_CONTROL_JUST_RELEASED)
			return Ret(ControlJustReleased(KX_A(1)));
		else if constexpr (index == GET_CONTROL_INSTRUCTIONAL_BUTTONS_STRING)
			return ControlButtonString(KX_A(1));
		else if constexpr (!std::is_void_v<Ret>)
			return Ret{};
#undef KX_A
	}
}
