#pragma once

#include "sysmon/core/Metrics.hpp"

#include <fstream>
#include <mutex>
#include <string>

namespace sysmon::core {

/// @brief Журнал событий. Пишет структурированные строки в файл (и опц. в stdout).
///
/// Формат строки (его потом разбирает модуль аналитики):
///   2026-06-20T14:03:01Z [INFO] cpu=12.3 mem=45.6 disk=70.1 msg=tick
///   2026-06-20T14:03:05Z [WARN] cpu=95.2 mem=80.1 disk=70.1 msg=high cpu load
class Logger {
public:
    explicit Logger(const std::string& path, bool alsoStdout = false);
    ~Logger();

    /// Записать снимок метрик как строку INFO/WARN в зависимости от порогов.
    void logSample(const MetricSample& sample);

    /// Записать произвольное событие.
    void log(LogLevel level, const MetricSample& sample, const std::string& message);

    /// Пороги, выше которых снимок логируется как WARNING.
    void setThresholds(double cpu, double mem, double disk);

    const std::string& path() const { return path_; }

private:
    void writeLine(const std::string& line);

    std::string path_;
    std::ofstream out_;
    std::mutex mutex_;
    bool alsoStdout_;

    double cpuThreshold_ = 90.0;
    double memThreshold_ = 90.0;
    double diskThreshold_ = 95.0;
};

}  // namespace sysmon::core
