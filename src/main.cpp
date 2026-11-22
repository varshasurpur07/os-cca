#include "Types.hpp"
#include "ThreadPool.hpp"
#include "FileSystem.hpp"
#include "Scanner.hpp"
#include "Tui.hpp"

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <iomanip>
#include <chrono>

using namespace DiskAnalyzer;

void print_help(const char* prog_name) {
    std::cout << "\n=================================================================\n";
    std::cout << " LINUX DISK SPACE ANALYZER (Operating Systems Project)\n";
    std::cout << "=================================================================\n";
    std::cout << "Usage: " << prog_name << " [OPTIONS] [PATH]\n\n";
    std::cout << "Options:\n";
    std::cout << "  -h, --help                 Display this help message\n";
    std::cout << "  -t, --threads <N>          Number of worker threads (default: hardware concurrency)\n";
    std::cout << "  -c, --cli                  CLI batch mode (non-interactive summary table)\n";
    std::cout << "  -a, --apparent             Show apparent size by default (st_size)\n";
    std::cout << "  -e, --export <file.json>   Export scan tree results to JSON file\n";
    std::cout << "\nInteractive TUI Controls (when launched):\n";
    std::cout << "  Up / Down (k/j)            Navigate items\n";
    std::cout << "  Enter / Right (l)          Enter selected directory\n";
    std::cout << "  Backspace / Left (h/b)     Go up to parent directory\n";
    std::cout << "  a                          Toggle Apparent Size vs Allocated Disk Blocks\n";
    std::cout << "  s                          Cycle sort mode (Size, Name, Items, Blocks)\n";
    std::cout << "  i                          Inspect Inode & POSIX metadata (Viva demo)\n";
    std::cout << "  d                          Delete item (calls unlink() / rmdir())\n";
    std::cout << "  ? / h                      Show help screen\n";
    std::cout << "  q                          Quit\n";
    std::cout << "=================================================================\n\n";
}

void print_cli_summary(std::shared_ptr<FileItem> root, const FilesystemInfo& fs, const ScanStats& stats) {
    std::cout << "\n=================================================================\n";
    std::cout << "                 DISK SPACE ANALYSIS REPORT                      \n";
    std::cout << "=================================================================\n";
    std::cout << "Root Path:          " << root->full_path << "\n";
    std::cout << "Filesystem Type:    " << fs.fs_type << "\n";
    if (fs.total_space > 0) {
        std::cout << "Total Capacity:     " << FileSystem::format_bytes(fs.total_space) << "\n";
        std::cout << "Available Space:    " << FileSystem::format_bytes(fs.available_space) << "\n";
    }
    std::cout << "-----------------------------------------------------------------\n";
    std::cout << "Files Scanned:      " << stats.files_scanned.load() << "\n";
    std::cout << "Directories:        " << stats.dirs_scanned.load() << "\n";
    std::cout << "Total Apparent:     " << FileSystem::format_bytes(root->apparent_size) << "\n";
    std::cout << "Total Allocated:    " << FileSystem::format_bytes(root->allocated_size) << "\n";
    std::cout << "Hardlinks Deduped:  " << stats.hardlinks_deduplicated.load() << "\n";

    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(stats.end_time - stats.start_time).count();
    std::cout << "Scan Duration:      " << duration << " ms\n";
    std::cout << "-----------------------------------------------------------------\n";
    std::cout << "TOP ENTRIES IN ROOT DIRECTORY:\n";
    std::cout << " TYPE   APPARENT SIZE   ALLOCATED DISK   ITEMS   NAME\n";

    for (size_t i = 0; i < std::min<size_t>(root->children.size(), 20); ++i) {
        const auto& item = root->children[i];
        std::string app_str = FileSystem::format_bytes(item->apparent_size);
        std::string alloc_str = FileSystem::format_bytes(item->allocated_size);
        while (app_str.length() < 13) app_str = " " + app_str;
        while (alloc_str.length() < 14) alloc_str = " " + alloc_str;

        std::string items_cnt = item->is_directory() ? std::to_string(item->file_count + item->dir_count) : "-";
        while (items_cnt.length() < 6) items_cnt = " " + items_cnt;

        std::cout << " " << item->get_type_str() << " "
                  << app_str << "   "
                  << alloc_str << "   "
                  << items_cnt << "   "
                  << item->name << (item->is_directory() ? "/" : "") << "\n";
    }
    std::cout << "=================================================================\n\n";
}

