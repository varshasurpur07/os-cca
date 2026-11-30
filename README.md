# Linux Disk Space Analyzer
---
Course / Mini-Project in Computer Science and Engineering
BMS Institute of Technology & Management (BMSIT&M)
Autonomous Institution under VTU, Yelahanka, Bengaluru – 560064
Academic Year: 2026–27

Submitted by:

1) Varsha Surpur – 1BY25CS327
2) BS Pranathi – 1TD25CS052  
3) Anwesha Nagaraj - 1TD25CS041 
4) Nagireddy Shruthi Reddy - 1BY25CS198 
Under the Guidance of:

Prof. Indrakumar, Department of Computer Science and Engineering

---




An interactive, high-performance **Linux Disk Space Analyzer** engineered in modern C++ (C++17) as an Operating Systems course project. It provides an intuitive Terminal User Interface (TUI) reminiscent of `ncdu` / `baobab`, powered by a multi-threaded parallel directory scanner and direct POSIX system call abstractions.

---

##  Key Features

- **GNOME Baobab Dashboard (GUI)**: Pixel-perfect recreation of the GNOME Disk Usage Analyzer with an interactive multi-ring Sunburst (Rings Chart), Squarified Treemap, working back/breadcrumb navigation, live directory scanner, and an OS Inode Inspector modal.
- **Multi-Threaded Parallel Traversal Engine**: Uses a configurable worker Thread Pool (`std::thread`, `std::mutex`, `std::condition_variable`) to scan large directory trees concurrently across CPU hardware cores.
- **Apparent Size vs. Actual Disk Allocation**: Accurately demonstrates the OS distinction between file byte count (`st_size`) and physical 512-byte block allocation (`st_blocks * 512`), accounting for filesystem block sizing and internal fragmentation.
- **Inode & Hard Link Deduplication**: Tracks filesystem index nodes `(st_dev, st_ino)` to avoid double-counting disk blocks occupied by hard links (`st_nlink > 1`).
- **Interactive Terminal UI (TUI)**: Lightweight, zero-dependency ANSI/VT100 escape engine with live bar charts, real-time navigation, sorting, and drill-down capabilities.
- **Cycle Detection & Symlink Safety**: Inspects metadata via `lstat()` without following symbolic link loops.
- **Inspection Modal (`i`)**: On-demand inspection of POSIX metadata (Inode number, Device ID, Hardlink count, Octal & string permissions, UID/GID, modification timestamps).
- **Dual Mode (TUI & CLI)**: Interactive TUI for exploration or headless CLI mode (`--cli`) for scripts and automated grading reports.
- **JSON Export**: Serializes scanned hierarchy and disk allocation metrics into structured JSON (`--export results.json`).
- **Cross-Platform Compatibility**: Native POSIX on Linux/Ubuntu/Debian, with seamless fallback support on Windows via MinGW/MSYS2.

---

##  Operating Systems Concepts Demonstrated

| OS Concept | Implementation in Project |
| :--- | :--- |
| **System Calls (VFS)** | `lstat()`, `opendir()`, `readdir()`, `statvfs()`, `unlink()`, `rmdir()` |
| **Concurrency & Synchronization** | Worker Thread Pool, Producer-Consumer task queue, Mutexes, Condition Variables, Atomic Counters |
| **Storage & Allocation** | `st_size` (apparent size) vs `st_blocks * 512` (physical block allocation) |
| **Index Nodes (Inodes)** | Tracking `st_dev` and `st_ino`, deduplication of hard links (`st_nlink > 1`) |
| **Filesystem Statistics** | Superblock / VFS metrics (`statvfs`), filesystem block size (`f_frsize`), free/available blocks |
| **Terminal I/O Subsystem** | Terminal Raw Mode (`termios` on Linux, `SetConsoleMode` on Windows), ANSI escape codes |

---

##  Architecture Overview

