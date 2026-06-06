#if !defined(_WIN32)

#include "sysmon/core/SystemCollector.hpp"

#include <sys/statvfs.h>
#include <unistd.h>

#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace sysmon::core {

namespace {

struct RawCpu {
    std::uint64_t idle = 0;
    std::uint64_t total = 0;
};

// Разбор одной строки /proc/stat вида:
// cpu  user nice system idle iowait irq softirq steal guest guest_nice
bool parseCpuLine(const std::string& line, RawCpu& out) {
    std::istringstream iss(line);
    std::string tag;
    iss >> tag;
    std::uint64_t value = 0;
    std::uint64_t sum = 0;
    std::uint64_t idleField = 0;
    int index = 0;
    while (iss >> value) {
        sum += value;
        if (index == 3) idleField += value;  // idle
        if (index == 4) idleField += value;  // iowait
        ++index;
    }
    if (index < 4) return false;
    out.idle = idleField;
    out.total = sum;
    return true;
}

double cpuDelta(std::uint64_t prevIdle, std::uint64_t prevTotal, const RawCpu& cur) {
    const std::uint64_t totalDiff = cur.total - prevTotal;
    const std::uint64_t idleDiff = cur.idle - prevIdle;
    if (totalDiff == 0) return 0.0;
    const double busy = static_cast<double>(totalDiff - idleDiff);
    return 100.0 * busy / static_cast<double>(totalDiff);
}

}  // namespace

SystemCollector::SystemCollector() = default;
SystemCollector::~SystemCollector() = default;

std::string SystemCollector::platformName() const { return "linux"; }

MetricSample SystemCollector::sample() {
    MetricSample s;
    s.timestampMs = nowMs();

    // --- ЦП: /proc/stat ---
    std::ifstream stat("/proc/stat");
    std::string line;
    RawCpu total{};
    std::vector<RawCpu> perCore;
    if (stat.is_open()) {
        while (std::getline(stat, line)) {
            if (line.rfind("cpu", 0) != 0) break;  // строки cpu* идут первыми
            RawCpu raw{};
            if (!parseCpuLine(line, raw)) continue;
            if (line.size() > 3 && (line[3] == ' ')) {
                total = raw;  // агрегат "cpu  ..."
            } else {
                perCore.push_back(raw);  // "cpu0", "cpu1", ...
            }
        }
    }

    s.coreCount = static_cast<std::uint32_t>(perCore.size());
    if (s.coreCount == 0) {
        long n = sysconf(_SC_NPROCESSORS_ONLN);
        s.coreCount = n > 0 ? static_cast<std::uint32_t>(n) : 1;
    }

    if (hasPrev_) {
        s.cpuPercent = cpuDelta(prevTotal_.idle, prevTotal_.total, total);
        s.perCorePercent.reserve(perCore.size());
        for (std::size_t i = 0; i < perCore.size() && i < prevPerCore_.size(); ++i) {
            s.perCorePercent.push_back(
                cpuDelta(prevPerCore_[i].idle, prevPerCore_[i].total, perCore[i]));
        }
    }

    prevTotal_ = {total.idle, total.total};
    prevPerCore_.assign(perCore.size(), {});
    for (std::size_t i = 0; i < perCore.size(); ++i) {
        prevPerCore_[i] = {perCore[i].idle, perCore[i].total};
    }
    hasPrev_ = true;

    // --- ОЗУ: /proc/meminfo ---
    std::ifstream mem("/proc/meminfo");
    std::uint64_t totalKb = 0, availKb = 0;
    std::string key;
    std::uint64_t val = 0;
    std::string unit;
    while (mem >> key >> val >> unit) {
        if (key == "MemTotal:") totalKb = val;
        else if (key == "MemAvailable:") availKb = val;
        if (totalKb && availKb) break;
    }
    if (totalKb > 0) {
        s.memTotalBytes = totalKb * 1024ULL;
        const std::uint64_t usedKb = totalKb > availKb ? totalKb - availKb : 0;
        s.memUsedBytes = usedKb * 1024ULL;
        s.memPercent = 100.0 * static_cast<double>(usedKb) / static_cast<double>(totalKb);
    }

    // --- Диск: statvfs("/") ---
    struct statvfs vfs{};
    if (statvfs("/", &vfs) == 0) {
        const std::uint64_t blockSize = vfs.f_frsize ? vfs.f_frsize : vfs.f_bsize;
        const std::uint64_t totalBytes = static_cast<std::uint64_t>(vfs.f_blocks) * blockSize;
        const std::uint64_t freeBytes = static_cast<std::uint64_t>(vfs.f_bavail) * blockSize;
        s.diskTotalBytes = totalBytes;
        s.diskUsedBytes = totalBytes > freeBytes ? totalBytes - freeBytes : 0;
        if (totalBytes > 0) {
            s.diskPercent = 100.0 * static_cast<double>(s.diskUsedBytes) /
                            static_cast<double>(totalBytes);
        }
    }

    return s;
}

}  // namespace sysmon::core

#endif  // !_WIN32
