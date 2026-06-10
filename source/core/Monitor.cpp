#include "sysmon/core/Monitor.hpp"

namespace sysmon::core {

Monitor::Monitor(ICollector& collector, MetricBuffer& buffer, std::chrono::milliseconds interval)
    : collector_(collector), buffer_(buffer), interval_(interval) {}

Monitor::~Monitor() {
    stop();
}

void Monitor::start() {
    if (running_.exchange(true)) {
        return;  // уже запущен
    }
    worker_ = std::thread(&Monitor::loop, this);
}

void Monitor::stop() {
    if (!running_.exchange(false)) {
        return;
    }
    if (worker_.joinable()) {
        worker_.join();
    }
}

void Monitor::loop() {
    while (running_.load()) {
        MetricSample sample = collector_.sample();
        if (sample.timestampMs == 0) {
            sample.timestampMs = nowMs();
        }
        buffer_.push(sample);
        onSample_.emit(sample);  // уведомляем подписчиков (Logger, веб и т.д.)

        // Дробим сон, чтобы быстро реагировать на stop().
        auto remaining = interval_;
        const auto step = std::chrono::milliseconds(50);
        while (running_.load() && remaining.count() > 0) {
            const auto chunk = remaining < step ? remaining : step;
            std::this_thread::sleep_for(chunk);
            remaining -= chunk;
        }
    }
}

}  // namespace sysmon::core
