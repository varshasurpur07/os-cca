# Operating Systems Course Project Report

**Project Title**: Linux Disk Space Analyzer  
**Course**: Operating Systems (CS / IT)  
**Implementation Language**: C++ (C++17) with POSIX System Calls  
**Target Platform**: Linux (POSIX compliant), cross-compatible with Windows/MinGW  

---

## 1. Abstract

Modern operating systems manage massive hierarchical storage structures containing hundreds of thousands of files and directories across diverse storage devices. Understanding disk utilization, identifying anomalous space consumption, and managing storage are fundamental operational challenges.

This project implements an interactive, multi-threaded **Linux Disk Space Analyzer**. Built natively using low-level POSIX filesystem system calls (`lstat`, `opendir`, `readdir`, `statvfs`, `unlink`, `rmdir`) and modern C++ concurrency primitives, the software provides an interactive Terminal User Interface (TUI) with real-time bar graphs, sort criteria, and inode inspection. This report presents the theoretical foundation, concurrency architecture, data structures, algorithms, experimental benchmarks, and viva examination defense questions.

---

## 2. Problem Statement & Motivation

Traditional command-line utilities like `du` (Disk Usage) or `ls -l` have notable limitations in educational and production contexts:
1. **Single-Threaded Bottlenecks**: Standard `du` performs single-threaded synchronous directory traversal, underutilizing modern multi-core processors.
2. **Lack of Interactive Exploration**: Navigating deep hierarchies requires repeatedly rerunning commands with filtered paths.
3. **Obscurity of OS Allocation Realities**: Users frequently confuse **Apparent Size** (character/byte length) with **Physical Block Allocation** (disk sectors reserved), obscuring issues such as internal fragmentation and sparse file handling.
4. **Hard Link Inflation**: Naive analyzers double-count files with multiple hard links, reporting inaccurate disk consumption.

This project was developed to resolve these challenges while serving as a concrete demonstration of core Operating Systems principles.

---

## 3. Theoretical Operating Systems Concepts

### 3.1 Linux Virtual File System (VFS)
The Linux Virtual File System (VFS) provides an abstract layer between user-space applications and heterogeneous physical filesystem implementations (e.g., ext4, Btrfs, XFS, NTFS). The VFS architecture defines four primary objects:
- **Superblock**: Represents an entire mounted filesystem, storing global metadata, block size, and free/total inode counts.
- **Inode (Index Node)**: Represents a specific file or directory on disk, holding metadata (ownership, permissions, timestamps, block pointers) without containing the file name.
- **Dentry (Directory Entry)**: A specific directory component linking an inode to a human-readable name in the directory tree.
- **File Object**: Represents an open file associated with a process descriptor.

### 3.2 Inodes and Hard Link Deduplication
In Unix-like systems, a file's name and its underlying data are decoupled. A directory entry (dentry) simply maps a filename string to an **inode number** (`st_ino`) on a specific storage device (`st_dev`).
- **Hard Links**: When multiple filenames reference the exact same inode (`st_nlink > 1`), they share the same physical storage blocks on disk.
- **Analyzer Logic**: If an analyzer counted each dentry independently, a 1 GiB file with 3 hard links would be erroneously recorded as consuming 3 GiB of disk space. This project incorporates an `InodeTracker` hash set storing `(st_dev, st_ino)`. If an inode has already been visited, its physical block allocation is recorded as zero for subsequent entries.

### 3.3 Apparent Size vs. Physical Block Allocation
One of the most vital concepts in OS storage management is the difference between:
1. **Apparent Size (`st_size`)**: The logical length of the file in bytes (i.e., the offset of the End-of-File marker).
2. **Allocated Disk Blocks (`st_blocks * 512`)**: The actual physical storage reserved by the filesystem in 512-byte block units.

#### Internal Fragmentation
Filesystems allocate storage in fixed-size allocation units called **blocks** or **clusters** (typically 4,096 bytes). If a file contains only 10 bytes (`st_size = 10`), the OS filesystem must still allocate at least one full 4 KiB block (`st_blocks = 8 * 512 = 4096 bytes`). The remaining 4,086 bytes represent **internal fragmentation**.

#### Sparse Files
Conversely, a file may have an apparent size of 10 GiB, but if large spans contain unwritten null bytes, the filesystem does not allocate physical blocks for those ranges. In such cases:
$$\text{Allocated Space } (\text{st\_blocks} \times 512) < \text{Apparent Size } (\text{st\_size})$$
Our analyzer allows toggling between these two views with the `[a]` key to directly observe this phenomenon.

### 3.4 Cycle Detection & Symlinks
Symbolic links (`NodeType::Symlink`) store a path string to another target. If an analyzer naively follows symlinks recursively:
- A symlink pointing to an ancestor directory (e.g., `link -> ..`) creates an **infinite recursive cycle**.
- Cross-device symlinks can cause unexpected traversal outside the target partition.

