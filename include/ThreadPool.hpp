#ifndef THREADPOOL_HPP
#define THREADPOOL_HPP

#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <atomic>

namespace DiskAnalyzer {

/**
 * @brief Multi-threaded Worker Pool for parallel filesystem traversal.
 *
 * Operating System Concepts Demonstrated:
 * - Thread Synchronization (Mutexes & Critical Sections)
 * - Inter-thread Signaling (Condition Variables)
 * - Producer-Consumer concurrency pattern
 * - Work-stealing & Load-balancing across CPU hardware cores
 */
class ThreadPool {
public:
    explicit ThreadPool(size_t num_threads);
    ~ThreadPool();

    // Prevent copying
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    /**
     * @brief Submits a callable task to the thread pool work queue.
     */
    void enqueue(std::function<void()> task);

    /**
     * @brief Blocks calling thread until all queued tasks and running worker threads have finished.
     */
    void wait_until_idle();

    /**
     * @brief Signals workers to terminate and joins all threads.
     */
    void shutdown();

    size_t get_thread_count() const {
        return workers.size();
    }

private:
    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;

    std::mutex queue_mutex;
    std::condition_variable cv_task_available;
    std::condition_variable cv_all_idle;

    std::atomic<size_t> active_workers{0};
    std::atomic<bool> stop_flag{false};
};

} // namespace DiskAnalyzer

#endif // THREADPOOL_HPP
