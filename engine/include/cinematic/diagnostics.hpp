#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace cinematic {

enum class LogLevel : std::uint8_t {
    Trace = 0,
    Debug = 1,
    Info = 2,
    Warning = 3,
    Error = 4,
    Critical = 5
};

struct LogEntry {
    std::uint64_t sequence = 0;
    LogLevel level = LogLevel::Info;
    std::string category;
    std::string message;
};

struct LogFilter {
    LogLevel minimumLevel = LogLevel::Trace;
    std::string category;
    std::string text;
};

class Diagnostics {
public:
    explicit Diagnostics(std::size_t capacity = 2048);

    // Returns the entry sequence, or zero when the input is rejected.
    std::uint64_t write(LogLevel level,
                        const std::string& category,
                        const std::string& message);

    std::vector<LogEntry> snapshot(const LogFilter& filter = {}) const;
    void clear();
    std::size_t size() const;
    std::size_t capacity() const;
    std::uint64_t droppedCount() const;

private:
    const std::size_t capacity_;
    mutable std::mutex mutex_;
    std::deque<LogEntry> entries_;
    std::uint64_t nextSequence_ = 1;
    std::uint64_t droppedCount_ = 0;
};

} // namespace cinematic
