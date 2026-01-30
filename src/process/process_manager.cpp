#include "nexus_os/process/process_manager.hpp"
#include "nexus_os/core/logger.hpp"
#include <random>
#include <algorithm>

namespace nexus_os::process {

ProcessManager::ProcessManager() {}

void ProcessManager::init(memory::MemoryManager& memory_manager) {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    memory_manager_ = &memory_manager;
    process_table_.clear();
    next_pid_ = 100;
}

std::shared_ptr<PCB> ProcessManager::create_process(const std::string& name, uint32_t priority, uint32_t burst_time, uint32_t memory_size, int parent_pid) {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    
    // Allocate memory
    uint32_t mem_addr = 0;
    if (memory_manager_) {
        // Allocate using First Fit by default or best fit
        bool alloc_ok = memory_manager_->allocate_memory(next_pid_, memory_size, core::MemoryAllocationPolicy::FIRST_FIT, mem_addr);
        if (!alloc_ok) {
            core::Logger::get_instance().log(core::LogSeverity::ERR, "ProcessManager", 
                "Failed to spawn process '" + name + "': Out of memory");
            return nullptr;
        }
    }
    
    auto pcb = std::make_shared<PCB>();
    pcb->pid = next_pid_++;
    pcb->ppid = parent_pid;
    pcb->name = name;
    pcb->state = core::ProcessState::READY;
    pcb->priority = priority;
    pcb->burst_time = burst_time;
    pcb->total_burst_time = burst_time;
    pcb->memory_size = memory_size;
    pcb->memory_addr = mem_addr;
    
    // Generate simulated page references for memory paging tests (e.g. 10 random page lookups)
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<uint32_t> page_dist(0, 15); // Pages 0-15
    for (int i = 0; i < 15; ++i) {
        pcb->page_references.push_back(page_dist(gen));
    }
    
    // Add to process table
    process_table_[pcb->pid] = pcb;
    
    // Register child in parent
    if (parent_pid != 0) {
        auto parent_it = process_table_.find(parent_pid);
        if (parent_it != process_table_.end()) {
            parent_it->second->child_pids.push_back(pcb->pid);
        }
    }
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ProcessManager", 
        "Spawning process: " + name + " (PID: " + std::to_string(pcb->pid) + ", Priority: " + std::to_string(priority) + ")");
        
    return pcb;
}

bool ProcessManager::terminate_process(int pid) {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    auto it = process_table_.find(pid);
    if (it == process_table_.end() || it->second->state == core::ProcessState::TERMINATED) {
        return false;
    }
    
    auto pcb = it->second;
    pcb->state = core::ProcessState::TERMINATED;
    
    // Release memory
    if (memory_manager_) {
        memory_manager_->deallocate_memory(pid);
    }
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ProcessManager", 
        "Terminated process: " + pcb->name + " (PID: " + std::to_string(pid) + ")");
        
    // Terminate children
    terminate_children_recursive(pid);
    
    return true;
}

void ProcessManager::terminate_children_recursive(int parent_pid) {
    // Collect child PIDs to avoid deadlock/iterator issues
    std::vector<int> children;
    auto parent_it = process_table_.find(parent_pid);
    if (parent_it != process_table_.end()) {
        children = parent_it->second->child_pids;
    }
    
    for (int child_pid : children) {
        auto it = process_table_.find(child_pid);
        if (it != process_table_.end() && it->second->state != core::ProcessState::TERMINATED) {
            it->second->state = core::ProcessState::TERMINATED;
            if (memory_manager_) {
                memory_manager_->deallocate_memory(child_pid);
            }
            core::Logger::get_instance().log(core::LogSeverity::INFO, "ProcessManager", 
                "Cascading Terminate: PID " + std::to_string(child_pid) + " (Child of " + std::to_string(parent_pid) + ")");
            terminate_children_recursive(child_pid);
        }
    }
}

bool ProcessManager::suspend_process(int pid) {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    auto it = process_table_.find(pid);
    if (it == process_table_.end() || it->second->state == core::ProcessState::TERMINATED) return false;
    
    it->second->state = core::ProcessState::WAITING;
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ProcessManager", "Suspended PID: " + std::to_string(pid));
    return true;
}

bool ProcessManager::resume_process(int pid) {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    auto it = process_table_.find(pid);
    if (it == process_table_.end() || it->second->state == core::ProcessState::TERMINATED) return false;
    
    it->second->state = core::ProcessState::READY;
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ProcessManager", "Resumed PID: " + std::to_string(pid));
    return true;
}

bool ProcessManager::block_process(int pid, const std::string& resource_name) {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    auto it = process_table_.find(pid);
    if (it == process_table_.end() || it->second->state == core::ProcessState::TERMINATED) return false;
    
    it->second->state = core::ProcessState::BLOCKED;
    it->second->requested_resource = resource_name;
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ProcessManager", 
        "Blocked PID " + std::to_string(pid) + " awaiting resource: " + resource_name);
    return true;
}

bool ProcessManager::unblock_process(int pid) {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    auto it = process_table_.find(pid);
    if (it == process_table_.end() || it->second->state == core::ProcessState::TERMINATED) return false;
    
    it->second->state = core::ProcessState::READY;
    it->second->requested_resource = "";
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ProcessManager", "Unblocked PID " + std::to_string(pid));
    return true;
}

std::shared_ptr<PCB> ProcessManager::get_process(int pid) {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    auto it = process_table_.find(pid);
    if (it != process_table_.end()) return it->second;
    return nullptr;
}

std::vector<std::shared_ptr<PCB>> ProcessManager::get_all_processes() {
    std::lock_guard<std::mutex> lock(proc_mutex_);
    std::vector<std::shared_ptr<PCB>> list;
    for (const auto& [_, pcb] : process_table_) {
        list.push_back(pcb);
    }
    return list;
}

} // namespace nexus_os::process
