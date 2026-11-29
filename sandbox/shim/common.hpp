#pragma once
// Sandbox stand-in for NexusV2's src/common.hpp: the same standard headers and
// helpers, without AsyncLogger and MinHook (no game process to hook here).
#include <windows.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <imgui.h>
#include <iostream>
#include <map>
#include <memory>
#include <string_view>
#include <thread>
#include <vector>
#include <stack>
#include <unordered_set>
#include <nlohmann/json.hpp>
#include "LogShim.hpp"
#include "core/localization/LocalizedImGui.hpp"

#undef Yield

#ifndef HEX
#define HEX(value) "0x" << std::hex << std::uppercase << DWORD64(value) << std::dec << std::nouppercase
#endif

namespace Nexus
{
	using namespace std::chrono_literals;
	using namespace std::string_view_literals;
}
