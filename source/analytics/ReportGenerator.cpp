#include "sysmon/analytics/ReportGenerator.hpp"

#include <cstdio>
#include <sstream>

namespace sysmon::analytics {

namespace {

std::string f1(double v) {
    char b[32];
    std::snprintf(b, sizeof(b), "%.1f", v);
    return std::string(b);
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out += c; break;
        }
    }
    return out;
}

std::string htmlEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            default:  out += c; break;
        }
    }
    return out;
}

void appendStatsJson(std::ostringstream& os, const char* name, const SeriesStats& st) {
    os << '"' << name << "\":{"
       << "\"min\":" << f1(st.min) << ",\"max\":" << f1(st.max)
       << ",\"avg\":" << f1(st.avg) << ",\"p95\":" << f1(st.p95)
       << ",\"count\":" << st.count << "}";
}

}  // namespace

std::string ReportGenerator::toText(const AnalysisReport& r) const {
    std::ostringstream os;
    os << "=== Отчёт мониторинга системы ===\n";
    os << "Период:        " << r.firstTime << "  ..  " << r.lastTime << "\n";
    os << "Записей всего: " << r.totalEntries
       << "  (INFO=" << r.infoCount << ", WARN=" << r.warnCount
       << ", ERROR=" << r.errorCount << ")\n\n";

    os << "ЦП  %:  min=" << f1(r.cpu.min) << "  avg=" << f1(r.cpu.avg)
       << "  p95=" << f1(r.cpu.p95) << "  max=" << f1(r.cpu.max) << "\n";
    os << "ОЗУ %:  min=" << f1(r.mem.min) << "  avg=" << f1(r.mem.avg)
       << "  p95=" << f1(r.mem.p95) << "  max=" << f1(r.mem.max) << "\n";
    os << "Диск %: min=" << f1(r.disk.min) << "  avg=" << f1(r.disk.avg)
       << "  p95=" << f1(r.disk.p95) << "  max=" << f1(r.disk.max) << "\n\n";

    os << "Пиков ЦП (>=90%):  " << r.cpuSpikes << "\n";
    os << "Пиков ОЗУ (>=90%): " << r.memSpikes << "\n";

    if (!r.topEvents.empty()) {
        os << "\nПоследние события:\n";
        for (const auto& e : r.topEvents) {
            os << "  " << e.timestampRaw << " [" << sysmon::core::toString(e.level)
               << "] " << e.message << "  (cpu=" << f1(e.cpu)
               << " mem=" << f1(e.mem) << ")\n";
        }
    }
    return os.str();
}

std::string ReportGenerator::toJson(const AnalysisReport& r) const {
    std::ostringstream os;
    os << "{";
    os << "\"totalEntries\":" << r.totalEntries
       << ",\"info\":" << r.infoCount
       << ",\"warn\":" << r.warnCount
       << ",\"error\":" << r.errorCount
       << ",\"firstTime\":\"" << jsonEscape(r.firstTime) << "\""
       << ",\"lastTime\":\"" << jsonEscape(r.lastTime) << "\""
       << ",\"cpuSpikes\":" << r.cpuSpikes
       << ",\"memSpikes\":" << r.memSpikes << ",";
    appendStatsJson(os, "cpu", r.cpu);  os << ",";
    appendStatsJson(os, "mem", r.mem);  os << ",";
    appendStatsJson(os, "disk", r.disk);
    os << ",\"events\":[";
    for (std::size_t i = 0; i < r.topEvents.size(); ++i) {
        const auto& e = r.topEvents[i];
        if (i) os << ",";
        os << "{\"time\":\"" << jsonEscape(e.timestampRaw) << "\""
           << ",\"level\":\"" << sysmon::core::toString(e.level) << "\""
           << ",\"cpu\":" << f1(e.cpu) << ",\"mem\":" << f1(e.mem)
           << ",\"msg\":\"" << jsonEscape(e.message) << "\"}";
    }
    os << "]}";
    return os.str();
}

std::string ReportGenerator::toHtml(const AnalysisReport& r) const {
    std::ostringstream os;
    os << "<div class=\"report\">";
    os << "<p><b>Период:</b> " << htmlEscape(r.firstTime) << " — "
       << htmlEscape(r.lastTime) << "</p>";
    os << "<p><b>Записей:</b> " << r.totalEntries << " (INFO " << r.infoCount
       << ", WARN " << r.warnCount << ", ERROR " << r.errorCount << ")</p>";
    os << "<table><tr><th>Метрика</th><th>min</th><th>avg</th><th>p95</th><th>max</th></tr>";
    os << "<tr><td>ЦП %</td><td>" << f1(r.cpu.min) << "</td><td>" << f1(r.cpu.avg)
       << "</td><td>" << f1(r.cpu.p95) << "</td><td>" << f1(r.cpu.max) << "</td></tr>";
    os << "<tr><td>ОЗУ %</td><td>" << f1(r.mem.min) << "</td><td>" << f1(r.mem.avg)
       << "</td><td>" << f1(r.mem.p95) << "</td><td>" << f1(r.mem.max) << "</td></tr>";
    os << "<tr><td>Диск %</td><td>" << f1(r.disk.min) << "</td><td>" << f1(r.disk.avg)
       << "</td><td>" << f1(r.disk.p95) << "</td><td>" << f1(r.disk.max) << "</td></tr>";
    os << "</table>";
    os << "<p><b>Пиков ЦП:</b> " << r.cpuSpikes << " &nbsp; <b>Пиков ОЗУ:</b> "
       << r.memSpikes << "</p>";
    os << "</div>";
    return os.str();
}

std::string ReportGenerator::toCsv(const std::vector<LogEntry>& entries) const {
    std::ostringstream os;
    os << "timestamp,level,cpu,mem,disk,message\n";
    for (const auto& e : entries) {
        os << e.timestampRaw << ',' << sysmon::core::toString(e.level) << ','
           << f1(e.cpu) << ',' << f1(e.mem) << ',' << f1(e.disk) << ',';
        // экранируем запятые/кавычки в сообщении
        std::string msg = e.message;
        bool quote = msg.find(',') != std::string::npos || msg.find('"') != std::string::npos;
        if (quote) {
            std::string q = "\"";
            for (char c : msg) { if (c == '"') q += '"'; q += c; }
            q += '"';
            os << q;
        } else {
            os << msg;
        }
        os << '\n';
    }
    return os.str();
}

}  // namespace sysmon::analytics
