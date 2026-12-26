#include <engine/core/task_graph.hpp>
#include <chrono>
#include <future>
#include <iostream>

using namespace engine;
using namespace std::chrono_literals;

int main() {
    JobSystem pool{1};
    std::promise<void> started, release, waiting;
    auto gate = release.get_future();
    Job running;
    running.func = [&] { started.set_value(); gate.wait(); };
    pool.submit(&running);
    started.get_future().wait(); // ワーカーが既にジョブを取り出している。
    auto fence = std::async(std::launch::async, [&] {
        waiting.set_value();
        pool.wait_all();
    });
    waiting.get_future().wait();
    bool returned_early = fence.wait_for(100ms) == std::future_status::ready;
    release.set_value();
    fence.get();
    pool.wait(&running);
    if (returned_early) {
        std::cerr << "wait_all returned while the worker was running\n";
        return 1;
    }

    TaskGraph graph{pool};
    std::atomic<unsigned> runs{0}, joins{0};
    auto a = graph.add("one", [&] { ++runs; });
    auto b = graph.add("two", [&] { ++runs; });
    auto joined = graph.add("join", [&] {
        if (runs.load() == (joins.load() + 1) * 2) ++joins;
    });
    graph.depends_on(joined, a);
    graph.depends_on(joined, b);
    for (unsigned i = 1; i <= 8; ++i) {
        graph.execute();
        if (joins.load() != i || runs.load() != i * 2) return 2;
    }
    return 0;
}
