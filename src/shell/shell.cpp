#include "nexus_os/shell/shell.hpp"
#include "nexus_os/core/kernel.hpp"
#include "nexus_os/utils/ansi_colors.hpp"
#include "nexus_os/utils/helpers.hpp"
#include "nexus_os/monitor/sys_monitor.hpp"
#include "nexus_os/ui/dashboard.hpp"
#include "nexus_os/ui/theme_manager.hpp"
#include "nexus_os/ui/animation_engine.hpp"
#include <iostream>
#include <thread>
#include <mutex>
#include <chrono>
#include <functional>
#include <atomic>
#ifdef _WIN32
#include "nexus_os/utils/gui_io.hpp"
#endif
#include <sstream>
#include <algorithm>
#include <iomanip>

extern HWND g_hwnd;

namespace nexus_os::shell {

// Concrete Command Subclasses
class HelpCommand : public Command {
public:
    HelpCommand(const std::unordered_map<std::string, std::unique_ptr<Command>>& cmds) 
        : Command("help", "Lists all available commands and their descriptions", core::UserRole::GUEST), cmds_(cmds) {}
        
    bool execute(const std::vector<std::string>&) override {
        std::cout << utils::ansi::BOLD << utils::ansi::SAPPHIRE << "\nAvailable Commands:\n" << utils::ansi::RESET;
        std::cout << utils::ansi::DIM << "---------------------------------------------------------\n" << utils::ansi::RESET;
        for (const auto& [name, cmd] : cmds_) {
            std::cout << "  " << utils::ansi::EMERALD << std::left << std::setw(12) << name 
                      << utils::ansi::RESET << " : " << cmd->get_description() 
                      << " (Role Required: " << core::to_string(cmd->get_min_role()) << ")\n";
        }
        std::cout << "\n";
        return true;
    }
private:
    const std::unordered_map<std::string, std::unique_ptr<Command>>& cmds_;
};

class ClearCommand : public Command {
public:
    ClearCommand() : Command("clear", "Clears the terminal screen", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        std::cout << utils::ansi::CLEAR_SCREEN;
        return true;
    }
};

class ExitCommand : public Command {
public:
    ExitCommand() : Command("exit", "Shutdown the operating system and exit", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        std::cout << utils::ansi::CORAL << "Shutting down NexusOS...\n" << utils::ansi::RESET;
        core::Kernel::get_instance().shutdown();
        std::exit(0);
        return true;
    }
};

class DateCommand : public Command {
public:
    DateCommand() : Command("date", "Displays system calendar date and time", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        std::cout << "Current DateTime: " << utils::helpers::get_current_time_str() << "\n";
        return true;
    }
};

class TimeCommand : public Command {
public:
    TimeCommand() : Command("time", "Displays system elapsed ticks and clock time", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        std::cout << "System Clock Tick: " << core::Kernel::get_instance().get_current_tick() << "\n";
        std::cout << "System Time: " << utils::helpers::get_current_time_only_str() << "\n";
        return true;
    }
};

class PsCommand : public Command {
public:
    PsCommand() : Command("ps", "Lists all active processes in the process control table", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        auto processes = core::Kernel::get_instance().get_process_manager().get_all_processes();
        if (processes.empty()) {
            std::cout << "No processes in process table.\n";
            return true;
        }
        
        std::vector<int> widths = {8, 8, 15, 12, 10, 10, 12, 10, 10, 12};
        std::cout << utils::helpers::make_table_separator(widths);
        std::cout << utils::helpers::make_table_row({"PID", "PPID", "Name", "State", "Priority", "Burst", "Mem Addr", "Mem Size", "CPU Used", "Wait Time"}, widths);
        std::cout << utils::helpers::make_table_separator(widths);
        
        for (const auto& p : processes) {
            std::stringstream hex_ss;
            hex_ss << "0x" << std::hex << std::uppercase << (p->memory_addr + 0x1000);
            
            std::cout << utils::helpers::make_table_row({
                std::to_string(p->pid),
                std::to_string(p->ppid),
                p->name,
                core::to_string(p->state),
                std::to_string(p->priority),
                std::to_string(p->burst_time) + "/" + std::to_string(p->total_burst_time),
                hex_ss.str(),
                std::to_string(p->memory_size) + " KB",
                std::to_string(p->total_burst_time - p->burst_time),
                std::to_string(p->waiting_time)
            }, widths);
        }
        std::cout << utils::helpers::make_table_separator(widths);
        return true;
    }
};

class KillCommand : public Command {
public:
    KillCommand() : Command("kill", "Terminates a process by its PID. Usage: kill <pid>", core::UserRole::USER) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.empty()) {
            std::cout << "Usage: kill <pid>\n";
            return false;
        }
        int pid = std::stoi(args[0]);
        bool ok = core::Kernel::get_instance().get_process_manager().terminate_process(pid);
        if (ok) {
            std::cout << "Sent termination signal to PID " << pid << "\n";
        } else {
            std::cout << "Failed to terminate PID " << pid << " (Not found or already dead)\n";
        }
        return ok;
    }
};

class CreateCommand : public Command {
public:
    CreateCommand() : Command("create", "Creates a process. Usage: create <name> <priority> <burst> <memory_kb>", core::UserRole::USER) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.size() < 4) {
            std::cout << "Usage: create <name> <priority> <burst> <memory_kb>\n";
            return false;
        }
        std::string name = args[0];
        uint32_t priority = std::stoi(args[1]);
        uint32_t burst = std::stoi(args[2]);
        uint32_t memory = std::stoi(args[3]);
        
        auto& k = core::Kernel::get_instance();
        auto* shell = Shell::get_instance();
        
        if (shell && shell->is_tui_running()) {
            std::cout << "Command Accepted...\n";
            shell->render_tui_frame();
            
            auto& ae = ui::AnimationEngine::get_instance();
            ae.start_creation_anim(name, priority, burst, memory);
            
            // Run Step-by-step Creation Animation Sequence (every 250ms)
            // Step 0: Creating PCB
            ae.set_creation_step(0);
            shell->render_tui_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            // Step 1: Assign PID
            ae.set_creation_step(1);
            shell->render_tui_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            // Step 2: Allocate Memory
            ae.set_creation_step(2);
            shell->render_tui_frame();
            
            // We run the actual memory allocation and PCB creation here
            auto pcb = k.get_process_manager().create_process(name, priority, burst, memory);
            if (!pcb) {
                ae.abort_creation_anim("Insufficient Memory");
                std::cout << "Command Failed: Insufficient Memory / Alloc Aborted\n";
                shell->render_tui_frame();
                return false;
            }
            int assigned_pid = pcb->pid;
            ae.set_creation_step(2, assigned_pid); // update PID in UI
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            // Step 3: Update Memory Map
            ae.set_creation_step(3);
            shell->render_tui_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            // Step 4: Update Process Table
            ae.set_creation_step(4);
            shell->render_tui_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            // Step 5: Update Ready Queue
            ae.set_creation_step(5);
            k.get_active_scheduler()->add_process(pcb);
            shell->render_tui_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            // Step 6: Notification
            ae.set_creation_step(6);
            shell->trigger_notification("Process " + name + " (PID " + std::to_string(assigned_pid) + ") Created");
            shell->render_tui_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            // Step 7: Event Log
            ae.set_creation_step(7);
            core::Logger::get_instance().log(core::LogSeverity::INFO, "Kernel", "Process " + name + " (PID " + std::to_string(assigned_pid) + ") successfully loaded.");
            shell->render_tui_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            // Step 8: Process Created (Final Successful state)
            ae.set_creation_step(8);
            shell->render_tui_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            
            ae.stop_creation_anim();
            shell->render_tui_frame();
            return true;
        } else {
            // CLI fallback
            auto pcb = k.get_process_manager().create_process(name, priority, burst, memory);
            if (pcb) {
                k.get_active_scheduler()->add_process(pcb);
                std::cout << "\n[ SUCCESS ] Created and loaded process. PID: " << pcb->pid << "\n";
                return true;
            }
            std::cout << "\n[ FAILED ] Process creation aborted by memory manager.\n";
            return false;
        }
    }
};