void export_json_recursive(std::ostream& out, const std::shared_ptr<FileItem>& node, int indent = 2) {
    std::string ind(indent, ' ');
    out << ind << "{\n";
    out << ind << "  \"name\": \"" << node->name << "\",\n";
    out << ind << "  \"type\": \"" << node->get_type_str() << "\",\n";
    out << ind << "  \"apparent_bytes\": " << node->apparent_size << ",\n";
    out << ind << "  \"allocated_bytes\": " << node->allocated_size << ",\n";
    out << ind << "  \"inode\": " << node->inode << ",\n";
    out << ind << "  \"files\": " << node->file_count << ",\n";
    out << ind << "  \"subdirs\": " << node->dir_count;

    if (!node->children.empty()) {
        out << ",\n" << ind << "  \"children\": [\n";
        for (size_t i = 0; i < node->children.size(); ++i) {
            export_json_recursive(out, node->children[i], indent + 4);
            if (i + 1 < node->children.size()) {
                out << ",";
            }
            out << "\n";
        }
        out << ind << "  ]\n";
    } else {
        out << "\n";
    }
    out << ind << "}";
}

int main(int argc, char* argv[]) {
    std::string target_path = ".";
    size_t thread_count = 0;
    bool cli_mode = false;
    bool apparent_size_mode = false;
    std::string export_path = "";

    // Parse command line arguments
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_help(argv[0]);
            return 0;
        } else if (arg == "-t" || arg == "--threads") {
            if (i + 1 < argc) {
                thread_count = static_cast<size_t>(std::stoul(argv[++i]));
            }
        } else if (arg == "-c" || arg == "--cli") {
            cli_mode = true;
        } else if (arg == "-a" || arg == "--apparent") {
            apparent_size_mode = true;
        } else if (arg == "-e" || arg == "--export") {
            if (i + 1 < argc) {
                export_path = argv[++i];
            }
        } else if (arg[0] != '-') {
            target_path = arg;
        }
    }

    std::cout << "\033[1;36m=== Linux Disk Space Analyzer (OS Project) ===\033[0m\n";
    std::cout << "Target Directory: " << target_path << "\n";
    
    size_t hardware_threads = std::thread::hardware_concurrency();
    size_t effective_threads = (thread_count > 0) ? thread_count : (hardware_threads > 0 ? hardware_threads : 4);
    std::cout << "Worker Threads:   " << effective_threads << " (Parallel Traversal Engine)\n";

    FilesystemInfo fs_info = FileSystem::get_filesystem_info(target_path);
    std::cout << "Filesystem:       " << fs_info.fs_type;
    if (fs_info.total_space > 0) {
        std::cout << " (" << FileSystem::format_bytes(fs_info.available_space) << " free of " 
                  << FileSystem::format_bytes(fs_info.total_space) << ")";
    }
    std::cout << "\nScanning in progress...\n" << std::flush;

    Scanner scanner(effective_threads);

    // Live progress callback with animated spinner
    const char spinner_frames[] = {'|', '/', '-', '\\'};
    size_t spinner_idx = 0;
    auto last_update = std::chrono::steady_clock::now();

    auto on_progress = [&](const ScanStats& stats, const std::string& current_dir) {
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last_update).count() > 80) {
            last_update = now;
            char frame = spinner_frames[(spinner_idx++) % 4];

            std::string trunc_dir = current_dir;
            if (trunc_dir.size() > 40) {
                trunc_dir = "..." + trunc_dir.substr(trunc_dir.size() - 37);
            }

            std::cout << "\r\033[K [" << frame << "] "
                      << "Files: " << stats.files_scanned.load() << " | "
                      << "Dirs: " << stats.dirs_scanned.load() << " | "
                      << "Size: " << FileSystem::format_bytes(stats.total_apparent_bytes.load()) << " | "
                      << trunc_dir << std::flush;
        }
    };

    auto root = scanner.scan(target_path, on_progress);

    // Clear progress line
    std::cout << "\r\033[K" << std::flush;

    if (!root) {
        std::cerr << "\033[1;31mError: Failed to access or analyze path: " << target_path << "\033[0m\n";
        return 1;
    }

    const auto& stats = scanner.get_stats();

    // Export to JSON if requested
    if (!export_path.empty()) {
        std::ofstream ofs(export_path);
        if (ofs.is_open()) {
            export_json_recursive(ofs, root);
            std::cout << "\033[1;32mScan results exported to: " << export_path << "\033[0m\n";
        } else {
            std::cerr << "\033[1;31mError: Could not open " << export_path << " for writing.\033[0m\n";
        }
    }

    if (cli_mode) {
        print_cli_summary(root, fs_info, stats);
    } else {
        Tui tui(root, fs_info, apparent_size_mode);
        tui.run();
    }

    return 0;
}
