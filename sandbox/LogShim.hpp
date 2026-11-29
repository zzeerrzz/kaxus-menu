#pragma once
// The sandbox has no AsyncLogger: LOG(...) << ... is accepted and dropped.
#ifndef LOG
struct KaxusLogSink
{
    template<typename T>
    KaxusLogSink& operator<<(const T&) { return *this; }
};
#define LOG(level) KaxusLogSink{}
#endif
