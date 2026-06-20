#include "HttpServer.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

#if defined(_WIN32)
#    ifndef WIN32_LEAN_AND_MEAN
#        define WIN32_LEAN_AND_MEAN
#    endif
#    include <winsock2.h>
#    include <ws2tcpip.h>
using socket_t = SOCKET;
static int closeSocket(socket_t s) { return closesocket(s); }
#else
#    include <arpa/inet.h>
#    include <netinet/in.h>
#    include <sys/socket.h>
#    include <unistd.h>
using socket_t = int;
static const socket_t INVALID_SOCKET = -1;
static int closeSocket(socket_t s) { return ::close(s); }
#endif

namespace sysmon::backend {

namespace {

#if defined(_WIN32)
struct WinsockGuard {
    bool ok = false;
    WinsockGuard() {
        WSADATA data;
        ok = (WSAStartup(MAKEWORD(2, 2), &data) == 0);
    }
    ~WinsockGuard() {
        if (ok) WSACleanup();
    }
};
WinsockGuard g_winsock;  // инициализация Winsock на всё время жизни процесса
#endif

std::string mimeFor(const std::string& path) {
    auto ends = [&](const char* ext) {
        const std::size_t n = std::strlen(ext);
        return path.size() >= n && path.compare(path.size() - n, n, ext) == 0;
    };
    if (ends(".html")) return "text/html; charset=utf-8";
    if (ends(".css")) return "text/css; charset=utf-8";
    if (ends(".js")) return "application/javascript; charset=utf-8";
    if (ends(".json")) return "application/json; charset=utf-8";
    if (ends(".svg")) return "image/svg+xml";
    if (ends(".png")) return "image/png";
    if (ends(".ico")) return "image/x-icon";
    return "application/octet-stream";
}

const char* statusText(int code) {
    switch (code) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 500: return "Internal Server Error";
        default:  return "OK";
    }
}

std::string readAll(socket_t sock) {
    // Читаем, пока не встретим конец заголовков. Тело GET нам не нужно.
    std::string data;
    char buf[4096];
    while (data.find("\r\n\r\n") == std::string::npos && data.size() < 65536) {
        const int n = recv(sock, buf, sizeof(buf), 0);
        if (n <= 0) break;
        data.append(buf, static_cast<std::size_t>(n));
    }
    return data;
}

void sendAll(socket_t sock, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const int n = send(sock, data.data() + sent,
                           static_cast<int>(data.size() - sent), 0);
        if (n <= 0) break;
        sent += static_cast<std::size_t>(n);
    }
}

HttpRequest parseRequest(const std::string& raw) {
    HttpRequest req;
    std::istringstream iss(raw);
    std::string requestLine;
    std::getline(iss, requestLine);
    if (!requestLine.empty() && requestLine.back() == '\r') requestLine.pop_back();

    std::istringstream rl(requestLine);
    std::string target;
    rl >> req.method >> target;

    const auto qpos = target.find('?');
    if (qpos != std::string::npos) {
        req.path = target.substr(0, qpos);
        req.query = target.substr(qpos + 1);
    } else {
        req.path = target;
    }

    std::string header;
    while (std::getline(iss, header)) {
        if (!header.empty() && header.back() == '\r') header.pop_back();
        if (header.empty()) break;
        const auto colon = header.find(':');
        if (colon == std::string::npos) continue;
        std::string key = header.substr(0, colon);
        std::string value = header.substr(colon + 1);
        while (!value.empty() && value.front() == ' ') value.erase(value.begin());
        std::transform(key.begin(), key.end(), key.begin(),
                       [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        req.headers[key] = value;
    }
    return req;
}

}  // namespace

HttpResponse HttpResponse::json(const std::string& b) {
    return {200, "application/json; charset=utf-8", b};
}
HttpResponse HttpResponse::html(const std::string& b) {
    return {200, "text/html; charset=utf-8", b};
}
HttpResponse HttpResponse::text(const std::string& b) {
    return {200, "text/plain; charset=utf-8", b};
}
HttpResponse HttpResponse::notFound() {
    return {404, "text/plain; charset=utf-8", "404 Not Found"};
}

HttpServer::HttpServer(std::string host, int port)
    : host_(std::move(host)), port_(port) {}

HttpServer::~HttpServer() {
    stop();
}

void HttpServer::route(const std::string& method, const std::string& path, Handler handler) {
    routes_[method + " " + path] = std::move(handler);
}

bool HttpServer::start() {
    if (running_.exchange(true)) return true;

    socket_t listenSock = socket(AF_INET, SOCK_STREAM, 0);
    if (listenSock == INVALID_SOCKET) {
        running_ = false;
        return false;
    }

    int opt = 1;
    setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(port_));
    addr.sin_addr.s_addr = (host_ == "0.0.0.0") ? INADDR_ANY : inet_addr(host_.c_str());
    if (addr.sin_addr.s_addr == INADDR_NONE) addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(listenSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        closeSocket(listenSock);
        running_ = false;
        return false;
    }
    if (listen(listenSock, 16) != 0) {
        closeSocket(listenSock);
        running_ = false;
        return false;
    }

    listenSock_ = static_cast<std::intptr_t>(listenSock);
    acceptThread_ = std::thread(&HttpServer::acceptLoop, this);
    return true;
}