class RunCommand : public Command {
public:
    RunCommand() : Command("run", "Runs CPU discrete simulation ticks manually. Usage: run <ticks>", core::UserRole::USER) {}
    bool execute(const std::vector<std::string>& args) override {
        uint32_t ticks = 1;
        if (!args.empty()) {
            ticks = std::stoi(args[0]);
        }
        
        auto& k = core::Kernel::get_instance();
        auto* shell = Shell::get_instance();
        
        if (shell && shell->is_tui_running()) {
            std::cout << "Simulation Started...\n" << std::flush;
            
            // Temporarily redirect standard out to a dummy buffer to avoid tick details leaking in Terminal panel
            std::stringstream dummy;
            auto* old = std::cout.rdbuf(dummy.rdbuf());
            
            for (uint32_t i = 0; i < ticks; ++i) {
                // Find running process before executing tick
                std::shared_ptr<process::PCB> running_proc = nullptr;
                for (const auto& p : k.get_process_manager().get_all_processes()) {
                    if (p->state == core::ProcessState::RUNNING) {
                        running_proc = p;
                        break;
                    }
                }
                
                k.tick_system(false);
                
                // Find running process after executing tick
                std::shared_ptr<process::PCB> running_proc_after = nullptr;
                for (const auto& p : k.get_process_manager().get_all_processes()) {
                    if (p->state == core::ProcessState::RUNNING) {
                        running_proc_after = p;
                        break;
                    }
                }
                
                std::string run_name = "System IDLE";
                int run_pid = 0;
                int run_burst = 0;
                if (running_proc_after) {
                    run_name = running_proc_after->name;
                    run_pid = running_proc_after->pid;
                    run_burst = running_proc_after->burst_time;
                }
                
                // Set run state in animation engine
                ui::AnimationEngine::get_instance().set_run_state(
                    true,
                    i + 1,
                    ticks,
                    run_name,
                    run_pid,
                    run_burst
                );
                
                // Detect Context Switch
                if (running_proc != running_proc_after && (running_proc || running_proc_after)) {
                    std::string from_name = running_proc ? running_proc->name : "IDLE";
                    std::string to_name = running_proc_after ? running_proc_after->name : "IDLE";
                    shell->trigger_notification("Context Switch: " + from_name + " ➔ " + to_name);
                }
                
                // Detect Process Finished
                if (running_proc && running_proc->state == core::ProcessState::TERMINATED) {
                    shell->trigger_notification("Process " + running_proc->name + " Finished");
                }
                
                uint32_t tick = k.get_current_tick();
                std::string status = "Tick " + std::to_string(tick) + ": ";
                if (running_proc_after) {
                    status += running_proc_after->name + " running (burst: " + std::to_string(running_proc_after->burst_time) + ")";
                } else {
                    status += "System IDLE";
                }
                
                core::Logger::get_instance().log(core::LogSeverity::INFO, "Scheduler", status);
                
                // Trigger TUI refresh asynchronously and sleep
                std::cout.rdbuf(old);
                shell->render_tui_frame();
                std::cout.rdbuf(dummy.rdbuf());
                
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
            }
            std::cout.rdbuf(old);
            ui::AnimationEngine::get_instance().set_run_state(false);
            shell->render_tui_frame();
        } else {
            // CLI fallback
            std::cout << "Simulating " << ticks << " system clock ticks...\n\n" << std::flush;
            for (uint32_t i = 0; i < ticks; ++i) {
                k.tick_system(false);
                
                uint32_t tick = k.get_current_tick();
                std::shared_ptr<process::PCB> running_proc = nullptr;
                for (const auto& p : k.get_process_manager().get_all_processes()) {
                    if (p->state == core::ProcessState::RUNNING) {
                        running_proc = p;
                        break;
                    }
                }
                
                std::cout << "Tick " << tick << "\n";
                if (running_proc) {
                    std::cout << "  " << running_proc->name << "\n";
                    std::cout << "  Burst: " << (running_proc->burst_time + 1) << " → " << running_proc->burst_time << "\n";
                } else {
                    std::cout << "  IDLE\n";
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
            }
        }
        return true;
    }
};

class MemoryCommand : public Command {
public:
    MemoryCommand() : Command("memory", "Displays virtual/physical memory maps and page table metrics", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        auto& mm = core::Kernel::get_instance().get_memory_manager();
        
        uint32_t total = 0, free_mem = 0, faults = 0, hits = 0, misses = 0;
        mm.get_metrics(total, free_mem, faults, hits, misses);
        uint32_t used_mem = total - free_mem;
        
        // Calculate fragmentation & count allocated blocks
        auto partitions = mm.get_partitions();
        uint32_t total_free = 0;
        uint32_t max_free = 0;
        uint32_t allocated_blocks_count = 0;
        for (const auto& block : partitions) {
            if (!block.allocated) {
                total_free += block.size;
                if (block.size > max_free) {
                    max_free = block.size;
                }
            } else {
                allocated_blocks_count++;
            }
        }
        double fragmentation = 0.0;
        if (total_free > 0) {
            fragmentation = (1.0 - (static_cast<double>(max_free) / total_free)) * 100.0;
        }
        
        std::cout << "\nMemory Allocation Diagnostics:\n";
        std::cout << "  Total Memory     : " << total << " KB\n";
        std::cout << "  Used Memory      : " << used_mem << " KB\n";
        std::cout << "  Free Memory      : " << free_mem << " KB\n";
        std::cout << "  Allocated Blocks : " << allocated_blocks_count << "\n";
        std::cout << "  Fragmentation    : " << std::fixed << std::setprecision(1) << fragmentation << "%\n\n";
        
        std::cout << "Partition Blocks Table:\n";
        std::vector<int> block_widths = {12, 12, 8, 12};
        std::cout << utils::helpers::make_table_separator(block_widths);
        std::cout << utils::helpers::make_table_row({"Address", "Size", "PID", "Status"}, block_widths);
        std::cout << utils::helpers::make_table_separator(block_widths);
        for (const auto& block : partitions) {
            std::stringstream hex_ss;
            hex_ss << "0x" << std::hex << std::uppercase << (block.start_addr + 0x1000);
            std::cout << utils::helpers::make_table_row({
                hex_ss.str(),
                std::to_string(block.size) + " KB",
                block.allocated ? std::to_string(block.pid) : "-",
                block.allocated ? "Allocated" : "Free"
            }, block_widths);
        }
        std::cout << utils::helpers::make_table_separator(block_widths) << "\n";
        
        std::cout << "Memory Frame Visual Map:\n";
        std::cout << mm.get_memory_map_visualization() << "\n";
        
        std::cout << "Page & Cache Metrics:\n";
        std::cout << "  Page Faults  : " << faults << "\n";
        std::cout << "  TLB Hits     : " << hits << "\n";
        std::cout << "  TLB Misses   : " << misses << "\n";
        if (hits + misses > 0) {
            double hit_ratio = (static_cast<double>(hits) / (hits + misses)) * 100.0;
            std::cout << "  TLB Hit Rate : " << std::fixed << std::setprecision(2) << hit_ratio << "%\n";
        }
        std::cout << "\n";
        return true;
    }
};

class SchedulerCommand : public Command {
public:
    SchedulerCommand() : Command("scheduler", "Queries or sets active scheduler strategy. Usage: scheduler [<FCFS|SJF|RR|PRIORITY|MLQ|MLFQ>]", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>& args) override {
        auto& k = core::Kernel::get_instance();
        if (args.empty()) {
            std::cout << "Active Scheduler: " << core::to_string(k.get_active_scheduler_type()) << "\n";
            return true;
        }
        
        std::string name = args[0];
        core::SchedulingAlgorithm algo = core::SchedulingAlgorithm::ROUND_ROBIN;
        bool valid = true;
        
        if (name == "FCFS") algo = core::SchedulingAlgorithm::FCFS;
        else if (name == "SJF") algo = core::SchedulingAlgorithm::SJF;
        else if (name == "RR") algo = core::SchedulingAlgorithm::ROUND_ROBIN;
        else if (name == "PRIORITY") algo = core::SchedulingAlgorithm::PRIORITY;
        else if (name == "MLQ") algo = core::SchedulingAlgorithm::MLQ;
        else if (name == "MLFQ") algo = core::SchedulingAlgorithm::MLFQ;
        else {
            std::cout << "Unknown scheduling algorithm. Choose FCFS, SJF, RR, PRIORITY, MLQ, MLFQ\n";
            valid = false;
        }
        
        if (valid) {
            // Check permissions for modification
            if (!k.get_security_module().has_permission(core::UserRole::ADMIN)) {
                std::cout << utils::ansi::CORAL << "Security Alert: Only ADMIN role can modify scheduling algorithm.\n" << utils::ansi::RESET;
                return false;
            }
            k.set_active_scheduler(algo);
            std::cout << "Scheduler swapped to " << name << "\n";
        }
        return valid;
    }
};

class FilesCommand : public Command {
public:
    FilesCommand() : Command("files", "Displays virtual filesystem directory tree and allocation metrics", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        auto& vfs = core::Kernel::get_instance().get_vfs();
        std::cout << "\nVFS Tree View:\n";
        std::cout << vfs.get_tree_view();
        
        uint32_t total = 0, free = 0, used = 0, blk_sz = 0;
        vfs.get_storage_stats(total, free, used, blk_sz);
        std::cout << "\nDisk Storage Statistics:\n";
        std::cout << "  Block Size  : " << blk_sz << " Bytes\n";
        std::cout << "  Total Blocks: " << total << " (" << (total * blk_sz / 1024) << " KB)\n";
        std::cout << "  Used Blocks : " << used << " (" << (used * blk_sz / 1024) << " KB)\n";
        std::cout << "  Free Blocks : " << free << " (" << (free * blk_sz / 1024) << " KB)\n";
        return true;
    }
};

class UsersCommand : public Command {
public:
    UsersCommand() : Command("users", "Manages user credentials. Usage: users <list|create|delete> [<name> <password> <role>]", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.empty() || args[0] == "list") {
            auto users_list = core::Kernel::get_instance().get_user_manager().get_all_users();
            std::cout << "+-----------------+---------------------------------+\n";
            std::cout << "| Username        | Role                            |\n";
            std::cout << "+-----------------+---------------------------------+\n";
            for (const auto& u : users_list) {
                std::cout << "| " << std::left << std::setw(15) << u.username 
                          << " | " << std::setw(31) << core::to_string(u.role) << " |\n";
            }
            std::cout << "+-----------------+---------------------------------+\n";
            return true;
        }
        