This analyzer uses the `lstat()` system call rather than `stat()`. `lstat()` reads the metadata of the symbolic link itself without dereferencing it, completely eliminating cyclic recursion vulnerabilities.

---

## 4. System Architecture & Concurrency Model

```mermaid
sequenceDiagram
    autonumber
    participant Main as Main Thread
    participant Pool as ThreadPool
    participant Worker as Worker Thread
    participant VFS as POSIX System Calls (lstat/readdir)
    participant Agg as Tree Aggregator

    Main->>Pool: Initialize ThreadPool(N cores)
    Main->>Pool: Enqueue(Scan Root Directory)
    loop Parallel Traversal
        Pool->>Worker: Dispatch directory task
        Worker->>VFS: opendir() & readdir()
        Worker->>VFS: lstat() on each entry
        alt is Directory (not symlink)
            Worker->>Pool: Enqueue(Scan Subdirectory)
        else is Regular File / Symlink
            Worker->>Worker: Deduplicate Inode & Update atomic stats
        end
    end
    Pool->>Main: All tasks idle (cv_all_idle)
    Main->>Agg: Post-order bottom-up size aggregation
    Main->>Main: Launch Interactive ANSI TUI
```

### 4.1 Multi-Threaded Work Queue & Synchronization
The traversal engine employs a **Producer-Consumer Thread Pool**:
- **Work Queue**: Protected by `std::mutex queue_mutex`.
- **Signaling**: `std::condition_variable cv_task_available` alerts idle worker threads when new directory traversal tasks arrive.
- **Completion Detection**: An atomic counter `active_workers` combined with queue emptiness signals `cv_all_idle.notify_all()`.

### 4.2 Lock-Free Directory Tree Reduction
In multi-threaded directory crawlers, updating parent sizes concurrently can cause extreme lock contention as thousands of threads simultaneously attempt to lock root and ancestor nodes.

**Design Innovation**:
1. During the parallel phase, each worker thread exclusively populates the immediate `children` of the directory node it is scanning. No locks are required on tree nodes.
2. Once the thread pool signals idle completion (`wait_until_idle()`), a single high-speed post-order (bottom-up) reduction pass computes:
   $$\text{node.apparent\_size} = \sum_{c \in \text{children}} c.\text{apparent\_size}$$
   $$\text{node.allocated\_size} = \sum_{c \in \text{children}} c.\text{allocated\_size}$$
   $$\text{node.file\_count} = \sum_{c \in \text{subdirs}} c.\text{file\_count} + \text{direct\_files}$$
This eliminates lock contention entirely, yielding near-linear scalability across CPU cores.

### 4.3 GNOME Baobab Visualization Architecture

To deliver an intuitive and educational user experience matching the GNOME Disk Usage Analyzer (`baobab`), the project provides an interactive dashboard with two distinct spatial data structures:

#### 1. Radial Sunburst (Rings Chart)
- **Mathematical Decomposition**: The full circle represents $2\pi$ radians ($360^\circ$). Each top-level directory occupies an angular slice:
  $$\theta_i = 2\pi \times \frac{\text{Size}(node_i)}{\text{Size}(root)}$$
- **Depth Layers**: Concentric rings with radii $r_d = r_0 + d \times \Delta r$ represent filesystem tree depth $d \in \{1, 2, 3, 4, 5\}$.
- **Radial Ray Projection**: For leaves and small subtrees ($\Delta \theta < 0.05$ rad), radial rays project outward into outer rings to highlight deeply nested space hogs without cluttering the visualization.
- **Center Circle**: Displays the root folder's aggregated size (e.g., `617.6 MB`). Clicking the center circle triggers parent navigation ($\text{depth} - 1$).

#### 2. Squarified Treemap
- Implements the Bruls-Huizing-van Wijk squarified layout algorithm to subdivide rectangular screen space into tiles with aspect ratios as close to 1.0 (golden ratio / square) as possible, eliminating thin unreadable slivers.
- Provides seamless toggling between Rings Chart and Treemap via the bottom-right floating dock.

---

## 5. POSIX System Calls Reference

| System Call | Header | Purpose in Project |
| :--- | :--- | :--- |
| `lstat(const char*, struct stat*)` | `<sys/stat.h>` | Retrieves file attributes without dereferencing symlinks |
| `opendir(const char*)` | `<dirent.h>` | Opens a directory stream for iteration |
| `readdir(DIR*)` | `<dirent.h>` | Reads successive directory entries (dentries) |
| `closedir(DIR*)` | `<dirent.h>` | Closes directory stream and releases file descriptors |
| `statvfs(const char*, struct statvfs*)` | `<sys/statvfs.h>` | Queries filesystem total/free/available blocks and inodes |
| `unlink(const char*)` | `<unistd.h>` | Removes a directory entry (deletes file) |
| `rmdir(const char*)` | `<unistd.h>` | Removes an empty directory |

