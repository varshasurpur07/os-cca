#ifndef FILESYSTEM_HPP
#define FILESYSTEM_HPP

#include "Types.hpp"
#include <string>
#include <vector>
#include <unordered_set>
#include <mutex>

namespace DiskAnalyzer {

/**
 * @brief Thread-safe tracker to deduplicate hard links.
 * Hard links share the same inode on the same filesystem device (st_dev, st_ino).
 * Multiple directory entries pointing to the same inode do not consume additional physical disk blocks.
 */
class InodeTracker {
public:
    // Combined hash for (dev_id, inode)
    struct InodeKey {
        uint64_t dev_id;
        uint64_t inode;

        bool operator==(const InodeKey& other) const {
            return dev_id == other.dev_id && inode == other.inode;
        }
    };

    struct InodeKeyHash {
        std::size_t operator()(const InodeKey& k) const {
            return std::hash<uint64_t>()(k.dev_id) ^ (std::hash<uint64_t>()(k.inode) << 1);
        }
    };

    /**
     * @brief Checks if an inode has already been visited. If not, records it.
     * @return true if this inode is new, false if it has already been recorded (hard link duplicate).
     */
    bool register_inode(uint64_t dev_id, uint64_t inode) {
        if (inode == 0) return true; // Non-POSIX or unavailable
        std::lock_guard<std::mutex> lock(mutex_);
        InodeKey key{dev_id, inode};
        if (visited_inodes_.find(key) != visited_inodes_.end()) {
            return false; // Already visited
        }
        visited_inodes_.insert(key);
        return true;
    }

    void reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        visited_inodes_.clear();
    }

private:
    std::mutex mutex_;
    std::unordered_set<InodeKey, InodeKeyHash> visited_inodes_;
};

/**
 * @brief Filesystem operations and POSIX system call abstractions.
 */
class FileSystem {
public:
    /**
     * @brief Reads file metadata using POSIX lstat() or platform equivalent.
     */
    static bool get_metadata(const std::string& path, FileItem& out_item);

    /**
     * @brief Reads directory children entries using POSIX opendir() / readdir().
     */
    static bool list_directory(const std::string& dir_path, std::vector<std::string>& out_entries);

    /**
     * @brief Retrieves filesystem capacity and inode statistics using statvfs().
     */
    static FilesystemInfo get_filesystem_info(const std::string& path);

    /**
     * @brief Removes a file or directory using unlink() or rmdir() system calls.
     */
    static bool remove_entry(const std::string& path, bool is_directory);

    /**
     * @brief Formats byte count to human-readable string (B, KiB, MiB, GiB, TiB).
     */
    static std::string format_bytes(uint64_t bytes);

    /**
     * @brief Formats POSIX permission mode bits into standard "rwxr-xr-x" string.
     */
    static std::string format_permissions(uint32_t mode, NodeType type);

    /**
     * @brief Formats epoch timestamp into human-readable date-time string.
     */
    static std::string format_timestamp(int64_t epoch_seconds);

    /**
     * @brief Generates an ASCII visual percentage bar (e.g., "[##########          ]").
     */
    static std::string generate_bar(double percentage, int bar_width = 18);
};

} // namespace DiskAnalyzer

#endif // FILESYSTEM_HPP