        auto& sm = core::Kernel::get_instance().get_security_module();
        if (!sm.has_permission(core::UserRole::ADMIN)) {
            std::cout << utils::ansi::CORAL << "Security Alert: Only ADMIN role can modify users.\n" << utils::ansi::RESET;
            return false;
        }
        
        std::string sub = args[0];
        if (sub == "create") {
            if (args.size() < 4) {
                std::cout << "Usage: users create <name> <password> <ADMIN|USER|GUEST>\n";
                return false;
            }
            std::string name = args[1];
            std::string pw = args[2];
            std::string r_str = args[3];
            core::UserRole role = core::UserRole::GUEST;
            if (r_str == "ADMIN") role = core::UserRole::ADMIN;
            else if (r_str == "USER") role = core::UserRole::USER;
            
            bool ok = core::Kernel::get_instance().get_user_manager().create_user(name, pw, role);
            if (ok) std::cout << "Created user " << name << " successfully.\n";
            else std::cout << "Failed to create user (Already exists?)\n";
            return ok;
        } 
        else if (sub == "delete") {
            if (args.size() < 2) {
                std::cout << "Usage: users delete <name>\n";
                return false;
            }
            std::string name = args[1];
            bool ok = core::Kernel::get_instance().get_user_manager().delete_user(name);
            if (ok) std::cout << "Deleted user " << name << ".\n";
            else std::cout << "Failed to delete user.\n";
            return ok;
        }
        return false;
    }
};

class LogsCommand : public Command {
public:
    LogsCommand() : Command("logs", "Parses and logs binary file logs. Usage: logs [clear]", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>& args) override {
        if (!args.empty() && args[0] == "clear") {
            core::Logger::get_instance().clear_logs();
            std::cout << "Binary log file cleared.\n";
            return true;
        }
        
        auto logs = core::Logger::get_instance().read_logs();
        if (logs.empty()) {
            std::cout << "No logs recorded.\n";
            return true;
        }
        
        std::cout << "\nSystem Kernel Logs:\n";
        std::cout << "--------------------------------------------------------------------------------\n";
        for (const auto& entry : logs) {
            std::string sev_color = utils::ansi::RESET;
            if (entry.severity == core::LogSeverity::WARNING) sev_color = utils::ansi::GOLDEN;
            else if (entry.severity == core::LogSeverity::ERR) sev_color = utils::ansi::CORAL;
            else if (entry.severity == core::LogSeverity::CRITICAL) sev_color = utils::ansi::BOLD + utils::ansi::CORAL;
            
            // Format epoch to local time string
            std::time_t temp = entry.timestamp;
            std::tm* t = std::localtime(&temp);
            
            std::cout << utils::ansi::DIM << "[" << std::put_time(t, "%H:%M:%S") << "] " << utils::ansi::RESET
                      << sev_color << "[" << core::to_string(entry.severity) << "]" << utils::ansi::RESET
                      << " " << utils::ansi::TEAL << entry.module << ":" << utils::ansi::RESET
                      << " " << entry.message << "\n";
        }
        std::cout << "--------------------------------------------------------------------------------\n";
        return true;
    }
};