```
                      +-----------------------------+
                      |       CLI / Main Entry      |
                      +--------------+--------------+
                                     |
               +---------------------+---------------------+
               |                                           |
      +--------v--------+                         +--------v--------+
      |  Scanner Engine |                         | Filesystem VFS  |
      +--------+--------+                         +--------+--------+
               |                                           |
      +--------v--------+                         +--------v--------+
      |   ThreadPool    |                         |  POSIX Syscalls |
      | (Worker Threads)|                         |  (lstat/statvfs)|
      +--------+--------+                         +--------+--------+
               |                                           |
               +---------------------+---------------------+
                                     |
                          +----------v----------+
                          |   Aggregated Tree   |
                          |      (FileItem)     |
                          +----------+----------+
                                     |
                     +---------------+---------------+
                     |                               |
            +--------v--------+             +--------v--------+
            |  Interactive    |             |    CLI / JSON   |
            |    ANSI TUI     |             |  Report Output  |
            +-----------------+             +-----------------+
```

---

##  Project Structure

```
linux-disk-space-analyzer/
├── CMakeLists.txt         # Modern CMake build script
├── Makefile               # Standard POSIX Makefile (make, make cli, make test)
├── README.md              # Project documentation and guide
├── REPORT.md              # Full academic OS lab project report & viva questions
├── include/
│   ├── Types.hpp          # FileItem, NodeType, ScanStats, FilesystemInfo
│   ├── ThreadPool.hpp     # Concurrency worker pool & synchronization
│   ├── FileSystem.hpp     # System call abstraction layer & InodeTracker
│   ├── Scanner.hpp        # Parallel directory crawler & tree aggregation
│   └── Tui.hpp            # Interactive ANSI terminal UI engine
└── src/
    ├── main.cpp           # CLI argument parsing, progress animation, runner
    ├── ThreadPool.cpp     # Thread worker threads, condition variable signaling
    ├── FileSystem.cpp     # POSIX lstat/statvfs/readdir implementations
    ├── Scanner.cpp        # Traversal orchestration & metrics rollup
    └── Tui.cpp            # Raw keyboard input handler, ANSI screen buffer
```

---

##  Build and Installation

### 1. Build on Linux / macOS (GCC / Clang)

```bash
# Clone or navigate to the directory
cd linux-disk-space-analyzer

# Using standard GNU Make
make

# Or using CMake
mkdir build && cd build
cmake ..
cmake --build .
```

### 2. Build on Windows (MinGW / MSYS2)

```powershell
# Using G++ directly
g++ -std=c++17 -Wall -Wextra -O2 -Iinclude src/*.cpp -o disk_analyzer.exe

# Or using CMake with MinGW Makefiles / Ninja
cmake -B build -G "MinGW Makefiles"
cmake --build build
```

---

##  GNOME Baobab Visual Dashboard (Web & Desktop GUI)

The project includes an interactive, pixel-perfect recreation of **GNOME Baobab (Disk Usage Analyzer)** matching the official desktop environment:

### How to Run the GUI Dashboard
Simply open `dashboard.html` (or `index.html`) in any modern browser:
```bash
# Direct double-click on Windows or launch from terminal:
start dashboard.html

# Or serve locally using Python:
python -m http.server 8000
# Open http://localhost:8000 in your browser
```

### Features of the GUI Dashboard
1. **Interactive Sunburst (Rings Chart)**: Concentric rings mapping directory hierarchy depth, color-coded by subtree, with radial rays for deep files. Click any ring to drill down; click the center to go up.
2. **Squarified Treemap View**: Seamless toggle via the bottom-right dock to view hierarchical rectangle tiles.
3. **Working Breadcrumb & Navigation**: Click `<` (Back) or any breadcrumb chip to jump up.
4. **Live Computer Directory Scanner**: Click **"Scan Local Folder"** to scan ANY folder on your Windows or Linux machine in real time via the File System Access API.
5. **Exact 1:1 Preset from Baobab**: Pre-loaded with the exact values from the GNOME Baobab screenshot (617.6 MB Home Folder, Downloads 46%, .cache 41%, Music 7%, etc.).
6. **OS Inode & Syscall Inspector (`i`)**: Interactive modal with block allocation calculator (`st_size` vs `st_blocks * 512`), internal fragmentation math, hardlink deduplication explanation, and 10 viva exam defense questions.
7. **Adwaita Dark / Light Mode**: Toggle between crisp GNOME Adwaita Light and Dark themes.

