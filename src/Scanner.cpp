#include "Scanner.hpp"
#include <iostream>
#include <algorithm>

namespace DiskAnalyzer {

Scanner::Scanner(size_t num_threads) {
    if (num_threads == 0) {
        num_threads = std::thread::hardware_concurrency();
        if (num_threads == 0) {
            num_threads = 4;
        }
    }
    worker_threads_count = num_threads;
}

std::shared_ptr<FileItem> Scanner::scan(const std::string& root_path, ProgressCallback on_progress) {
    stats.files_scanned.store(0);
    stats.dirs_scanned.store(0);
    stats.total_apparent_bytes.store(0);
    stats.total_allocated_bytes.store(0);
    stats.hardlinks_deduplicated.store(0);
    stats.is_complete.store(false);
    stats.start_time = std::chrono::steady_clock::now();
    inode_tracker.reset();

    auto root = std::make_shared<FileItem>();
    if (!FileSystem::get_metadata(root_path, *root)) {
        return nullptr;
    }

    if (!root->is_directory()) {
        stats.files_scanned.store(1);
        stats.total_apparent_bytes.store(root->apparent_size);
        stats.total_allocated_bytes.store(root->allocated_size);
        stats.end_time = std::chrono::steady_clock::now();
        stats.is_complete.store(true);
        return root;
    }

    stats.dirs_scanned.store(1);

    // Concurrency engine: ThreadPool for parallel subtree traversal
    ThreadPool pool(worker_threads_count);

    // Recursive traversal helper
    std::function<void(std::shared_ptr<FileItem>)> dispatch_scan;
    dispatch_scan = [this, &pool, &dispatch_scan, on_progress](std::shared_ptr<FileItem> dir_node) {
        std::vector<std::string> entries;
        if (!FileSystem::list_directory(dir_node->full_path, entries)) {
            return;
        }

        std::string base_path = dir_node->full_path;
        if (!base_path.empty() && base_path.back() != '/' && base_path.back() != '\\') {
#ifdef _WIN32
            base_path += "\\";
#else
            base_path += "/";
#endif
        }

        if (on_progress) {
            std::lock_guard<std::mutex> lock(this->progress_mutex);
            this->current_scanning_path = dir_node->full_path;
            on_progress(this->stats, this->current_scanning_path);
        }

        for (const auto& entry_name : entries) {
            std::string child_path = base_path + entry_name;
            auto child_item = std::make_shared<FileItem>();
            if (!FileSystem::get_metadata(child_path, *child_item)) {
                continue;
            }

            child_item->parent = dir_node;

            // Inode Hardlink deduplication
            if (!child_item->is_directory() && child_item->nlink > 1) {
                if (!this->inode_tracker.register_inode(child_item->dev_id, child_item->inode)) {
                    // Already visited hard link: physical blocks are not charged twice
                    child_item->allocated_size = 0;
                    this->stats.hardlinks_deduplicated++;
                }
            }

            if (child_item->is_directory() && !child_item->is_symlink()) {
                this->stats.dirs_scanned++;
                dir_node->children.push_back(child_item);

                // Asynchronously dispatch sub-directory traversal to thread pool
                pool.enqueue([child_item, &dispatch_scan]() {
                    dispatch_scan(child_item);
                });
            } else {
                this->stats.files_scanned++;
                this->stats.total_apparent_bytes += child_item->apparent_size;
                this->stats.total_allocated_bytes += child_item->allocated_size;
                dir_node->children.push_back(child_item);
            }
        }
    };

    // Begin scanning root
    dispatch_scan(root);

    // Wait until all worker threads finish processing all directory tasks
    pool.wait_until_idle();
    pool.shutdown();

    stats.end_time = std::chrono::steady_clock::now();
    stats.is_complete.store(true);

    // Post-order bottom-up size & count aggregation
    aggregate_tree_metrics(root);

    // Sort by size descending
    sort_tree_recursive(*root, SortCriteria::BySizeDesc);

    return root;
}

void Scanner::aggregate_tree_metrics(std::shared_ptr<FileItem> node) {
    if (!node) return;

    if (!node->is_directory()) {
        return;
    }

    uint64_t total_app = 0;
    uint64_t total_alloc = 0;
    size_t files = 0;
    size_t dirs = 0;

    for (auto& child : node->children) {
        if (child->is_directory()) {
            aggregate_tree_metrics(child);
            total_app += child->apparent_size;
            total_alloc += child->allocated_size;
            dirs += 1 + child->dir_count;
            files += child->file_count;
        } else {
            total_app += child->apparent_size;
            total_alloc += child->allocated_size;
            files += 1;
        }
    }

    node->apparent_size = total_app;
    node->allocated_size = total_alloc;
    node->file_count = files;
    node->dir_count = dirs;
}

void Scanner::sort_node_children(FileItem& node, SortCriteria criteria) {
    auto comp = [criteria](const std::shared_ptr<FileItem>& a, const std::shared_ptr<FileItem>& b) {
        switch (criteria) {
            case SortCriteria::BySizeDesc:
                if (a->apparent_size != b->apparent_size)
                    return a->apparent_size > b->apparent_size;
                return a->name < b->name;
            case SortCriteria::BySizeAsc:
                if (a->apparent_size != b->apparent_size)
                    return a->apparent_size < b->apparent_size;
                return a->name < b->name;
            case SortCriteria::ByNameAsc:
                return a->name < b->name;
            case SortCriteria::ByNameDesc:
                return a->name > b->name;
            case SortCriteria::ByItemsDesc: {
                size_t items_a = a->file_count + a->dir_count;
                size_t items_b = b->file_count + b->dir_count;
                if (items_a != items_b) return items_a > items_b;
                return a->name < b->name;
            }
            case SortCriteria::ByAllocatedDesc:
                if (a->allocated_size != b->allocated_size)
                    return a->allocated_size > b->allocated_size;
                return a->name < b->name;
        }
        return false;
    };

    std::sort(node.children.begin(), node.children.end(), comp);
}

void Scanner::sort_tree_recursive(FileItem& root, SortCriteria criteria) {
    sort_node_children(root, criteria);
    for (auto& child : root.children) {
        if (child->is_directory()) {
            sort_tree_recursive(*child, criteria);
        }
    }
}

} // namespace DiskAnalyzer
