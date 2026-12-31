#include "desktop_mcp_bridge.hpp"

#include <openssl/crypto.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

namespace cinematic {
namespace {
constexpr std::size_t kMaxFrame = 1024u * 1024u;
constexpr std::uint16_t kPort = 39741;

bool sendAll(int fd, const std::string& value) {
    std::size_t offset = 0;
    while (offset < value.size()) {
        const ssize_t sent = ::send(fd, value.data() + offset,
                                    value.size() - offset, MSG_NOSIGNAL);
        if (sent <= 0) return false;
        offset += static_cast<std::size_t>(sent);
    }
    return true;
}

bool sendFrame(int fd, const nlohmann::json& value) {
    const std::string payload = value.dump();
    if (payload.size() > kMaxFrame) return false;
    return sendAll(fd, payload + "\n");
}

bool readFrame(int fd, nlohmann::json& output) {
    std::string payload;
    payload.reserve(512);
    while (payload.size() <= kMaxFrame) {
        char ch = 0;
        const ssize_t count = ::recv(fd, &ch, 1, 0);
        if (count <= 0) return false;
        if (ch == '\n') {
            if (!payload.empty() && payload.back() == '\r') payload.pop_back();
            try {
                output = nlohmann::json::parse(payload);
                return output.is_object();
            } catch (...) { return false; }
        }
        payload.push_back(ch);
    }
    return false;
}

bool allowedMethod(const std::string& method) {
    return method == "session.inspect" || method == "scene.inspect" ||
           method == "selection.inspect" || method == "history.inspect" ||
           method == "operation.propose" || method == "operation.apply";
}

std::string hex(const unsigned char* bytes, std::size_t size) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out(size * 2, '0');
    for (std::size_t i = 0; i < size; ++i) {
        out[i * 2] = digits[bytes[i] >> 4];
        out[i * 2 + 1] = digits[bytes[i] & 15];
    }
    return out;
}
} // namespace

DesktopMcpBridge::DesktopMcpBridge() = default;
DesktopMcpBridge::~DesktopMcpBridge() { stop(); }

bool DesktopMcpBridge::start(const std::string& token, std::string& error) {
    if (running()) return true;
    if (token.size() < 32 || token.size() > 4096) {
        error = "CINEMATIC_BRIDGE_TOKEN must contain 32 to 4096 bytes";
        return false;
    }
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { error = "Could not create MCP bridge socket"; return false; }
    int reuse = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(kPort);
    if (::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 ||
        ::listen(fd, 8) < 0) {
        error = errno == EADDRINUSE
            ? "MCP bridge port 39741 is already in use"
            : "Could not bind MCP bridge to IPv4 loopback";
        ::close(fd);
        return false;
    }
    listener_ = fd;
    token_ = token;
    stopping_ = false;
    worker_ = std::thread(&DesktopMcpBridge::serve, this);
    return true;
}

void DesktopMcpBridge::stop() {
    stopping_ = true;
    if (listener_ >= 0) {
        ::shutdown(listener_, SHUT_RDWR);
        ::close(listener_);
        listener_ = -1;
    }
    if (activeClient_ >= 0) ::shutdown(activeClient_, SHUT_RDWR);
    std::deque<std::shared_ptr<DesktopMcpRequest>> abandoned;
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        abandoned.swap(queue_);
    }
    for (const auto& request : abandoned)
        fail(request, "Desktop MCP bridge stopped");
    if (worker_.joinable()) worker_.join();
    token_.clear();
}

bool DesktopMcpBridge::running() const {
    return listener_ >= 0 && !stopping_;
}

std::shared_ptr<DesktopMcpRequest> DesktopMcpBridge::takeRequest() {
    std::lock_guard<std::mutex> lock(queueMutex_);
    if (queue_.empty()) return {};
    auto request = queue_.front();
    queue_.pop_front();
    return request;
}

void DesktopMcpBridge::complete(
    const std::shared_ptr<DesktopMcpRequest>& request, nlohmann::json result) {
    {
        std::lock_guard<std::mutex> lock(request->mutex);
        request->result = std::move(result);
        request->completed = true;
    }
    request->completedCondition.notify_one();
}

