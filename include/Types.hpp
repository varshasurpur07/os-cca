#ifndef TYPES_HPP
#define TYPES_HPP

#include <string>
#include <vector>
#include <memory>
#include <cstdint>
#include <atomic>
#include <chrono>

namespace DiskAnalyzer {

/**
 * @brief Represents the POSIX file type classification.
 * Matches file types recognized by stat() and S_IS* macros in <sys/stat.h>.
 */
enum class NodeType {
    RegularFile,
    Directory,
    Symlink,
    Fifo,           // Named pipe
    Socket,
    BlockDevice,
    CharDevice,
    Other
};

/**
 * @brief Sort options for file and directory views.
 */
enum class SortCriteria {
    BySizeDesc,      // Largest size first
    BySizeAsc,       // Smallest size first
    ByNameAsc,       // Alphabetical A-Z
    ByNameDesc,      // Alphabetical Z-A
    ByItemsDesc,     // Most contained items first (directories)
    ByAllocatedDesc  // Largest physical disk allocation first
};

/**
 * @brief Core node structure representing a file or directory in the scanned hierarchy.
 *
 * Operating System Concepts:
 * - Apparent Size: Byte count specified in directory entry (st_size).
 * - Allocated Size: Real physical storage space used on disk blocks (st_blocks * 512 bytes).
 * - Inode: Unique index node identifier on the filesystem (st_ino).
 * - Device ID: Identifies the filesystem device hosting the inode (st_dev).
 */
struct FileItem : public std::enable_shared_from_this<FileItem> {
    std::string name;
    std::string full_path;
    NodeType type = NodeType::Other;

    uint64_t apparent_size = 0;   // In bytes (st_size)
    uint64_t allocated_size = 0;  // In bytes (st_blocks * 512)
    
    // Aggregated metrics for directories
    size_t file_count = 0;
    size_t dir_count = 0;

    // POSIX Inode & Filesystem metadata
    uint64_t inode = 0;
    uint64_t dev_id = 0;
    uint32_t nlink = 0;
    uint32_t mode = 0;            // File permissions & mode bits
    uint32_t uid = 0;             // Owner user ID
    uint32_t gid = 0;             // Owner group ID
    int64_t  mtime = 0;           // Last modification epoch seconds

    // Tree hierarchy pointers
    std::weak_ptr<FileItem> parent;
    std::vector<std::shared_ptr<FileItem>> children;

    bool is_directory() const {
        return type == NodeType::Directory;
    }

    bool is_symlink() const {
        return type == NodeType::Symlink;
    }

    std::string get_type_str() const {
        switch (type) {
            case NodeType::Directory:   return "DIR ";
            case NodeType::RegularFile: return "FILE";
            case NodeType::Symlink:     return "LINK";
            case NodeType::Fifo:        return "FIFO";
            case NodeType::Socket:      return "SOCK";
            case NodeType::BlockDevice: return "BLKD";
            case NodeType::CharDevice:  return "CHRD";
            default:                    return "OTHR";
        }
    }
};

/**
 * @brief Thread-safe runtime statistics gathered during the scan.
 */
struct ScanStats {
    std::atomic<uint64_t> files_scanned{0};
    std::atomic<uint64_t> dirs_scanned{0};
    std::atomic<uint64_t> total_apparent_bytes{0};
    std::atomic<uint64_t> total_allocated_bytes{0};
    std::atomic<uint64_t> hardlinks_deduplicated{0};

    std::chrono::steady_clock::time_point start_time;
    std::chrono::steady_clock::time_point end_time;
    std::atomic<bool> is_complete{false};
};

/**
 * @brief Filesystem metadata obtained via statvfs() or system calls.
 */
struct FilesystemInfo {
    std::string mount_point;
    std::string fs_type;
    uint64_t total_space = 0;      // Total capacity in bytes
    uint64_t free_space = 0;       // Free unallocated space in bytes
    uint64_t available_space = 0;  // Space available to unprivileged user in bytes
    uint64_t total_inodes = 0;     // Total inode count
    uint64_t free_inodes = 0;      // Free inode count
    uint64_t block_size = 4096;    // Fundamental block size
};

} // namespace DiskAnalyzer

#endif // TYPES_HPP
