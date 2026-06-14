#pragma once

#include "sysmon/analytics/LogEntry.hpp"

#include <string>
#include <vector>

namespace sysmon::analytics {

/// @brief Разбор журнала, который пишет sysmon::core::Logger.
class LogParser {
public:
    /// Разобрать одну строку. Поле valid говорит об успехе.
    LogEntry parseLine(const std::string& line) const;

    /// Разобрать весь файл. Невалидные строки пропускаются.
    std::vector<LogEntry> parseFile(const std::string& path) const;
};

/// Преобразовать ISO-8601 UTC ("2026-06-20T14:03:01Z") в Unix-время (мс).
/// Возвращает 0 при ошибке разбора.
std::int64_t parseIsoUtc(const std::string& iso);

}  // namespace sysmon::analytics
