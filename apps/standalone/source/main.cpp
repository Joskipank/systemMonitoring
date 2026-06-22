// Интеграционная CLI-утилита: показывает, как ядро (Dev1) и аналитика (Dev2)
// собираются вместе без веб-слоя. Удобно для отладки и для CI.
//
// Сценарий: запускаем Monitor на N секунд (поток сбора пишет журнал через
// сигнал/слот), затем разбираем журнал и печатаем текстовый отчёт.

#include "sysmon/analytics/LogAnalyzer.hpp"
#include "sysmon/analytics/LogParser.hpp"
#include "sysmon/analytics/ReportGenerator.hpp"
#include "sysmon/core/Logger.hpp"
#include "sysmon/core/MetricBuffer.hpp"
#include "sysmon/core/Monitor.hpp"
#include "sysmon/core/SystemCollector.hpp"

#include <chrono>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>

namespace {

struct Options {
    int durationSec = 5;
    int intervalMs = 1000;
    std::string logPath = "sysmon.log";
    std::string analyzePath;   // если задан --analyze, только разбираем файл
    std::string format = "text";  // text|json|csv|html
    bool quiet = false;
};

void printUsage(const char* prog) {
    std::cout << "Использование: " << prog << " [опции]\n"
              << "  --duration N    сколько секунд собирать метрики (по умолч. 5)\n"
              << "  --interval MS   интервал опроса в мс (по умолч. 1000)\n"
              << "  --log PATH      путь к журналу (по умолч. sysmon.log)\n"
              << "  --analyze FILE  не собирать метрики, а разобрать готовый журнал\n"
              << "  --format FMT    формат отчёта: text|json|csv|html (по умолч. text)\n"
              << "  --quiet         не печатать снимки в реальном времени\n"
              << "  --help          показать эту справку\n";
}

Options parseArgs(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](int& out) {
            if (i + 1 < argc) out = std::atoi(argv[++i]);
        };
        if (a == "--duration") next(o.durationSec);
        else if (a == "--interval") next(o.intervalMs);
        else if (a == "--log") { if (i + 1 < argc) o.logPath = argv[++i]; }
        else if (a == "--analyze") { if (i + 1 < argc) o.analyzePath = argv[++i]; }
        else if (a == "--format") { if (i + 1 < argc) o.format = argv[++i]; }
        else if (a == "--quiet") o.quiet = true;
        else if (a == "--help") { printUsage(argv[0]); std::exit(0); }
    }
    return o;
}

}  // namespace

int main(int argc, char** argv) {
    using namespace sysmon;
    const Options opt = parseArgs(argc, argv);

    analytics::ReportGenerator reporter;
    auto emit = [&](const analytics::AnalysisReport& r, const std::string& srcPath) {
        if (opt.format == "json")      std::cout << reporter.toJson(r) << std::endl;
        else if (opt.format == "csv") {
            analytics::LogParser parser;
            std::cout << reporter.toCsv(parser.parseFile(srcPath)) << std::endl;
        }
        else if (opt.format == "html") std::cout << reporter.toHtml(r) << std::endl;
        else                           std::cout << reporter.toText(r) << std::endl;
    };

    // Режим «только аналитика»: разобрать готовый журнал и выйти.
    if (!opt.analyzePath.empty()) {
        analytics::LogAnalyzer analyzer;
        const auto report = analyzer.analyzeFile(opt.analyzePath);
        emit(report, opt.analyzePath);
        return 0;
    }

    core::SystemCollector collector;
    core::MetricBuffer buffer(1024);
    core::Logger logger(opt.logPath, /*alsoStdout=*/false);
    core::Monitor monitor(collector, buffer, std::chrono::milliseconds(opt.intervalMs));

    // si/sd: подписываем журнал и (опционально) консоль на сигнал нового снимка.
    monitor.sampleSignal().connect([&](const core::MetricSample& s) {
        logger.logSample(s);
    });
    if (!opt.quiet) {
        monitor.sampleSignal().connect([](const core::MetricSample& s) {
            char line[160];
            std::snprintf(line, sizeof(line),
                          "[%s] ЦП %5.1f%%  ОЗУ %5.1f%% (%s)  Диск %5.1f%%",
                          core::formatTimestamp(s.timestampMs).c_str(),
                          s.cpuPercent, s.memPercent,
                          core::humanBytes(s.memUsedBytes).c_str(), s.diskPercent);
            std::cout << line << std::endl;
        });
    }

    std::cout << "Платформа: " << collector.platformName()
              << ". Сбор метрик " << opt.durationSec << " c...\n";

    monitor.start();
    std::this_thread::sleep_for(std::chrono::seconds(opt.durationSec));
    monitor.stop();

    // Аналитика по собранному журналу.
    analytics::LogAnalyzer analyzer;
    const auto report = analyzer.analyzeFile(opt.logPath);

    std::cout << "\n";
    emit(report, opt.logPath);
    std::cout << "Журнал: " << opt.logPath << "  (снимков в буфере: "
              << buffer.size() << ")\n";
    return 0;
}
