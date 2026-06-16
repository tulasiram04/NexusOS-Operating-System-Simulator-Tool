#include "nexus_os/core/kernel.hpp"
#include "nexus_os/core/boot.hpp"
#include "nexus_os/scheduler/schedulers.hpp"
#include "nexus_os/thread/thread_manager.hpp"
#include "nexus_os/shell/shell.hpp"
#include <chrono>
#include <thread>
#include <iostream>

namespace nexus_os::core {

Kernel& Kernel::get_instance() {
    static Kernel instance;
    return instance;
}

Kernel::Kernel() 
    : security_module_(user_manager_),
      deadlock_manager_(resource_manager_),
      scheduler_(nullptr), 
      active_algo_(SchedulingAlgorithm::ROUND_ROBIN),
      current_tick_(0), 
      system_running_(false),
      simulation_paused_(true) {}

Kernel::~Kernel() {
    shutdown();
}

void Kernel::boot() {
    std::lock_guard<std::mutex> lock(kernel_mutex_);
    if (system_running_) return;
    
    // 1. Initialize Logger
    Logger::get_instance().init("logs/kernel.bin");
    Logger::get_instance().log(LogSeverity::INFO, "Kernel", "Boot process initiated.");
    
    // 2. Render boot screen animation
    BootManager boot_mgr;
    boot_mgr.render_boot_screen();
    
    // 3. Load configurations
    config_manager_.load("data/sys_config.txt");
    
    // 4. Initialize subsystems
    init_subsystems();
    
    // 5. Start background services
    system_running_ = true;
    start_daemon_threads();
    
    Logger::get_instance().log(LogSeverity::INFO, "Kernel", "NexusOS booted successfully.");
}

void Kernel::init_subsystems() {
    user_manager_.init("data/users.bin");
    
    uint32_t ram_size = std::stoi(config_manager_.get("ram_size_kb", "4096"));
    uint32_t pg_size = std::stoi(config_manager_.get("page_size_bytes", "4096"));
    memory_manager_.init(ram_size, pg_size);
    
    process_manager_.init(memory_manager_);
    
    uint32_t vfs_blocks = std::stoi(config_manager_.get("vfs_disk_size_kb", "10240")) * 1024 / 512;
    vfs_.init("data/disk.bin", vfs_blocks, 512);
    
    resource_manager_.init();
    
    // Set default scheduler based on config
    std::string default_sched = config_manager_.get("default_scheduler", "ROUND_ROBIN");
    if (default_sched == "FCFS") active_algo_ = SchedulingAlgorithm::FCFS;
    else if (default_sched == "SJF") active_algo_ = SchedulingAlgorithm::SJF;
    else if (default_sched == "PRIORITY") active_algo_ = SchedulingAlgorithm::PRIORITY;
    else if (default_sched == "MLQ") active_algo_ = SchedulingAlgorithm::MLQ;
    else if (default_sched == "MLFQ") active_algo_ = SchedulingAlgorithm::MLFQ;
    else active_algo_ = SchedulingAlgorithm::ROUND_ROBIN;
    
    set_active_scheduler(active_algo_);
}

void Kernel::start_daemon_threads() {
    // 1. Scheduler Daemon: Runs CPU execution cycles every 150ms (only if simulation is not paused)
    threads::ThreadManager::get_instance().start_system_thread("Scheduler_Daemon", [this](std::atomic<bool>& running) {
        while (running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            if (!this->is_simulation_paused()) {
                this->tick_system(false);
            }
        }
    });
    
    // 2. Resource/Deadlock Monitor: Scans for deadlocks every 2 seconds
    threads::ThreadManager::get_instance().start_system_thread("Resource_Monitor", [this](std::atomic<bool>& running) {
        while (running) {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            std::vector<int> deadlocked_pids;
            if (this->deadlock_manager_.detect_deadlock(deadlocked_pids)) {
                if (auto* s = shell::Shell::get_instance()) {
                    s->trigger_notification("DEADLOCK DETECTED");
                }
                std::vector<int> recovered;
                this->deadlock_manager_.resolve_deadlock(recovered);
            }
        }
    });
}

void Kernel::shutdown() {
    std::lock_guard<std::mutex> lock(kernel_mutex_);
    if (!system_running_) return;
    
    Logger::get_instance().log(LogSeverity::INFO, "Kernel", "Initiating system shutdown.");
    
    // Stop system background threads
    threads::ThreadManager::get_instance().stop_all_threads();
    
    // Save state
    config_manager_.save("data/sys_config.txt");
    vfs_.save_to_disk();
    
    system_running_ = false;
    
    Logger::get_instance().log(LogSeverity::INFO, "Kernel", "System halted.");
    Logger::get_instance().shutdown();
}

void Kernel::tick_system(bool print_output) {
    std::lock_guard<std::mutex> lock(kernel_mutex_);
    if (!system_running_) return;
    
    uint32_t tick = ++current_tick_;
    
    if (print_output) {
        std::cout << "\nTick " << tick << "\n";
    }
    
    // Tick scheduler internals (Round Robin quantum counts, MLFQ queue feedback, etc.)
    if (scheduler_) {
        scheduler_->tick(tick);
    }
    
    // Get all processes in system
    auto processes = process_manager_.get_all_processes();
    
    // Select process to run on CPU
    std::shared_ptr<process::PCB> running_proc = nullptr;
    if (scheduler_) {
        running_proc = scheduler_->select_next_process(tick);
    }
    
    // Record Gantt chart timeline history (limit to last 40 ticks for clean formatting)
    std::string current_run_name = running_proc ? running_proc->name : "IDLE";
    gantt_history_.push_back(current_run_name);
    if (gantt_history_.size() > 40) {
        gantt_history_.erase(gantt_history_.begin());
    }
    
    if (running_proc) {
        cpu_busy_ticks_++;
        
        // Detect and handle context switches
        if (last_running_pid_ != 0 && last_running_pid_ != running_proc->pid) {
            context_switch_count_++;
            if (auto* s = shell::Shell::get_instance()) {
                s->trigger_notification("Context Switch (PID " + std::to_string(running_proc->pid) + ")");
            }
            if (print_output) {
                std::cout << "Context Switch\n";
            }
        }
        
        if (print_output) {
            std::cout << "Running " << running_proc->name << " PID" << running_proc->pid << "\n";
        }
        
        // State transition: READY -> RUNNING
        if (running_proc->state == ProcessState::READY) {
            running_proc->state = ProcessState::RUNNING;
            Logger::get_instance().log(LogSeverity::INFO, "Scheduler", 
                "Process Dispatch -> Running PID " + std::to_string(running_proc->pid) + " (" + running_proc->name + ")");
        }
        
        // Response time calculation
        if (running_proc->start_time == -1) {
            running_proc->start_time = tick;
            running_proc->response_time = tick - running_proc->arrival_time;
        }
        
        // Simulate Memory Page Access during processing
        if (!running_proc->page_references.empty()) {
            uint32_t page_num = running_proc->page_references[running_proc->current_page_ref_idx];
            
            bool tlb_hit = false, page_fault = false;
            bool write_op = (page_num % 2 == 0);
            
            std::string rep_policy_str = config_manager_.get("replacement_policy", "LRU");
            PageReplacementAlgorithm rep_algo = PageReplacementAlgorithm::LRU;
            if (rep_policy_str == "FIFO") rep_algo = PageReplacementAlgorithm::FIFO;
            else if (rep_policy_str == "OPTIMAL") rep_algo = PageReplacementAlgorithm::OPTIMAL;
            
            memory_manager_.access_page(running_proc->pid, page_num, rep_algo, write_op, tlb_hit, page_fault);
            
            running_proc->current_page_ref_idx = (running_proc->current_page_ref_idx + 1) % running_proc->page_references.size();
        }
        
        // Decrement processing burst time
        if (running_proc->burst_time > 0) {
            running_proc->burst_time--;
        }
        
        if (print_output) {
            std::cout << "Remaining Burst " << running_proc->burst_time << "\n";
        }
        
        last_running_pid_ = running_proc->pid;
        
        // Check if finished
        if (running_proc->burst_time == 0) {
            running_proc->state = ProcessState::TERMINATED;
            running_proc->completion_time = tick;
            running_proc->turnaround_time = running_proc->completion_time - running_proc->arrival_time;
            running_proc->waiting_time = running_proc->turnaround_time - running_proc->total_burst_time;
            
            completed_processes_count_++;
            if (auto* s = shell::Shell::get_instance()) {
                s->trigger_notification("Process Finished (PID " + std::to_string(running_proc->pid) + ")");
            }
            
            // Free allocated memory and resources
            memory_manager_.deallocate_memory(running_proc->pid);
            resource_manager_.release_all_resources(running_proc->pid);
            
            Logger::get_instance().log(LogSeverity::INFO, "Scheduler", 
                "Process Completed -> Terminated PID " + std::to_string(running_proc->pid) + " (" + running_proc->name + ")");
            
            // Clear last running PID since it terminated
            last_running_pid_ = 0;
        }
    } else {
        cpu_idle_ticks_++;
        if (print_output) {
            std::cout << "CPU Idle\n";
        }
        last_running_pid_ = 0;
    }
    
    // Accumulate metrics for waiting queue
    for (auto& proc : processes) {
        if (proc->state == ProcessState::READY) {
            proc->waiting_time++;
        }
    }
}

void Kernel::set_active_scheduler(SchedulingAlgorithm algo) {
    // Collect existing processes to migrate them to new scheduler queues
    std::vector<std::shared_ptr<process::PCB>> old_ready;
    if (scheduler_) {
        old_ready = scheduler_->get_ready_queue();
    }
    
    // Create new strategy
    switch (algo) {
        case SchedulingAlgorithm::FCFS:
            scheduler_ = std::make_shared<scheduler::FCFSScheduler>();
            break;
        case SchedulingAlgorithm::SJF:
            scheduler_ = std::make_shared<scheduler::SJFScheduler>(true); // Preemptive SRTF
            break;
        case SchedulingAlgorithm::ROUND_ROBIN: {
            uint32_t quantum = std::stoi(config_manager_.get("quantum", "2"));
            scheduler_ = std::make_shared<scheduler::RRScheduler>(quantum);
            break;
        }
        case SchedulingAlgorithm::PRIORITY:
            scheduler_ = std::make_shared<scheduler::PriorityScheduler>(true); // Preemptive Priority
            break;
        case SchedulingAlgorithm::MLQ:
            scheduler_ = std::make_shared<scheduler::MLQScheduler>();
            break;
        case SchedulingAlgorithm::MLFQ:
            scheduler_ = std::make_shared<scheduler::MLFQScheduler>();
            break;
    }
    
    active_algo_ = algo;
    if (auto* s = shell::Shell::get_instance()) {
        s->trigger_notification("Scheduler Switched (" + to_string(algo) + ")");
    }
    
    // Migrate processes
    for (auto& p : old_ready) {
        if (p->state == ProcessState::READY || p->state == ProcessState::RUNNING) {
            scheduler_->add_process(p);
        }
    }
    
    Logger::get_instance().log(LogSeverity::INFO, "Kernel", 
        "Swapped CPU scheduler at runtime to: " + to_string(algo));
}

SchedulingAlgorithm Kernel::get_active_scheduler_type() const {
    return active_algo_;
}

double Kernel::get_cpu_utilization() const {
    uint32_t total = cpu_busy_ticks_ + cpu_idle_ticks_;
    if (total == 0) return 0.0;
    return (static_cast<double>(cpu_busy_ticks_) / total) * 100.0;
}

double Kernel::get_cpu_throughput() const {
    if (current_tick_ == 0) return 0.0;
    // 1 tick = 150ms = 0.15s
    double total_sec = current_tick_ * 0.15;
    return completed_processes_count_ / total_sec;
}

void Kernel::get_scheduler_averages(double& avg_waiting_time, double& avg_turnaround_time, double& avg_response_time) const {
    auto processes = const_cast<process::ProcessManager&>(process_manager_).get_all_processes();
    
    double wait_sum = 0, ta_sum = 0, resp_sum = 0;
    uint32_t count = 0;
    
    for (const auto& proc : processes) {
        if (proc->state == ProcessState::TERMINATED) {
            wait_sum += proc->waiting_time;
            ta_sum += proc->turnaround_time;
            resp_sum += proc->response_time;
            count++;
        }
    }
    
    if (count == 0) {
        avg_waiting_time = 0.0;
        avg_turnaround_time = 0.0;
        avg_response_time = 0.0;
    } else {
        avg_waiting_time = wait_sum / count;
        avg_turnaround_time = ta_sum / count;
        avg_response_time = resp_sum / count;
    }
}

} // namespace nexus_os::core
