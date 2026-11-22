#include "ThreadPool.hpp"

namespace DiskAnalyzer {

ThreadPool::ThreadPool(size_t num_threads) {
    if (num_threads == 0) {
        num_threads = 1;
    }

    workers.reserve(num_threads);
    for (size_t i = 0; i < num_threads; ++i) {
        workers.emplace_back([this]() {
            while (true) {
                std::function<void()> task;

                {
                    std::unique_lock<std::mutex> lock(this->queue_mutex);
                    this->cv_task_available.wait(lock, [this]() {
                        return this->stop_flag.load() || !this->tasks.empty();
                    });

                    if (this->stop_flag.load() && this->tasks.empty()) {
                        return;
                    }

                    task = std::move(this->tasks.front());
                    this->tasks.pop();
                    this->active_workers++;
                }

                // Execute task outside the lock
                task();

                {
                    std::unique_lock<std::mutex> lock(this->queue_mutex);
                    this->active_workers--;
                    if (this->tasks.empty() && this->active_workers == 0) {
                        this->cv_all_idle.notify_all();
                    }
                }
            }
        });
    }
}

void ThreadPool::enqueue(std::function<void()> task) {
    {
        std::unique_lock<std::mutex> lock(queue_mutex);
        tasks.push(std::move(task));
    }
    cv_task_available.notify_one();
}

void ThreadPool::wait_until_idle() {
    std::unique_lock<std::mutex> lock(queue_mutex);
    cv_all_idle.wait(lock, [this]() {
        return tasks.empty() && (active_workers == 0);
    });
}

void ThreadPool::shutdown() {
    {
        std::unique_lock<std::mutex> lock(queue_mutex);
        if (stop_flag.load()) {
            return;
        }
        stop_flag.store(true);
    }
    cv_task_available.notify_all();

    for (std::thread& worker : workers) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

ThreadPool::~ThreadPool() {
    shutdown();
}

} // namespace DiskAnalyzer
