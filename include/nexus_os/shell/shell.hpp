#ifndef NEXUS_OS_SHELL_HPP
#define NEXUS_OS_SHELL_HPP

#include "nexus_os/shell/command.hpp"
#include <unordered_map>
#include <vector>
#include <string>
#include <memory>
#include <atomic>
#include <thread>
#include <mutex>
#include <chrono>

namespace nexus_os::ui {
class Dashboard;
}

namespace nexus_os::shell {

struct TuiTheme {
    std::string name;
    std::string primary;
    std::string secondary;
    std::string text;
    std::string success;
    std::string warning;
    std::string danger;
    std::string highlight;
};

struct TuiNotification {
    std::string message;
    std::chrono::steady_clock::time_point timestamp;
};

class Shell {
public:
    Shell();
    ~Shell();
    void init();
    void run();
    
    void register_command(std::unique_ptr<Command> cmd);
    std::string get_current_dir() const { return current_dir_; }
    void set_current_dir(const std::string& path) { current_dir_ = path; }
    
    // TUI interfaces
    void add_log_line(const std::string& line);
    void trigger_notification(const std::string& msg);
    void set_theme(const std::string& theme_name);
    TuiTheme get_theme() const;
    std::vector<TuiNotification> get_notifications() const;
    std::mutex& get_tui_mutex() const { return tui_mutex_; }
    std::vector<std::string> get_console_lines() const { return console_lines_; }
    std::string get_current_input() const { return current_input_; }
    int get_cursor_pos() const { return cursor_pos_; }
    int get_scroll_offset() const { return scroll_offset_; }
    void set_scroll_offset(int offset) { scroll_offset_ = offset; }
    bool is_tui_running() const { return tui_running_; }
    void render_tui_frame();
    static Shell* get_instance();
    
private:
    std::unordered_map<std::string, std::unique_ptr<Command>> commands_;
    std::vector<std::string> history_;
    std::string current_dir_;
    
    // TUI data structures
    std::vector<std::string> console_lines_;
    int scroll_offset_ = 0;
    std::vector<TuiNotification> notifications_;
    std::string active_theme_ = "classic";
    std::unordered_map<std::string, TuiTheme> themes_;
    
    std::thread renderer_thread_;
    std::atomic<bool> tui_running_{false};
    mutable std::mutex tui_mutex_;
    int history_index_ = -1;
    
    std::string current_input_;
    int cursor_pos_ = 0;
    std::streambuf* old_stdout_buffer_ = nullptr;
    
    static Shell* instance_;
    
    void load_default_commands();
    bool execute_line(const std::string& line);
    void prompt_login();
    
    void start_tui();
    void stop_tui();

public:
    std::streambuf* get_old_stdout_buffer() const { return old_stdout_buffer_; }
};

} // namespace nexus_os::shell

#endif // NEXUS_OS_SHELL_HPP