---

##  Usage Instructions

### Interactive TUI Mode (Default)

Launch the interactive analyzer on the current directory:
```bash
./disk_analyzer
```

Scan a specific target directory:
```bash
./disk_analyzer /var/log
```

Specify custom worker thread count:
```bash
./disk_analyzer -t 8 /home/user
```

### Non-Interactive CLI Mode

Print a summary table of the top space-consuming entries (ideal for scripts and automated grading):
```bash
./disk_analyzer --cli /usr
```

Export scan hierarchy to JSON:
```bash
./disk_analyzer --cli -e scan_results.json /home/user
```

---

##  TUI Keybindings

| Key | Action | OS Concept / Rationale |
| :---: | :--- | :--- |
| `Up` / `k` | Move cursor up | Directory entry selection |
| `Down` / `j` | Move cursor down | Directory entry selection |
| `Enter` / `Right` / `l` | Enter selected directory | Subtree drill-down |
| `Backspace` / `Left` / `h` / `b` | Go up to parent directory | Parent pointer (`..`) traversal |
| `PgUp` / `PgDn` | Scroll page up/down | Rapid navigation in large directories |
| `a` | **Toggle Apparent vs Allocated Size** | Demonstrates `st_size` vs `st_blocks * 512` |
| `s` | **Cycle Sort Order** | Sort by Size $\rightarrow$ Name $\rightarrow$ Items $\rightarrow$ Block Allocation |
| `i` | **Inspect Inode Details** | Displays Inode number, Device ID, Hardlink count, Permissions, UID/GID |
| `d` | **Delete Item** | Executes `unlink()` or `rmdir()` with confirmation dialog |
| `?` or `h` | Help Screen | In-app documentation overlay |
| `q` or `Esc` | Quit | Restores original terminal screen buffer and raw mode |

---

##  Sample Output

### TUI Screen Interface
```
  LINUX DISK SPACE ANALYZER  |  OS Project
Path: /usr/lib
Disk: 450.20 GiB Total | 180.50 GiB Available (40.1% free) | FS: POSIX (VFS)
 TYPE    APPARENT SIZE    USAGE [BAR]        ITEMS   NAME
 DIR         1.42 GiB    [############........] 52.4%     1420   x86_64-linux-gnu/
 DIR       412.30 MiB    [####................] 15.2%      310   modules/
 DIR       215.10 MiB    [##..................]  7.9%       145   firmware/
 FILE       85.40 MiB    [#...................]  3.1%         -   libLLVM-15.so.1
 FILE       42.10 MiB    [....................]  1.5%         -   libclang-cpp.so
 [1/48] Total: 2.71 GiB | Apparent [a] | Sort [s] | Inode Info [i] | Del [d] | Help [?] | Quit [q]
```

### Inode Inspection Modal (`i`)
```
============ FILE / INODE METADATA (OS INFO) ============
Name:           libc.so.6
Full Path:      /lib/x86_64-linux-gnu/libc.so.6
File Type:      FILE
Apparent Size:  2.15 MiB (2254928 bytes)
Allocated Disk: 2.16 MiB (2260992 bytes)
Inode (st_ino): 1441852
Device ID:      2050
Hard Links:     1
Permissions:    -rwxr-xr-x
Owner UID/GID:  0 / 0
Last Modified:  2026-09-15 11:24
================ Press ANY KEY to Close ================
```