void DesktopMcpBridge::fail(
    const std::shared_ptr<DesktopMcpRequest>& request, const std::string& error) {
    {
        std::lock_guard<std::mutex> lock(request->mutex);
        request->error = error;
        request->completed = true;
    }
    request->completedCondition.notify_one();
}

void DesktopMcpBridge::serve() {
    while (!stopping_) {
        sockaddr_in peer{};
        socklen_t peerSize = sizeof(peer);
        const int client = ::accept(listener_, reinterpret_cast<sockaddr*>(&peer), &peerSize);
        if (client < 0) {
            if (stopping_) break;
            continue;
        }
        activeClient_ = client;
        timeval authTimeout{5, 0};
        ::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &authTimeout, sizeof(authTimeout));
        ::setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &authTimeout, sizeof(authTimeout));
        nlohmann::json challenge;
        std::array<unsigned char, 32> nonce{};
        if (RAND_bytes(nonce.data(), static_cast<int>(nonce.size())) != 1 ||
            !sendFrame(client, {{"type", "challenge"}, {"nonce", hex(nonce.data(), nonce.size())}})) {
            ::close(client); activeClient_ = -1;
            continue;
        }
        nlohmann::json auth;
        if (!readFrame(client, auth) || auth.value("type", "") != "authenticate" ||
            !auth.contains("proof") || !auth["proof"].is_string()) {
            sendFrame(client, {{"type", "error"}, {"message", "Authentication required"}});
            ::close(client); activeClient_ = -1;
            continue;
        }
        std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
        unsigned int digestSize = 0;
        HMAC(EVP_sha256(), token_.data(), static_cast<int>(token_.size()),
             nonce.data(), nonce.size(), digest.data(), &digestSize);
        const std::string expected = hex(digest.data(), digestSize);
        const std::string supplied = auth["proof"].get<std::string>();
        if (supplied.size() != expected.size() ||
            CRYPTO_memcmp(supplied.data(), expected.data(), expected.size()) != 0) {
            sendFrame(client, {{"type", "error"}, {"message", "Authentication failed"}});
            ::close(client); activeClient_ = -1;
            continue;
        }
        if (!sendFrame(client, {{"type", "authenticated"}})) {
            ::close(client); activeClient_ = -1;
            continue;
        }
        timeval requestTimeout{75, 0};
        ::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &requestTimeout, sizeof(requestTimeout));
        ::setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &requestTimeout, sizeof(requestTimeout));
        nlohmann::json message;
        if (!readFrame(client, message) || !message.contains("id") ||
            !message["id"].is_number_integer() || !message.contains("method") ||
            !message["method"].is_string()) {
            sendFrame(client, {{"id", message.value("id", nlohmann::json())},
                               {"ok", false}, {"error", "Malformed bridge request"}});
            ::close(client); activeClient_ = -1;
            continue;
        }
        const auto id = message["id"];
        const std::string method = message["method"].get<std::string>();
        const auto params = message.value("params", nlohmann::json::object());
        if (!allowedMethod(method) || !params.is_object()) {
            sendFrame(client, {{"id", id}, {"ok", false},
                               {"error", "Unsupported method or invalid params"}});
            ::close(client); activeClient_ = -1;
            continue;
        }
        auto request = std::make_shared<DesktopMcpRequest>();
        request->id = id.get<std::uint64_t>();
        request->method = method;
        request->params = params;
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            if (queue_.size() >= 64 || stopping_) {
                sendFrame(client, {{"id", id}, {"ok", false},
                                   {"error", "Editor request queue is full or stopping"}});
                ::close(client); activeClient_ = -1;
                continue;
            }
            queue_.push_back(request);
        }
        std::unique_lock<std::mutex> lock(request->mutex);
        const bool ready = request->completedCondition.wait_for(
            lock, std::chrono::seconds(70), [&] { return request->completed; });
        if (!ready) {
            sendFrame(client, {{"id", id}, {"ok", false}, {"error", "Editor approval timed out"}});
        } else if (!request->error.empty()) {
            sendFrame(client, {{"id", id}, {"ok", false}, {"error", request->error}});
        } else {
            sendFrame(client, {{"id", id}, {"ok", true}, {"result", request->result}});
        }
        lock.unlock();
        ::close(client); activeClient_ = -1;
    }
}
} // namespace cinematic
