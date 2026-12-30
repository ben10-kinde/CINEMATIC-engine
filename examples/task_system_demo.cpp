#include "cinematic/task_system.hpp"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <thread>

using namespace cinematic;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    TaskSystem tasks(2, 8);
    check(tasks.workerCount() == 2, "worker pool starts");

    std::atomic<int> completed{0};
    std::atomic<bool> progressReady{false};
    std::atomic<bool> releaseFirst{false};
    const TaskHandle first = tasks.submit(
        "asset-import", [&](const TaskContext& context) {
            context.setProgress(1.5f);
            context.setProgress(std::numeric_limits<float>::quiet_NaN());
            progressReady.store(true);
            while (!releaseFirst.load() &&
                   !context.cancellationRequested())
                std::this_thread::yield();
            if (context.cancellationRequested()) return;
            completed.fetch_add(1);
            context.setProgress(0.75f);
        });
    check(first.valid(), "submit accepted task");
    while (!progressReady.load()) std::this_thread::yield();
    TaskSnapshot snapshot;
    check(tasks.get(first, snapshot), "read running task snapshot");
    check(snapshot.state == TaskState::Running &&
          snapshot.progress == 1.0f, "clamp progress and ignore non-finite updates");
    releaseFirst.store(true);
    check(tasks.wait(first), "wait for task");
    check(tasks.get(first, snapshot), "read completed task snapshot");
    check(snapshot.state == TaskState::Succeeded &&
          snapshot.progress == 1.0f, "successful task state and progress");
    check(completed.load() == 1, "task body executed");

    const TaskHandle failed = tasks.submit(
        "bad-import", [](const TaskContext&) {
            throw std::runtime_error("invalid asset data");
        });
    check(failed.valid() && tasks.wait(failed), "wait for failed task");
    check(tasks.get(failed, snapshot), "read failed task");
    check(snapshot.state == TaskState::Failed &&
          snapshot.error == "invalid asset data", "capture task exception");

    const TaskHandle cancelled = tasks.submit(
        "cancel-me", [](const TaskContext& context) {
            while (!context.cancellationRequested()) {
                std::this_thread::yield();
            }
        });
    check(cancelled.valid(), "submit cancellable task");
    check(tasks.cancel(cancelled), "request task cancellation");
    check(tasks.wait(cancelled), "wait for cancellation");
    check(tasks.get(cancelled, snapshot) &&
          snapshot.state == TaskState::Cancelled, "cancelled task state");

    check(tasks.forget(first), "forget completed task");
    check(!tasks.get(first, snapshot), "forgotten task is unavailable");
    check(!tasks.submit("", [](const TaskContext&) {}).valid(),
          "reject unnamed task");
    tasks.shutdown();
    check(!tasks.submit("after-shutdown", [](const TaskContext&) {}).valid(),
          "reject work after shutdown");

    TaskSystem bounded(1, 1);
    std::atomic<bool> releaseWorker{false};
    std::atomic<bool> workerStarted{false};
    const TaskHandle active = bounded.submit(
        "active", [&](const TaskContext& context) {
            workerStarted.store(true);
            while (!releaseWorker.load() &&
                   !context.cancellationRequested())
                std::this_thread::yield();
        });
    check(active.valid(), "submit active bounded task");
    while (!workerStarted.load()) std::this_thread::yield();
    const TaskHandle queued = bounded.submit(
        "queued", [](const TaskContext&) {});
    check(queued.valid(), "fill bounded pending queue");
    check(!bounded.submit("overflow", [](const TaskContext&) {}).valid(),
          "reject work beyond queue capacity");
    check(bounded.cancel(queued), "cancel queued task");
    check(bounded.pendingCount() == 0, "cancelled task releases queue slot");
    const TaskHandle replacement = bounded.submit(
        "replacement", [](const TaskContext&) {});
    check(replacement.valid(), "cancellation releases queue capacity");
    releaseWorker.store(true);
    check(bounded.wait(active), "active task completes");
    check(bounded.wait(replacement), "replacement task completes");
    bounded.shutdown();

    std::cout << "TASK SYSTEM: ALL CHECKS PASSED\n";
    return 0;
}
