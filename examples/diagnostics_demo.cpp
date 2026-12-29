#include "cinematic/diagnostics.hpp"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

using namespace cinematic;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << std::endl;
        std::exit(1);
    }
}

int main() {
    Diagnostics log(3);
    check(log.capacity() == 3, "configured capacity");
    check(log.write(LogLevel::Info, "engine", "boot") == 1,
          "first sequence");
    check(log.write(LogLevel::Warning, "renderer", "slow frame") == 2,
          "second sequence");
    check(log.write(LogLevel::Error, "assets", "decode failed") == 3,
          "third sequence");
    check(log.write(LogLevel::Debug, "engine", "discarded oldest") == 4,
          "fourth sequence");
    check(log.size() == 3 && log.droppedCount() == 1,
          "bounded storage drops oldest entry");

    const auto errors = log.snapshot(LogFilter{LogLevel::Error, "", ""});
    check(errors.size() == 1 && errors[0].category == "assets",
          "minimum severity filter");
    const auto renderer = log.snapshot(LogFilter{LogLevel::Trace, "renderer", ""});
    check(renderer.size() == 1 && renderer[0].message == "slow frame",
          "category filter");
    const auto matching = log.snapshot(LogFilter{LogLevel::Trace, "", "oldest"});
    check(matching.size() == 1, "message substring filter");
    check(log.write(LogLevel::Info, "", "invalid") == 0,
          "reject empty category");
    check(log.write(LogLevel::Info, "engine", "") == 0,
          "reject empty message");

    Diagnostics concurrent(5000);
    std::vector<std::thread> writers;
    for (int threadIndex = 0; threadIndex < 4; ++threadIndex) {
        writers.emplace_back([&concurrent, threadIndex] {
            for (int i = 0; i < 500; ++i)
                concurrent.write(LogLevel::Info, "worker",
                                 "thread-" + std::to_string(threadIndex));
        });
    }
    for (auto& writer : writers) writer.join();
    const auto all = concurrent.snapshot();
    check(all.size() == 2000 && concurrent.droppedCount() == 0,
          "concurrent writes are retained");
    for (std::size_t i = 1; i < all.size(); ++i)
        check(all[i - 1].sequence < all[i].sequence,
              "snapshot sequence is strictly increasing");

    concurrent.clear();
    check(concurrent.size() == 0, "clear removes retained entries");
    check(concurrent.droppedCount() == 0,
          "clear preserves lifetime drop count");
    std::cout << "Diagnostics regression checks passed" << std::endl;
    return 0;
}
