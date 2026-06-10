#pragma once

#include "sysmon/core/ICollector.hpp"
#include "sysmon/core/MetricBuffer.hpp"
#include "sysmon/core/Metrics.hpp"
#include "sysmon/core/Signal.hpp"

#include <atomic>
#include <chrono>
#include <thread>

namespace sysmon::core {

/// @brief Многопоточный оркестратор сбора метрик.
///
/// В отдельном потоке с заданным интервалом снимает метрики через ICollector,
/// складывает их в MetricBuffer и испускает сигнал onSample. Подписчики
/// (Logger, отчёты, веб) реагируют через слоты — модули не связаны напрямую.
class Monitor {
public:
    Monitor(ICollector& collector, MetricBuffer& buffer,
            std::chrono::milliseconds interval = std::chrono::milliseconds(1000));
    ~Monitor();

    Monitor(const Monitor&) = delete;
    Monitor& operator=(const Monitor&) = delete;

    /// Сигнал нового снимка (si/sd). Подключайте слоты до/после start().
    Signal<const MetricSample&>& sampleSignal() { return onSample_; }

    void start();
    void stop();
    bool running() const { return running_.load(); }

    void setInterval(std::chrono::milliseconds interval) { interval_ = interval; }

private:
    void loop();

    ICollector& collector_;
    MetricBuffer& buffer_;
    Signal<const MetricSample&> onSample_;

    std::thread worker_;
    std::atomic<bool> running_{false};
    std::chrono::milliseconds interval_;
};

}  // namespace sysmon::core
