#pragma once

#include "qre/core/types.hpp"

#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <future>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace qre::performance {

class ThreadPool {
public:
    explicit ThreadPool(unsigned int worker_count = 0);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    [[nodiscard]] unsigned int worker_count() const noexcept;

    template <typename Function>
    auto submit(Function&& function) -> std::future<std::invoke_result_t<Function>>
    {
        using Result = std::invoke_result_t<Function>;
        auto task = std::make_shared<std::packaged_task<Result()>>(std::forward<Function>(function));
        auto future = task->get_future();

        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopping_) {
                throw DomainError("cannot submit work to a stopped thread pool");
            }
            tasks_.emplace([task] {
                (*task)();
            });
        }

        condition_.notify_one();
        return future;
    }

    template <typename Function>
    void parallel_for(std::size_t begin, std::size_t end, Function&& function)
    {
        if (end < begin) {
            throw DomainError("parallel_for end must be greater than or equal to begin");
        }

        const std::size_t count = end - begin;
        if (count == 0U) {
            return;
        }

        const std::size_t chunks = std::min<std::size_t>(count, worker_count_);
        const std::size_t base_chunk_size = count / chunks;
        const std::size_t remainder = count % chunks;

        std::vector<std::future<void>> futures;
        futures.reserve(chunks);

        std::size_t chunk_begin = begin;
        for (std::size_t chunk = 0; chunk < chunks; ++chunk) {
            const std::size_t chunk_size = base_chunk_size + (chunk < remainder ? 1U : 0U);
            const std::size_t chunk_end = chunk_begin + chunk_size;

            futures.push_back(submit([chunk_begin, chunk_end, &function] {
                for (std::size_t index = chunk_begin; index < chunk_end; ++index) {
                    function(index);
                }
            }));
            chunk_begin = chunk_end;
        }

        for (auto& future : futures) {
            future.get();
        }
    }

private:
    unsigned int worker_count_ {};
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    bool stopping_ {};

    void worker_loop();
};

} // namespace qre::performance
