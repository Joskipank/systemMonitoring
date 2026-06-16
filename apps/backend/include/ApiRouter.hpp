#pragma once

#include "HttpServer.hpp"
#include "sysmon/core/MetricBuffer.hpp"

#include <string>

namespace sysmon::backend {

/// @brief Регистрирует REST-эндпоинты, связывая ядро/аналитику с HTTP-слоем.
///
///   GET /api/metrics        — последний снимок (JSON)
///   GET /api/history?n=120  — последние n снимков (JSON-массив)
///   GET /api/logs?n=100     — хвост журнала (JSON {lines:[...]})
///   GET /api/report         — сводный отчёт аналитики (JSON)
///   GET /api/report.txt     — тот же отчёт текстом
///   GET /api/export.csv     — выгрузка журнала в CSV
class ApiRouter {
public:
    ApiRouter(sysmon::core::MetricBuffer& buffer, std::string logPath);

    void registerRoutes(HttpServer& server);

private:
    sysmon::core::MetricBuffer& buffer_;
    std::string logPath_;
};

}  // namespace sysmon::backend
