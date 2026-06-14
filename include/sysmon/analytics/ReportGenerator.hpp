#pragma once

#include "sysmon/analytics/LogAnalyzer.hpp"
#include "sysmon/analytics/LogEntry.hpp"

#include <string>
#include <vector>

namespace sysmon::analytics {

/// @brief Рендеринг AnalysisReport в разные форматы.
class ReportGenerator {
public:
    /// Человекочитаемый текстовый отчёт (для консоли / .txt).
    std::string toText(const AnalysisReport& report) const;

    /// JSON — для веб-API (без внешних библиотек).
    std::string toJson(const AnalysisReport& report) const;

    /// HTML-фрагмент — для встраивания во вкладку «Отчёт».
    std::string toHtml(const AnalysisReport& report) const;

    /// CSV-выгрузка всех записей журнала.
    std::string toCsv(const std::vector<LogEntry>& entries) const;
};

}  // namespace sysmon::analytics
