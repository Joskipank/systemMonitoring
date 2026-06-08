#include "sysmon/core/MetricBuffer.hpp"

namespace sysmon::core {

MetricBuffer::MetricBuffer(std::size_t capacity)
    : capacity_(capacity == 0 ? 1 : capacity) {}

void MetricBuffer::push(const MetricSample& sample) {
    std::lock_guard<std::mutex> lock(mutex_);
    data_.push_back(sample);
    while (data_.size() > capacity_) {
        data_.pop_front();
    }
}

MetricSample MetricBuffer::latest(bool& hasValue) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (data_.empty()) {
        hasValue = false;
        return MetricSample{};
    }
    hasValue = true;
    return data_.back();
}

std::vector<MetricSample> MetricBuffer::history(std::size_t count) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<MetricSample> result;
    if (count == 0 || data_.empty()) {
        return result;
    }
    const std::size_t take = count < data_.size() ? count : data_.size();
    result.reserve(take);
    for (std::size_t i = data_.size() - take; i < data_.size(); ++i) {
        result.push_back(data_[i]);
    }
    return result;
}

std::vector<MetricSample> MetricBuffer::all() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::vector<MetricSample>(data_.begin(), data_.end());
}

std::size_t MetricBuffer::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return data_.size();
}

}  // namespace sysmon::core
