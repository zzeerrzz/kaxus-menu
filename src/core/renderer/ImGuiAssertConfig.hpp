#pragma once

// assert() goes through _wassert and bypasses the CRT report hook used by the
// DLL. Route Debug ImGui failures through that hook before stopping, so the
// first failure (not the later DLL teardown error) has a usable stack trace.
#if defined(_DEBUG) && defined(_MSC_VER)
#include <crtdbg.h>
#include <cstdlib>
#define IM_ASSERT(expression) do { if (!(expression)) { \
    if (_CrtDbgReport(_CRT_ASSERT, __FILE__, __LINE__, nullptr, "%s", #expression) == 1) __debugbreak(); \
    std::abort(); \
} } while (0)
#endif
