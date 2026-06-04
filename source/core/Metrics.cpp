#include "sysmon/core/Metrics.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <ctime>

namespace sysmon::core {

const char* toString(LogLevel level) {
    switch (level) {
        case LogLevel::Info:    return "INFO";
        case LogLevel::Warning: return "WARN";
        case LogLevel::Error:   return "ERROR";
    }
    return "INFO";
}

std::int64_t nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string formatTimestamp(std::int64_t timestampMs) {
    const std::time_t seconds = static_cast<std::time_t>(timestampMs / 1000);
    std::tm tmUtc{};
#ifdef _WIN32
    gmtime_s(&tmUtc, &seconds);
#else
    gmtime_r(&seconds, &tmUtc);
#endif
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                  tmUtc.tm_year + 1900, tmUtc.tm_mon + 1, tmUtc.tm_mday,
                  tmUtc.tm_hour, tmUtc.tm_min, tmUtc.tm_sec);
    return std::string(buf);
}

std::string humanBytes(std::uint64_t bytes) {
    static const std::array<const char*, 6> units{"B", "KB", "MB", "GB", "TB", "PB"};
    double value = static_cast<double>(bytes);
    std::size_t unit = 0;
    while (value >= 1024.0 && unit + 1 < units.size()) {
        value /= 1024.0;
        ++unit;
    }
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%.1f %s", value, units[unit]);
    return std::string(buf);
}

}  // namespace sysmon::core