class CpuCommand : public Command {
public:
    CpuCommand() : Command("cpu", "Displays CPU utilization, throughput metrics, and dynamic Gantt Chart representation", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        auto& k = core::Kernel::get_instance();
        
        double avg_wait = 0, avg_ta = 0, avg_resp = 0;
        k.get_scheduler_averages(avg_wait, avg_ta, avg_resp);
        
        // 1. Get running process name & calculate queue lengths
        auto processes = k.get_process_manager().get_all_processes();
        std::string running_name = "None";
        uint32_t ready_queue_len = 0;
        for (const auto& p : processes) {
            if (p->state == core::ProcessState::RUNNING) {
                running_name = p->name + " (PID: " + std::to_string(p->pid) + ")";
            }
            if (p->state == core::ProcessState::READY) {
                ready_queue_len++;
            }
        }
        
        std::cout << "\nCPU Performance Dashboard:\n";
        std::cout << "  Current Scheduler    : " << core::to_string(k.get_active_scheduler_type()) << "\n";
        std::cout << "  Running Process      : " << running_name << "\n";
        std::cout << "  Ready Queue Length   : " << ready_queue_len << " processes\n";
        std::cout << "  CPU Utilization      : " << std::fixed << std::setprecision(1) << k.get_cpu_utilization() << "%\n";
        std::cout << "  Context Switch Count : " << k.get_context_switch_count() << "\n";
        std::cout << "  Average Waiting Time : " << std::fixed << std::setprecision(1) << avg_wait << " ticks\n";
        std::cout << "  Average Turnaround   : " << std::fixed << std::setprecision(1) << avg_ta << " ticks\n";
        std::cout << "  Average Response     : " << std::fixed << std::setprecision(1) << avg_resp << " ticks\n";
        std::cout << "  Throughput           : " << std::fixed << std::setprecision(2) << k.get_cpu_throughput() << " processes/sec\n\n";
        
        // 2. Render dynamic Gantt timeline chart progress
        auto ready = k.get_active_scheduler()->get_ready_queue();
        std::cout << "Gantt Chart Execution Timeline (last 40 ticks):\n";
        auto history = k.get_gantt_history();
        if (history.empty()) {
            std::cout << "  No history recorded yet.\n";
        } else {
            std::vector<std::pair<std::string, uint32_t>> blocks;
            for (const auto& item : history) {
                if (blocks.empty() || blocks.back().first != item) {
                    blocks.push_back({item, 1});
                } else {
                    blocks.back().second++;
                }
            }
            std::cout << "  |";
            for (const auto& b : blocks) {
                std::cout << " " << b.first << " (" << b.second << "t) |";
            }
            std::cout << "\n";
        }
        std::cout << "\n";
        
        std::cout << "Active Processes Progress Status:\n";
        if (ready.empty()) {
            std::cout << "  [IDLE] " << utils::helpers::draw_progress_bar(100, 30, utils::ansi::AMETHYST) << "\n";
        } else {
            for (const auto& p : ready) {
                if (p->state == core::ProcessState::READY || p->state == core::ProcessState::RUNNING) {
                    double completed = 0;
                    if (p->total_burst_time > 0) {
                        completed = ((p->total_burst_time - p->burst_time) * 100.0) / p->total_burst_time;
                    }
                    std::cout << "  PID " << std::left << std::setw(3) << p->pid 
                              << " (" << std::setw(8) << p->name << ") : " 
                              << utils::helpers::draw_progress_bar(completed, 20, utils::ansi::SAPPHIRE) << "\n";
                }
            }
        }
        std::cout << "\n";
        return true;
    }
};

class ResourceCommand : public Command {
public:
    ResourceCommand() : Command("resource", "Shows hardware device allocations. Usage: resource [request|release] [<res> <count>]", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>& args) override {
        auto& rm = core::Kernel::get_instance().get_resource_manager();
        auto& sm = core::Kernel::get_instance().get_security_module();
        
        if (args.empty()) {
            std::cout << "\nDevice Allocations Map:\n";
            std::cout << rm.get_resource_status_table();
            return true;
        }
        
        std::string sub = args[0];
        if (sub == "request") {
            if (args.size() < 3) {
                std::cout << "Usage: resource request <resource_name> <count>\n";
                return false;
            }
            std::string res = args[1];
            uint32_t cnt = std::stoi(args[2]);
            
            int active_pid = 100; // Simulated process request from shell
            std::unordered_map<std::string, uint32_t> req;
            req[res] = cnt;
            
            bool ok = rm.request_resources(active_pid, req);
            if (ok) std::cout << "Allocated " << cnt << " units of " << res << " to PID " << active_pid << "\n";
            else {
                std::cout << "Allocation blocked: insufficient blocks or invalid resource type. Process PID " << active_pid << " is blocked.\n";
                core::Kernel::get_instance().get_process_manager().block_process(active_pid, res);
            }
            return ok;
        } 
        else if (sub == "release") {
            if (args.size() < 3) {
                std::cout << "Usage: resource release <resource_name> <count>\n";
                return false;
            }
            std::string res = args[1];
            uint32_t cnt = std::stoi(args[2]);
            
            int active_pid = 100;
            std::unordered_map<std::string, uint32_t> rel;
            rel[res] = cnt;
            
            rm.release_resources(active_pid, rel);
            std::cout << "Released resources.\n";
            return true;
        }
        return false;
    }
};

class DeadlockCommand : public Command {
public:
    DeadlockCommand() : Command("deadlock", "Executes graph deadlock scan and checks Banker's algorithm safe sequence", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        auto& dm = core::Kernel::get_instance().get_deadlock_manager();
        
        std::cout << "\n" << dm.get_rag_visualization() << "\n";
        
        std::vector<int> deadlocks;
        bool dl = dm.detect_deadlock(deadlocks);
        if (dl) {
            std::cout << utils::ansi::CORAL << "STATUS: DEADLOCK DETECTED! Deadlocked processes: ";
            for (int p : deadlocks) std::cout << "PID " << p << " ";
            std::cout << "\nType 'deadlock recover' or wait for the automatic deadlock daemon check.\n" << utils::ansi::RESET;
        } else {
            std::cout << utils::ansi::EMERALD << "STATUS: SYSTEM SAFE. No circular resource dependencies.\n" << utils::ansi::RESET;
        }
        
        // Banker's check
        auto alloc = core::Kernel::get_instance().get_resource_manager().get_allocation_matrix();
        // Assume maximum claims equal standard allocation + pending requests
        std::unordered_map<int, std::unordered_map<std::string, uint32_t>> max_claims;
        for (const auto& [pid, map] : alloc) {
            max_claims[pid] = map;
        }
        
        std::vector<int> safe_seq;
        bool safe = dm.check_safe_state(max_claims, safe_seq);
        if (safe) {
            std::cout << "Banker's Algorithm State Check: SAFE\n";
            std::cout << "Safe Execution Order Sequence: ";
            for (int p : safe_seq) std::cout << "PID(" << p << ") ";
            std::cout << "\n";
        } else {
            std::cout << utils::ansi::CORAL << "Banker's Algorithm State Check: UNSAFE STATE\n" << utils::ansi::RESET;
        }
        return true;
    }
};

