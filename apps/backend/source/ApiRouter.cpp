#include "ApiRouter.hpp"

#include "sysmon/analytics/LogAnalyzer.hpp"
#include "sysmon/analytics/LogParser.hpp"
#include "sysmon/analytics/ReportGenerator.hpp"
#include "sysmon/core/Metrics.hpp"

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <sstream>
#include <string>

namespace sysmon::backend {

namespace {

std::string num(double v) {
    char b[32];
    std::snprintf(b, sizeof(b), "%.1f", v);
    return std::string(b);
}

std::string sampleToJson(const sysmon::core::MetricSample& s) {
    std::ostringstream os;
    os << "{\"timestamp\":" << s.timestampMs
       << ",\"time\":\"" << sysmon::core::formatTimestamp(s.timestampMs) << "\""
       << ",\"cpu\":" << num(s.cpuPercent)
       << ",\"mem\":" << num(s.memPercent)
       << ",\"disk\":" << num(s.diskPercent)
       << ",\"memUsed\":" << s.memUsedBytes
       << ",\"memTotal\":" << s.memTotalBytes
       << ",\"diskUsed\":" << s.diskUsedBytes
       << ",\"diskTotal\":" << s.diskTotalBytes
       << ",\"cores\":" << s.coreCount
       << ",\"perCore\":[";
    for (std::size_t i = 0; i < s.perCorePercent.size(); ++i) {
        if (i) os << ",";
        os << num(s.perCorePercent[i]);
    }
    os << "]}";
    return os.str();
}

// Получить значение query-параметра ("n=120" -> 120), иначе def.
int queryInt(const std::string& query, const std::string& key, int def) {
    const std::string token = key + "=";
    const auto pos = query.find(token);
    if (pos == std::string::npos) return def;
    const int v = std::atoi(query.c_str() + pos + token.size());
    return v > 0 ? v : def;
}

// Последние n строк текстового файла.
std::vector<std::string> tailLines(const std::string& path, std::size_t n) {
    std::ifstream in(path);
    std::deque<std::string> ring;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        ring.push_back(line);
        if (ring.size() > n) ring.pop_front();
    }
    return std::vector<std::string>(ring.begin(), ring.end());
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (c == '\n' || c == '\r') {
            out += ' ';
        } else {
            out += c;
        }
    }
    return out;
}

}  // namespace

ApiRouter::ApiRouter(sysmon::core::MetricBuffer& buffer, std::string logPath)
    : buffer_(buffer), logPath_(std::move(logPath)) {}

void ApiRouter::registerRoutes(HttpServer& server) {
    server.route("GET", "/api/metrics", [this](const HttpRequest&) {
        bool has = false;
        const auto s = buffer_.latest(has);
        if (!has) return HttpResponse::json("{}");
        return HttpResponse::json(sampleToJson(s));
    });

    server.route("GET", "/api/history", [this](const HttpRequest& req) {
        const int n = queryInt(req.query, "n", 120);
        const auto hist = buffer_.history(static_cast<std::size_t>(n));
        std::ostringstream os;
        os << "[";
        for (std::size_t i = 0; i < hist.size(); ++i) {
            if (i) os << ",";
            os << sampleToJson(hist[i]);
        }
        os << "]";
        return HttpResponse::json(os.str());
    });

    server.route("GET", "/api/logs", [this](const HttpRequest& req) {
        const int n = queryInt(req.query, "n", 100);
        const auto lines = tailLines(logPath_, static_cast<std::size_t>(n));
        std::ostringstream os;
        os << "{\"lines\":[";
        for (std::size_t i = 0; i < lines.size(); ++i) {
            if (i) os << ",";
            os << "\"" << jsonEscape(lines[i]) << "\"";
        }
        os << "]}";
        return HttpResponse::json(os.str());
    });

    server.route("GET", "/api/report", [this](const HttpRequest&) {
        sysmon::analytics::LogAnalyzer analyzer;
        sysmon::analytics::ReportGenerator reporter;
        const auto report = analyzer.analyzeFile(logPath_);
        return HttpResponse::json(reporter.toJson(report));
    });

    server.route("GET", "/api/report.txt", [this](const HttpRequest&) {
        sysmon::analytics::LogAnalyzer analyzer;
        sysmon::analytics::ReportGenerator reporter;
        const auto report = analyzer.analyzeFile(logPath_);
        return HttpResponse::text(reporter.toText(report));
    });

    server.route("GET", "/api/export.csv", [this](const HttpRequest&) {
        sysmon::analytics::LogParser parser;
        sysmon::analytics::ReportGenerator reporter;
        const auto entries = parser.parseFile(logPath_);
        HttpResponse resp;
        resp.status = 200;
        resp.contentType = "text/csv; charset=utf-8";
        resp.body = reporter.toCsv(entries);
        return resp;
    });
}

}  // namespace sysmon::backend
