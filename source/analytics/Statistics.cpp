#include "sysmon/analytics/Statistics.hpp"

#include <algorithm>

namespace sysmon::analytics {

SeriesStats computeStats(const std::vector<double>& values) {
    SeriesStats st;
    if (values.empty()) return st;

    st.count = values.size();
    st.min = values.front();
    st.max = values.front();
    double sum = 0.0;
    for (double v : values) {
        st.min = std::min(st.min, v);
        st.max = std::max(st.max, v);
        sum += v;
    }
    st.avg = sum / static_cast<double>(values.size());

    std::vector<double> sorted(values);
    std::sort(sorted.begin(), sorted.end());
    // 95-й перцентиль методом ближайшего ранга.
    std::size_t idx = static_cast<std::size_t>(0.95 * (sorted.size() - 1) + 0.5);
    if (idx >= sorted.size()) idx = sorted.size() - 1;
    st.p95 = sorted[idx];
    return st;
}

std::size_t countAbove(const std::vector<double>& values, double threshold) {
    std::size_t n = 0;
    for (double v : values) {
        if (v >= threshold) ++n;
    }
    return n;
}

}  // namespace sysmon::analytics
