#include "sysmon/core/Logger.hpp"

#include <cstdio>
#include <iostream>

namespace sysmon::core {

namespace {
std::string fmt1(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", v);
    return std::string(buf);
}
}  // namespace

Logger::Logger(const std::string& path, bool alsoStdout)
    : path_(path), out_(path, std::ios::app), alsoStdout_(alsoStdout) {}

Logger::~Logger() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (out_.is_open()) {
        out_.flush();
        out_.close();
    }
}

void Logger::setThresholds(double cpu, double mem, double disk) {
    cpuThreshold_ = cpu;
    memThreshold_ = mem;
    diskThreshold_ = disk;
}

void Logger::logSample(const MetricSample& sample) {
    const bool warn = sample.cpuPercent >= cpuThreshold_ ||
                      sample.memPercent >= memThreshold_ ||
                      sample.diskPercent >= diskThreshold_;
    if (warn) {
        std::string what;
        if (sample.cpuPercent >= cpuThreshold_) what = "high cpu load";
        else if (sample.memPercent >= memThreshold_) what = "high memory usage";
        else what = "low disk space";
        log(LogLevel::Warning, sample, what);
    } else {
        log(LogLevel::Info, sample, "tick");
    }
}

void Logger::log(LogLevel level, const MetricSample& sample, const std::string& message) {
    std::string line = formatTimestamp(sample.timestampMs);
    line += " [";
    line += toString(level);
    line += "] cpu=" + fmt1(sample.cpuPercent);
    line += " mem=" + fmt1(sample.memPercent);
    line += " disk=" + fmt1(sample.diskPercent);
    line += " msg=" + message;
    writeLine(line);
}

void Logger::writeLine(const std::string& line) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (out_.is_open()) {
        out_ << line << '\n';
        out_.flush();
    }
    if (alsoStdout_) {
        std::cout << line << '\n';
    }
}

}  // namespace sysmon::core
