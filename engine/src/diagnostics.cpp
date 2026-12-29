#include "cinematic/diagnostics.hpp"

#include <algorithm>
#include <utility>

namespace cinematic {

Diagnostics::Diagnostics(std::size_t capacity)
    : capacity_(std::max<std::size_t>(1, capacity)) {}

std::uint64_t Diagnostics::write(LogLevel level,
                                 const std::string& category,
                                 const std::string& message) {
    if (category.empty() || message.empty()) return 0;
    if (static_cast<unsigned int>(level) >
        static_cast<unsigned int>(LogLevel::Critical))
        return 0;

    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint64_t sequence = nextSequence_++;
    if (nextSequence_ == 0) ++nextSequence_;

    if (entries_.size() == capacity_) {
        entries_.pop_front();
        ++droppedCount_;
    }
    entries_.push_back(LogEntry{sequence, level, category, message});
    return sequence;
}

std::vector<LogEntry> Diagnostics::snapshot(const LogFilter& filter) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<LogEntry> result;
    result.reserve(entries_.size());
    for (const auto& entry : entries_) {
        if (static_cast<unsigned int>(entry.level) <
            static_cast<unsigned int>(filter.minimumLevel))
            continue;
        if (!filter.category.empty() && entry.category != filter.category)
            continue;
        if (!filter.text.empty() &&
            entry.message.find(filter.text) == std::string::npos)
            continue;
        result.push_back(entry);
    }
    return result;
}

void Diagnostics::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
}

std::size_t Diagnostics::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.size();
}

std::size_t Diagnostics::capacity() const {
    return capacity_;
}

std::uint64_t Diagnostics::droppedCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return droppedCount_;
}

} // namespace cinematic
