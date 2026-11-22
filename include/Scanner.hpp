#ifndef SCANNER_HPP
#define SCANNER_HPP

#include "Types.hpp"
#include "ThreadPool.hpp"
#include "FileSystem.hpp"
#include <string>
#include <memory>
#include <atomic>
#include <functional>

namespace DiskAnalyzer {

/**
 * @brief Multi-threaded Directory Scanner using a Thread Pool and Inode Tracking.
 *
 * Operating System Concepts:
 * - Parallel Directory Traversal
 * - Inode & Hard Link Deduplication (VFS)
 * - Work-stealing & Concurrency Optimization
 * - Cycle Detection & Symlink Safety
 */
class Scanner {
public:
    using ProgressCallback = std::function<void(const ScanStats&, const std::string& current_dir)>;

    explicit Scanner(size_t num_threads = 0);
    ~Scanner() = default;

    /**
     * @brief Performs a parallel recursive scan of the given directory path.
     * @param root_path Directory path to analyze.
     * @param on_progress Optional callback for live progress updates.
     * @return Root node of the scanned directory tree.
     */
    std::shared_ptr<FileItem> scan(const std::string& root_path, ProgressCallback on_progress = nullptr);

    /**
     * @brief Sorts children of a directory node according to specified criteria.
     */
    static void sort_node_children(FileItem& node, SortCriteria criteria);

    /**
     * @brief Recursively sorts all subdirectories in the tree.
     */
    static void sort_tree_recursive(FileItem& root, SortCriteria criteria);

    const ScanStats& get_stats() const {
        return stats;
    }

private:
    void scan_directory_parallel(std::shared_ptr<FileItem> dir_node, ProgressCallback on_progress);
    void aggregate_tree_metrics(std::shared_ptr<FileItem> node);

    size_t worker_threads_count;
    ScanStats stats;
    InodeTracker inode_tracker;
    std::mutex progress_mutex;
    std::string current_scanning_path;
};

} // namespace DiskAnalyzer

#endif // SCANNER_HPP
