#pragma once
#include <windows.h>
#include <algorithm>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stack>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include "LogShim.hpp"
#include "core/localization/LocalizedImGui.hpp"

#undef Yield
