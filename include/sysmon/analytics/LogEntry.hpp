#pragma once

#include "sysmon/core/Metrics.hpp"

#include <cstdint>
#include <string>

namespace sysmon::analytics {

/// @brief Разобранная строка журнала.
struct LogEntry {
    std::int64_t timestampMs = 0;
    std::string timestampRaw;
    sysmon::core::LogLevel level = sysmon::core::LogLevel::Info;
    double cpu = 0.0;
    double mem = 0.0;
    double disk = 0.0;
    std::string message;
    bool valid = false;  ///< false, если строку не удалось разобрать.
};

}  // namespace sysmon::analytics
