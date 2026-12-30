#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace cinematic {

enum class TaskState {
    Queued,
    Running,
    Succeeded,
    Failed,
    Cancelled
};

struct TaskHandle {
    std::uint64_t id = 0;
    bool valid() const { return id != 0; }
    bool operator==(const TaskHandle& other) const { return id == other.id; }
};

struct TaskControl;

class TaskContext {
public:
    bool cancellationRequested() const;
    void setProgress(float progress) const;

private:
    explicit TaskContext(std::shared_ptr<TaskControl> control);
    std::shared_ptr<TaskControl> control_;
    friend class TaskSystem;
};

struct TaskSnapshot {
    TaskHandle handle;
    std::string name;
    TaskState state = TaskState::Queued;
    float progress = 0.0f;
    std::string error;

    bool terminal() const {
        return state == TaskState::Succeeded ||
               state == TaskState::Failed ||
               state == TaskState::Cancelled;
    }
};

class TaskSystem {
public:
    using TaskFunction = std::function<void(const TaskContext&)>;

    explicit TaskSystem(std::size_t workerCount = 1,
                        std::size_t maxQueuedTasks = 64);
    ~TaskSystem();

    TaskSystem(const TaskSystem&) = delete;
    TaskSystem& operator=(const TaskSystem&) = delete;

    TaskHandle submit(const std::string& name, TaskFunction function);
    bool cancel(TaskHandle handle);
    bool get(TaskHandle handle, TaskSnapshot& output) const;
    bool wait(TaskHandle handle);
    bool forget(TaskHandle handle);
    std::size_t pendingCount() const;
    std::size_t workerCount() const;
    void shutdown();

private:
    void workerLoop();
    static bool isTerminal(TaskState state);

    mutable std::mutex mutex_;
    std::mutex shutdownMutex_;
    std::condition_variable workAvailable_;
    std::condition_variable taskCompleted_;
    std::deque<std::shared_ptr<TaskControl>> queue_;
    std::unordered_map<std::uint64_t, std::shared_ptr<TaskControl>> tasks_;
    std::vector<std::thread> workers_;
    std::uint64_t nextId_ = 1;
    std::size_t maxQueuedTasks_ = 64;
    bool stopping_ = false;
};

} // namespace cinematic
