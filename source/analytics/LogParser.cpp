#include "sysmon/analytics/LogParser.hpp"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

namespace sysmon::analytics {

std::int64_t parseIsoUtc(const std::string& iso) {
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%dZ", &y, &mo, &d, &h, &mi, &s) != 6) {
        return 0;
    }
    std::tm tm{};
    tm.tm_year = y - 1900;
    tm.tm_mon = mo - 1;
    tm.tm_mday = d;
    tm.tm_hour = h;
    tm.tm_min = mi;
    tm.tm_sec = s;
#ifdef _WIN32
    const std::time_t t = _mkgmtime(&tm);
#else
    const std::time_t t = timegm(&tm);
#endif
    if (t == static_cast<std::time_t>(-1)) return 0;
    return static_cast<std::int64_t>(t) * 1000;
}

namespace {

sysmon::core::LogLevel parseLevel(const std::string& token) {
    if (token == "[WARN]") return sysmon::core::LogLevel::Warning;
    if (token == "[ERROR]") return sysmon::core::LogLevel::Error;
    return sysmon::core::LogLevel::Info;
}

}  // namespace

LogEntry LogParser::parseLine(const std::string& line) const {
    LogEntry e;
    if (line.empty()) return e;

    std::istringstream iss(line);
    std::string ts, level;
    if (!(iss >> ts >> level)) return e;

    e.timestampRaw = ts;
    e.timestampMs = parseIsoUtc(ts);
    e.level = parseLevel(level);

    std::string token;
    while (iss >> token) {
        const auto eq = token.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = token.substr(0, eq);
        const std::string value = token.substr(eq + 1);
        if (key == "cpu") {
            e.cpu = std::atof(value.c_str());
        } else if (key == "mem") {
            e.mem = std::atof(value.c_str());
        } else if (key == "disk") {
            e.disk = std::atof(value.c_str());
        } else if (key == "msg") {
            // msg= идёт последним и может содержать пробелы — забираем остаток.
            std::string rest;
            std::getline(iss, rest);
            e.message = value + rest;
        }
    }

    e.valid = (e.timestampMs != 0);
    return e;
}

std::vector<LogEntry> LogParser::parseFile(const std::string& path) const {
    std::vector<LogEntry> entries;
    std::ifstream in(path);
    if (!in.is_open()) return entries;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        LogEntry e = parseLine(line);
        if (e.valid) entries.push_back(std::move(e));
    }
    return entries;
}

}  // namespace sysmon::analytics
