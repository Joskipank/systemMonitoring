#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <thread>

namespace sysmon::backend {

/// @brief Разобранный HTTP-запрос (нам достаточно метода, пути и заголовков).
struct HttpRequest {
    std::string method;
    std::string path;   ///< путь без query-строки
    std::string query;  ///< сырая query-строка (после '?')
    std::map<std::string, std::string> headers;
};

/// @brief Ответ сервера.
struct HttpResponse {
    int status = 200;
    std::string contentType = "text/plain; charset=utf-8";
    std::string body;

    static HttpResponse json(const std::string& b);
    static HttpResponse html(const std::string& b);
    static HttpResponse text(const std::string& b);
    static HttpResponse notFound();
};

using Handler = std::function<HttpResponse(const HttpRequest&)>;

/// @brief Минимальный HTTP/1.1 сервер на сокетах (POSIX + Winsock).
///
/// Многопоточность: цикл accept крутится в отдельном потоке, каждый клиент
/// обрабатывается в своём detached-потоке. Статика отдаётся из каталога,
/// API-маршруты регистрируются через route().
class HttpServer {
public:
    HttpServer(std::string host, int port);
    ~HttpServer();

    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    /// Зарегистрировать обработчик: метод ("GET") + точный путь ("/api/metrics").
    void route(const std::string& method, const std::string& path, Handler handler);

    /// Каталог со статикой (index.html, style.css, app.js).
    void setStaticDir(const std::string& dir) { staticDir_ = dir; }

    bool start();
    void stop();
    void wait();  ///< блокируется, пока сервер работает

    bool running() const { return running_.load(); }
    int port() const { return port_; }

private:
    void acceptLoop();
    void handleClient(std::intptr_t clientSock);
    HttpResponse dispatch(const HttpRequest& req);
    HttpResponse serveStatic(const std::string& path);

    std::string host_;
    int port_;
    std::string staticDir_;
    std::map<std::string, Handler> routes_;  // ключ: "METHOD path"

    std::intptr_t listenSock_ = -1;
    std::thread acceptThread_;
    std::atomic<bool> running_{false};
};

}  // namespace sysmon::backend