class HistoryCommand : public Command {
public:
    HistoryCommand(const std::vector<std::string>& hist) : Command("history", "Prints command input history logs", core::UserRole::GUEST), hist_(hist) {}
    bool execute(const std::vector<std::string>&) override {
        std::cout << "Console Command History:\n";
        for (size_t i = 0; i < hist_.size(); ++i) {
            std::cout << "  " << i + 1 << " : " << hist_[i] << "\n";
        }
        return true;
    }
private:
    const std::vector<std::string>& hist_;
};

class VersionCommand : public Command {
public:
    VersionCommand() : Command("version", "Displays NexusOS core kernel version", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        std::cout << "NexusOS Kernel Version: v2.0.0-LTS (Build: Modern C++20 TUI)\n";
        return true;
    }
};

class AboutCommand : public Command {
public:
    AboutCommand() : Command("about", "Describes the purpose of this project", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        std::cout << "\nNexusOS – A Complete Multi-threaded Operating System Simulator\n";
        std::cout << "Developed by a Senior Systems Architect using Modern C++.\n";
        std::cout << "Includes CPU schedulers, thread managers, virtual filesystem parser, \n";
        std::cout << "deadlock Bankers safety matrices, and physical RAM frame allocators.\n\n";
        return true;
    }
};

// Linux-like VFS Individual Command implementations
class LsCommand : public Command {
public:
    LsCommand(const Shell& shell) : Command("ls", "Lists files in directory. Usage: ls [<path>]", core::UserRole::GUEST), shell_(shell) {}
    bool execute(const std::vector<std::string>& args) override {
        std::string target = shell_.get_current_dir();
        if (!args.empty()) {
            target = args[0];
            // Resolve relative path
            if (target[0] != '/' && target[0] != '\\') {
                target = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + target;
            }
        }
        
        auto node = core::Kernel::get_instance().get_vfs().resolve_path(target);
        if (!node) {
            std::cout << "ls: path not found: " << target << "\n";
            return false;
        }
        
        if (!node->is_directory) {
            std::cout << (node->is_directory ? "[DIR] " : "[FILE] ") 
                      << node->name << " (Size: " << node->size << " bytes, Owner: " << node->owner << ")\n";
            return true;
        }
        
        if (node->children.empty()) {
            std::cout << "(Directory is empty)\n";
            return true;
        }
        
        for (const auto& [name, child] : node->children) {
            std::string color = child->is_directory ? utils::ansi::SAPPHIRE : utils::ansi::RESET;
            std::cout << color << (child->is_directory ? "[DIR]  " : "[FILE] ") 
                      << std::left << std::setw(15) << name << utils::ansi::RESET 
                      << " Size: " << std::right << std::setw(5) << child->size << " bytes"
                      << "  Owner: " << child->owner << "\n";
        }
        return true;
    }
private:
    const Shell& shell_;
};

class CdCommand : public Command {
public:
    CdCommand(Shell& shell) : Command("cd", "Changes current working directory. Usage: cd <path>", core::UserRole::GUEST), shell_(shell) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.empty()) {
            shell_.set_current_dir("/");
            return true;
        }
        
        std::string target = args[0];
        if (target[0] != '/' && target[0] != '\\') {
            target = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + target;
        }
        
        auto node = core::Kernel::get_instance().get_vfs().resolve_path(target);
        if (!node || !node->is_directory) {
            std::cout << "cd: no such directory: " << args[0] << "\n";
            return false;
        }
        
        // Clean path representation
        std::vector<std::string> parts = utils::helpers::split(target, '/');
        std::vector<std::string> clean;
        for (const auto& p : parts) {
            if (p.empty() || p == ".") continue;
            if (p == "..") {
                if (!clean.empty()) clean.pop_back();
            } else {
                clean.push_back(p);
            }
        }
        std::string new_path = "";
        for (const auto& p : clean) {
            new_path += "/" + p;
        }
        if (new_path.empty()) new_path = "/";
        
        shell_.set_current_dir(new_path);
        return true;
    }
private:
    Shell& shell_;
};

class MkdirCommand : public Command {
public:
    MkdirCommand(const Shell& shell) : Command("mkdir", "Creates directory. Usage: mkdir <path>", core::UserRole::USER), shell_(shell) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.empty()) {
            std::cout << "Usage: mkdir <path>\n";
            return false;
        }
        
        std::string target = args[0];
        if (target[0] != '/' && target[0] != '\\') {
            target = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + target;
        }
        
        std::string active_user = core::Kernel::get_instance().get_security_module().get_current_user().username;
        bool ok = core::Kernel::get_instance().get_vfs().create_directory(target, active_user);
        if (!ok) {
            std::cout << "mkdir: failed to create directory: " << args[0] << " (Check permissions/path)\n";
        }
        return ok;
    }
private:
    const Shell& shell_;
};

class TouchCommand : public Command {
public:
    TouchCommand(const Shell& shell) : Command("touch", "Creates an empty file. Usage: touch <path> [<content>]", core::UserRole::USER), shell_(shell) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.empty()) {
            std::cout << "Usage: touch <path> [<content>]\n";
            return false;
        }
        
        std::string target = args[0];
        if (target[0] != '/' && target[0] != '\\') {
            target = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + target;
        }
        
        std::string content = "";
        if (args.size() > 1) {
            content = args[1];
        }
        
        std::string active_user = core::Kernel::get_instance().get_security_module().get_current_user().username;
        bool ok = core::Kernel::get_instance().get_vfs().create_file(target, content, active_user);
        if (!ok) {
            std::cout << "touch: failed to create file (already exists, path invalid, or disk full)\n";
        }
        return ok;
    }
private:
    const Shell& shell_;
};

class CatCommand : public Command {
public:
    CatCommand(const Shell& shell) : Command("cat", "Prints contents of a file. Usage: cat <path>", core::UserRole::GUEST), shell_(shell) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.empty()) {
            std::cout << "Usage: cat <path>\n";
            return false;
        }
        
        std::string target = args[0];
        if (target[0] != '/' && target[0] != '\\') {
            target = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + target;
        }
        
        std::string active_user = core::Kernel::get_instance().get_security_module().get_current_user().username;
        auto file = core::Kernel::get_instance().get_vfs().read_file(target, active_user);
        if (file) {
            std::cout << file->content << "\n";
            return true;
        }
        std::cout << "cat: failed to read file (not found or permission denied)\n";
        return false;
    }
private:
    const Shell& shell_;
};

