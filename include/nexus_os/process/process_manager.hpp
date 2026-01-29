#ifndef NEXUS_OS_PROCESS_MANAGER_HPP
#define NEXUS_OS_PROCESS_MANAGER_HPP

#include "nexus_os/process/pcb.hpp"
#include "nexus_os/memory/memory_manager.hpp"
#include <unordered_map>
#include <vector>
#include <mutex>
#include <memory>

namespace nexus_os::process {

class ProcessManager {
public:
    ProcessManager();
    void init(memory::MemoryManager& memory_manager);
    
    std::shared_ptr<PCB> create_process(const std::string& name, uint32_t priority, uint32_t burst_time, uint32_t memory_size, int parent_pid = 0);
    bool terminate_process(int pid);
    
    bool suspend_process(int pid);
    bool resume_process(int pid);
    bool block_process(int pid, const std::string& resource_name);
    bool unblock_process(int pid);
    
    std::shared_ptr<PCB> get_process(int pid);
    std::vector<std::shared_ptr<PCB>> get_all_processes();
    
private:
    std::mutex proc_mutex_;
    memory::MemoryManager* memory_manager_ = nullptr;
    
    std::unordered_map<int, std::shared_ptr<PCB>> process_table_;
    int next_pid_ = 100; // Start PIDs at 100 for visual clarity
    
    void terminate_children_recursive(int parent_pid);
};

} // namespace nexus_os::process

#endif // NEXUS_OS_PROCESS_MANAGER_HPP
        