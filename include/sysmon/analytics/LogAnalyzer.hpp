#pragma once

#include "sysmon/analytics/LogEntry.hpp"
#include "sysmon/analytics/Statistics.hpp"

#include <string>
#include <vector>

namespace sysmon::analytics {

/// @brief Сводный отчёт по журналу.
struct AnalysisReport {
    std::size_t totalEntries = 0;
    std::size_t infoCount = 0;
    std::size_t warnCount = 0;
    std::size_t errorCount = 0;

    std::string firstTime;
    std::string lastTime;

    SeriesStats cpu;
    SeriesStats mem;
    SeriesStats disk;

    std::size_t cpuSpikes = 0;   ///< число снимков с ЦП >= 90%
    std::size_t memSpikes = 0;   ///< число снимков с ОЗУ >= 90%

    std::vector<LogEntry> topEvents;  ///< последние предупреждения/ошибки
};

/// @brief Анализатор журнала: сводит записи в AnalysisReport.
class LogAnalyzer {
public:
    AnalysisReport analyze(const std::vector<LogEntry>& entries) const;
    AnalysisReport analyzeFile(const std::string& path) const;

    void setSpikeThresholds(double cpu, double mem) {
        cpuSpike_ = cpu;
        memSpike_ = mem;
    }

private:
    double cpuSpike_ = 90.0;
    double memSpike_ = 90.0;
    std::size_t maxTopEvents_ = 20;
};

}  // namespace sysmon::analytics
