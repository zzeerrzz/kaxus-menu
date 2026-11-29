#pragma once
#include <windows.h>
#include "types/script/types.hpp"
#include "core/backend/ScriptMgr.hpp" // For ScriptMgr::Yield

using DWORD = unsigned long;

namespace Nexus 
{
    inline void scriptWait(int ms)
    {
        Nexus::ScriptMgr::Yield(std::chrono::milliseconds(ms));
    }
}

using namespace Nexus;
