#include "cinematic/task_system.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace cinematic {

struct TaskControl {
    TaskHandle handle;
    std::string name;
    TaskSystem::TaskFunction function;
    std::atomic<TaskState> state{TaskState::Queued};
    std::atomic<float> progress{0.0f};
    std::atomic<bool> cancelRequested{false};
    mutable std::mutex errorMutex;
    std::string error;
};

TaskContext::TaskContext(std::shared_ptr<TaskControl> control)
    : control_(std::move(control)) {}

bool TaskContext::cancellationRequested() const {
    return !control_ ||
           control_->cancelRequested.load(std::memory_order_acquire);
}

void TaskContext::setProgress(float progress) const {
    if (!control_) return;
    if (!std::isfinite(progress)) return;
    const float bounded = std::max(0.0f, std::min(1.0f, progress));
    control_->progress.store(bounded, std::memory_order_release);
}

TaskSystem::TaskSystem(std::size_t workerCount,
                       std::size_t maxQueuedTasks)
    : maxQueuedTasks_(std::max<std::size_t>(1, maxQueuedTasks)) {
    workerCount = std::max<std::size_t>(1, workerCount);
    workers_.reserve(workerCount);
    try {
        for (std::size_t i = 0; i < workerCount; ++i)
            workers_.emplace_back(&TaskSystem::workerLoop, this);
    } catch (...) {
        shutdown();
        throw;
    }
}

TaskSystem::~TaskSystem() {
    shutdown();
}

bool TaskSystem::isTerminal(TaskState state) {
    return state == TaskState::Succeeded ||
           state == TaskState::Failed ||
           state == TaskState::Cancelled;
}

TaskHandle TaskSystem::submit(const std::string& name,
                              TaskFunction function) {
    if (name.empty() || !function) return {};

    std::lock_guard<std::mutex> lock(mutex_);
    if (stopping_ || queue_.size() >= maxQueuedTasks_) return {};

    auto control = std::make_shared<TaskControl>();
    control->handle = TaskHandle{nextId_++};
    if (nextId_ == 0) ++nextId_;
    control->name = name;
    control->function = std::move(function);
    tasks_.emplace(control->handle.id, control);
    queue_.push_back(control);
    workAvailable_.notify_one();
    return control->handle;
}

bool TaskSystem::cancel(TaskHandle handle) {
    if (!handle.valid()) return false;

    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(handle.id);
    if (it == tasks_.end()) return false;

    auto& control = it->second;
    const TaskState state = control->state.load(std::memory_order_acquire);
    if (isTerminal(state)) return false;

    control->cancelRequested.store(true, std::memory_order_release);
    if (state == TaskState::Queued) {
        control->state.store(TaskState::Cancelled, std::memory_order_release);
        control->progress.store(0.0f, std::memory_order_release);
        queue_.erase(
            std::remove(queue_.begin(), queue_.end(), control),
            queue_.end());
        taskCompleted_.notify_all();
    }
    workAvailable_.notify_all();
    return true;
}

bool TaskSystem::get(TaskHandle handle, TaskSnapshot& output) const {
    if (!handle.valid()) return false;

    std::shared_ptr<TaskControl> control;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = tasks_.find(handle.id);
        if (it == tasks_.end()) return false;
        control = it->second;
    }

    output.handle = control->handle;
    output.name = control->name;
    output.state = control->state.load(std::memory_order_acquire);
    output.progress = control->progress.load(std::memory_order_acquire);
    {
        std::lock_guard<std::mutex> lock(control->errorMutex);
        output.error = control->error;
    }
    return true;
}

bool TaskSystem::wait(TaskHandle handle) {
    if (!handle.valid()) return false;

    std::unique_lock<std::mutex> lock(mutex_);
    auto it = tasks_.find(handle.id);
    if (it == tasks_.end()) return false;
    auto control = it->second;
    taskCompleted_.wait(lock, [&] {
        return isTerminal(control->state.load(std::memory_order_acquire));
    });
    return true;
}

bool TaskSystem::forget(TaskHandle handle) {
    if (!handle.valid()) return false;

    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(handle.id);
    if (it == tasks_.end() ||
        !isTerminal(it->second->state.load(std::memory_order_acquire)))
        return false;
    tasks_.erase(it);
    return true;
}

std::size_t TaskSystem::pendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

std::size_t TaskSystem::workerCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return workers_.size();
}

void TaskSystem::shutdown() {
    std::lock_guard<std::mutex> shutdownLock(shutdownMutex_);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_) {
            // A second caller may still need to join workers below.
        } else {
            stopping_ = true;
            for (const auto& control : queue_) {
                control->cancelRequested.store(true, std::memory_order_release);
                control->state.store(TaskState::Cancelled, std::memory_order_release);
            }
            queue_.clear();
            for (auto& entry : tasks_) {
                if (entry.second->state.load(std::memory_order_acquire) ==
                    TaskState::Running)
                    entry.second->cancelRequested.store(true, std::memory_order_release);
            }
        }
    }
    workAvailable_.notify_all();
    taskCompleted_.notify_all();

    for (auto& worker : workers_)
        if (worker.joinable()) worker.join();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        workers_.clear();
    }
}

void TaskSystem::workerLoop() {
    for (;;) {
        std::shared_ptr<TaskControl> control;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            workAvailable_.wait(lock, [&] {
                return stopping_ || !queue_.empty();
            });
            if (stopping_) return;
            control = queue_.front();
            queue_.pop_front();

            if (control->cancelRequested.load(std::memory_order_acquire)) {
                control->state.store(TaskState::Cancelled, std::memory_order_release);
                taskCompleted_.notify_all();
                continue;
            }
            control->state.store(TaskState::Running, std::memory_order_release);
        }

        try {
            control->function(TaskContext(control));
            if (control->cancelRequested.load(std::memory_order_acquire)) {
                control->state.store(TaskState::Cancelled, std::memory_order_release);
            } else {
                control->progress.store(1.0f, std::memory_order_release);
                control->state.store(TaskState::Succeeded, std::memory_order_release);
            }
        } catch (const std::exception& exception) {
            {
                std::lock_guard<std::mutex> lock(control->errorMutex);
                control->error = exception.what();
            }
            control->state.store(
                control->cancelRequested.load(std::memory_order_acquire)
                    ? TaskState::Cancelled : TaskState::Failed,
                std::memory_order_release);
        } catch (...) {
            {
                std::lock_guard<std::mutex> lock(control->errorMutex);
                control->error = "Unknown task failure";
            }
            control->state.store(
                control->cancelRequested.load(std::memory_order_acquire)
                    ? TaskState::Cancelled : TaskState::Failed,
                std::memory_order_release);
        }
        taskCompleted_.notify_all();
    }
}

} // namespace cinematic
