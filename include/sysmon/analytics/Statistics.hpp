#pragma once

#include <cstddef>
#include <vector>

namespace sysmon::analytics {

/// @brief Базовые статистики по числовому ряду.
struct SeriesStats {
    double min = 0.0;
    double max = 0.0;
    double avg = 0.0;
    double p95 = 0.0;  ///< 95-й перцентиль.
    std::size_t count = 0;
};

/// Посчитать статистики по ряду значений (пустой ряд -> нули).
SeriesStats computeStats(const std::vector<double>& values);

/// Сколько значений >= порога (для подсчёта пиков нагрузки).
std::size_t countAbove(const std::vector<double>& values, double threshold);

}  // namespace sysmon::analytics
