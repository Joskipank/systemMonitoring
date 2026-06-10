#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sysmon::core {

/// @brief Один снимок состояния системы в момент времени.
struct MetricSample {
    std::int64_t timestampMs = 0;  ///< Unix-время в миллисекундах.

    double cpuPercent = 0.0;            ///< Суммарная загрузка ЦП, 0..100.
    std::vector<double> perCorePercent; ///< Загрузка по ядрам (может быть пустым).

    double memPercent = 0.0;            ///< Использование ОЗУ, 0..100.
    std::uint64_t memUsedBytes = 0;
    std::uint64_t memTotalBytes = 0;

    double diskPercent = 0.0;           ///< Заполненность диска, 0..100.
    std::uint64_t diskUsedBytes = 0;
    std::uint64_t diskTotalBytes = 0;

    std::uint32_t coreCount = 0;        ///< Число логических ядер.
};

/// @brief Уровни сообщений журнала.
enum class LogLevel { Info, Warning, Error };

const char* toString(LogLevel level);

/// Форматирование Unix-времени (мс) в ISO-8601 UTC: 2026-06-20T14:03:01Z.
std::string formatTimestamp(std::int64_t timestampMs);

/// Текущее Unix-время в миллисекундах.
std::int64_t nowMs();

/// Человекочитаемый размер: 1536 -> "1.5 KB".
std::string humanBytes(std::uint64_t bytes);

}  // namespace sysmon::core