class RmCommand : public Command {
public:
    RmCommand(const Shell& shell) : Command("rm", "Deletes file or directory. Usage: rm <path>", core::UserRole::USER), shell_(shell) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.empty()) {
            std::cout << "Usage: rm <path>\n";
            return false;
        }
        
        std::string target = args[0];
        if (target[0] != '/' && target[0] != '\\') {
            target = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + target;
        }
        
        std::string active_user = core::Kernel::get_instance().get_security_module().get_current_user().username;
        bool ok = core::Kernel::get_instance().get_vfs().delete_node(target, active_user);
        if (!ok) {
            std::cout << "rm: failed to delete path (not found or permission denied)\n";
        }
        return ok;
    }
private:
    const Shell& shell_;
};

class MvCommand : public Command {
public:
    MvCommand(const Shell& shell) : Command("mv", "Moves or renames node. Usage: mv <src> <dest>", core::UserRole::USER), shell_(shell) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.size() < 2) {
            std::cout << "Usage: mv <src> <dest>\n";
            return false;
        }
        
        std::string src = args[0];
        if (src[0] != '/' && src[0] != '\\') {
            src = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + src;
        }
        
        std::string dest = args[1];
        if (dest[0] != '/' && dest[0] != '\\') {
            dest = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + dest;
        }
        
        std::string active_user = core::Kernel::get_instance().get_security_module().get_current_user().username;
        bool ok = core::Kernel::get_instance().get_vfs().move_node(src, dest, active_user);
        if (!ok) {
            std::cout << "mv: failed to move path\n";
        }
        return ok;
    }
private:
    const Shell& shell_;
};

class CpCommand : public Command {
public:
    CpCommand(const Shell& shell) : Command("cp", "Copies file to destination. Usage: cp <src> <dest>", core::UserRole::USER), shell_(shell) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.size() < 2) {
            std::cout << "Usage: cp <src> <dest>\n";
            return false;
        }
        
        std::string src = args[0];
        if (src[0] != '/' && src[0] != '\\') {
            src = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + src;
        }
        
        std::string dest = args[1];
        if (dest[0] != '/' && dest[0] != '\\') {
            dest = shell_.get_current_dir() + (shell_.get_current_dir() == "/" ? "" : "/") + dest;
        }
        
        std::string active_user = core::Kernel::get_instance().get_security_module().get_current_user().username;
        bool ok = core::Kernel::get_instance().get_vfs().copy_node(src, dest, active_user);
        if (!ok) {
            std::cout << "cp: failed to copy file\n";
        }
        return ok;
    }
private:
    const Shell& shell_;
};

class DiskCommand : public Command {
public:
    DiskCommand() : Command("disk", "Displays physical file block sectors bitmap", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        auto& vfs = core::Kernel::get_instance().get_vfs();
        std::cout << "\n" << vfs.get_allocation_map_visualization() << "\n";
        return true;
    }
};

class LogoutCommand : public Command {
public:
    LogoutCommand() : Command("logout", "Log out the current user session", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        core::Kernel::get_instance().get_security_module().logout();
        std::cout << "Logged out successfully.\n";
        return true;
    }
};

class MonitorCommand : public Command {
public:
    MonitorCommand() : Command("monitor", "Enters real-time top-like operating system metrics dashboard", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>&) override {
        monitor::SystemMonitor sys_mon;
        sys_mon.run_live_monitor();
        return true;
    }
};


// Shell Implementations
Shell* Shell::instance_ = nullptr;

Shell* Shell::get_instance() {
    return instance_;
}

class ThemeCommand : public Command {
public:
    ThemeCommand() : Command("theme", "Swaps TUI color theme. Usage: theme <classic|dark|matrix|cyberpunk|blue>", core::UserRole::GUEST) {}
    bool execute(const std::vector<std::string>& args) override {
        if (args.empty()) {
            std::cout << "Usage: theme <classic|dark|matrix|cyberpunk|blue>\n";
            return false;
        }
        std::string theme_name = args[0];
        if (auto* s = Shell::get_instance()) {
            s->set_theme(theme_name);
        }
        return true;
    }
};

Shell::Shell() : current_dir_("/"), scroll_offset_(0) {
    instance_ = this;
    
    // Initialize themes: name, primary, secondary, text, success, warning, danger, highlight
    themes_["classic"] = {"classic", utils::ansi::SAPPHIRE, utils::ansi::BOLD, utils::ansi::RESET, utils::ansi::EMERALD, utils::ansi::MINT, utils::ansi::CORAL, utils::ansi::AMETHYST};
    themes_["dark"] = {"dark", "\033[90m", "\033[37m", "\033[37m", "\033[32m", "\033[33m", "\033[31m", "\033[97m"};
    themes_["matrix"] = {"matrix", "\033[32m", "\033[92m\033[1m", "\033[32m", "\033[92m", "\033[32m", "\033[32m", "\033[92m"};
    themes_["cyberpunk"] = {"cyberpunk", "\033[95m", "\033[93m", "\033[96m", "\033[92m", "\033[93m", "\033[91m", "\033[95m"};
    themes_["blue"] = {"blue", "\033[34m", "\033[36m", "\033[36m", "\033[32m", "\033[33m", "\033[31m", "\033[97m"};
}

Shell::~Shell() {
    stop_tui();
}

void Shell::init() {
    load_default_commands();
}

void Shell::register_command(std::unique_ptr<Command> cmd) {
    std::string name = cmd->get_name();
    commands_[name] = std::move(cmd);
}

void Shell::load_default_commands() {
    register_command(std::make_unique<HelpCommand>(commands_));
    register_command(std::make_unique<ClearCommand>());
    register_command(std::make_unique<ExitCommand>());
    register_command(std::make_unique<DateCommand>());
    register_command(std::make_unique<TimeCommand>());
    register_command(std::make_unique<PsCommand>());
    register_command(std::make_unique<KillCommand>());
    register_command(std::make_unique<CreateCommand>());
    register_command(std::make_unique<RunCommand>());
    register_command(std::make_unique<MemoryCommand>());
    register_command(std::make_unique<SchedulerCommand>());
    register_command(std::make_unique<FilesCommand>());
    register_command(std::make_unique<UsersCommand>());
    register_command(std::make_unique<LogsCommand>());
    register_command(std::make_unique<CpuCommand>());
    register_command(std::make_unique<ResourceCommand>());
    register_command(std::make_unique<DeadlockCommand>());
    register_command(std::make_unique<HistoryCommand>(history_));
    register_command(std::make_unique<VersionCommand>());
    register_command(std::make_unique<AboutCommand>());
    register_command(std::make_unique<ThemeCommand>());
    
    // Linux style commands
    register_command(std::make_unique<LsCommand>(*this));
    register_command(std::make_unique<CdCommand>(*this));
    register_command(std::make_unique<MkdirCommand>(*this));
    register_command(std::make_unique<TouchCommand>(*this));
    register_command(std::make_unique<CatCommand>(*this));
    register_command(std::make_unique<RmCommand>(*this));
    register_command(std::make_unique<MvCommand>(*this));
    register_command(std::make_unique<CpCommand>(*this));
    register_command(std::make_unique<DiskCommand>());
    register_command(std::make_unique<LogoutCommand>());
    register_command(std::make_unique<MonitorCommand>());
}