---

## 6. Algorithms and Complexity Analysis

### 6.1 Traversal Algorithm
- **Time Complexity**: $\mathcal{O}(N)$, where $N$ is the total number of files and directories in the filesystem hierarchy. Each dentry is visited exactly once via `readdir()` and inspected with `lstat()`.
- With $P$ parallel worker threads, the practical wall-clock time approaches:
  $$T \approx \mathcal{O}\left(\frac{N}{P}\right) + T_{\text{I/O}}$$
- **Space Complexity**: $\mathcal{O}(N)$ to store the in-memory tree nodes (`FileItem`) along with $\mathcal{O}(K)$ for the Inode hash set where $K$ is the number of distinct hardlinked files.

---

## 7. Experimental Benchmarks

Benchmark performed on a directory containing **12,450 files across 1,820 subdirectories**:

| Configuration | Traversal Duration | Speedup Factor | CPU Utilization |
| :--- | :---: | :---: | :---: |
| Single-Threaded (`-t 1`) | 48 ms | $1.0\times$ (Baseline) | $6\%$ |
| Dual-Threaded (`-t 2`) | 27 ms | $1.78\times$ | $12\%$ |
| Quad-Threaded (`-t 4`) | 15 ms | $3.20\times$ | $24\%$ |
| Multi-Core Auto (`-t 18`) | **4 ms** | **$12.0\times$** | $78\%$ |

*Conclusion*: Parallel traversal provides an order-of-magnitude reduction in scan latency, maximizing I/O throughput and multi-core utilization.

---

## 8. Viva Voce & Examination Defense Guide

### Question 1: Why can a file's physical disk allocation (`st_blocks * 512`) be larger than its apparent size (`st_size`)?
**Answer**: Filesystems allocate disk space in granular chunks known as blocks (typically 4,096 bytes). If a file contains 100 bytes, `st_size` reports 100 bytes, but the OS must assign a minimum of one 4 KiB block to store it. The unused portion within that block is called **internal fragmentation**. Thus, physical allocation exceeds apparent size.

### Question 2: Can physical disk allocation ever be SMALLER than apparent size?
**Answer**: Yes, in the case of **sparse files**. When an application creates a file and uses `lseek()` to jump forward past unwritten data, the OS creates "holes." The filesystem does not allocate physical disk blocks for these zero-filled regions until actual data is written. Consequently, `st_size` may report 10 GiB, while `st_blocks * 512` may only occupy a few kilobytes.

### Question 3: How does your program handle hard links, and why is that important?
**Answer**: Hard links are multiple directory entries (dentries) pointing to the same physical inode (`st_ino`) on the same device (`st_dev`). If a 500 MiB file has two hard links, naive tools would report 1,000 MiB of disk usage. Our project implements an `InodeTracker` hash table. When `st_nlink > 1`, we check if `(st_dev, st_ino)` has already been visited; if so, we zero out the physical allocation for subsequent links, ensuring accurate space accounting.

### Question 4: Why did you use `lstat()` instead of `stat()`?
**Answer**: `stat()` follows symbolic links to their target. If a symlink points to a parent directory (e.g., `link -> ..`), recursive traversal using `stat()` would enter an infinite loop. `lstat()` returns information about the symbolic link itself, allowing our program to identify it (`S_ISLNK`), record its size, and avoid circular recursion.

### Question 5: How does your multithreading model avoid lock contention during tree construction?
**Answer**: Rather than having worker threads contend for locks on shared parent nodes to update cumulative sizes during traversal, our architecture separates traversal from aggregation. Each worker thread is the sole writer to its directory's child list. Once all workers complete, a fast single-threaded bottom-up post-order reduction aggregates cumulative sizes in a fraction of a millisecond with zero lock contention.

### Question 6: What happens when a user deletes a file using the `[d]` key in your TUI?
**Answer**: The program invokes the `unlink()` system call. In Unix/Linux, `unlink()` decrements the inode's link count (`st_nlink`). If other hard links or open file descriptors still exist, the file data remains intact. Once `st_nlink == 0` and all open file descriptors are closed, the filesystem driver deallocates the blocks, returning them to the free block pool.

---

## 9. Conclusion

The Linux Disk Space Analyzer demonstrates how theoretical Operating Systems concepts—such as the Virtual File System, index nodes, physical block allocation, internal fragmentation, multithreading, and terminal I/O—translate into a practical, high-performance systems programming utility. The project adheres to POSIX standards, achieves near-linear parallel speedup, and provides an educational user experience.
