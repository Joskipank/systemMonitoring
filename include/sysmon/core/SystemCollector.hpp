#pragma once

#include "sysmon/core/ICollector.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace sysmon::core {

/// @brief Платформенный сборщик метрик.
/// Реализация выбирается на этапе компиляции: SystemCollector_linux.cpp
/// (читает /proc и statvfs) либо SystemCollector_windows.cpp (WinAPI/PDH).
class SystemCollector : public ICollector {
public:
    SystemCollector();
    ~SystemCollector() override;

    MetricSample sample() override;
    std::string platformName() const override;

private:
    // Предыдущее состояние счётчиков ЦП для расчёта дельты между вызовами.
    struct CpuSnapshot {
        std::uint64_t idle = 0;
        std::uint64_t total = 0;
    };

    CpuSnapshot prevTotal_{};
    std::vector<CpuSnapshot> prevPerCore_;
    bool hasPrev_ = false;
};

}  // namespace sysmon::core
