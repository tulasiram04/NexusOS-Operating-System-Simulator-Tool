#ifndef NEXUS_OS_KERNEL_HPP
#define NEXUS_OS_KERNEL_HPP

#include "nexus_os/core/config.hpp"
#include "nexus_os/core/logger.hpp"
#include "nexus_os/users/user_manager.hpp"
#include "nexus_os/security/security_module.hpp"
#include "nexus_os/process/process_manager.hpp"
#include "nexus_os/memory/memory_manager.hpp"
#include "nexus_os/filesystem/vfs.hpp"
#include "nexus_os/resource/resource_manager.hpp"
#include "nexus_os/deadlock/deadlock_manager.hpp"
#include "nexus_os/scheduler/cpu_scheduler.hpp"
#include "nexus_os/core/types.hpp"
#include <memory>
#include <mutex>
#include <atomic>

namespace nexus_os::core {

class Kernel {
public:
    static Kernel& get_instance();
    
    void boot();
    void shutdown();
    
    // Subsystem getters
    ConfigManager& get_config_manager() { return config_manager_; }
    users::UserManager& get_user_manager() { return user_manager_; }
    security::SecurityModule& get_security_module() { return security_module_; }
    process::ProcessManager& get_process_manager() { return process_manager_; }
    memory::MemoryManager& get_memory_manager() { return memory_manager_; }
    filesystem::VFS& get_vfs() { return vfs_; }
    resource::ResourceManager& get_resource_manager() { return resource_manager_; }
    deadlock::DeadlockManager& get_deadlock_manager() { return deadlock_manager_; }
    
    // CPU Ticker Execution Loop
    void tick_system(bool print_output = false);
    uint32_t get_current_tick() const { return current_tick_; }
    
    // Scheduler Strategy Manipulation
    void set_active_scheduler(SchedulingAlgorithm algo);
    SchedulingAlgorithm get_active_scheduler_type() const;
    std::shared_ptr<scheduler::CPUScheduler> get_active_scheduler() { return scheduler_; }
    
    // Metrics
    double get_cpu_utilization() const;
    double get_cpu_throughput() const;
    void get_scheduler_averages(double& avg_waiting_time, double& avg_turnaround_time, double& avg_response_time) const;
    
    bool is_system_running() const { return system_running_; }
    
    bool is_simulation_paused() const { return simulation_paused_; }
    void set_simulation_paused(bool paused) { simulation_paused_ = paused; }
    
    std::vector<std::string> get_gantt_history() const {
        std::lock_guard<std::mutex> lock(kernel_mutex_);
        return gantt_history_;
    }
    
    uint32_t get_context_switch_count() const {
        std::lock_guard<std::mutex> lock(kernel_mutex_);
        return context_switch_count_;
    }
    
private:
    Kernel();
    ~Kernel();
    
    Kernel(const Kernel&) = delete;
    Kernel& operator=(const Kernel&) = delete;
    
    void init_subsystems();
    void start_daemon_threads();
    
    // Subsystems
    ConfigManager config_manager_;
    users::UserManager user_manager_;
    security::SecurityModule security_module_;
    process::ProcessManager process_manager_;
    memory::MemoryManager memory_manager_;
    filesystem::VFS vfs_;
    resource::ResourceManager resource_manager_;
    deadlock::DeadlockManager deadlock_manager_;
    
    std::shared_ptr<scheduler::CPUScheduler> scheduler_;
    SchedulingAlgorithm active_algo_;
    
    std::atomic<uint32_t> current_tick_;
    std::atomic<bool> system_running_;
    std::atomic<bool> simulation_paused_;
    
    int last_running_pid_ = 0;
    uint32_t context_switch_count_ = 0;
    std::vector<std::string> gantt_history_;
    
    // Scheduler Metric Stats
    uint32_t cpu_idle_ticks_ = 0;
    uint32_t cpu_busy_ticks_ = 0;
    uint32_t completed_processes_count_ = 0;
    
    mutable std::mutex kernel_mutex_;
};

} // namespace nexus_os::core

#endif // NEXUS_OS_KERNEL_HPP
