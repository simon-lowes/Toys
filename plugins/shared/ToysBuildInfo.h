#pragma once

#include <juce_core/juce_core.h>

#ifndef TOYS_VERSION_STR
 #define TOYS_VERSION_STR "1.0.0"
#endif

#ifndef TOYS_BUILD_NUMBER
 #define TOYS_BUILD_NUMBER "local"
#endif

#ifndef TOYS_GIT_HASH
 #define TOYS_GIT_HASH "dev"
#endif

#ifndef TOYS_REPORT_SERVER
 #define TOYS_REPORT_SERVER ""
#endif

#ifndef TOYS_AUTO_CRASH_REPORT
 #define TOYS_AUTO_CRASH_REPORT 0
#endif

namespace toys::buildInfo
{

inline juce::String version()
{
    return TOYS_VERSION_STR;
}

inline juce::String buildNumber()
{
    return TOYS_BUILD_NUMBER;
}

inline juce::String gitHash()
{
    return TOYS_GIT_HASH;
}

inline juce::String reportServer()
{
    return TOYS_REPORT_SERVER;
}

inline bool autoCrashReportEnabled() noexcept
{
    return (TOYS_AUTO_CRASH_REPORT) != 0;
}

inline juce::String buildLine()
{
    const auto bn = buildNumber();
    if (bn == "local")
        return "v" + version() + "  local (" + gitHash() + ")";
    return "v" + version() + "  build " + bn + " (" + gitHash() + ")";
}

inline juce::String diagnosticHeader()
{
    return "TOYS " + buildLine();
}

} // namespace toys::buildInfo