/*
void Shell::prompt_login() {
    auto& sm = core::Kernel::get_instance().get_security_module();
    ui::RenderEngine engine(120, 53);
    
    std::string username = "";
    std::string password = "";
    bool entering_password = false;
    bool auth_failed = false;
    
    while (!sm.is_logged_in()) {
        engine.clear();
        
        // Draw centered logon card
        int bx = 35, by = 20, bw = 50, bh = 13;
        engine.draw_box(bx, by, bw, bh, "", "\033[37m"); // Classic grey border
        
        // Draw Blue Title Bar (Win2k Logon style)
        std::string title = " Logon Information";
        std::string final_title = title + std::string(bw - 2 - title.length(), ' ');
        engine.draw_text(bx + 1, by + 1, final_title, "\033[97m\033[44m"); // White on Blue
        
        engine.draw_text(bx + 3, by + 3, "Enter your credentials to access the simulator.", "\033[97m");
        
        // Username Input Box
        engine.draw_text(bx + 3, by + 5, "Username: ", "\033[36m");
        std::string user_val = username + (entering_password ? "" : "█");
        std::string user_box = "[ " + user_val + std::string(std::max(0, 20 - (int)user_val.length()), ' ') + " ]";
        engine.draw_text(bx + 13, by + 5, user_box, "\033[97m");
        
        // Password Input Box
        engine.draw_text(bx + 3, by + 7, "Password: ", "\033[36m");
        std::string mask(password.length(), '*');
        std::string pass_val = mask + (entering_password ? "█" : "");
        std::string pass_box = "[ " + pass_val + std::string(std::max(0, 20 - (int)pass_val.length()), ' ') + " ]";
        engine.draw_text(bx + 13, by + 7, pass_box, "\033[97m");
        
        // Status Message
        if (auth_failed) {
            engine.draw_text(bx + 3, by + 9, "[ ACCESS DENIED ] Incorrect credentials.", "\033[91m");
        } else {
            engine.draw_text(bx + 3, by + 9, "Press [TAB] to switch fields, [ENTER] to log on.", "\033[90m");
        }
        
        engine.flush();
        
        // Read keypress
        int ch = nexus_os::utils::gui::getch();
        if (ch == 0 || ch == 224) {
            int sub = nexus_os::utils::gui::getch();
            if (sub == 72 || sub == 80 || sub == 75 || sub == 77) {
                // Ignore arrows
            }
        } else if (ch == 13) { // ENTER
            if (!entering_password) {
                entering_password = true;
            } else {
                // Perform authentication
                if (sm.login(username, password)) {
                    engine.draw_text(bx + 3, by + 9, "                                                ", "\033[97m");
                    engine.draw_text(bx + 3, by + 9, "[ ACCESS GRANTED ] Starting NexusOS...", "\033[92m");
                    engine.flush();
                    std::this_thread::sleep_for(std::chrono::milliseconds(600));
                } else {
                    auth_failed = true;
                    username.clear();
                    password.clear();
                    entering_password = false;
                }
            }
        } else if (ch == 8) { // BACKSPACE
            if (entering_password) {
                if (!password.empty()) password.pop_back();
            } else {
                if (!username.empty()) username.pop_back();
            }
        } else if (ch == 9) { // TAB
            entering_password = !entering_password;
        } else if (ch == 27) { // ESC
            std::exit(0);
        } else if (ch >= 32 && ch <= 126) { // Printables
            if (entering_password) {
                if (password.length() < 18) password += (char)ch;
            } else {
                if (username.length() < 18) username += (char)ch;
            }
        }
    }
}
*/

class ConsoleRedirector : public std::streambuf {
public:
    ConsoleRedirector(std::streambuf* old_buf, std::function<void(std::string)> on_line) 
        : old_buf_(old_buf), on_line_(on_line) {}
protected:
    int overflow(int c) override {
        if (c == '\n') {
            on_line_(current_line_);
            current_line_.clear();
        } else if (c != EOF) {
            current_line_ += static_cast<char>(c);
        }
        return c;
    }
    int sync() override {
        if (!current_line_.empty()) {
            on_line_(current_line_);
            current_line_.clear();
        }
        return 0;
    }
private:
    std::streambuf* old_buf_;
    std::function<void(std::string)> on_line_;
    std::string current_line_;
};

void Shell::run() {
    auto& sm = core::Kernel::get_instance().get_security_module();
    
    // Automatically log on as admin to access GDI dashboard
    sm.login("admin", "admin");
    
    // Start GDI dashboard immediately
    start_tui();
    
    // Clear prompt inputs
    current_input_.clear();
    cursor_pos_ = 0;
    history_index_ = -1;
    
    while (tui_running_) {
#ifdef _WIN32
        int ch = nexus_os::utils::gui::getch();
        if (ch == 0 || ch == 224) {
            int sub = nexus_os::utils::gui::getch();
            if (sub == 73) { // PAGE UP (Scroll Up)
                std::lock_guard<std::mutex> lock(tui_mutex_);
                scroll_offset_ += 3;
                int max_scroll = static_cast<int>(console_lines_.size()) - 10;
                if (max_scroll < 0) max_scroll = 0;
                if (scroll_offset_ > max_scroll) scroll_offset_ = max_scroll;
            } else if (sub == 81) { // PAGE DOWN (Scroll Down)
                std::lock_guard<std::mutex> lock(tui_mutex_);
                scroll_offset_ -= 3;
                if (scroll_offset_ < 0) scroll_offset_ = 0;
            } else {
                std::lock_guard<std::mutex> lock(tui_mutex_);
                scroll_offset_ = 0;
                if (sub == 72) { // UP ARROW
                    if (!history_.empty()) {
                        if (history_index_ == -1) {
                            history_index_ = static_cast<int>(history_.size()) - 1;
                        } else if (history_index_ > 0) {
                            history_index_--;
                        }
                        current_input_ = history_[history_index_];
                        cursor_pos_ = static_cast<int>(current_input_.length());
                    }
                } else if (sub == 80) { // DOWN ARROW
                    if (history_index_ != -1) {
                        if (history_index_ < static_cast<int>(history_.size()) - 1) {
                            history_index_++;
                            current_input_ = history_[history_index_];
                        } else {
                            history_index_ = -1;
                            current_input_.clear();
                        }
                        cursor_pos_ = static_cast<int>(current_input_.length());
                    }
                } else if (sub == 75) { // LEFT ARROW
                    if (cursor_pos_ > 0) cursor_pos_--;
                } else if (sub == 77) { // RIGHT ARROW
                    if (cursor_pos_ < static_cast<int>(current_input_.length())) cursor_pos_++;
                } else if (sub == 59) { // F1 -> Help command
                    std::string prompt_str = sm.get_current_user().username + "@nexusos:" + current_dir_ + "$ ";
                    add_log_line(prompt_str + "help");
                    execute_line("help");
                } else if (sub == 60) { // F2 -> Clear console logs
                    console_lines_.clear();
                } else if (sub == 61) { // F3 -> Prep kill command
                    current_input_ = "kill ";
                    cursor_pos_ = 5;
                } else if (sub == 62) { // F4 -> Memory stats command
                    std::string prompt_str = sm.get_current_user().username + "@nexusos:" + current_dir_ + "$ ";
                    add_log_line(prompt_str + "memory");
                    execute_line("memory");
                } else if (sub == 63) { // F5 -> Process table command
                    std::string prompt_str = sm.get_current_user().username + "@nexusos:" + current_dir_ + "$ ";
                    add_log_line(prompt_str + "ps");
                    execute_line("ps");
                } else if (sub == 64) { // F6 -> Logs command
                    std::string prompt_str = sm.get_current_user().username + "@nexusos:" + current_dir_ + "$ ";
                    add_log_line(prompt_str + "logs");
                    execute_line("logs");
                } else if (sub == 68) { // F10 -> Exit
                    std::string prompt_str = sm.get_current_user().username + "@nexusos:" + current_dir_ + "$ ";
                    add_log_line(prompt_str + "exit");
                    execute_line("exit");
                    break;
                }
            }
        } else if (ch == 8) { // BACKSPACE
            std::lock_guard<std::mutex> lock(tui_mutex_);
            scroll_offset_ = 0;
            if (!current_input_.empty() && cursor_pos_ > 0) {
                current_input_.erase(cursor_pos_ - 1, 1);
                cursor_pos_--;
            }
        } else if (ch == 13 || ch == 10) { // ENTER
            std::string line_to_exec;
            {
                std::lock_guard<std::mutex> lock(tui_mutex_);
                scroll_offset_ = 0;
                line_to_exec = current_input_;
                current_input_.clear();
                cursor_pos_ = 0;
                history_index_ = -1;
            }
            
            line_to_exec = utils::helpers::trim(line_to_exec);
            if (!line_to_exec.empty()) {
                std::string prompt_str = sm.get_current_user().username + "@nexusos:" + current_dir_ + "$ ";
                add_log_line(prompt_str + line_to_exec);
                history_.push_back(line_to_exec);
                
                execute_line(line_to_exec);
                
                if (line_to_exec == "exit") {
                    break;
                }
            }
        } else if (ch >= 32 && ch <= 126) {
            std::lock_guard<std::mutex> lock(tui_mutex_);
            scroll_offset_ = 0;
            current_input_.insert(cursor_pos_, 1, static_cast<char>(ch));
            cursor_pos_++;
        }
#else
        std::string mock_line;
        if (std::getline(std::cin, mock_line)) {
            mock_line = utils::helpers::trim(mock_line);
            if (!mock_line.empty()) {
                history_.push_back(mock_line);
                execute_line(mock_line);
                if (mock_line == "exit") break;
            }
        } else {
            break;
        }
#endif
        render_tui_frame();
    }
    
    stop_tui();
}

