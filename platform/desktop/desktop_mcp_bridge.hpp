#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>

namespace cinematic {

struct DesktopMcpRequest {
    std::uint64_t id{};
    std::string method;
    nlohmann::json params;
    nlohmann::json result;
    std::string error;
    bool completed{false};
    bool approved{false};
    bool destructiveConfirmed{false};
    std::mutex mutex;
    std::condition_variable completedCondition;
};

// Authenticated, loopback-only desktop transport. Requests are handed to the
// SDL/editor thread; the socket worker never touches Scene or editor objects.
class DesktopMcpBridge {
public:
    DesktopMcpBridge();
    ~DesktopMcpBridge();
    DesktopMcpBridge(const DesktopMcpBridge&) = delete;
    DesktopMcpBridge& operator=(const DesktopMcpBridge&) = delete;

    bool start(const std::string& token, std::string& error);
    void stop();
    std::shared_ptr<DesktopMcpRequest> takeRequest();
    void complete(const std::shared_ptr<DesktopMcpRequest>& request,
                  nlohmann::json result);
    void fail(const std::shared_ptr<DesktopMcpRequest>& request,
              const std::string& error);
    bool running() const;

private:
    void serve();
    std::atomic<int> listener_{-1};
    std::atomic<int> activeClient_{-1};
    std::string token_;
    std::thread worker_;
    mutable std::mutex queueMutex_;
    std::deque<std::shared_ptr<DesktopMcpRequest>> queue_;
    std::atomic<bool> stopping_{false};
};

} // namespace cinematic
