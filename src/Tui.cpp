#include "Tui.hpp"
#include "FileSystem.hpp"
#include "Scanner.hpp"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <algorithm>

#ifdef _WIN32
    #include <windows.h>
    #include <conio.h>
#else
    #include <termios.h>
    #include <unistd.h>
    #include <sys/ioctl.h>
#endif

namespace DiskAnalyzer {

Tui::Tui(std::shared_ptr<FileItem> root, const FilesystemInfo& fs_info, bool start_apparent_size)
    : root_node(root), current_dir(root), filesystem_info(fs_info), show_apparent_size(start_apparent_size) {
}

Tui::~Tui() {
    restore_terminal();
}

void Tui::init_terminal() {
    if (is_initialized) return;

#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD out_mode = 0;
    if (GetConsoleMode(hOut, &out_mode)) {
        SetConsoleMode(hOut, out_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#else
    struct termios raw;
    struct termios* orig = new struct termios();
    tcgetattr(STDIN_FILENO, orig);
    raw = *orig;
    raw.c_lflag &= ~(ECHO | ICANON);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    original_termios_ptr = orig;
#endif

    // Switch to alternate screen buffer, hide cursor
    std::cout << "\033[?1049h\033[?25l" << std::flush;
    is_initialized = true;
}

void Tui::restore_terminal() {
    if (!is_initialized) return;

    // Show cursor, restore primary screen buffer
    std::cout << "\033[?25h\033[?1049l\033[0m" << std::flush;

#ifndef _WIN32
    if (original_termios_ptr) {
        struct termios* orig = static_cast<struct termios*>(original_termios_ptr);
        tcsetattr(STDIN_FILENO, TCSAFLUSH, orig);
        delete orig;
        original_termios_ptr = nullptr;
    }
#endif

    is_initialized = false;
}

void Tui::get_terminal_size(int& rows, int& cols) {
    rows = 24;
    cols = 80;

#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
        cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        rows = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
    }
#else
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        cols = ws.ws_col;
        rows = ws.ws_row;
    }
#endif
    if (cols < 40) cols = 40;
    if (rows < 10) rows = 10;
}

KeyEvent Tui::read_key() {
    KeyEvent ev;

#ifdef _WIN32
    int ch = _getch();
    if (ch == 0 || ch == 0xE0) {
        int code = _getch();
        switch (code) {
            case 72: ev.code = KeyCode::Up; break;
            case 80: ev.code = KeyCode::Down; break;
            case 75: ev.code = KeyCode::Left; break;
            case 77: ev.code = KeyCode::Right; break;
            case 73: ev.code = KeyCode::PageUp; break;
            case 81: ev.code = KeyCode::PageDown; break;
            default: ev.code = KeyCode::None; break;
        }
    } else if (ch == 13) {
        ev.code = KeyCode::Enter;
    } else if (ch == 8) {
        ev.code = KeyCode::Backspace;
    } else if (ch == 27) { // ESC
        ev.code = KeyCode::Quit;
    } else {
        ev.code = KeyCode::KeyChar;
        ev.ch = static_cast<char>(ch);
    }
#else
    char c = 0;
    if (read(STDIN_FILENO, &c, 1) <= 0) {
        ev.code = KeyCode::None;
        return ev;
    }

    if (c == 27) { // Escape sequence
        char seq[3];
        if (read(STDIN_FILENO, &seq[0], 1) <= 0) {
            ev.code = KeyCode::Quit;
            return ev;
        }
        if (read(STDIN_FILENO, &seq[1], 1) <= 0) {
            ev.code = KeyCode::Quit;
            return ev;
        }

        if (seq[0] == '[') {
            switch (seq[1]) {
                case 'A': ev.code = KeyCode::Up; break;
                case 'B': ev.code = KeyCode::Down; break;
                case 'C': ev.code = KeyCode::Right; break;
                case 'D': ev.code = KeyCode::Left; break;
                case '5': 
                    read(STDIN_FILENO, &seq[2], 1); // consume '~'
                    ev.code = KeyCode::PageUp; 
                    break;
                case '6': 
                    read(STDIN_FILENO, &seq[2], 1); // consume '~'
                    ev.code = KeyCode::PageDown; 
                    break;
                default: ev.code = KeyCode::None; break;
            }
        }
    } else if (c == '\n' || c == '\r') {
        ev.code = KeyCode::Enter;
    } else if (c == 127 || c == '\b') {
        ev.code = KeyCode::Backspace;
    } else {
        ev.code = KeyCode::KeyChar;
        ev.ch = c;
    }
#endif

    return ev;
}

void Tui::run() {
    init_terminal();

    bool running = true;
    while (running) {
        render();

        KeyEvent ev = read_key();

        if (show_info_modal) {
            show_info_modal = false;
            continue;
        }

        if (show_help_modal) {
            show_help_modal = false;
            continue;
        }

        if (show_delete_modal) {
            if (ev.code == KeyCode::KeyChar && (ev.ch == 'y' || ev.ch == 'Y')) {
                confirm_delete();
            } else {
                status_message = "Deletion canceled.";
            }
            show_delete_modal = false;
            continue;
        }

        int rows, cols;
        get_terminal_size(rows, cols);

        switch (ev.code) {
            case KeyCode::Up:
                navigate_up();
                break;
            case KeyCode::Down:
                navigate_down();
                break;
            case KeyCode::Left:
            case KeyCode::Backspace:
                leave_directory();
                break;
            case KeyCode::Right:
            case KeyCode::Enter:
                enter_directory();
                break;
            case KeyCode::PageUp:
                navigate_page_up(rows - 6);
                break;
            case KeyCode::PageDown:
                navigate_page_down(rows - 6);
                break;
            case KeyCode::KeyChar:
                switch (ev.ch) {
                    case 'q':
                    case 'Q':
                        running = false;
                        break;
                    case 'k':
                    case 'K':
                        navigate_up();
                        break;
                    case 'j':
                    case 'J':
                        navigate_down();
                        break;
                    case 'h':
                    case 'H':
                    case 'b':
                    case 'B':
                        leave_directory();
                        break;
                    case 'l':
                    case 'L':
                        enter_directory();
                        break;
                    case 's':
                    case 'S':
                        toggle_sort();
                        break;
                    case 'a':
                    case 'A':
                        toggle_size_mode();
                        break;
                    case 'i':
                    case 'I':
                        if (current_dir && !current_dir->children.empty()) {
                            show_info_modal = true;
                        }
                        break;
                    case 'd':
                    case 'D':
                        if (current_dir && !current_dir->children.empty()) {
                            show_delete_modal = true;
                        }
                        break;
                    case '?':
                        show_help_modal = true;
                        break;
                    default:
                        break;
                }
                break;
            case KeyCode::Quit:
                running = false;
                break;
            default:
                break;
        }
    }

    restore_terminal();
}

void Tui::render() {
    int rows, cols;
    get_terminal_size(rows, cols);

    std::ostringstream ss;
    // Cursor to top-left, clear screen
    ss << "\033[H\033[2J";

    render_header(cols);
    render_list(rows, cols);
    render_footer(rows, cols);

    if (show_info_modal) {
        render_info_modal(rows, cols);
    } else if (show_delete_modal) {
        render_delete_confirm_modal(rows, cols);
    } else if (show_help_modal) {
        render_help_modal(rows, cols);
    }
}

void Tui::render_header(int cols) {
    std::ostringstream line1, line2, line3;

    // Line 1: Title Bar
    line1 << "\033[44;37;1m  LINUX DISK SPACE ANALYZER  |  OS Project\033[0m";
    std::string str1 = line1.str();
    std::cout << str1;
    // Fill remainder of title line with spaces
    int printed_len = 42;
    for (int i = printed_len; i < cols; ++i) std::cout << "\033[44m \033[0m";
    std::cout << "\n";

    // Line 2: Path & Filesystem capacity
    std::string path_display = current_dir ? current_dir->full_path : "/";
    if (path_display.size() > static_cast<size_t>(cols - 12)) {
        path_display = "..." + path_display.substr(path_display.size() - (cols - 15));
    }
    std::cout << "\033[1;36mPath: \033[0m\033[1m" << path_display << "\033[0m\n";

    // Line 3: Storage info
    uint64_t total_sp = filesystem_info.total_space;
    uint64_t free_sp = filesystem_info.available_space;
    if (total_sp > 0) {
        double free_pct = (static_cast<double>(free_sp) / total_sp) * 100.0;
        std::cout << "\033[90mDisk: " << FileSystem::format_bytes(total_sp) 
                  << " Total | " << FileSystem::format_bytes(free_sp) 
                  << " Available (" << std::fixed << std::setprecision(1) << free_pct << "% free)"
                  << " | FS: " << filesystem_info.fs_type << "\033[0m\n";
    } else {
        std::cout << "\033[90mDirectory Items: " << (current_dir ? current_dir->children.size() : 0) << "\033[0m\n";
    }

    // Column Headers
    std::cout << "\033[7;1m";
    std::cout << " TYPE   ";
    if (show_apparent_size) {
        std::cout << " APPARENT SIZE   ";
    } else {
        std::cout << " ALLOCATED DISK  ";
    }
    std::cout << " USAGE [BAR]        ITEMS   NAME";
    for (int i = 52; i < cols; ++i) std::cout << " ";
    std::cout << "\033[0m\n";
}

void Tui::render_list(int rows, int cols) {
    if (!current_dir) return;

    const auto& items = current_dir->children;
    int available_rows = rows - 5; // header (4) + footer (1)
    if (available_rows < 1) available_rows = 1;

    if (items.empty()) {
        std::cout << "\n    \033[33m(Directory is empty or inaccessible)\033[0m\n";
        for (int i = 2; i < available_rows; ++i) std::cout << "\n";
        return;
    }

    // Adjust scroll window
    if (selected_index < scroll_offset) {
        scroll_offset = selected_index;
    }
    if (selected_index >= scroll_offset + available_rows) {
        scroll_offset = selected_index - available_rows + 1;
    }

    uint64_t parent_size = show_apparent_size ? current_dir->apparent_size : current_dir->allocated_size;
    if (parent_size == 0) parent_size = 1;

    for (int r = 0; r < available_rows; ++r) {
        size_t idx = scroll_offset + r;
        if (idx >= items.size()) {
            std::cout << "\n";
            continue;
        }

        const auto& item = items[idx];
        bool is_selected = (idx == selected_index);

        uint64_t item_size = show_apparent_size ? item->apparent_size : item->allocated_size;
        double pct = (static_cast<double>(item_size) / parent_size) * 100.0;
        if (pct > 100.0) pct = 100.0;

        std::string size_str = FileSystem::format_bytes(item_size);
        while (size_str.length() < 12) size_str = " " + size_str;

        std::string bar = FileSystem::generate_bar(pct, 12);
        while (bar.length() < 21) bar += " ";

        std::string items_cnt = item->is_directory() ? std::to_string(item->file_count + item->dir_count) : "-";
        while (items_cnt.length() < 7) items_cnt = " " + items_cnt;

        std::string display_name = item->name + (item->is_directory() ? "/" : "");
        int max_name_len = cols - 54;
        if (max_name_len > 0 && static_cast<int>(display_name.size()) > max_name_len) {
            display_name = display_name.substr(0, max_name_len - 3) + "...";
        }

        if (is_selected) {
            std::cout << "\033[7m"; // Inverted highlight
        }

        // Type
        std::cout << " " << item->get_type_str() << "  ";

        // Size
        std::cout << size_str << "   ";

        // Bar
        std::cout << bar << " ";

        // Items count
        std::cout << items_cnt << "   ";

        // Name with color
        if (!is_selected) {
            if (item->is_directory()) {
                std::cout << "\033[1;36m"; // Bold Cyan
            } else if (item->is_symlink()) {
                std::cout << "\033[33m";   // Yellow
            } else {
                std::cout << "\033[32m";   // Green
            }
        }
        std::cout << display_name;

        // Reset styling
        std::cout << "\033[0m\n";
    }
}

void Tui::render_footer(int rows, int cols) {
    (void)rows;
    if (!current_dir) return;

    size_t total_items = current_dir->children.size();
    size_t current_pos = total_items > 0 ? (selected_index + 1) : 0;
    uint64_t current_size = show_apparent_size ? current_dir->apparent_size : current_dir->allocated_size;

    std::ostringstream ss;
    ss << " [" << current_pos << "/" << total_items << "] "
       << "Total: " << FileSystem::format_bytes(current_size) << " | "
       << (show_apparent_size ? "Apparent [a]" : "Allocated [a]") << " | "
       << "Sort [s] | Inode Info [i] | Del [d] | Help [?] | Quit [q]";

    std::string footer_str = ss.str();
    if (footer_str.size() > static_cast<size_t>(cols)) {
        footer_str = footer_str.substr(0, cols);
    }

    std::cout << "\033[100;37m" << footer_str;
    for (size_t i = footer_str.size(); i < static_cast<size_t>(cols); ++i) {
        std::cout << " ";
    }
    std::cout << "\033[0m" << std::flush;
}

void Tui::render_info_modal(int rows, int cols) {
    if (!current_dir || current_dir->children.empty() || selected_index >= current_dir->children.size()) {
        return;
    }

    const auto& item = current_dir->children[selected_index];

    int box_w = 64;
    int box_h = 14;
    if (box_w > cols - 4) box_w = cols - 4;
    int start_y = (rows - box_h) / 2;
    int start_x = (cols - box_w) / 2;

    auto print_box_line = [start_x, box_w](int row, const std::string& text) {
        std::cout << "\033[" << row << ";" << start_x << "H\033[47;30m ";
        std::string t = text;
        if (static_cast<int>(t.size()) > box_w - 4) {
            t = t.substr(0, box_w - 7) + "...";
        }
        std::cout << t;
        for (int i = static_cast<int>(t.size()) + 1; i < box_w - 1; ++i) {
            std::cout << " ";
        }
        std::cout << " \033[0m";
    };

    print_box_line(start_y,     "============ FILE / INODE METADATA (OS INFO) ============");
    print_box_line(start_y + 1, "Name:           " + item->name);
    print_box_line(start_y + 2, "Full Path:      " + item->full_path);
    print_box_line(start_y + 3, "File Type:      " + item->get_type_str());
    print_box_line(start_y + 4, "Apparent Size:  " + FileSystem::format_bytes(item->apparent_size) + " (" + std::to_string(item->apparent_size) + " bytes)");
    print_box_line(start_y + 5, "Allocated Disk: " + FileSystem::format_bytes(item->allocated_size) + " (" + std::to_string(item->allocated_size) + " bytes)");
    print_box_line(start_y + 6, "Inode (st_ino): " + std::to_string(item->inode));
    print_box_line(start_y + 7, "Device ID:      " + std::to_string(item->dev_id));
    print_box_line(start_y + 8, "Hard Links:     " + std::to_string(item->nlink));
    print_box_line(start_y + 9, "Permissions:    " + FileSystem::format_permissions(item->mode, item->type));
    print_box_line(start_y + 10,"Owner UID/GID:  " + std::to_string(item->uid) + " / " + std::to_string(item->gid));
    print_box_line(start_y + 11,"Last Modified:  " + FileSystem::format_timestamp(item->mtime));
    print_box_line(start_y + 12,"================ Press ANY KEY to Close ================");
    std::cout << std::flush;
}

void Tui::render_delete_confirm_modal(int rows, int cols) {
    if (!current_dir || current_dir->children.empty() || selected_index >= current_dir->children.size()) {
        return;
    }

    const auto& item = current_dir->children[selected_index];
    int box_w = 60;
    int box_h = 7;
    int start_y = (rows - box_h) / 2;
    int start_x = (cols - box_w) / 2;

    auto print_modal_line = [start_x, box_w](int row, const std::string& text) {
        std::cout << "\033[" << row << ";" << start_x << "H\033[41;37;1m ";
        std::string t = text;
        if (static_cast<int>(t.size()) > box_w - 4) {
            t = t.substr(0, box_w - 7) + "...";
        }
        std::cout << t;
        for (int i = static_cast<int>(t.size()) + 1; i < box_w - 1; ++i) {
            std::cout << " ";
        }
        std::cout << " \033[0m";
    };

    print_modal_line(start_y,     "--------------- CONFIRM DELETION (SYSTEM CALL) ---------------");
    print_modal_line(start_y + 1, "Target: " + item->name);
    print_modal_line(start_y + 2, "Warning: Executes unlink() / rmdir() system call!");
    print_modal_line(start_y + 3, "Size:   " + FileSystem::format_bytes(item->apparent_size));
    print_modal_line(start_y + 4, "Are you sure you want to delete this permanently? (y/N)");
    print_modal_line(start_y + 5, "--------------------------------------------------------------");
    std::cout << std::flush;
}

void Tui::render_help_modal(int rows, int cols) {
    int box_w = 66;
    int box_h = 15;
    int start_y = (rows - box_h) / 2;
    int start_x = (cols - box_w) / 2;

    auto print_help_line = [start_x, box_w](int row, const std::string& text) {
        std::cout << "\033[" << row << ";" << start_x << "H\033[46;30m ";
        std::string t = text;
        if (static_cast<int>(t.size()) > box_w - 4) {
            t = t.substr(0, box_w - 7) + "...";
        }
        std::cout << t;
        for (int i = static_cast<int>(t.size()) + 1; i < box_w - 1; ++i) {
            std::cout << " ";
        }
        std::cout << " \033[0m";
    };

    print_help_line(start_y,      "================ LINUX DISK ANALYZER HELP ================");
    print_help_line(start_y + 1,  " Up / k         : Move selection up");
    print_help_line(start_y + 2,  " Down / j       : Move selection down");
    print_help_line(start_y + 3,  " Enter / Right  : Drill down into selected directory");
    print_help_line(start_y + 4,  " Backspace/Left : Navigate to parent directory");
    print_help_line(start_y + 5,  " PgUp / PgDn    : Fast page scrolling");
    print_help_line(start_y + 6,  " a              : Toggle Apparent Size vs Allocated Disk Blocks");
    print_help_line(start_y + 7,  " s              : Cycle sort (Size, Name, Item count, Blocks)");
    print_help_line(start_y + 8,  " i              : Inspect Inode & POSIX metadata (Viva demo)");
    print_help_line(start_y + 9,  " d              : Delete item (calls unlink() / rmdir())");
    print_help_line(start_y + 10, " ? / h          : Toggle this Help menu");
    print_help_line(start_y + 11, " q / Esc        : Quit application");
    print_help_line(start_y + 12, "================ Press ANY KEY to Close ================");
    std::cout << std::flush;
}

void Tui::navigate_down() {
    if (!current_dir || current_dir->children.empty()) return;
    if (selected_index + 1 < current_dir->children.size()) {
        selected_index++;
    }
}

void Tui::navigate_up() {
    if (selected_index > 0) {
        selected_index--;
    }
}

void Tui::navigate_page_down(int rows) {
    if (!current_dir || current_dir->children.empty()) return;
    selected_index = std::min(selected_index + rows, current_dir->children.size() - 1);
}

void Tui::navigate_page_up(int rows) {
    if (selected_index > static_cast<size_t>(rows)) {
        selected_index -= rows;
    } else {
        selected_index = 0;
    }
}

void Tui::enter_directory() {
    if (!current_dir || current_dir->children.empty() || selected_index >= current_dir->children.size()) {
        return;
    }

    auto selected_item = current_dir->children[selected_index];
    if (selected_item->is_directory() && !selected_item->is_symlink()) {
        current_dir = selected_item;
        selected_index = 0;
        scroll_offset = 0;
        // Apply active sort
        Scanner::sort_node_children(*current_dir, current_sort);
    }
}

void Tui::leave_directory() {
    if (!current_dir) return;

    auto parent = current_dir->parent.lock();
    if (parent) {
        // Find index of current directory in parent's children
        auto it = std::find(parent->children.begin(), parent->children.end(), current_dir);
        if (it != parent->children.end()) {
            selected_index = std::distance(parent->children.begin(), it);
        } else {
            selected_index = 0;
        }
        current_dir = parent;
        scroll_offset = 0;
    }
}

void Tui::toggle_sort() {
    if (!current_dir) return;

    switch (current_sort) {
        case SortCriteria::BySizeDesc:
            current_sort = SortCriteria::ByNameAsc;
            break;
        case SortCriteria::ByNameAsc:
            current_sort = SortCriteria::ByItemsDesc;
            break;
        case SortCriteria::ByItemsDesc:
            current_sort = SortCriteria::ByAllocatedDesc;
            break;
        case SortCriteria::ByAllocatedDesc:
            current_sort = SortCriteria::BySizeDesc;
            break;
        default:
            current_sort = SortCriteria::BySizeDesc;
            break;
    }

    Scanner::sort_node_children(*current_dir, current_sort);
}

void Tui::toggle_size_mode() {
    show_apparent_size = !show_apparent_size;
}

void Tui::confirm_delete() {
    if (!current_dir || current_dir->children.empty() || selected_index >= current_dir->children.size()) {
        return;
    }

    auto item = current_dir->children[selected_index];
    bool success = FileSystem::remove_entry(item->full_path, item->is_directory());
    if (success) {
        status_message = "Deleted: " + item->name;
        current_dir->children.erase(current_dir->children.begin() + selected_index);
        if (selected_index >= current_dir->children.size() && selected_index > 0) {
            selected_index--;
        }
    } else {
        status_message = "Failed to delete: Permission denied or non-empty directory.";
    }
}

} // namespace DiskAnalyzer
