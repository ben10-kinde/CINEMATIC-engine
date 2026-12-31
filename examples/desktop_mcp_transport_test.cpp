#include "../platform/desktop/desktop_mcp_bridge.hpp"

#include <openssl/hmac.h>
#include <openssl/evp.h>
#include <array>
#include <cstdio>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>

namespace {
std::string readLine(int fd) {
    std::string value;
    char ch = 0;
    while (::recv(fd, &ch, 1, 0) == 1) {
        if (ch == '\n') return value;
        value.push_back(ch);
        if (value.size() > 1024u * 1024u) break;
    }
    return {};
}

bool sendText(int fd, const std::string& value) {
    std::size_t offset = 0;
    while (offset < value.size()) {
        const auto n = ::send(fd, value.data() + offset, value.size() - offset, 0);
        if (n <= 0) return false;
        offset += static_cast<std::size_t>(n);
    }
    return true;
}

std::string hex(const unsigned char* bytes, unsigned int size) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string value(size * 2, '0');
    for (unsigned int i = 0; i < size; ++i) {
        value[i * 2] = digits[bytes[i] >> 4];
        value[i * 2 + 1] = digits[bytes[i] & 15];
    }
    return value;
}
}

int main() {
    const std::string token = "desktop-mcp-transport-test-token-32-bytes";
    cinematic::DesktopMcpBridge bridge;
    std::string error;
    if (!bridge.start(token, error)) {
        std::cerr << "bridge start failed: " << error << '\n';
        return 1;
    }

    bool clientPassed = false;
    std::thread client([&] {
        const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return;
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(39741);
        if (::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            ::close(fd);
            return;
        }
        nlohmann::json challenge;
        try { challenge = nlohmann::json::parse(readLine(fd)); }
        catch (...) { ::close(fd); return; }
        if (challenge.value("type", "") != "challenge" ||
            !challenge.contains("nonce") || !challenge["nonce"].is_string()) {
            ::close(fd); return;
        }
        std::array<unsigned char, 32> nonce{};
        const std::string nonceText = challenge["nonce"].get<std::string>();
        if (nonceText.size() != 64) { ::close(fd); return; }
        for (std::size_t i = 0; i < nonce.size(); ++i) {
            unsigned int byte = 0;
            if (std::sscanf(nonceText.c_str() + i * 2, "%2x", &byte) != 1) {
                ::close(fd); return;
            }
            nonce[i] = static_cast<unsigned char>(byte);
        }
        std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
        unsigned int digestSize = 0;
        HMAC(EVP_sha256(), token.data(), static_cast<int>(token.size()),
             nonce.data(), nonce.size(), digest.data(), &digestSize);
        const auto proof = hex(digest.data(), digestSize);
        if (!sendText(fd, nlohmann::json{{"type","authenticate"},{"proof",proof}}.dump() + "\n")) {
            ::close(fd); return;
        }
        try {
            const auto authenticated = nlohmann::json::parse(readLine(fd));
            if (authenticated.value("type", "") != "authenticated") {
                ::close(fd); return;
            }
        } catch (...) { ::close(fd); return; }
        if (!sendText(fd, nlohmann::json{{"id",77},{"method","session.inspect"},
                                         {"params",nlohmann::json::object()}}.dump() + "\n")) {
            ::close(fd); return;
        }
        try {
            const auto response = nlohmann::json::parse(readLine(fd));
            clientPassed = response.value("id", 0) == 77 &&
                response.value("ok", false) &&
                response["result"].value("transport_test", false);
        } catch (...) {}
        ::close(fd);
    });

    std::shared_ptr<cinematic::DesktopMcpRequest> request;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline && !request) {
        request = bridge.takeRequest();
        if (!request) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (!request || request->method != "session.inspect" || request->id != 77) {
        bridge.stop();
        client.join();
        std::cerr << "desktop bridge did not dispatch the authenticated request\n";
        return 2;
    }
    bridge.complete(request, {{"transport_test", true}});
    client.join();
    bridge.stop();
    if (!clientPassed) {
        std::cerr << "desktop bridge response did not reach the client\n";
        return 3;
    }
    std::cout << "desktop MCP authenticated transport passed\n";
    return 0;
}
