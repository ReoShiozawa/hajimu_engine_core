/**
 * src/core/task_graph.cpp — ジョブシステム + タスクグラフ実装
 */
#include <engine/core/task_graph.hpp>
#include <engine/core/log.hpp>
#include <cassert>
#include <algorithm>

namespace engine {

// ── JobSystem ───────────────────────────────────────────

JobSystem::JobSystem(u32 worker_count) {
    if (worker_count == 0) {
        const auto threads = std::thread::hardware_concurrency();
        worker_count = threads > 1 ? threads - 1 : 1;
    }
    queues_.resize(worker_count);
    workers_.reserve(worker_count);
    for (u32 i = 0; i < worker_count; ++i) {
        workers_.emplace_back([this, i] { worker_loop(i); });
    }
    ENG_INFO("JobSystem: %u workers started", worker_count);
}

JobSystem::~JobSystem() {
    shutdown_.store(true, std::memory_order_release);
    cv_.notify_all();
    for (auto& w : workers_) {
        if (w.joinable()) w.join();
    }
}

void JobSystem::submit(Job* job) {
    if (!job) return;
    if (job->unfinished_deps.load(std::memory_order_acquire) <= 0) {
        // 即座にキューへ
        {
            std::lock_guard lock(mutex_);
            queues_[next_queue_].push_back(job);
            next_queue_ = (next_queue_ + 1) % static_cast<u32>(queues_.size());
            ++outstanding_;
        }
        cv_.notify_one();
    }
    // deps > 0 の場合は、依存完了時に dependents 経由で投入される
}

void JobSystem::run_job(Job* job) {
    if (job->func) job->func();
    for (Job* dependent : job->dependents) {
        if (dependent->unfinished_deps.fetch_sub(1, std::memory_order_acq_rel) == 1)
            submit(dependent);
    }
    // wait(job) の復帰後に呼び出し側はジョブを破棄できるため、これを
    // job への最後のアクセスとする。後続はすでに outstanding_ に含まれる。
    job->completed.store(true, std::memory_order_release);
    {
        std::lock_guard lock(mutex_);
        --outstanding_;
    }
    cv_.notify_all();
}

void JobSystem::wait(Job* job) {
    if (!job) return;
    while (!job->completed.load(std::memory_order_acquire)) {
        if (auto* ready = steal()) run_job(ready);
        else std::this_thread::yield();
    }
}

void JobSystem::wait_all() {
    std::unique_lock lock(mutex_);
    while (outstanding_ != 0) {
        auto ready = std::find_if(queues_.begin(), queues_.end(),
                                  [](const auto& q) { return !q.empty(); });
        if (ready == queues_.end()) {
            // キューは空でもワーカーが実行中。待機中は mutex_ を明け渡す。
            cv_.wait(lock);
        } else {
            auto* job = ready->front();
            ready->pop_front();
            lock.unlock();
            run_job(job);
            lock.lock();
        }
    }
}

Job* JobSystem::steal() {
    std::lock_guard lock(mutex_);
    for (auto& q : queues_) {
        if (!q.empty()) {
            Job* job = q.front();
            q.pop_front();
            return job;
        }
    }
    return nullptr;
}

void JobSystem::worker_loop(u32 id) {
    while (!shutdown_.load(std::memory_order_acquire)) {
        Job* job = nullptr;
        {
            std::lock_guard lock(mutex_);
            if (id < queues_.size() && !queues_[id].empty()) {
                job = queues_[id].front();
                queues_[id].pop_front();
            }
        }
        if (!job) job = steal();
        if (job) {
            run_job(job);
        } else {
            std::unique_lock lock(mutex_);
            cv_.wait_for(lock, std::chrono::milliseconds(1));
        }
    }
}

JobSystem& global_job_system() {
    static JobSystem sys;
    return sys;
}

// ── TaskGraph ───────────────────────────────────────────

Job* TaskGraph::add(std::string_view /*name*/, JobFunc func) {
    auto job = std::make_unique<Job>();
    job->func = std::move(func);
    Job* ptr = job.get();
    jobs_.push_back(std::move(job));
    roots_.push_back(ptr);
    return ptr;
}

void TaskGraph::depends_on(Job* after, Job* before) {
    if (!after || !before) return;
    after->unfinished_deps.fetch_add(1, std::memory_order_relaxed);
    before->dependents.push_back(after);
    // after はもはや root ではない
    auto it = std::find(roots_.begin(), roots_.end(), after);
    if (it != roots_.end()) roots_.erase(it);
}

void TaskGraph::execute() {
    // execute() は同期的なので、前回の依存カウンタを今回用に再構成できる。
    for (const auto& job : jobs_) {
        job->completed.store(false, std::memory_order_relaxed);
        job->unfinished_deps.store(0, std::memory_order_relaxed);
    }
    for (const auto& job : jobs_) {
        for (auto* dependent : job->dependents)
            dependent->unfinished_deps.fetch_add(1, std::memory_order_relaxed);
    }
    // ルートジョブを submit
    for (auto* root : roots_) {
        js_.submit(root);
    }
    // 全ジョブの完了を待機
    for (auto& job : jobs_) {
        js_.wait(job.get());
    }
}

void TaskGraph::clear() {
    jobs_.clear();
    roots_.clear();
}

} // namespace engine
