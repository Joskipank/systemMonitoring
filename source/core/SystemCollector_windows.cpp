#if defined(_WIN32)

#include "sysmon/core/SystemCollector.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>

namespace sysmon::core {

namespace {

std::uint64_t toU64(const FILETIME& ft) {
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return static_cast<std::uint64_t>(u.QuadPart);
}

}  // namespace

SystemCollector::SystemCollector() = default;
SystemCollector::~SystemCollector() = default;

std::string SystemCollector::platformName() const { return "windows"; }

MetricSample SystemCollector::sample() {
    MetricSample s;
    s.timestampMs = nowMs();

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    s.coreCount = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;

    // --- ЦП: GetSystemTimes (idle / kernel / user) ---
    FILETIME idleFt{}, kernelFt{}, userFt{};
    if (GetSystemTimes(&idleFt, &kernelFt, &userFt)) {
        const std::uint64_t idle = toU64(idleFt);
        // kernel включает idle, поэтому total = kernel + user.
        const std::uint64_t total = toU64(kernelFt) + toU64(userFt);
        if (hasPrev_) {
            const std::uint64_t totalDiff = total - prevTotal_.total;
            const std::uint64_t idleDiff = idle - prevTotal_.idle;
            if (totalDiff > 0) {
                const double busy = static_cast<double>(totalDiff - idleDiff);
                s.cpuPercent = 100.0 * busy / static_cast<double>(totalDiff);
            }
        }
        prevTotal_ = {idle, total};
        hasPrev_ = true;
    }
    // Поядерная разбивка на Windows требует PDH/NtQuery — опускаем,
    // оставляем perCorePercent пустым (агрегат cpuPercent заполнен).

    // --- ОЗУ: GlobalMemoryStatusEx ---
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        s.memTotalBytes = mem.ullTotalPhys;
        s.memUsedBytes = mem.ullTotalPhys - mem.ullAvailPhys;
        s.memPercent = static_cast<double>(mem.dwMemoryLoad);
    }

    // --- Диск: GetDiskFreeSpaceExA для C:\ ---
    ULARGE_INTEGER freeAvail{}, totalBytes{}, totalFree{};
    if (GetDiskFreeSpaceExA("C:\\", &freeAvail, &totalBytes, &totalFree)) {
        s.diskTotalBytes = totalBytes.QuadPart;
        s.diskUsedBytes = totalBytes.QuadPart - totalFree.QuadPart;
        if (totalBytes.QuadPart > 0) {
            s.diskPercent = 100.0 * static_cast<double>(s.diskUsedBytes) /
                            static_cast<double>(totalBytes.QuadPart);
        }
    }

    return s;
}

}  // namespace sysmon::core

#endif  // _WIN32
