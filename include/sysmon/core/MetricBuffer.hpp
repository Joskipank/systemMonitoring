#pragma once

#include "sysmon/core/Metrics.hpp"

#include <cstddef>
#include <deque>
#include <mutex>
#include <vector>

namespace sysmon::core {

/// @brief Потокобезопасное кольцевое хранилище последних N снимков.
/// Пишет поток сбора (Monitor), читает веб-слой / отчёты — поэтому мьютекс.
class MetricBuffer {
public:
    explicit MetricBuffer(std::size_t capacity = 600);

    void push(const MetricSample& sample);

    /// Последний снимок. hasValue == false, если буфер пуст.
    MetricSample latest(bool& hasValue) const;

    /// Последние count снимков (или меньше). Порядок — от старых к новым.
    std::vector<MetricSample> history(std::size_t count) const;

    std::vector<MetricSample> all() const;

    std::size_t size() const;
    std::size_t capacity() const { return capacity_; }

private:
    mutable std::mutex mutex_;
    std::deque<MetricSample> data_;
    std::size_t capacity_;
};

}  // namespace sysmon::core
