# Linux Disk Space Analyzer

---

Course / Mini-Project in Computer Science and Engineering  
BMS Institute of Technology & Management (BMSIT&M)  
Autonomous Institution under VTU, Yelahanka, Bengaluru – 560064  
Academic Year: 2026–27  

**Submitted by:**
1. Varsha Surpur – `1BY25CS327`
2. BS Pranathi – `1TD25CS052`
3. Anwesha Nagaraj – `1TD25CS041`
4. Nagireddy Shruthi Reddy – `1BY25CS198`

**Under the Guidance of:**  
Prof. Indrakumar, Department of Computer Science and Engineering

---

A multi-threaded **Linux Disk Space Analyzer** written in C++17 using direct POSIX system calls (`lstat`, `opendir`, `readdir`, `statvfs`, `unlink`, `rmdir`), an interactive ANSI/VT100 Terminal User Interface (TUI), and a GNOME Baobab-inspired web dashboard.

> Detailed OS theory, benchmarks, and viva Q&A are available in [docs/REPORT.md](docs/REPORT.md).

---

## Features

- **Multi-Threaded Directory Traversal**: Uses a POSIX worker thread pool (`std::thread`, `std::mutex`, `std::condition_variable`) to scan directory trees across CPU cores.
- **Apparent vs. Allocated Size**: Compares logical file length (`st_size`) against physical 512-byte disk block allocation (`st_blocks * 512`), highlighting internal fragmentation and sparse files.
- **Hard Link Deduplication**: Tracks `(st_dev, st_ino)` pairs in an `InodeTracker` hash set so hard-linked files (`st_nlink > 1`) are not double-counted.
- **Symlink Cycle Safety**: Uses `lstat()` instead of `stat()` to inspect symbolic links without entering recursive loops.
- **Interactive TUI & Batch CLI**: Zero-dependency `termios` + ANSI TUI with sorting, drill-down, deletion (`d`), and an Inode metadata inspector (`i`), plus `--cli` and `--export` modes.
- **Web Dashboard (`web/dashboard.html`)**: Interactive Sunburst (Rings Chart) and Squarified Treemap visualizer that loads the generated `scan_data.json`.

---

## Project Structure

```text
os-cca/
├── src/            # C++17 implementation (main, Scanner, FileSystem, ThreadPool, Tui)
├── include/        # Header files
├── web/            # Interactive web dashboard (dashboard.html)
├── docs/           # Full OS report (REPORT.md) and presentation slides (slides.html)
├── Makefile        # GNU Make build configuration
├── run.sh          # Build, scan, and serve the web dashboard
├── .gitignore
└── README.md
```

---

## Build on Linux (Ubuntu / Debian)

Ensure `g++`, `make`, and `python3` are installed:

```bash
sudo apt update && sudo apt install -y build-essential python3
make
```

---

## How to Run

### Quick Start (Build + Scan + Web Dashboard)
```bash
chmod +x run.sh
./run.sh /path/to/scan    # defaults to current directory (.)
```
This compiles `disk_analyzer`, generates `scan_data.json`, starts a local HTTP server via `python3 -m http.server`, and opens `http://localhost:8080/web/dashboard.html`.

### Interactive Terminal UI (TUI)
```bash
./disk_analyzer /var/log
./disk_analyzer -t 8 /home/user
```
**Keybindings:** `↑/↓` (`j/k`) navigate • `Enter/→` open folder • `Backspace/←` go up • `a` toggle apparent/allocated size • `s` cycle sort • `i` inspect inode • `d` delete • `q` quit

### Non-Interactive CLI & JSON Export
```bash
./disk_analyzer --cli /usr
./disk_analyzer --cli -e scan_data.json /home/user
```

---

## Sample Output

```text
  LINUX DISK SPACE ANALYZER  |  OS Project
Path: /usr/lib
Disk: 450.20 GiB Total | 180.50 GiB Available (40.1% free) | FS: POSIX (VFS)
 TYPE    APPARENT SIZE    USAGE [BAR]        ITEMS   NAME
 DIR         1.42 GiB    [############........] 52.4%     1420   x86_64-linux-gnu/
 DIR       412.30 MiB    [####................] 15.2%      310   modules/
 DIR       215.10 MiB    [##..................]  7.9%       145   firmware/
 FILE       85.40 MiB    [#...................]  3.1%         -   libLLVM-15.so.1
 [1/48] Total: 2.71 GiB | Apparent [a] | Sort [s] | Inode Info [i] | Del [d] | Help [?] | Quit [q]
```

---

## Live Dashboard & Links

- **Live Web Dashboard (UI Preview):** https://varshasurpur07.github.io/os-cca/web/dashboard.html
- **Presentation Slides:** https://varshasurpur07.github.io/os-cca/docs/slides.html
- **GitHub Repository:** https://github.com/varshasurpur07/os-cca
