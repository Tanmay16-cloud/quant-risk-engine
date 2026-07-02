#include "qre/performance/thread_pool.hpp"

#include <algorithm>

namespace qre::performance {

namespace {

unsigned int resolve_worker_count(unsigned int requested)
{
    if (requested > 0U) {
        return requested;
    }

    return std::max(1U, std::thread::hardware_concurrency());
}

} // namespace

ThreadPool::ThreadPool(unsigned int worker_count)
    : worker_count_(resolve_worker_count(worker_count))
{
    workers_.reserve(worker_count_);
    for (unsigned int worker = 0; worker < worker_count_; ++worker) {
        workers_.emplace_back([this] {
            worker_loop();
        });
    }
}

ThreadPool::~ThreadPool()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    condition_.notify_all();

    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

unsigned int ThreadPool::worker_count() const noexcept
{
    return worker_count_;
}

void ThreadPool::worker_loop()
{
    while (true) {
        std::function<void()> task;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            condition_.wait(lock, [this] {
                return stopping_ || !tasks_.empty();
            });

            if (stopping_ && tasks_.empty()) {
                return;
            }

            task = std::move(tasks_.front());
            tasks_.pop();
        }

        task();
    }
}

} // namespace qre::performance

