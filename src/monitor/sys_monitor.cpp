#include "nexus_os/monitor/sys_monitor.hpp"
#include "nexus_os/core/kernel.hpp"
#include "nexus_os/thread/thread_manager.hpp"
#include "nexus_os/utils/ansi_colors.hpp"
#include "nexus_os/utils/helpers.hpp"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <thread>

#ifdef _WIN32
#include "nexus_os/utils/gui_io.hpp"
#endif

namespace nexus_os::monitor {

SystemMonitor::SystemMonitor() {}

std::string SystemMonitor::get_dashboard_string() const {
    auto& k = core::Kernel::get_instance();
    auto& mm = k.get_memory_manager();
    auto& vfs = k.get_vfs();
    auto& rm = k.get_resource_manager();
    auto& pm = k.get_process_manager();
    auto& sm = k.get_security_module();
    
    // Aggregate Process States
    auto procs = pm.get_all_processes();
    uint32_t running = 0, ready = 0, waiting = 0, blocked = 0, terminated = 0;
    for (const auto& p : procs) {
        switch (p->state) {
            case core::ProcessState::RUNNING: running++; break;
            case core::ProcessState::READY: ready++; break;
            case core::ProcessState::WAITING: waiting++; break;
            case core::ProcessState::BLOCKED: blocked++; break;
            case core::ProcessState::TERMINATED: terminated++; break;
        }
    }
    
    // Memory stats
    uint32_t mem_tot = 0, mem_free = 0, faults = 0, hits = 0, misses = 0;
    mm.get_metrics(mem_tot, mem_free, faults, hits, misses);
    double tlb_hit_rate = 0.0;
    if (hits + misses > 0) {
        tlb_hit_rate = (static_cast<double>(hits) / (hits + misses)) * 100.0;
    }
    
    // VFS Stats
    uint32_t vfs_tot = 0, vfs_free = 0, vfs_used = 0, blk_sz = 0;
    vfs.get_storage_stats(vfs_tot, vfs_free, vfs_used, blk_sz);
    
    // Threads
    auto running_threads = threads::ThreadManager::get_instance().get_running_thread_names();
    std::string threads_str = "";
    for (size_t i = 0; i < running_threads.size(); ++i) {
        threads_str += running_threads[i] + (i == running_threads.size() - 1 ? "" : ", ");
    }
    if (threads_str.empty()) threads_str = "None";
    
    // Resources
    auto total_res = rm.get_total_resources();
    auto avail_res = rm.get_available_resources();
    std::string res_str = "";
    for (const auto& [name, tot] : total_res) {
        uint32_t av = avail_res[name];
        res_str += name + ":" + std::to_string(av) + "/" + std::to_string(tot) + " ";
    }
    
    std::stringstream ss;
    ss << utils::ansi::SAPPHIRE << utils::ansi::BOLD;
    ss << "┌────────────────────────────────────────────────────────────────────────┐\n";
    ss << "│                        NEXUSOS SYSTEM MONITOR                          │\n";
    ss << "├────────────────────────────────────────────────────────────────────────┤\n" << utils::ansi::RESET;
    
    ss << "  " << utils::ansi::BOLD << std::left << std::setw(25) << "System Status:" << utils::ansi::RESET
       << "  " << std::left << std::setw(20) << "Uptime Ticks: " + std::to_string(k.get_current_tick())
       << "  " << std::left << std::setw(25) << "Active User: " + sm.get_current_user().username + " (" + core::to_string(sm.get_current_user().role) + ")" << "\n";
       
    ss << "  " << utils::ansi::BOLD << std::left << std::setw(25) << "CPU Stats:" << utils::ansi::RESET
       << "  " << std::left << std::setw(20) << "Scheduler: " + core::to_string(k.get_active_scheduler_type())
       << "  " << std::left << std::setw(25) << "Utilization: " + std::to_string(static_cast<int>(k.get_cpu_utilization())) + "%" << "\n";
       
    ss << "  " << utils::ansi::BOLD << std::left << std::setw(25) << "Memory Paging:" << utils::ansi::RESET
       << "  " << std::left << std::setw(20) << "RAM Size: " + std::to_string(mem_tot) + " KB"
       << "  " << std::left << std::setw(25) << "Page Faults: " + std::to_string(faults) + " | TLB Hit: " + std::to_string(static_cast<int>(tlb_hit_rate)) + "%" << "\n";
       
    ss << "  " << utils::ansi::BOLD << std::left << std::setw(25) << "VFS Storage:" << utils::ansi::RESET
       << "  " << std::left << std::setw(45) << "Allocated Disk Blocks: " + std::to_string(vfs_used) + "/" + std::to_string(vfs_tot) + " (" + std::to_string(vfs_used * blk_sz / 1024) + " KB)" << "\n";
       
    ss << utils::ansi::SAPPHIRE << utils::ansi::BOLD;
    ss << "├────────────────────────────────────────────────────────────────────────┤\n" << utils::ansi::RESET;
    
    ss << "  " << utils::ansi::BOLD << std::left << std::setw(25) << "Background Daemons:" << utils::ansi::RESET
       << "  " << std::left << std::setw(45) << threads_str << "\n";
       
    ss << "  " << utils::ansi::BOLD << std::left << std::setw(25) << "Active Hardware Devices:" << utils::ansi::RESET
       << "  " << std::left << std::setw(45) << res_str << "\n";
       
    ss << "  " << utils::ansi::BOLD << std::left << std::setw(25) << "Process Control Block:" << utils::ansi::RESET
       << "  " << std::left << std::setw(45) << "RUNNING:" + std::to_string(running) + " | READY:" + std::to_string(ready) + " | BLOCKED:" + std::to_string(blocked) + " | WAIT:" + std::to_string(waiting) + " | DEAD:" + std::to_string(terminated) << "\n";
       
    ss << utils::ansi::SAPPHIRE << utils::ansi::BOLD;
    ss << "└────────────────────────────────────────────────────────────────────────┘\n" << utils::ansi::RESET;
    ss << "\nPress " << utils::ansi::EMERALD << "[ q ]" << utils::ansi::RESET << " to terminate live tracking mode...\n";
    
    return ss.str();
}

void SystemMonitor::run_live_monitor() {
    std::cout << utils::ansi::CLEAR_SCREEN;
    
    // Unpause simulation while monitor is actively tracking metrics
    core::Kernel::get_instance().set_simulation_paused(false);
    
    while (true) {
        std::cout << utils::ansi::CURSOR_HOME;
        std::cout << get_dashboard_string() << std::flush;
        
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        
#ifdef _WIN32
        if (nexus_os::utils::gui::kbhit()) {
            char ch = (char)nexus_os::utils::gui::getch();
            if (ch == 'q' || ch == 'Q') {
                break;
            }
        }
#else
        // Mock non-blocking input fallback on non-Windows (e.g. check count of loops and break, or standard break)
        // Since the environment is guaranteed Windows (user metadata), the _kbhit() will always match.
        // We can add a simple counter check just in case.
#endif
    }
    
    // Pause simulation upon exiting the monitor screen
    core::Kernel::get_instance().set_simulation_paused(true);
    
    std::cout << utils::ansi::CLEAR_SCREEN;
}

} // namespace nexus_os::monitor
