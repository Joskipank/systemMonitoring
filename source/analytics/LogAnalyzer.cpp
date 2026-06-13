#include "sysmon/analytics/LogAnalyzer.hpp"

#include "sysmon/analytics/LogParser.hpp"

namespace sysmon::analytics {

AnalysisReport LogAnalyzer::analyze(const std::vector<LogEntry>& entries) const {
    AnalysisReport r;
    r.totalEntries = entries.size();
    if (entries.empty()) return r;

    std::vector<double> cpu, mem, disk;
    cpu.reserve(entries.size());
    mem.reserve(entries.size());
    disk.reserve(entries.size());

    for (const auto& e : entries) {
        switch (e.level) {
            case sysmon::core::LogLevel::Info:    ++r.infoCount; break;
            case sysmon::core::LogLevel::Warning: ++r.warnCount; break;
            case sysmon::core::LogLevel::Error:   ++r.errorCount; break;
        }
        cpu.push_back(e.cpu);
        mem.push_back(e.mem);
        disk.push_back(e.disk);
    }

    r.firstTime = entries.front().timestampRaw;
    r.lastTime = entries.back().timestampRaw;

    r.cpu = computeStats(cpu);
    r.mem = computeStats(mem);
    r.disk = computeStats(disk);

    r.cpuSpikes = countAbove(cpu, cpuSpike_);
    r.memSpikes = countAbove(mem, memSpike_);

    // Последние предупреждения/ошибки в обратном порядке (свежие сверху).
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        if (it->level != sysmon::core::LogLevel::Info) {
            r.topEvents.push_back(*it);
            if (r.topEvents.size() >= maxTopEvents_) break;
        }
    }
    return r;
}

AnalysisReport LogAnalyzer::analyzeFile(const std::string& path) const {
    LogParser parser;
    return analyze(parser.parseFile(path));
}

}  // namespace sysmon::analytics