bool Shell::execute_line(const std::string& line) {
    std::vector<std::string> raw_tokens = utils::helpers::split(line, ' ');
    std::vector<std::string> tokens;
    
    std::string quoted_arg = "";
    bool in_quotes = false;
    for (const auto& tok : raw_tokens) {
        if (tok.empty()) continue;
        if (!in_quotes && tok[0] == '"') {
            in_quotes = true;
            quoted_arg = tok.substr(1);
            if (quoted_arg.back() == '"') {
                quoted_arg.pop_back();
                tokens.push_back(quoted_arg);
                in_quotes = false;
            }
        } else if (in_quotes) {
            quoted_arg += " " + tok;
            if (quoted_arg.back() == '"') {
                quoted_arg.pop_back();
                tokens.push_back(quoted_arg);
                in_quotes = false;
            }
        } else {
            tokens.push_back(tok);
        }
    }
    
    if (tokens.empty()) return false;
    
    std::string cmd_name = tokens[0];
    std::vector<std::string> args(tokens.begin() + 1, tokens.end());
    
    auto it = commands_.find(cmd_name);
    if (it != commands_.end()) {
        auto& sm = core::Kernel::get_instance().get_security_module();
        if (sm.has_permission(it->second->get_min_role())) {
            try {
                return it->second->execute(args);
            } catch (const std::exception& e) {
                std::cout << utils::ansi::CORAL << "Error executing command '" << cmd_name << "': " << e.what() << "\n" << utils::ansi::RESET;
                return false;
            }
        } else {
            std::cout << utils::ansi::CORAL << "Security Alert: Permission denied.\n" << utils::ansi::RESET;
            return false;
        }
    } else {
        std::cout << "nexusos: command not found: " << cmd_name << ". Type 'help' to see list.\n";
        return false;
    }
}

void Shell::start_tui() {
    if (tui_running_) return;
    
    ui::Dashboard::get_instance().init();
    
    old_stdout_buffer_ = std::cout.rdbuf();
    static ConsoleRedirector redirector(old_stdout_buffer_, [](std::string line) {
        if (auto* s = Shell::get_instance()) {
            s->add_log_line(line);
        }
    });
    std::cout.rdbuf(&redirector);
    
    tui_running_ = true;
    ui::Dashboard::get_instance().start_refresh_thread();
}

void Shell::stop_tui() {
    if (tui_running_) {
        tui_running_ = false;
        ui::Dashboard::get_instance().stop_refresh_thread();
        if (old_stdout_buffer_) {
            std::cout.rdbuf(old_stdout_buffer_);
            old_stdout_buffer_ = nullptr;
        }
        std::cout << "\033[?25h\033[2J\033[H" << std::flush; // Show cursor and clear screen
    }
}

void Shell::render_tui_frame() {
    if (::g_hwnd) {
        InvalidateRect(::g_hwnd, NULL, FALSE);
    }
}

void Shell::add_log_line(const std::string& line) {
    std::lock_guard<std::mutex> lock(tui_mutex_);
    scroll_offset_ = 0;
    std::vector<std::string> sublines = utils::helpers::split(line, '\n');
    for (auto& s : sublines) {
        if (!s.empty() && s[0] == '\r') {
            if (!console_lines_.empty()) {
                console_lines_.back() = s.substr(1);
            } else {
                console_lines_.push_back(s.substr(1));
            }
        } else {
            console_lines_.push_back(s);
        }
        if (console_lines_.size() > 1000) {
            console_lines_.erase(console_lines_.begin());
        }
    }
}

void Shell::trigger_notification(const std::string& msg) {
    std::lock_guard<std::mutex> lock(tui_mutex_);
    notifications_.push_back({msg, std::chrono::steady_clock::now()});
}

void Shell::set_theme(const std::string& theme_name) {
    std::lock_guard<std::mutex> lock(tui_mutex_);
    if (themes_.find(theme_name) != themes_.end()) {
        active_theme_ = theme_name;
        ui::ThemeManager::get_instance().set_theme(theme_name);
        std::cout << "Swapped theme to " << theme_name << "\n";
    } else {
        std::cout << "Unknown theme. Available: classic, dark, matrix, cyberpunk, blue\n";
    }
}

TuiTheme Shell::get_theme() const {
    std::lock_guard<std::mutex> lock(tui_mutex_);
    auto it = themes_.find(active_theme_);
    if (it != themes_.end()) return it->second;
    return themes_.at("classic");
}

std::vector<TuiNotification> Shell::get_notifications() const {
    std::lock_guard<std::mutex> lock(tui_mutex_);
    return notifications_;
}

} // namespace nexus_os::shell
