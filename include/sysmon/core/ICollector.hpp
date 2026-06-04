#pragma once

#include "sysmon/core/Metrics.hpp"

#include <string>

namespace sysmon::core {

/// @brief Абстракция источника метрик. Позволяет подменять реализацию
/// (реальная ОС, мок для тестов) без изменения остального ядра.
class ICollector {
public:
    virtual ~ICollector() = default;

    /// Снять один снимок метрик. Может блокироваться на короткое окно
    /// измерения (зависит от реализации платформы).
    virtual MetricSample sample() = 0;

    /// Название платформы, например "linux" или "windows".
    virtual std::string platformName() const = 0;
};

}  // namespace sysmon::core
