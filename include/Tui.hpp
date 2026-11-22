#ifndef TUI_HPP
#define TUI_HPP

#include "Types.hpp"
#include <memory>
#include <string>
#include <vector>

namespace DiskAnalyzer {

enum class KeyCode {
    None,
    Up,
    Down,
    Left,
    Right,
    Enter,
    Backspace,
    PageUp,
    PageDown,
    KeyChar,
    Quit
};

struct KeyEvent {
    KeyCode code = KeyCode::None;
    char ch = 0;
};

/**
 * @brief Interactive Terminal User Interface (TUI) Engine.
 *
 * Built with pure ANSI/VT100 escape sequences for zero-dependency portability
 * across Linux terminals and modern Windows terminals.
 *
 * Demonstrates:
 * - Terminal I/O & Raw Mode (POSIX termios / Windows Console APIs)
 * - Real-time state-driven UI rendering
 * - Filesystem navigation & interactive drill-down
 */
class Tui {
public:
    explicit Tui(std::shared_ptr<FileItem> root, const FilesystemInfo& fs_info, bool start_apparent_size = true);
    ~Tui();

    /**
     * @brief Launches the interactive TUI event loop.
     */
    void run();

private:
    void init_terminal();
    void restore_terminal();
    void get_terminal_size(int& rows, int& cols);

    KeyEvent read_key();

    void render();
    void render_header(int cols);
    void render_list(int rows, int cols);
    void render_footer(int rows, int cols);
    void render_info_modal(int rows, int cols);
    void render_delete_confirm_modal(int rows, int cols);
    void render_help_modal(int rows, int cols);

    void navigate_down();
    void navigate_up();
    void navigate_page_down(int rows);
    void navigate_page_up(int rows);
    void enter_directory();
    void leave_directory();
    void toggle_sort();
    void toggle_size_mode();
    void confirm_delete();

    std::shared_ptr<FileItem> root_node;
    std::shared_ptr<FileItem> current_dir;
    FilesystemInfo filesystem_info;

    size_t selected_index = 0;
    size_t scroll_offset = 0;
    SortCriteria current_sort = SortCriteria::BySizeDesc;
    bool show_apparent_size = true;  // true = st_size, false = st_blocks * 512

    // Modals
    bool show_info_modal = false;
    bool show_delete_modal = false;
    bool show_help_modal = false;
    std::string status_message;

    // Terminal raw mode state
    bool is_initialized = false;
#ifdef _WIN32
    unsigned long original_console_mode = 0;
#else
    void* original_termios_ptr = nullptr;
#endif
};

} // namespace DiskAnalyzer

#endif // TUI_HPP
