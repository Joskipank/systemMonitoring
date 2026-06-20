// Точка сборки воедино: ядро (Dev1) + аналитика (Dev2) + интерфейс (Dev3).
//
// Поток сбора (Monitor) пишет метрики в потокобезопасный буфер и журнал
// через сигнал/слот; HTTP-сервер в своих потоках отдаёт веб-интерфейс
// (apps/frontend) и REST-API, который читает буфер и строит отчёты.

#include "ApiRouter.hpp"
#include "HttpServer.hpp"

#include "sysmon/core/Logger.hpp"
#include "sysmon/core/MetricBuffer.hpp"
#include "sysmon/core/Monitor.hpp"
#include "sysmon/core/SystemCollector.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

namespace {

std::atomic<bool> g_stop{false};
void onSignal(int) { g_stop.store(true); }

struct Options {
    std::string host = "127.0.0.1";
    int port = 8080;
    int intervalMs = 1000;
    std::string logPath = "sysmon.log";
    std::string webDir = "apps/frontend";
};

Options parseArgs(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto strArg = [&](std::string& out) { if (i + 1 < argc) out = argv[++i]; };
        auto intArg = [&](int& out) { if (i + 1 < argc) out = std::atoi(argv[++i]); };
        if (a == "--host") strArg(o.host);
        else if (a == "--port") intArg(o.port);
        else if (a == "--interval") intArg(o.intervalMs);
        else if (a == "--log") strArg(o.logPath);
        else if (a == "--web") strArg(o.webDir);
        else if (a == "--help") {
            std::cout << "sysmon-server [--host H] [--port N] [--interval MS] "
                         "[--log PATH] [--web DIR]\n";
            std::exit(0);
        }
    }
    return o;
}

}  // namespace

int main(int argc, char** argv) {
    using namespace sysmon;
    const Options opt = parseArgs(argc, argv);

    std::signal(SIGINT, onSignal);
#ifdef SIGTERM
    std::signal(SIGTERM, onSignal);
#endif

    // --- Ядро (Dev 1) ---
    core::SystemCollector collector;
    core::MetricBuffer buffer(900);  // ~15 минут при опросе раз в секунду
    core::Logger logger(opt.logPath, /*alsoStdout=*/false);
    core::Monitor monitor(collector, buffer, std::chrono::milliseconds(opt.intervalMs));

    // si/sd: журнал подписан на сигнал нового снимка.
    monitor.sampleSignal().connect(
        [&](const core::MetricSample& s) { logger.logSample(s); });

    // --- Интерфейс (Dev 3) + сборка с аналитикой (Dev 2) ---
    backend::HttpServer server(opt.host, opt.port);
    server.setStaticDir(opt.webDir);
    backend::ApiRouter api(buffer, opt.logPath);
    api.registerRoutes(server);

    monitor.start();
    if (!server.start()) {
        std::cerr << "Не удалось открыть порт " << opt.port
                  << " (занят?). Попробуйте --port другой.\n";
        monitor.stop();
        return 1;
    }

    std::cout << "Платформа: " << collector.platformName() << "\n"
              << "Мониторинг запущен. Откройте: http://" << opt.host << ":"
              << opt.port << "/\n"
              << "Журнал: " << opt.logPath << "  |  статика: " << opt.webDir << "\n"
              << "Остановка: Ctrl+C\n";

    while (!g_stop.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    std::cout << "\nОстановка...\n";
    server.stop();
    monitor.stop();
    return 0;
}
