#include "FileSystem.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <algorithm>

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <dirent.h>
#include <unistd.h>

namespace DiskAnalyzer {

bool FileSystem::get_metadata(const std::string& path, FileItem& out_item) {
    out_item.full_path = path;
    
    // Extract base name
    size_t last_slash = path.find_last_of('/');
    if (last_slash != std::string::npos && last_slash + 1 < path.size()) {
        out_item.name = path.substr(last_slash + 1);
    } else if (last_slash != std::string::npos && path.size() > 1) {
        // Trailing slash
        size_t prev_slash = path.find_last_of('/', last_slash - 1);
        if (prev_slash != std::string::npos) {
            out_item.name = path.substr(prev_slash + 1, last_slash - prev_slash - 1);
        } else {
            out_item.name = path.substr(0, last_slash);
        }
    } else {
        out_item.name = path;
    }

    // POSIX Implementation using lstat (does NOT follow symlinks)
    struct stat st;
    if (lstat(path.c_str(), &st) != 0) {
        return false;
    }

    out_item.apparent_size = static_cast<uint64_t>(st.st_size);
    // In POSIX, st_blocks represents the number of 512-byte blocks allocated
    out_item.allocated_size = static_cast<uint64_t>(st.st_blocks) * 512;
    out_item.inode = static_cast<uint64_t>(st.st_ino);
    out_item.dev_id = static_cast<uint64_t>(st.st_dev);
    out_item.nlink = static_cast<uint32_t>(st.st_nlink);
    out_item.mode = static_cast<uint32_t>(st.st_mode);
    out_item.uid = static_cast<uint32_t>(st.st_uid);
    out_item.gid = static_cast<uint32_t>(st.st_gid);
    out_item.mtime = static_cast<int64_t>(st.st_mtime);

    if (S_ISDIR(st.st_mode)) {
        out_item.type = NodeType::Directory;
    } else if (S_ISREG(st.st_mode)) {
        out_item.type = NodeType::RegularFile;
    } else if (S_ISLNK(st.st_mode)) {
        out_item.type = NodeType::Symlink;
    } else if (S_ISFIFO(st.st_mode)) {
        out_item.type = NodeType::Fifo;
    } else if (S_ISSOCK(st.st_mode)) {
        out_item.type = NodeType::Socket;
    } else if (S_ISBLK(st.st_mode)) {
        out_item.type = NodeType::BlockDevice;
    } else if (S_ISCHR(st.st_mode)) {
        out_item.type = NodeType::CharDevice;
    } else {
        out_item.type = NodeType::Other;
    }

    return true;
}

bool FileSystem::list_directory(const std::string& dir_path, std::vector<std::string>& out_entries) {
    out_entries.clear();
    DIR* dir = opendir(dir_path.c_str());
    if (!dir) {
        return false;
    }

    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") {
            continue;
        }
        out_entries.push_back(name);
    }

    closedir(dir);
    return true;
}

FilesystemInfo FileSystem::get_filesystem_info(const std::string& path) {
    FilesystemInfo info;
    info.mount_point = path;

    struct statvfs vfs;
    if (statvfs(path.c_str(), &vfs) == 0) {
        uint64_t frsize = (vfs.f_frsize > 0) ? vfs.f_frsize : vfs.f_bsize;
        info.block_size = frsize;
        info.total_space = static_cast<uint64_t>(vfs.f_blocks) * frsize;
        info.free_space = static_cast<uint64_t>(vfs.f_bfree) * frsize;
        info.available_space = static_cast<uint64_t>(vfs.f_bavail) * frsize;
        info.total_inodes = vfs.f_files;
        info.free_inodes = vfs.f_ffree;
        info.fs_type = "POSIX (VFS)";
    }

    return info;
}

bool FileSystem::remove_entry(const std::string& path, bool is_directory) {
    if (is_directory) {
        return (rmdir(path.c_str()) == 0);
    } else {
        return (unlink(path.c_str()) == 0);
    }
}

std::string FileSystem::format_bytes(uint64_t bytes) {
    const char* units[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB"};
    int unit_idx = 0;
    double count = static_cast<double>(bytes);

    while (count >= 1024.0 && unit_idx < 5) {
        count /= 1024.0;
        unit_idx++;
    }

    std::ostringstream ss;
    if (unit_idx == 0) {
        ss << std::fixed << std::setprecision(0) << count << " " << units[unit_idx];
    } else {
        ss << std::fixed << std::setprecision(2) << count << " " << units[unit_idx];
    }
    return ss.str();
}

std::string FileSystem::format_permissions(uint32_t mode, NodeType type) {
    std::string perm = "----------";
    
    // File type symbol
    if (type == NodeType::Directory)    perm[0] = 'd';
    else if (type == NodeType::Symlink) perm[0] = 'l';
    else if (type == NodeType::Fifo)    perm[0] = 'p';
    else if (type == NodeType::Socket)  perm[0] = 's';
    else if (type == NodeType::BlockDevice) perm[0] = 'b';
    else if (type == NodeType::CharDevice)  perm[0] = 'c';

    // User
    if (mode & S_IRUSR) perm[1] = 'r';
    if (mode & S_IWUSR) perm[2] = 'w';
    if (mode & S_IXUSR) perm[3] = 'x';
    // Group
    if (mode & S_IRGRP) perm[4] = 'r';
    if (mode & S_IWGRP) perm[5] = 'w';
    if (mode & S_IXGRP) perm[6] = 'x';
    // Other
    if (mode & S_IROTH) perm[7] = 'r';
    if (mode & S_IWOTH) perm[8] = 'w';
    if (mode & S_IXOTH) perm[9] = 'x';

    return perm;
}

std::string FileSystem::format_timestamp(int64_t epoch_seconds) {
    if (epoch_seconds <= 0) {
        return "Unknown";
    }
    time_t raw_time = static_cast<time_t>(epoch_seconds);
    struct tm* time_info = localtime(&raw_time);
    if (!time_info) {
        return "Unknown";
    }

    char buffer[64];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", time_info);
    return std::string(buffer);
}

std::string FileSystem::generate_bar(double percentage, int bar_width) {
    if (bar_width < 4) bar_width = 10;
    if (percentage < 0.0) percentage = 0.0;
    if (percentage > 100.0) percentage = 100.0;

    int filled = static_cast<int>((percentage / 100.0) * bar_width);
    if (filled > bar_width) filled = bar_width;

    std::string bar = "[";
    for (int i = 0; i < filled; ++i) {
        bar += "#";
    }
    for (int i = filled; i < bar_width; ++i) {
        bar += ".";
    }
    bar += "] ";

    std::ostringstream ss;
    ss << bar << std::fixed << std::setprecision(1) << percentage << "%";
    return ss.str();
}

} // namespace DiskAnalyzer