void HttpServer::stop() {
    if (!running_.exchange(false)) return;
    if (listenSock_ != -1) {
        closeSocket(static_cast<socket_t>(listenSock_));  // прерывает accept()
        listenSock_ = -1;
    }
    if (acceptThread_.joinable()) acceptThread_.join();
}

void HttpServer::wait() {
    if (acceptThread_.joinable()) acceptThread_.join();
}

void HttpServer::acceptLoop() {
    auto listenSock = static_cast<socket_t>(listenSock_);
    while (running_.load()) {
        sockaddr_in client{};
        socklen_t len = sizeof(client);
        socket_t clientSock = accept(listenSock, reinterpret_cast<sockaddr*>(&client), &len);
        if (clientSock == INVALID_SOCKET) {
            if (!running_.load()) break;
            continue;
        }
        // Каждое соединение — в своём потоке (демонстрация многопоточности).
        std::thread(&HttpServer::handleClient, this,
                    static_cast<std::intptr_t>(clientSock))
            .detach();
    }
}

void HttpServer::handleClient(std::intptr_t clientSock) {
    auto sock = static_cast<socket_t>(clientSock);
    const std::string raw = readAll(sock);
    HttpResponse resp;
    if (raw.empty()) {
        resp = HttpResponse{400, "text/plain", "400 Bad Request"};
    } else {
        const HttpRequest req = parseRequest(raw);
        resp = dispatch(req);
    }

    std::ostringstream out;
    out << "HTTP/1.1 " << resp.status << ' ' << statusText(resp.status) << "\r\n"
        << "Content-Type: " << resp.contentType << "\r\n"
        << "Content-Length: " << resp.body.size() << "\r\n"
        << "Access-Control-Allow-Origin: *\r\n"
        << "Connection: close\r\n\r\n"
        << resp.body;
    sendAll(sock, out.str());
    closeSocket(sock);
}

HttpResponse HttpServer::dispatch(const HttpRequest& req) {
    const auto it = routes_.find(req.method + " " + req.path);
    if (it != routes_.end()) {
        return it->second(req);
    }
    if (req.method == "GET" && !staticDir_.empty()) {
        return serveStatic(req.path);
    }
    return HttpResponse::notFound();
}

HttpResponse HttpServer::serveStatic(const std::string& path) {
    std::string rel = (path == "/") ? "/index.html" : path;
    if (rel.find("..") != std::string::npos) return HttpResponse::notFound();

    const std::string full = staticDir_ + rel;
    std::ifstream f(full, std::ios::binary);
    if (!f.is_open()) return HttpResponse::notFound();

    std::ostringstream ss;
    ss << f.rdbuf();
    HttpResponse resp;
    resp.status = 200;
    resp.contentType = mimeFor(rel);
    resp.body = ss.str();
    return resp;
}

}  // namespace sysmon::backend
