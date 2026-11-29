#pragma once

#include "common.hpp"
#include "core/util/Joaat.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>

#include <GTAVMenuBase/menu.h>

namespace Nexus::NativeMenuUi
{
	bool UpdateNativeTextInput();
	void BeginNativeTextInput(std::string_view initial, int maxLength, std::function<void(std::string)> commit);

	void RenderBoolCommand(NativeMenu::Menu& menu, Nexus::joaat_t id);

	uint64_t ParseRockstarId(std::string_view input);

template <size_t N>
void CopyTextBuffer(char (&destination)[N], std::string_view value)
{
	const size_t count = std::min(value.size(), N - 1);
	std::memcpy(destination, value.data(), count);
	destination[count] = '\0';
}

} // namespace Nexus::NativeMenuUi